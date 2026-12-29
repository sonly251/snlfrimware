#ifndef _snl_mp3_player_h
#define _snl_mp3_player_h
// ============================================================================
//  mp3_player.h — MP3-плеер: файлы с SD-карты -> декодер Helix (библиотека «libhelix») -> I2S -> MAX98357A.
//
//  Управление:
//    Экран плеера : LEFT/RIGHT — предыдущий/следующий трек, UP/DOWN — громкость,
//                   OK — Play/Pause, удержание OK — Stop, BACK — список треков
//    Список       : UP/DOWN — выбор, OK — играть, LEFT/RIGHT — режим (все / один / случайно),
//                   BACK — выход в меню (музыка продолжает играть в фоне)
//  Треки ищутся в /music (рекурсивно, глубина 3), а если такой папки нет — по всей карте (глубина 2).
//  Громкость и режим сохраняются в EEPROM. Декодирование идёт в аудио-задаче (ядро 0), UI не блокируется.
// ============================================================================

#include <EEPROM.h>
#include <MP3DecoderHelix.h>
#include <strings.h>
#include "ui_kit.h"

using namespace libhelix;

#define MP3_MAX_TRACKS   400
#define MP3_PATH_LEN     120
#define MP3_SLICE        256          // сколько байт отдаём декодеру за один вызов (ограничивает всплеск PCM)
#define MP3_RDBUF        4096         // буфер чтения с SD (в PSRAM)

// ---------------------------------------------------------------- состояние
static char    (*mp3Paths)[MP3_PATH_LEN] = nullptr;      // пути (PSRAM)
static uint16_t  mp3Ord[MP3_MAX_TRACKS];                 // позиция в списке -> индекс в mp3Paths (после сортировки)
static int       mp3Count = 0;
static bool      mp3Scanned = false;
static int       mp3Cur = -1;                            // позиция загруженного трека, -1 — ничего
static int       mp3Sel = 0;                             // курсор в списке
static uint8_t   mp3Mode = 0;                            // 0 — все по кругу, 1 — один трек, 2 — случайно
static int       mp3Hist[12];
static int       mp3HistN = 0;

static File      mp3File;
static bool      mp3FileOpen = false;
static uint8_t*  mp3Rd = nullptr;
static size_t    mp3RdLen = 0, mp3RdPos = 0;
static uint32_t  mp3FileSize = 0, mp3AudioStart = 0;
static volatile uint32_t mp3BytesRead = 0;
static bool      mp3DecOn = false;
static volatile bool mp3InfoSet = false;
static volatile uint32_t mp3BitRate = 0;
static volatile uint32_t mp3SampRate = 44100;
static char      mp3Title[72];
static char      mp3Artist[56];

static uint8_t   mp3View = 0;                            // 0 — плеер, 1 — список
static bool      mp3UiInit = false;
static UiKey     mp3kL, mp3kR, mp3kU, mp3kD, mp3kOk, mp3kBk;
static uint32_t  mp3FlashL = 0, mp3FlashR = 0, mp3FlashOk = 0;
static char      mp3ToastTxt[24];
static uint32_t  mp3ToastUntil = 0;
static float     mp3ListPos = 0, mp3EqLvl[8];
static float     mp3VinylAng = 0;
static uint32_t  mp3SaveDue = 0;                         // отложенное сохранение громкости (EEPROM не мучаем на каждом шаге)
static uint32_t  mp3SwitchT = 0;                         // момент смены трека (для анимации появления названия)

static bool mp3NeedsSd() { return mp3FileOpen; }

// Интернет-радио (radio.h) использует тот же декодер и аудио-движок: пока оно играет, MP3 с SD запускать нельзя без остановки радио.
static volatile bool radioActive = false;
static void radioStopNet();

// ---------------------------------------------------------------- EEPROM
static void mp3LoadSettings() {
  Preferences p; p.begin("snlrec", false);
  int v = p.getInt("vol", -1);
  p.end();
  if (v < 0) {                                 // старая шкала 0..30 -> новая 0..50
    const uint8_t old = EEPROM.read(EE_SFX_VOL);
    v = old <= 30 ? old * 5 / 3 : 33;
  }
  audioSetSfxVolume(v);
  uint8_t m = EEPROM.read(EE_MP3_MODE);
  mp3Mode = (m <= 2) ? m : 0;
}
static void mp3SaveSettings() {
  { Preferences p; p.begin("snlrec", false); p.putInt("vol", audioGetSfxVolume()); p.end(); }
  EEPROM.write(EE_MP3_MODE, mp3Mode);
  EEPROM.commit();
}

// ---------------------------------------------------------------- текст: любые кодировки -> UTF-8 (латиница + кириллица)
static void mp3PutCp(char* out, size_t cap, size_t& n, uint32_t cp) {
  if (cp < 0x20) return;
  if (cp < 0x80) { if (n + 1 < cap) out[n++] = (char)cp; return; }
  if ((cp >= 0x410 && cp <= 0x44F) || cp == 0x401 || cp == 0x451) {
    if (n + 2 < cap) { out[n++] = (char)(0xC0 | (cp >> 6)); out[n++] = (char)(0x80 | (cp & 0x3F)); }
    return;
  }
  if (n + 1 < cap) out[n++] = '?';
}
static uint32_t mp3Cp1251(uint8_t b) {
  if (b >= 0xC0) return 0x410 + (b - 0xC0);
  if (b == 0xA8) return 0x401;
  if (b == 0xB8) return 0x451;
  return '?';
}
static bool mp3ValidUtf8(const uint8_t* b, size_t n) {
  for (size_t i = 0; i < n;) {
    uint8_t c = b[i];
    int k = (c < 0x80) ? 0 : ((c & 0xE0) == 0xC0) ? 1 : ((c & 0xF0) == 0xE0) ? 2 : ((c & 0xF8) == 0xF0) ? 3 : -1;
    if (k < 0) return false;
    for (int j = 1; j <= k; j++) if (i + j >= n || (b[i + j] & 0xC0) != 0x80) return false;
    i += 1 + k;
  }
  return true;
}
static void mp3DecodeText(const uint8_t* b, size_t n, uint8_t enc, char* out, size_t cap) {
  size_t o = 0;
  if (enc == 1 || enc == 2) {                                   // UTF-16 (с BOM / BE)
    bool le = false; size_t i = 0;
    if (enc == 1 && n >= 2) { if (b[0] == 0xFF && b[1] == 0xFE) { le = true; i = 2; } else if (b[0] == 0xFE && b[1] == 0xFF) { i = 2; } }
    for (; i + 1 < n; i += 2) {
      uint32_t cp = le ? (b[i] | (b[i + 1] << 8)) : ((b[i] << 8) | b[i + 1]);
      if (cp == 0) break;
      mp3PutCp(out, cap, o, cp);
    }
  } else if (enc == 3 || (enc == 0 && mp3ValidUtf8(b, n))) {    // UTF-8
    for (size_t i = 0; i < n && b[i];) {
      uint8_t c = b[i]; uint32_t cp; int k;
      if (c < 0x80) { cp = c; k = 0; }
      else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; k = 1; }
      else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; k = 2; }
      else { cp = c & 0x07; k = 3; }
      for (int j = 1; j <= k && i + j < n; j++) cp = (cp << 6) | (b[i + j] & 0x3F);
      i += 1 + k;
      mp3PutCp(out, cap, o, cp);
    }
  } else {                                                       // ISO-8859-1 / чаще всего CP1251 с неверной меткой
    for (size_t i = 0; i < n && b[i]; i++) mp3PutCp(out, cap, o, b[i] < 0x80 ? b[i] : mp3Cp1251(b[i]));
  }
  out[o] = 0;
}

// Читает ID3v2 (TIT2/TPE1), определяет начало аудио. Файл остаётся открытым, позиция — на начале аудио.
static void mp3ParseTags(const char* path) {
  mp3Title[0] = 0; mp3Artist[0] = 0; mp3AudioStart = 0;
  uint8_t h[10];
  mp3File.seek(0);
  if (mp3File.read(h, 10) == 10 && memcmp(h, "ID3", 3) == 0) {
    uint8_t ver = h[3];
    uint32_t tagSize = ((uint32_t)(h[6] & 0x7F) << 21) | ((uint32_t)(h[7] & 0x7F) << 14) | ((uint32_t)(h[8] & 0x7F) << 7) | (h[9] & 0x7F);
    uint32_t end = 10 + tagSize;
    mp3AudioStart = end + ((h[5] & 0x10) ? 10 : 0);
    uint32_t pos = 10;
    if ((h[5] & 0x40) && ver >= 3) {                              // расширенный заголовок — пропускаем
      uint8_t e[4];
      if (mp3File.read(e, 4) == 4) {
        uint32_t es = (ver == 4) ? (((uint32_t)(e[0] & 0x7F) << 21) | ((uint32_t)(e[1] & 0x7F) << 14) | ((uint32_t)(e[2] & 0x7F) << 7) | (e[3] & 0x7F))
                                 : (((uint32_t)e[0] << 24) | ((uint32_t)e[1] << 16) | ((uint32_t)e[2] << 8) | e[3]) + 4;
        pos += es;
      }
    }
    for (int guard = 0; guard < 80 && pos + 10 <= end; guard++) {
      mp3File.seek(pos);
      char id[5] = {0}; uint32_t sz = 0; uint32_t hl;
      if (ver == 2) {
        uint8_t fh[6]; if (mp3File.read(fh, 6) != 6) break;
        memcpy(id, fh, 3); sz = ((uint32_t)fh[3] << 16) | ((uint32_t)fh[4] << 8) | fh[5]; hl = 6;
        if (!strcmp(id, "TT2")) strcpy(id, "TIT2"); else if (!strcmp(id, "TP1")) strcpy(id, "TPE1");
      } else {
        uint8_t fh[10]; if (mp3File.read(fh, 10) != 10) break;
        memcpy(id, fh, 4);
        sz = (ver == 4) ? (((uint32_t)(fh[4] & 0x7F) << 21) | ((uint32_t)(fh[5] & 0x7F) << 14) | ((uint32_t)(fh[6] & 0x7F) << 7) | (fh[7] & 0x7F))
                        : (((uint32_t)fh[4] << 24) | ((uint32_t)fh[5] << 16) | ((uint32_t)fh[6] << 8) | fh[7]);
        hl = 10;
      }
      if (id[0] == 0 || sz == 0 || pos + hl + sz > end) break;
      bool isT = !strcmp(id, "TIT2"), isA = !strcmp(id, "TPE1");
      if ((isT && !mp3Title[0]) || (isA && !mp3Artist[0])) {
        uint8_t buf[160];
        uint32_t rd = sz > sizeof(buf) ? sizeof(buf) : sz;
        if (mp3File.read(buf, rd) == (int)rd && rd >= 2) {
          if (isT) mp3DecodeText(buf + 1, rd - 1, buf[0], mp3Title, sizeof(mp3Title));
          else     mp3DecodeText(buf + 1, rd - 1, buf[0], mp3Artist, sizeof(mp3Artist));
        }
      }
      pos += hl + sz;
      if (mp3Title[0] && mp3Artist[0]) break;
    }
  }
  mp3File.seek(mp3AudioStart);
  if (!mp3Title[0]) {                                              // нет тега — имя файла без папки и расширения
    const char* nm = strrchr(path, '/'); nm = nm ? nm + 1 : path;
    size_t len = strlen(nm);
    if (len > 4 && !strcasecmp(nm + len - 4, ".mp3")) len -= 4;
    char tmp[72]; if (len > sizeof(tmp) - 1) len = sizeof(tmp) - 1;
    memcpy(tmp, nm, len); tmp[len] = 0;
    mp3DecodeText((const uint8_t*)tmp, len, 3, mp3Title, sizeof(mp3Title));
  }
}

// ---------------------------------------------------------------- декодер
static void mp3PcmCb(MP3FrameInfo &info, short *pcm, size_t len, void *ref) {
  (void)ref;
  if (!mp3InfoSet) {
    mp3InfoSet = true;
    mp3BitRate = (uint32_t)info.bitrate;
    mp3SampRate = (uint32_t)info.samprate;
    audioSetRate((uint32_t)info.samprate);
  }
  audioPcmPush((const int16_t*)pcm, len, info.nChans > 0 ? info.nChans : 2);
}
static MP3DecoderHelix mp3dec(mp3PcmCb);

// Вызывается из аудио-задачи под мьютексом: скармливает декодеру очередной срез файла.
static bool mp3Pump() {
  if (!mp3FileOpen || !mp3Rd) return false;
  if (mp3RdPos >= mp3RdLen) {
    int n = mp3File.read(mp3Rd, MP3_RDBUF);
    if (n <= 0) return false;                                      // конец файла
    mp3RdLen = (size_t)n; mp3RdPos = 0;
  }
  size_t take = mp3RdLen - mp3RdPos;
  if (take > MP3_SLICE) take = MP3_SLICE;
  size_t off = 0;
  while (off < take) {
    size_t w = mp3dec.write(mp3Rd + mp3RdPos + off, take - off);
    if (w == 0) break;
    off += w;
  }
  mp3RdPos += take;
  mp3BytesRead += (uint32_t)take;
  return true;
}

static bool mp3Alloc() {
  if (!mp3Paths) {
    mp3Paths = (char (*)[MP3_PATH_LEN])heap_caps_malloc((size_t)MP3_MAX_TRACKS * MP3_PATH_LEN, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!mp3Paths) mp3Paths = (char (*)[MP3_PATH_LEN])malloc((size_t)MP3_MAX_TRACKS * MP3_PATH_LEN);
  }
  if (!mp3Rd) {
    mp3Rd = (uint8_t*)heap_caps_malloc(MP3_RDBUF, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!mp3Rd) mp3Rd = (uint8_t*)malloc(MP3_RDBUF);
  }
  return mp3Paths && mp3Rd;
}

#define MP3_PATH(pos) (mp3Paths[mp3Ord[(pos)]])

// закрывает файл и декодер; вызывать под мьютексом аудио
static void mp3CloseLocked() {
  if (mp3FileOpen) { mp3File.close(); mp3FileOpen = false; }
  if (mp3DecOn) { mp3dec.end(); mp3DecOn = false; }
  mp3RdLen = mp3RdPos = 0;
}

static void mp3Stop() {
  if (radioActive) radioStopNet();
  if (audioMusicLock(600)) {
    audioMusicHalt();
    mp3CloseLocked();
    audioMusicUnlock();
  }
  audioMFinished = false;
  mp3BytesRead = 0;
  audioFramesPlayed = 0;
}

static bool mp3Open(int pos) {
  if (pos < 0 || pos >= mp3Count || !mp3Alloc()) return false;
  if (!snlSdMount()) return false;
  if (radioActive) radioStopNet();                                // радио и SD-плеер делят декодер
  if (!audioMusicLock(800)) return false;
  audioMusicHalt();
  mp3CloseLocked();
  bool ok = false;
  mp3File = SD.open(MP3_PATH(pos), FILE_READ);
  if (mp3File) {
    mp3FileOpen = true;
    mp3FileSize = (uint32_t)mp3File.size();
    mp3ParseTags(MP3_PATH(pos));
    mp3InfoSet = false; mp3BitRate = 0; mp3BytesRead = mp3AudioStart;
    mp3RdLen = mp3RdPos = 0;
    mp3DecOn = mp3dec.begin();
    if (mp3DecOn) {
      audioMusicSetPump(mp3Pump);
      audioMusicBegin();
      mp3Cur = pos;
      ok = true;
    } else {
      mp3CloseLocked();
    }
  }
  audioMusicUnlock();
  if (ok) { mp3SwitchT = millis(); mp3VinylAng = 0; }
  return ok;
}

// Один файл по пути, без плейлиста и автоперехода (будильник).
static bool mp3PlayOnce(const char* path) {
  if (!mp3Alloc() || !snlSdMount()) return false;
  if (radioActive) radioStopNet();
  if (!audioMusicLock(800)) return false;
  audioMusicHalt();
  mp3CloseLocked();
  bool ok = false;
  mp3File = SD.open(path, FILE_READ);
  if (mp3File) {
    mp3FileOpen = true;
    mp3FileSize = (uint32_t)mp3File.size();
    mp3ParseTags(path);
    mp3InfoSet = false; mp3BitRate = 0; mp3BytesRead = mp3AudioStart;
    mp3DecOn = mp3dec.begin();
    if (mp3DecOn) {
      audioMusicSetPump(mp3Pump);
      audioMusicBegin();
      audioSoloClip = true;                        // после audioMusicBegin(): он флаг сбрасывает
      mp3Cur = -1;
      ok = true;
    } else {
      mp3CloseLocked();
    }
  }
  audioMusicUnlock();
  return ok;
}

// ---------------------------------------------------------------- навигация
static void mp3HistPush(int p) {
  if (p < 0) return;
  if (mp3HistN == 12) { for (int i = 1; i < 12; i++) mp3Hist[i - 1] = mp3Hist[i]; mp3HistN = 11; }
  mp3Hist[mp3HistN++] = p;
}

// Выбирает следующую позицию. autoAdv — смена по окончанию трека (в режиме «один» остаёмся на нём).
static int mp3PickNext(bool forward, bool autoAdv) {
  if (mp3Count <= 0) return -1;
  if (mp3Cur < 0) return mp3Sel < mp3Count ? mp3Sel : 0;
  if (mp3Mode == 1 && autoAdv) return mp3Cur;
  if (mp3Mode == 2) {
    if (!forward && mp3HistN > 0) return mp3Hist[--mp3HistN];
    if (mp3Count == 1) return 0;
    int n; do { n = (int)random(mp3Count); } while (n == mp3Cur);
    return n;
  }
  int n = mp3Cur + (forward ? 1 : -1);
  if (n >= mp3Count) n = 0;
  if (n < 0) n = mp3Count - 1;
  return n;
}

static bool mp3Go(bool forward, bool autoAdv) {
  int from = mp3Cur;
  for (int tries = 0; tries < 4; tries++) {
    int p = mp3PickNext(forward, autoAdv);
    if (p < 0) return false;
    bool pushHist = (mp3Mode == 2 && forward && from >= 0 && p != from);
    if (mp3Open(p)) { if (pushHist) mp3HistPush(from); mp3Sel = p; return true; }
    mp3Cur = p;                                                   // битый файл — пробуем следующий
    autoAdv = false;
  }
  return false;
}

static void mp3TogglePlay() {
  AudioMusicState st = audioMusicState();
  if (st == AM_PLAYING) audioMusicPause(true);
  else if (st == AM_PAUSED) audioMusicPause(false);
  else { if (mp3Count > 0) mp3Open(mp3Cur >= 0 ? mp3Cur : (mp3Sel < mp3Count ? mp3Sel : 0)); }
}

// Вызывается из loop(): автопереход на следующий трек (работает и когда экран плеера закрыт)
static void mp3Service() {
  if (radioActive) { audioMFinished = false; return; }
  if (audioSoloClip) {                                     // доигрывает одиночный клип (мяу) — следующий трек не включаем
    audioMFinished = false;
    if (audioMState != AM_PLAYING) audioSoloClip = false;
    return;
  }
  if (audioMFinished) {
    audioMFinished = false;
    mp3Go(true, true);
  }
}

static void mp3PauseForSleep() { if (audioMusicState() == AM_PLAYING) audioMusicPause(true); }

static void mp3DrawScan(const char* line);

static bool mp3IsMp3(const char* n) {
  size_t l = strlen(n);
  return l > 4 && !strcasecmp(n + l - 4, ".mp3");
}

static void mp3ScanDir(const char* dir, int depth) {
  File d = SD.open(dir);
  if (!d) return;
  if (!d.isDirectory()) { d.close(); return; }
  while (mp3Count < MP3_MAX_TRACKS) {
    File e = d.openNextFile();
    if (!e) break;
    const char* nm = e.name();
    bool isDir = e.isDirectory();
    char full[MP3_PATH_LEN];
    const char* ep = e.path();
    strncpy(full, ep ? ep : "", sizeof(full) - 1); full[sizeof(full) - 1] = 0;
    bool skip = (nm == nullptr || nm[0] == '.' || !strcasecmp(nm, "System Volume Information"));
    bool isTrack = !skip && !isDir && mp3IsMp3(nm);
    e.close();
    if (skip || !full[0]) continue;
    if (isDir) { if (depth > 0) mp3ScanDir(full, depth - 1); }
    else if (isTrack && strlen(full) < MP3_PATH_LEN - 1) {
      strcpy(mp3Paths[mp3Count], full);
      mp3Ord[mp3Count] = mp3Count;
      mp3Count++;
      if ((mp3Count & 7) == 0) mp3DrawScan(dir);
    }
    yield();
  }
  d.close();
}

static int mp3Cmp(const void* a, const void* b) {
  return strcasecmp(mp3Paths[*(const uint16_t*)a], mp3Paths[*(const uint16_t*)b]);
}

static void mp3Scan() {
  mp3Scanned = true;
  mp3Count = 0;
  if (!mp3Alloc() || !snlSdMount()) return;
  mp3DrawScan("/");
  if (SD.exists("/music")) mp3ScanDir("/music", 3);
  else mp3ScanDir("/", 2);
  if (mp3Count > 1) qsort(mp3Ord, mp3Count, sizeof(uint16_t), mp3Cmp);
  mp3Cur = -1;
  mp3Sel = 0;
  mp3HistN = 0;
}

// ---------------------------------------------------------------- отрисовка
static void mp3Toast(const char* t) {
  strncpy(mp3ToastTxt, t, sizeof(mp3ToastTxt) - 1);
  mp3ToastTxt[sizeof(mp3ToastTxt) - 1] = 0;
  mp3ToastUntil = millis() + 1100;
}
static void mp3DrawToast() {
  if ((int32_t)(millis() - mp3ToastUntil) >= 0) return;
  int w = uiTextW(mp3ToastTxt) + 24;
  int x = (UI_W - w) / 2, y = UI_H / 2 - 12;
  display.fillRoundRect(x, y, w, 24, 8, uiP.accent);
  uiTextC(UI_W / 2, y + 8, mp3ToastTxt, uiP.bg);
}

static void mp3DrawScan(const char* line) {
  (void)line;
  uiRefreshPalette();
  uiClear();
  uiHeader("MP3 PLAYER", uiP.accent);
  int t = (millis() / 90) % 12;
  const int scy = UI_BODY_Y + 40;
  for (int i = 0; i < 12; i++) {                                   // спиннер
    float a = (i * 30 - 90) * DEG_TO_RAD;
    int x = UI_W / 2 + (int)(cosf(a) * 24), y = scy + (int)(sinf(a) * 24);
    int age = (t - i + 12) % 12;
    display.fillCircle(x, y, age < 3 ? 4 : 2, age < 6 ? uiP.accent : uiP.line);
  }
  uiText2C(UI_W / 2, UI_BODY_Y + 84, "SCANNING SD...", uiP.fg);
  char b[28]; snprintf(b, sizeof(b), "%d", mp3Count);
  uiTextC(UI_W / 2, UI_BODY_Y + 108, b, uiP.dim);
  display.display();
}

static void mp3Fmt(char* out, size_t cap, uint32_t sec) {
  snprintf(out, cap, "%u:%02u", (unsigned)(sec / 60), (unsigned)(sec % 60));
}

static void mp3DrawVinyl(int cx, int cy, int r, bool spin) {
  display.fillCircle(cx, cy, r, uiP.panelHi);
  display.drawCircle(cx, cy, r, uiP.line);
  for (int g = 6; g < r - 10; g += 6) display.drawCircle(cx, cy, r - g, uiP.line);   // дорожки пластинки
  float a = mp3VinylAng * DEG_TO_RAD;
  for (int k = 0; k < 2; k++) {                                     // два блика на вращающемся диске
    float aa = a + k * 3.14159f;
    int x0 = cx + (int)(cosf(aa) * (r / 3 + 3)), y0 = cy + (int)(sinf(aa) * (r / 3 + 3));
    int x1 = cx + (int)(cosf(aa) * (r - 3)),     y1 = cy + (int)(sinf(aa) * (r - 3));
    display.drawLine(x0, y0, x1, y1, uiP.dim);
    display.drawLine(x0 + 1, y0, x1 + 1, y1, uiP.dim);
  }
  display.fillCircle(cx, cy, r / 3, spin ? uiP.accent : uiP.dim);
  display.fillCircle(cx, cy, 3, uiP.bg);
}

static void mp3DrawEq(int x, int base, int maxH) {
  bool playing = (audioMusicState() == AM_PLAYING);
  for (int b = 0; b < 8; b++) {
    float target = 0;
    if (playing) {
      float v = (float)audioBands[b] / 9000.0f;                      // 0..1 (по огибающей блока)
      if (v > 1) v = 1;
      target = sqrtf(v) * (0.55f + 0.45f * ((b & 1) ? 1.0f : 0.8f));
    }
    mp3EqLvl[b] = uiApproach(mp3EqLvl[b], target, target > mp3EqLvl[b] ? 0.55f : 0.18f);
    int h = (int)(mp3EqLvl[b] * maxH + 0.5f);
    if (h < 2) h = 2;
    display.fillRect(x + b * 11, base - h, 9, h, uiP.accent);
    if (h > maxH * 2 / 3) display.fillRect(x + b * 11, base - h, 9, 3, uiP.accent2);
  }
}

static void mp3DrawGlyphBtn(int kind, int x, int y, int s, bool flash) {
  uint16_t c = flash ? uiP.accent2 : uiP.dim;
  if (kind == 0) uiGlyphPrev(x, y, s, c); else uiGlyphNext(x, y, s, c);
}

static const char* mp3FooterHint(uint32_t t) {
  switch ((t / 2600) % 3) {
    case 0:  return "OK:PLAY/PAUSE BACK:LIST";
    case 1:  return "<>:TRACK  UP/DN:VOLUME";
    default: return "HOLD OK: STOP";
  }
}

static void mp3DrawPlayer() {
  uiRefreshPalette();
  uiClear();
  uiHeader("MP3 PLAYER", uiP.accent);
  uint32_t now = millis();
  AudioMusicState st = audioMusicState();
  bool playing = (st == AM_PLAYING);

  if (playing) mp3VinylAng += 4.5f;
  if (mp3VinylAng >= 360) mp3VinylAng -= 360;
  mp3DrawVinyl(66, UI_BODY_Y + 50, 44, playing);
  mp3DrawEq(18, UI_H - UI_FTR_H - 4, 24);

  const int rx = 132, rw = UI_W - rx - UI_PAD;
  bool loaded = (mp3Cur >= 0 && (mp3FileOpen || st != AM_STOPPED));
  float slide = uiEase((float)(now - mp3SwitchT) / 260.0f);          // название «выезжает» при смене трека
  int tOff = (int)((1.0f - slide) * 24);

  if (!loaded) {
    uiText2(rx, UI_BODY_Y + 6, mp3Count > 0 ? "NO TRACK" : "NO MP3 FILES", uiP.fg);
    uiText(rx, UI_BODY_Y + 30, mp3Count > 0 ? "BACK: OPEN LIST" : "PUT MP3 IN /music", uiP.dim);
  } else {
    display.setClipRect(rx, UI_BODY_Y + 4, rw - 18, 10);
    uiMarquee(rx + tOff, UI_BODY_Y + 5, rw - 18 - tOff, mp3Title, uiP.fg, now - mp3SwitchT);
    display.clearClipRect();
    uiMarquee(rx, UI_BODY_Y + 22, rw, mp3Artist[0] ? mp3Artist : "UNKNOWN ARTIST", uiP.dim, now - mp3SwitchT);
    if (mp3Mode == 2) uiGlyphShuffle(rx + rw - 12, UI_BODY_Y + 5, uiP.accent2);
    else uiGlyphRepeat(rx + rw - 12, UI_BODY_Y + 5, mp3Mode == 1 ? uiP.accent2 : uiP.dim, mp3Mode == 1);
  }

  // прогресс и время
  uint32_t played = audioFramesPlayed / (audioRate ? audioRate : 44100);
  float frac = 0; uint32_t total = 0;
  if (loaded) {
    if (mp3BitRate > 0 && mp3FileSize > mp3AudioStart) {
      total = (uint32_t)((uint64_t)(mp3FileSize - mp3AudioStart) * 8 / mp3BitRate);
      if (total > 0) frac = (float)played / (float)total;
    } else if (mp3FileSize > 0) {
      frac = (float)mp3BytesRead / (float)mp3FileSize;
    }
  }
  uiBar(rx, UI_BODY_Y + 42, rw, 7, frac, uiP.accent, uiP.panelHi);
  if (loaded) {
    char a[12], b[12], c[16];
    mp3Fmt(a, sizeof(a), played);
    if (total) mp3Fmt(b, sizeof(b), total); else strcpy(b, "--:--");
    snprintf(c, sizeof(c), "%d/%d", mp3Cur + 1, mp3Count);
    uiText(rx, UI_BODY_Y + 54, a, uiP.fg);
    uiTextC(rx + rw / 2, UI_BODY_Y + 54, c, uiP.dim);
    uiTextR(rx + rw, UI_BODY_Y + 54, b, uiP.dim);
  }

  // кнопки управления
  int cx = rx + rw / 2, cy = UI_BODY_Y + 86;
  mp3DrawGlyphBtn(0, cx - 56, cy - 7, 14, now - mp3FlashL < 160);
  mp3DrawGlyphBtn(1, cx + 42, cy - 7, 14, now - mp3FlashR < 160);
  bool okFlash = now - mp3FlashOk < 160;
  display.fillCircle(cx, cy, 20, okFlash ? uiP.accent2 : uiP.accent);
  if (playing) uiGlyphPause(cx - 8, cy - 8, 16, uiP.bg);
  else uiGlyphPlay(cx - 4, cy - 8, 16, uiP.bg);

  // громкость
  int vol = audioGetMusicVolume();
  uiGlyphSpeaker(rx, UI_BODY_Y + 116, uiP.fg, vol == 0 ? 0 : (vol < 8 ? 1 : (vol < 18 ? 2 : 3)));
  uiBar(rx + 24, UI_BODY_Y + 119, rw - 56, 7, (float)vol / AUDIO_VOL_MAX, uiP.accent, uiP.panelHi);
  char vb[6]; snprintf(vb, sizeof(vb), "%d", vol);
  uiTextR(rx + rw, UI_BODY_Y + 117, vb, uiP.dim);

  uiFooter(mp3FooterHint(now));
  mp3DrawToast();
  display.display();
}

static void mp3DrawList() {
  uiRefreshPalette();
  uiClear();
  char title[40];
  if (mp3Count) snprintf(title, sizeof(title), "%s %d/%d", trs("TRACKS"), mp3Sel + 1, mp3Count);
  else snprintf(title, sizeof(title), "%s", trs("TRACKS"));
  uiHeader(title, uiP.accent2);
  if (mp3Count == 0) {
    uiMessage(snlSdMounted ? "NO MP3 FILES" : "NO SD CARD", "OK: RESCAN", uiP.warn);
    uiFooter("OK:RESCAN  BACK:EXIT");
    display.display();
    return;
  }
  const int rowH = UI_ROW_H, rows = 8, y0 = UI_BODY_Y + 1;
  float target = (float)mp3Sel - 3.0f;
  if (target > mp3Count - rows) target = (float)(mp3Count - rows);
  if (target < 0) target = 0;
  mp3ListPos = uiApproach(mp3ListPos, target, 0.35f);
  const int listTop = UI_HDR_H + 1, listBot = listTop + rows * rowH + 3;
  display.setClipRect(0, listTop, UI_W, listBot - listTop);
  int hy = y0 + (int)((mp3Sel - mp3ListPos) * rowH + 0.5f);
  display.fillRoundRect(3, hy, UI_W - 14, rowH - 1, 4, uiP.accent);
  int first = (int)mp3ListPos - 1; if (first < 0) first = 0;
  for (int i = first; i < mp3Count && i <= first + rows + 2; i++) {
    int y = y0 + (int)((i - mp3ListPos) * rowH + 0.5f);
    if (y < UI_HDR_H - rowH || y > UI_H) continue;
    bool sel = (i == mp3Sel), cur = (i == mp3Cur);
    uint16_t col = sel ? uiP.bg : (cur ? uiP.accent2 : uiP.fg);
    char num[6]; snprintf(num, sizeof(num), "%02d", (i + 1) % 100);
    uiText(UI_PAD, y + 4, num, sel ? uiP.bg : uiP.dim);
    // имя файла без папки и расширения
    const char* p = MP3_PATH(i);
    const char* nm = strrchr(p, '/'); nm = nm ? nm + 1 : p;
    char nb[48]; size_t l = strlen(nm);
    if (l > 4 && !strcasecmp(nm + l - 4, ".mp3")) l -= 4;
    if (l > sizeof(nb) - 1) l = sizeof(nb) - 1;
    memcpy(nb, nm, l); nb[l] = 0;
    char dec[48]; mp3DecodeText((const uint8_t*)nb, l, 3, dec, sizeof(dec));
    // setClipRect() пересекается только с границами экрана, а не с областью списка, поэтому границы строки
    // сужаем вручную: иначе при прокрутке вверх название выезжающей строки рисовалось поверх шапки.
    int ry0 = y < listTop ? listTop : y, ry1 = (y + rowH) > listBot ? listBot : (y + rowH);
    const int tx = UI_PAD + 24, tw = UI_W - tx - 40;
    if (ry1 > ry0) {
      display.setClipRect(tx, ry0, tw, ry1 - ry0);
      bool fullRow = (ry0 == y && ry1 == y + rowH);
      if (sel && fullRow && uiTextW(dec) > tw - 4) uiMarquee(tx + 1, y + 4, tw - 4, dec, col, millis());   // бегущая строка — только у полностью видимой строки
      else uiText(tx + 1, y + 4, dec, col);
    }
    display.setClipRect(0, listTop, UI_W, listBot - listTop);
    if (cur) {                                                       // отметка «сейчас играет»
      bool pl = (audioMusicState() == AM_PLAYING);
      int bx = UI_W - 34;
      for (int b = 0; b < 3; b++) {
        int h = pl ? 3 + (int)((sinf(millis() / 120.0f + b * 1.7f) + 1.0f) * 4.0f) : 4;
        display.fillRect(bx + b * 6, y + 13 - h, 4, h, sel ? uiP.bg : uiP.accent2);
      }
    }
  }
  display.clearClipRect();
  uiScrollbar(UI_W - 8, UI_BODY_Y + 1, rows * rowH - 1, mp3Count, mp3Sel, uiP.accent2, uiP.panelHi);
  uiFooter("OK:PLAY <>:MODE BACK:EXIT");
  mp3DrawToast();
  display.display();
}

// ---------------------------------------------------------------- вход в приложение и главный цикл экрана
void initMP3Player() {
  mp3UiInit = false;
}

static void mp3CycleMode(int dir) {
  mp3Mode = (uint8_t)((mp3Mode + 3 + dir) % 3);
  mp3SaveSettings();
  mp3Toast(mp3Mode == 0 ? "REPEAT ALL" : (mp3Mode == 1 ? "REPEAT ONE" : "SHUFFLE"));
}

static void mp3ChangeVolume(int d) {
  int v = audioGetMusicVolume() + d;
  audioSetMusicVolume(v);
  mp3SaveDue = millis() + 1500;
}

void runMP3Player() {
  if (mp3SaveDue && (int32_t)(millis() - mp3SaveDue) >= 0) { mp3SaveDue = 0; mp3SaveSettings(); }
  if (!mp3UiInit) {
    mp3UiInit = true;
    if (!mp3Scanned) mp3Scan();
    uiKeyInit(mp3kL, PIN_BTN_LEFT); uiKeyInit(mp3kR, PIN_BTN_RIGHT); uiKeyInit(mp3kU, PIN_BTN_UP);
    uiKeyInit(mp3kD, PIN_BTN_DOWN); uiKeyInit(mp3kOk, PIN_BTN_OK);   uiKeyInit(mp3kBk, PIN_BTN_BACK);
    mp3View = (mp3Cur >= 0 || audioMusicState() != AM_STOPPED) ? 0 : 1;
    if (mp3Cur >= 0) mp3Sel = mp3Cur;
    mp3ListPos = (float)mp3Sel;
    for (int i = 0; i < 8; i++) mp3EqLvl[i] = 0;
    mp3SwitchT = millis() - 400;
    lastButtonPress = millis();
  }

  if (mp3View == 0) {
    uint8_t eL = uiKey(mp3kL, PIN_BTN_LEFT, false);
    uint8_t eR = uiKey(mp3kR, PIN_BTN_RIGHT, false);
    uint8_t eU = uiKey(mp3kU, PIN_BTN_UP, true, 300, 70);
    uint8_t eD = uiKey(mp3kD, PIN_BTN_DOWN, true, 300, 70);
    uint8_t eO = uiKey(mp3kOk, PIN_BTN_OK, false, 0, 0, 650);
    uint8_t eB = uiKey(mp3kBk, PIN_BTN_BACK, false);
    if (eL == UI_KEY_PRESS) { mp3FlashL = millis(); if (mp3Count) mp3Go(false, false); }
    if (eR == UI_KEY_PRESS) { mp3FlashR = millis(); if (mp3Count) mp3Go(true, false); }
    if (eU) mp3ChangeVolume(+1);
    if (eD) mp3ChangeVolume(-1);
    if (eO == UI_KEY_PRESS) { mp3FlashOk = millis(); mp3TogglePlay(); }
    if (eO == UI_KEY_LONG)  { mp3FlashOk = millis(); mp3Stop(); mp3Toast("STOPPED"); }
    if (eB == UI_KEY_PRESS) { mp3View = 1; if (mp3Cur >= 0) mp3Sel = mp3Cur; }
    mp3DrawPlayer();
  } else {
    uint8_t eL = uiKey(mp3kL, PIN_BTN_LEFT, false);
    uint8_t eR = uiKey(mp3kR, PIN_BTN_RIGHT, false);
    uint8_t eU = uiKey(mp3kU, PIN_BTN_UP, true, 320, 75);
    uint8_t eD = uiKey(mp3kD, PIN_BTN_DOWN, true, 320, 75);
    uint8_t eO = uiKey(mp3kOk, PIN_BTN_OK, false);
    uint8_t eB = uiKey(mp3kBk, PIN_BTN_BACK, false);
    if (eU && mp3Count) mp3Sel = (mp3Sel + mp3Count - 1) % mp3Count;
    if (eD && mp3Count) mp3Sel = (mp3Sel + 1) % mp3Count;
    if (eL == UI_KEY_PRESS) mp3CycleMode(-1);
    if (eR == UI_KEY_PRESS) mp3CycleMode(+1);
    if (eO == UI_KEY_PRESS) {
      if (mp3Count == 0) { mp3Scan(); }
      else {
        if (mp3Sel == mp3Cur && audioMusicState() != AM_STOPPED) { /* тот же трек уже играет — просто показываем плеер */ }
        else if (mp3Mode == 2 && mp3Cur >= 0) { mp3HistPush(mp3Cur); mp3Open(mp3Sel); }
        else mp3Open(mp3Sel);
        mp3View = 0;
        mp3SwitchT = millis();
      }
    }
    if (eB == UI_KEY_PRESS) {
      mp3UiInit = false;
      if (mp3SaveDue) { mp3SaveDue = 0; mp3SaveSettings(); }
      changeState(APPS_MENU);
      lastButtonPress = millis();
      return;
    }
    mp3DrawList();
  }
}

#endif
