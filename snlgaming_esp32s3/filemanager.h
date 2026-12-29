#ifndef _filemanager_h
#define _filemanager_h

#include <LittleFS.h>
#include "sd_shared.h"
#include <SPI.h>
#include <SD.h>
#include <esp_partition.h>
#include <WiFi.h>
#include <WebServer.h>
#include <string.h>
#include <strings.h>
#include "zipx.h"            // распаковка .zip (inflate без внешних библиотек)

void changeState(int state);

#define FM_MAX_ENTRIES 64     // максимум пунктов в одной папке
#define FM_NAME_LEN    64     // максимум БАЙТ в имени (с нулём); кириллица = 2 байта на букву
#define FM_PATH_LEN    128    // максимум длины полного пути
#define FM_COLS        50     // символов в строке экрана (320 px: 8 px поля + 50 * 6 + 12)
#define FM_HDR_COLS    40     // символов пути в шапке
#define FM_NAME_SHOW   38     // символов имени в списке
#define FM_ROWS        8      // строк в списке (по UI_ROW_H = 16 px)
#define FM_TROWS       10     // строк текста / HEX в просмотре (по 13 px)
#define FM_HEX_BPR     8      // байт в строке HEX-просмотра
#define FM_BMP_BYTES   1024   // монохромная картинка 128x64 (показывается в двойном размере, Scale2x)
#define FM_BMP2_BYTES  6800   // монохромная картинка 320x170 / 8 (показывается 1:1)
#define FM_CLR_W       320    // цветная картинка/видео — на весь экран
#define FM_CLR_H       170
#define FM_CLR_BYTES   (FM_CLR_W * FM_CLR_H * 2)   // RGB565, старший байт первым = 108800
#define FM_CLR_LEG_W   160    // прежний формат 160x80 (25600 байт): показывается в 2x на весь экран
#define FM_CLR_LEG_H   80
#define FM_CLR_LEG_BYTES (FM_CLR_LEG_W * FM_CLR_LEG_H * 2)

// Иконка пункта меню (26x26)
const unsigned char iconFiles[] PROGMEM = { 0x1f, 0xff, 0xfe, 0x00,
  0x20, 0x00, 0x01, 0x00,
  0x40, 0x00, 0x00, 0x80,
  0x80, 0x00, 0x00, 0x40,
  0xbf, 0xe0, 0x00, 0x40,
  0xa0, 0x10, 0x00, 0x40,
  0xa0, 0x0f, 0xff, 0x40,
  0xa0, 0x00, 0x01, 0x40,
  0xa0, 0x00, 0x01, 0x40,
  0xbf, 0xff, 0xff, 0x40,
  0xa0, 0x00, 0x01, 0x40,
  0xa0, 0x00, 0x01, 0x40,
  0xa7, 0xff, 0xe1, 0x40,
  0xa0, 0x00, 0x01, 0x40,
  0xa0, 0x00, 0x01, 0x40,
  0xa7, 0xfc, 0x01, 0x40,
  0xa0, 0x00, 0x01, 0x40,
  0xa0, 0x00, 0x01, 0x40,
  0xa7, 0xff, 0xf1, 0x40,
  0xa0, 0x00, 0x01, 0x40,
  0xa0, 0x00, 0x01, 0x40,
  0xbf, 0xff, 0xff, 0x40,
  0x80, 0x00, 0x00, 0x40,
  0x40, 0x00, 0x00, 0x80,
  0x20, 0x00, 0x01, 0x00,
  0x1f, 0xff, 0xfe, 0x00 };

// Иконка файла 26x26 — bitmap из предоставленного изображения.
// Используется в меню действий для выбранного файла.
const unsigned char iconFile26[] PROGMEM = {
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
0x00, 0x3f, 0xe0, 0x00, 0x00, 0x20, 0x10, 0x00, 0x00, 0x20, 0x0f, 0xff, 0x00, 0x20, 0x00,
0x01, 0x00, 0x20, 0x00, 0x01, 0x00, 0x3f, 0xff, 0xff, 0x00, 0x20, 0x00, 0x01, 0x00, 0x20,
0x00, 0x01, 0x00, 0x27, 0xff, 0xe1, 0x00, 0x20, 0x00, 0x01, 0x00, 0x20, 0x00, 0x01, 0x00,
0x27, 0xfc, 0x01, 0x00, 0x20, 0x00, 0x01, 0x00, 0x20, 0x00, 0x01, 0x00, 0x27, 0xff, 0xe1,
0x00, 0x20, 0x00, 0x01, 0x00, 0x20, 0x00, 0x01, 0x00, 0x3f, 0xff, 0xff, 0x00, 0x00, 0x00,
0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

#define FM_ICON_W 8
#define FM_ICON_H 7

// ---------- состояния экрана ----------

#define FM_LIST    0
#define FM_MENU    1
#define FM_CONFIRM 2
#define FM_VIEW    3
#define FM_INFO    4
#define FM_NOFS    5
#define FM_SERVER  6
#define FM_VIDEO   7
#define FM_FW      8      // установка прошивки из .bin (модуль fwupdate.h)
#define FM_RENAME  9      // клавиатура переименования (код в notepad.h)

static void rnBegin(fs::FS& fs, const char* path);
static int  rnStep();                 // 0 — идёт ввод, 1 — переименовано, 2 — отмена
static const char* rnNewName();

// ---------- режимы просмотра ----------
#define FM_V_TEXT 0
#define FM_V_HEX  1
#define FM_V_BMP  2
#define FM_V_CLR  3      // цветная картинка 160x80 (BMP / сырой RGB565)
#define FM_V_COUNT 4

struct FmEntry {
  char     name[FM_NAME_LEN];
  bool     isDir;
  uint32_t size;
};

static FmEntry fmEntries[FM_MAX_ENTRIES];
static FmEntry fmUploadRow = { "+ UPLOAD", false, 0 };   // служебная строка: загрузка файлов по Wi-Fi
static int     fmCount = 0;
static int     fmSkipped = 0;          // пункты, которые не поместились (лимит / длинное имя)
static bool fmFromDesk = false;          // файл открыт с рабочего стола: после просмотра — обратно на стол
#define FM_ROOT "/sd"                 // корень проводника — сразу SD-карта (LittleFS и flash скрыты)
static char    fmDir[FM_PATH_LEN] = FM_ROOT;

static int     fmPhase = FM_LIST;
static int     fmSel = 0, fmTop = 0;
static int     fmMenuSel = 0;
static bool    fmDirty = true;
static unsigned long fmLastDraw = 0, fmMarqStart = 0, fmMsgUntil = 0, fmBannerUntil = 0;
static bool    fmMarqActive = false, fmMsgShown = false, fmBannerShown = false;
static char    fmMsg[21] = "";
static bool    fmConfirmZip = false;      // экран подтверждения FM_CONFIRM сейчас спрашивает про распаковку .zip
static void    fmAskZip(const char* path);
static bool    fwLooksLikeApp(const char* vpath);   // fwupdate.h: файл — образ прошивки ESP32?
static void    fwOpenFromFM(const char* vpath);
static void    fwRun();

// цель действия (меню / удаление / инфо)
static char     fmTarget[FM_PATH_LEN];
static bool     fmTargetIsDir = false;
static uint32_t fmTargetSize = 0;

// просмотр файла
static char     fmViewPath[FM_PATH_LEN];
static uint32_t fmViewSize = 0;
static int      fmViewMode = FM_V_TEXT;
static int      fmViewModes = 0;       // битовая маска доступных режимов
static int      fmViewPos = 0;         // текст: номер строки, HEX: номер строки по 4 байта
static bool     fmViewMore = false;
static uint8_t* fmBmp = NULL;
static uint8_t* fmClr = NULL;          // цветная картинка 320x170 RGB565 (108800 байт)
static int      fmBmpW = 128, fmBmpH = 64;   // размер монохромной картинки в fmBmp (128x64 или 320x170)

// Большие буферы (до 106 КБ) — в PSRAM, если она есть; иначе обычная куча.
static uint8_t* fmAllocBig(size_t n) {
  uint8_t* p = (uint8_t*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = (uint8_t*)malloc(n);
  return p;
}

// ============================================================
// Видео (состояние плеера)
// ============================================================
#define FM_VID_FRAME     1024     // 128x64 / 8 (монохромное видео)
#define FM_VID_DEF_FPS   15
#define FM_VID_SEEK_SEC  5

static File     fmVid;
static uint8_t* fmVidBuf = NULL;        // текущий кадр (1024 байта; цветное видео — 25600)
static bool     fmVidColor = false;     // цветное видео SNLC/SNLD: кадры RGB565 (SNLD 320x170, прежний SNLC 160x80 показывается в 2x)
static bool     fmVidLegacy = false;    // SNLC: кадр 160x80
static uint32_t fmVidFrameBytes = FM_VID_FRAME;   // размер одного кадра в файле
static uint32_t fmVidHdr = 0;           // размер заголовка в файле
static uint32_t fmVidFrames = 0;        // всего кадров
static uint32_t fmVidCur = 0;           // номер показанного кадра
static uint32_t fmVidBase = 0;          // кадр, с которого отсчитывается время
static unsigned long fmVidT0 = 0;       // millis() в момент кадра fmVidBase
static int      fmVidFps = FM_VID_DEF_FPS;
static bool     fmVidPaused = false, fmVidEnded = false, fmVidLoop = false;
static bool     fmVidDirty = true, fmVidOverlayShown = false;
static unsigned long fmVidOverlayUntil = 0;
static const char* fmVidNote = "";      // короткая подпись в плашке (LOOP ON и т.п.)
static char     fmVidVolTxt[16];        // подпись «VOL nn» (плашка хранит указатель, поэтому буфер статический)

// ---- звук в цветном видео (SNLC со звуком) ----
// Заголовок: байт 5 = 1 (PCM int16 LE, моно), байты 6..7 = число отсчётов на кадр (LE); частота звука = fps * отсчётов.
// Раскладка файла: [8 байт заголовка][K кусков звука][запись 0][запись 1]...,  запись i = [звук куска i+K][кадр i].
// Звук опережает картинку на K = max(2, (fps+2)/4) кадров (~0.25-0.4 с): плеер читает файл подряд, без прыжков между
// звуком и кадром, а кольцо PCM всегда содержит запас. Часами служит аудио-поток (audioFramesPlayed): картинка
// подстраивается под звук, а не наоборот. Старые файлы (байты 5..7 = 0) играют как раньше, без звука.
#define FM_VID_AUDIO_MAXSPC  5000      // максимум отсчётов на кадр (буфер до 10 КБ)
#define FM_VID_AUDIO_LAT     1280      // задержка DMA I2S в кадрах (6 блоков по 256, с запасом): вычитаем из часов
static bool      fmVidAudio = false;
static uint32_t  fmVidSpc = 0;          // отсчётов звука на один кадр видео
static uint32_t  fmVidAB = 0;           // байт звука в одной записи (отсчёты * 2)
static uint32_t  fmVidLead = 0;         // K — опережение звука, кадров
static uint32_t  fmVidStride = 0;       // размер одной записи
static uint32_t  fmVidRecBase = 0;      // смещение записи 0 (после заголовка и опережающих кусков звука)
static int16_t*  fmVidABuf = NULL;

// ---- сжатое видео: SNLX = 320x170, SNLH = 160x85 (растягивается 2x) ----
// Блок 4x4 пикселя = 8 байт: два цвета RGB565 (старший байт первым) + 4 байта индексов (байт на строку, младшие биты = левый пиксель).
#define FM_VIDZ_FULL_BYTES  (80 * 43 * 8)        // 27520
#define FM_VIDZ_HALF_BYTES  (40 * 22 * 8)        // 7040
#define FM_VID_TFT_SPI_HZ   80000000UL           // шина экрана во время видео; мусор на экране — поставьте 40000000UL
static uint8_t fmVidZ = 0;                       // 0 = несжатое, 1 = SNLX, 2 = SNLH

static void fmDecodeZ(const uint8_t* src) {
  static uint16_t band[FM_CLR_W * 8];            // полоса во внутренней ОЗУ: PSRAM пишется большими кусками
  const int sc = fmVidZ;                         // масштаб 1 или 2
  const int bw = FM_CLR_W / (4 * sc), bh = (sc == 1) ? 43 : 22, rows = 4 * sc;
  uint8_t* fb = display.getBuffer();
  for (int by = 0; by < bh; by++) {
    for (int bx = 0; bx < bw; bx++, src += 8) {
      const uint16_t a = (uint16_t)((src[0] << 8) | src[1]), b = (uint16_t)((src[2] << 8) | src[3]);
      const int r0 = a >> 11, g0 = (a >> 5) & 63, b0 = a & 31;
      const int r1 = b >> 11, g1 = (b >> 5) & 63, b1 = b & 31;
      uint16_t pal[4];
      pal[0] = a; pal[1] = b;
      pal[2] = (uint16_t)((((2 * r0 + r1) / 3) << 11) | (((2 * g0 + g1) / 3) << 5) | ((2 * b0 + b1) / 3));
      pal[3] = (uint16_t)((((r0 + 2 * r1) / 3) << 11) | (((g0 + 2 * g1) / 3) << 5) | ((b0 + 2 * b1) / 3));
      for (int i = 0; i < 4; i++) pal[i] = __builtin_bswap16(pal[i]);
      for (int y = 0; y < 4; y++) {
        uint8_t bits = src[4 + y];
        uint16_t* d = band + y * sc * FM_CLR_W + bx * 4 * sc;
        for (int x = 0; x < 4; x++, bits >>= 2) {
          const uint16_t v = pal[bits & 3];
          if (sc == 1) d[x] = v;
          else { d[2 * x] = v; d[2 * x + 1] = v; d[FM_CLR_W + 2 * x] = v; d[FM_CLR_W + 2 * x + 1] = v; }
        }
      }
    }
    const int y0 = by * rows;
    int n = FM_CLR_H - y0; if (n > rows) n = rows;
    if (n > 0) memcpy(fb + (size_t)y0 * FM_CLR_W * 2, band, (size_t)n * FM_CLR_W * 2);
  }
}

static void fmCloseVideo() {
  if (fmVidZ) {                                  // вернуть обычный режим экрана
    display.setSpiHz(TFT_SPI_HZ);
    display.setDiff(true);
    fmVidZ = 0;
  }
  if (fmVidAudio) {                               // остановить звук и вернуть частоту I2S
    if (audioMusicLock(600)) { audioMusicHalt(); audioMusicUnlock(); }
    audioSetRate(AUDIO_SAMPLE_RATE);
    fmVidAudio = false;
  }
  if (fmVidABuf) { free(fmVidABuf); fmVidABuf = NULL; }
  if (fmVid) fmVid.close();
  if (fmVidBuf) { free(fmVidBuf); fmVidBuf = NULL; }
  fmVidFrames = 0;
  fmVidColor = false; fmVidLegacy = false;
  fmVidFrameBytes = FM_VID_FRAME;
  display.setFrameCap(16);                        // вернуть обычный лимит кадров
}

// ============================================================
// SD-карта (SPI) — общая шина с дисплеем, см. sd_shared.h
// ============================================================
#define fmSdMounted snlSdMounted
bool fmSdErr = false;            // карта пропала / не читается в открытой папке

static bool fmSdMount() {
  if (snlSdMount()) { fmSdErr = false; return true; }
  return false;
}

static void fmSdUnmount() {
  fmCloseVideo();                               // файл видео должен быть закрыт до SD.end()
  snlSdUnmount();                               // не размонтирует, пока плеер держит файл
}

// ============================================================
// Вспомогательные функции
// ============================================================
static inline bool fmBtn(int pin) { return digitalRead(pin) == LOW; }

static void fmSetMsg(const char* m) {
  strncpy(fmMsg, m, sizeof(fmMsg) - 1);
  fmMsg[sizeof(fmMsg) - 1] = 0;
  fmMsgUntil = millis() + 2000;
  fmDirty = true;
}

static bool fmJoin(char* out, size_t n, const char* dir, const char* name) {
  size_t dl = strlen(dir), nl = strlen(name);
  bool root = (dl == 1 && dir[0] == '/');
  size_t need = (root ? 0 : dl) + 1 + nl + 1;
  if (need > n) return false;
  if (root) snprintf(out, n, "/%s", name);
  else      snprintf(out, n, "%s/%s", dir, name);
  return true;
}

static void fmParentOf(char* path) {       // обрезает путь на месте
  char* s = strrchr(path, '/');
  if (!s || s == path) { path[0] = '/'; path[1] = 0; }
  else *s = 0;
}

static const char* fmBaseName(const char* p) {
  const char* s = strrchr(p, '/');
  return s ? s + 1 : p;
}

static bool fmEndsWithNoCase(const char* s, const char* suffix) {
  size_t sl = strlen(s), xl = strlen(suffix);
  return sl >= xl && strcasecmp(s + sl - xl, suffix) == 0;
}

static void fmFmtSize(char* out, size_t n, uint32_t b) {
  if (b < 1024UL)            snprintf(out, n, "%luB", (unsigned long)b);
  else if (b < 10240UL)      snprintf(out, n, "%lu.%luK", (unsigned long)(b / 1024), (unsigned long)((b % 1024) * 10 / 1024));
  else if (b < 1048576UL)    snprintf(out, n, "%luK", (unsigned long)(b / 1024));
  else                       snprintf(out, n, "%lu.%luM", (unsigned long)(b >> 20), (unsigned long)(((b & 0xFFFFF) * 10) >> 20));
}

static void fmFmtBig(char* out, size_t n, uint64_t b) {   // для объёма карты (может быть > 4 ГБ)
  if (b >= (1ULL << 30)) snprintf(out, n, "%lu.%luG", (unsigned long)(b >> 30), (unsigned long)(((b & 0x3FFFFFFFULL) * 10) >> 30));
  else fmFmtSize(out, n, (uint32_t)b);
}

// ============================================================
// Шрифт 5x7 для просмотра текстовых файлов: весь ASCII, UTF-8, кириллица,
// ₽ ÷ × ± ° « » … € £ ¥ • · стрелки. Латиница с диакритикой рисуется
// базовой буквой, типографские кавычки/тире — обычными. Остальное — '?'.
// Бит 0 байта-столбца = верхняя строка глифа.
// ============================================================
// Таблицы кириллицы FM_CYR_UP / FM_CYR_LO / FM_CYR_YO_* теперь лежат в lang.h
// (их же использует LangDisplay для русского интерфейса).

struct FmSym { uint16_t cp; uint8_t c[5]; };
static const FmSym FM_SYMS[] PROGMEM = {
  {0x20BD, {0x10,0x7F,0x19,0x19,0x06}},  // ₽
  {0x00F7, {0x08,0x08,0x2A,0x08,0x08}},  // ÷
  {0x00D7, {0x22,0x14,0x08,0x14,0x22}},  // ×
  {0x00B1, {0x44,0x44,0x5F,0x44,0x44}},  // ±
  {0x00B0, {0x00,0x07,0x05,0x07,0x00}},  // °
  {0x00AB, {0x08,0x14,0x2A,0x14,0x22}},  // «
  {0x00BB, {0x22,0x14,0x2A,0x14,0x08}},  // »
  {0x2026, {0x40,0x00,0x40,0x00,0x40}},  // …
  {0x20AC, {0x14,0x3E,0x55,0x55,0x41}},  // €
  {0x00A3, {0x48,0x7E,0x49,0x41,0x42}},  // £
  {0x00A5, {0x01,0x2A,0x3C,0x2A,0x01}},  // ¥
  {0x2022, {0x00,0x1C,0x1C,0x1C,0x00}},  // •
  {0x00B7, {0x00,0x00,0x08,0x00,0x00}},  // ·
  {0x2190, {0x08,0x1C,0x2A,0x08,0x08}},  // ←
  {0x2191, {0x04,0x02,0x7F,0x02,0x04}},  // ↑
  {0x2192, {0x08,0x08,0x2A,0x1C,0x08}},  // →
  {0x2193, {0x10,0x20,0x7F,0x20,0x10}},  // ↓
};
#define FM_SYMS_N (sizeof(FM_SYMS) / sizeof(FM_SYMS[0]))

static int fmSymIndex(uint32_t cp) {
  for (size_t i = 0; i < FM_SYMS_N; i++) if (pgm_read_word(&FM_SYMS[i].cp) == cp) return (int)i;
  return -1;
}

// Unicode -> код ячейки (то, что умеет рисовать fmDrawCell)
static uint16_t fmCellFor(uint32_t cp) {
  if (cp >= 32 && cp < 127) return (uint16_t)cp;
  if (fmSymIndex(cp) >= 0) return (uint16_t)cp;
  if (cp >= 0x410 && cp <= 0x44F) return (uint16_t)cp;                 // А-Яа-я
  if (cp == 0x401 || cp == 0x451) return (uint16_t)cp;                 // Ёё
  switch (cp) {
    case 0x00A0: case 0x2002: case 0x2003: case 0x2009: case 0x202F: return ' ';
    case 0x2018: case 0x2019: case 0x201A: case 0x2032: return '\'';
    case 0x201C: case 0x201D: case 0x201E: case 0x2033: return '"';
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212: return '-';
    case 0x2039: return '<';   case 0x203A: return '>';
    case 0x2116: return '#';   case 0x2248: return '~';
    case 0x00A1: return '!';   case 0x00BF: return '?';
    case 0x00A2: return 'c';   case 0x00A9: return 'C';   case 0x00AE: return 'R';   case 0x2122: return 'T';
    case 0x00A7: return 'S';   case 0x00B6: return 'P';
    case 0x00B2: return '2';   case 0x00B3: return '3';   case 0x00B9: return '1';   case 0x00B5: return 'u';
    case 0x00BC: case 0x00BD: case 0x00BE: return '/';
    case 0x0406: case 0x0407: return 'I';   case 0x0456: case 0x0457: return 'i';   // І Ї і ї
    case 0x0404: return 'E';   case 0x0454: return 'e';                                // Є є
    case 0x0490: return 0x413; case 0x0491: return 0x433;                              // Ґ ґ
  }
  if (cp >= 0xC0 && cp <= 0xFF) {            // латиница с диакритикой -> базовая буква
    static const char lat[] =
      "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTB"     // C0-DF
      "aaaaaaaceeeeiiiidnooooo/ouuuuyty";    // E0-FF
    return (uint16_t)lat[cp - 0xC0];
  }
  return '?';
}

// Рисует одну ячейку 5x7 в точке (x,y), строго 1:1; цвет — как у текущей темы.
static uint16_t fmInk = 0xFFDF;                       // цвет текста проводника (ставится перед выводом строки)
static void fmDrawCell(int x, int y, uint16_t cell) {
  uint16_t col = fmInk;
  if (cell >= 32 && cell < 127) { display.drawChar(x, y, (unsigned char)cell, col, col, 1); return; }
  uint8_t g[5];
  int si = fmSymIndex(cell);
  if (si >= 0)                              for (int i = 0; i < 5; i++) g[i] = pgm_read_byte(&FM_SYMS[si].c[i]);
  else if (cell == 0x401)                   for (int i = 0; i < 5; i++) g[i] = pgm_read_byte(&FM_CYR_YO_UP[i]);
  else if (cell == 0x451)                   for (int i = 0; i < 5; i++) g[i] = pgm_read_byte(&FM_CYR_YO_LO[i]);
  else if (cell >= 0x410 && cell <= 0x42F)  for (int i = 0; i < 5; i++) g[i] = pgm_read_byte(&FM_CYR_UP[cell - 0x410][i]);
  else if (cell >= 0x430 && cell <= 0x44F)  for (int i = 0; i < 5; i++) g[i] = pgm_read_byte(&FM_CYR_LO[cell - 0x430][i]);
  else { display.drawChar(x, y, '?', col, col, 1); return; }
  for (int cx = 0; cx < 5; cx++)
    for (int ry = 0; ry < 8; ry++)
      if (g[cx] & (1 << ry)) display.drawPixel(x + cx, y + ry, col);
}

// Печать строки ячеек (завершается нулём), шаг 6 пикселей.
static void fmPrintCells(int x, int y, const uint16_t* s) {
  for (int i = 0; s[i] && i < FM_COLS; i++) fmDrawCell(x + i * 6, y, s[i]);
}

// ---------- UTF-8: имена файлов считаем в СИМВОЛАХ, а не в байтах ----------
static bool fmIsAscii(const char* s) {
  for (; *s; s++) if ((uint8_t)*s >= 0x80) return false;
  return true;
}
static size_t fmU8Len(const char* s) {            // число символов
  size_t n = 0;
  for (; *s; s++) if (((uint8_t)*s & 0xC0) != 0x80) n++;
  return n;
}
static const char* fmU8Skip(const char* s, size_t chars) {   // указатель на символ номер chars
  while (*s && chars > 0) {
    s++;
    while (((uint8_t)*s & 0xC0) == 0x80) s++;
    chars--;
  }
  return s;
}
static uint32_t fmU8Next(const char*& p) {        // декодирует один символ, сдвигает p
  uint8_t c = (uint8_t)*p++;
  if (c < 0x80) return c;
  int need = ((c & 0xE0) == 0xC0) ? 1 : ((c & 0xF0) == 0xE0) ? 2 : ((c & 0xF8) == 0xF0) ? 3 : 0;
  uint32_t cp = need == 1 ? (c & 0x1F) : need == 2 ? (c & 0x0F) : (c & 0x07);
  if (need == 0) return '?';
  while (need > 0 && ((uint8_t)*p & 0xC0) == 0x80) { cp = (cp << 6) | ((uint8_t)*p++ & 0x3F); need--; }
  return need ? '?' : cp;
}
// копирует не более maxChars символов (не режет UTF-8 посередине)
static void fmU8Copy(char* out, const char* s, size_t maxChars) {
  const char* e = fmU8Skip(s, maxChars);
  size_t n = (size_t)(e - s);
  memcpy(out, s, n);
  out[n] = 0;
}

// печатает не более FM_COLS символов строки s, начиная с символа off.
// ASCII идёт через display.print (там работает перевод интерфейса), строки с
// не-ASCII (русские имена файлов) рисуются побуквенно — на любом языке интерфейса.
static void fmPrintAt(int x, int y, const char* s, size_t off = 0) {
  if (fmIsAscii(s)) {
    char tmp[FM_COLS + 1];
    size_t len = strlen(s);
    if (off > len) off = len;
    strncpy(tmp, s + off, FM_COLS);
    tmp[FM_COLS] = 0;
    display.setTextColor(fmInk);
    display.setCursor(x, y);
    display.print(tmp);
    return;
  }
  const char* p = fmU8Skip(s, off);
  for (int i = 0; *p && i < FM_COLS; i++) fmDrawCell(x + i * 6, y, fmCellFor(fmU8Next(p)));
}

// Строка, прижатая к правому краю панели (одинаково у всех строк списка, независимо от длины)
static void fmPrintRight(int y, const char* s, int margin = 6) {
  int w = (int)fmU8Len(s) * 6;
  if (fmIsAscii(s)) {
    w = (int)trLen(trs(s)) * 6;                                  // в русском интерфейсе строку может подменить перевод
    display.setTextColor(fmInk);
    display.setCursor(UI_W - margin - w, y);
    display.print(s);
  } else {
    const char* p = s;
    const int px = UI_W - margin - w;
    for (int i = 0; *p; i++) fmDrawCell(px + i * 6, y, fmCellFor(fmU8Next(p)));
  }
}

// конец строки с префиксом ".." если не помещается (буфер out — FM_COLS*4+1 байт)
static void fmTailText(char* out, const char* s, size_t cols = FM_COLS) {
  size_t len = fmU8Len(s);
  if (len <= cols) { strcpy(out, s); return; }
  out[0] = '.'; out[1] = '.';
  strcpy(out + 2, fmU8Skip(s, len - (cols - 2)));
}

// бегущая строка для длинных путей
static void fmMarquee(int x, int y, const char* s) {
  size_t len = fmU8Len(s);
  if (len <= FM_COLS) { fmPrintAt(x, y, s); return; }
  size_t steps = len - FM_COLS;
  size_t t = (size_t)(((millis() - fmMarqStart) / 300) % (steps + 8));
  size_t off = (t < 4) ? 0 : ((t - 4 > steps) ? steps : (t - 4));
  fmPrintAt(x, y, s, off);
}

static void fmBegin() {
  uiRefreshPalette();
  uiClear();
  display.setTextSize(1);
  fmInk = uiP.fg;
}

// Иконка «открытая папка» для шапки с путём (11x9) — отличается от закрытой папки в списке
static void fmGlyphFolderOpen(int x, int y, uint16_t c) {
  display.drawFastHLine(x, y, 4, c);                  // ушко
  display.drawPixel(x + 4, y + 1, c);
  display.drawFastHLine(x + 4, y + 1, 5, c);
  display.drawFastVLine(x, y, 9, c);                  // задняя стенка
  display.drawFastHLine(x, y + 8, 7, c);
  display.drawFastVLine(x + 8, y + 1, 3, c);
  for (int r = 0; r < 5; r++)                         // передняя «откинутая» створка
    display.drawFastHLine(x + 3 - r / 2, y + 4 + r, 8, c);
}

static void fmHeader(const char* text, const char* right = NULL) {
  char tmp[FM_HDR_COLS * 4 + 1];
  fmTailText(tmp, text, right ? FM_HDR_COLS - 12 : FM_HDR_COLS);
  display.fillRect(0, 0, UI_W, UI_HDR_H + 1, uiP.bg);
  display.drawFastHLine(0, UI_HDR_H, UI_W, uiP.accent);
  fmGlyphFolderOpen(UI_PAD, (UI_HDR_H - 9) / 2, uiP.accent2);
  fmInk = uiP.fg;
  fmPrintAt(UI_PAD + 18, (UI_HDR_H - 8) / 2 + 1, tmp);
  uiStatusIcons();
  if (right) { fmInk = uiP.dim; fmPrintRight((UI_HDR_H - 8) / 2 + 1, right, UI_PAD + uiStatusIconsWidth() + 10); fmInk = uiP.fg; }
}

// подвал: подсказка или сообщение (msg = true — акцентным цветом)
static void fmFooter(const char* hint, bool msg = false) {
  display.fillRect(0, UI_H - UI_FTR_H, UI_W, UI_FTR_H, uiP.panel);
  display.drawFastHLine(0, UI_H - UI_FTR_H, UI_W, uiP.line);
  fmInk = msg ? uiP.accent2 : uiP.dim;
  fmPrintAt(UI_PAD, UI_H - UI_FTR_H + (UI_FTR_H - 8) / 2 + 1, hint);
  fmInk = uiP.fg;
}

// ============================================================
// Работа с каталогом
// ============================================================
static inline bool fmAtRoot() { return strcmp(fmDir, FM_ROOT) == 0; }
static inline bool fmHasUp()  { return !fmAtRoot(); }
static bool fmIsFs(const char* p);
static inline bool fmIsSd(const char* p);
static inline bool fmCanUpload() { return fmIsFs(fmDir); }           // загрузка — только в /littlefs

// буфер обмена: COPY / MOVE запоминают файл, "+ PASTE" в нужной папке вставляет
static bool fmClipActive = false, fmClipMove = false, fmClipIsDir = false;
static char fmClipPath[FM_PATH_LEN] = "";
static FmEntry fmPasteRow = { "+ PASTE", false, 0 };
static inline bool fmIsPasteRow(const FmEntry* e) { return e == &fmPasteRow; }
static inline bool fmCanPaste() { return fmClipActive && fmIsSd(fmDir); }

static int fmItemCount() { return fmCount + (fmHasUp() ? 1 : 0) + (fmCanPaste() ? 1 : 0) + (fmCanUpload() ? 1 : 0); }

static FmEntry* fmItem(int i) {
  if (fmHasUp()) { if (i == 0) return NULL; i--; }
  if (fmCanPaste()) { if (i == 0) return &fmPasteRow; i--; }
  if (fmCanUpload()) { if (i == 0) return &fmUploadRow; i--; }
  return (i >= 0 && i < fmCount) ? &fmEntries[i] : NULL;
}
static inline bool fmIsUploadRow(const FmEntry* e) { return e == &fmUploadRow; }

// полный путь пункта списка ("..": путь родительской папки)
static bool fmItemPath(char* out, size_t n, int i) {
  FmEntry* e = fmItem(i);
  if (!e) {
    strncpy(out, fmDir, n); out[n - 1] = 0;
    fmParentOf(out);
    return true;
  }
  if (fmIsUploadRow(e) || fmIsPasteRow(e)) { strncpy(out, fmDir, n); out[n - 1] = 0; return true; }   // папка, куда загрузим / вставим
  return fmJoin(out, n, fmDir, e->name);
}

static bool fmLess(const FmEntry& a, const FmEntry& b) {
  if (a.isDir != b.isDir) return a.isDir;     // папки сверху
  return strcasecmp(a.name, b.name) < 0;
}

static void fmSortEntries() {
  for (int i = 1; i < fmCount; i++) {
    FmEntry key = fmEntries[i];
    int j = i - 1;
    while (j >= 0 && fmLess(key, fmEntries[j])) { fmEntries[j + 1] = fmEntries[j]; j--; }
    fmEntries[j + 1] = key;
  }
}

// ============================================================
// Виртуальная файловая система проводника
//   /            — корень: три папки
//   /littlefs/…  — обычные файлы во внутренней памяти (LittleFS), можно удалять
//   /sd/…        — файлы на SD-карте, можно удалять
//   /flash/…     — разделы флеш-памяти (прошивка, NVS, ...), только чтение (HEX)
// ============================================================
#define FM_FS_PREFIX    "/littlefs"
#define FM_SD_PREFIX    "/sd"
#define FM_FLASH_PREFIX "/flash"

static bool fmUnder(const char* p, const char* prefix) {
  size_t n = strlen(prefix);
  return strncmp(p, prefix, n) == 0 && (p[n] == 0 || p[n] == '/');
}
static inline bool fmIsFlash(const char* p) { return fmUnder(p, FM_FLASH_PREFIX); }
static inline bool fmIsLfs(const char* p)   { return fmUnder(p, FM_FS_PREFIX); }
static inline bool fmIsSd(const char* p)    { return fmUnder(p, FM_SD_PREFIX); }
static bool fmIsFs(const char* p)           { return fmIsLfs(p) || fmIsSd(p); }   // любое файловое хранилище
// удалять можно только содержимое /littlefs и /sd, но не сами эти папки
static inline bool fmCanDelete(const char* p) {
  return strncmp(p, FM_FS_PREFIX "/", strlen(FM_FS_PREFIX) + 1) == 0 ||
         strncmp(p, FM_SD_PREFIX "/", strlen(FM_SD_PREFIX) + 1) == 0;
}

// какая файловая система стоит за виртуальным путём
static inline fs::FS& fmFsOf(const char* v) {
  if (fmIsSd(v)) return SD;
  return LittleFS;
}

// виртуальный путь -> реальный путь внутри своей ФС (LittleFS или SD)
static bool fmFsReal(const char* v, char* out, size_t n) {
  const char* r;
  if (fmIsLfs(v))     r = v + strlen(FM_FS_PREFIX);
  else if (fmIsSd(v)) r = v + strlen(FM_SD_PREFIX);
  else return false;
  if (*r == 0) r = "/";
  if (strlen(r) + 1 > n) return false;
  strcpy(out, r);
  return true;
}

static File fmFsOpen(const char* v, const char* mode = "r") {
  char r[FM_PATH_LEN];
  if (!fmFsReal(v, r, sizeof(r))) return File();
  if (fmIsSd(v) && !fmSdMounted) return File();
  return fmFsOf(v).open(r, mode);
}
static bool fmFsRemove(const char* v) {
  char r[FM_PATH_LEN];
  if (!fmFsReal(v, r, sizeof(r))) return false;
  if (fmIsSd(v) && !fmSdMounted) return false;
  return fmFsOf(v).remove(r);
}
static bool fmFsRmdir(const char* v) {
  char r[FM_PATH_LEN];
  if (!fmFsReal(v, r, sizeof(r))) return false;
  if (fmIsSd(v) && !fmSdMounted) return false;
  return fmFsOf(v).rmdir(r);
}

static const esp_partition_t* fmFindPart(const char* label) {
  esp_partition_iterator_t it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, NULL);
  while (it) {
    const esp_partition_t* p = esp_partition_get(it);
    if (p && strcmp(p->label, label) == 0) { esp_partition_iterator_release(it); return p; }
    it = esp_partition_next(it);
  }
  return NULL;
}

// чтение из файла LittleFS или из раздела флеш-памяти
static size_t fmReadAt(const char* v, uint32_t off, uint8_t* buf, size_t n) {
  if (fmIsFlash(v)) {
    const esp_partition_t* p = fmFindPart(fmBaseName(v));
    if (!p || off >= p->size) return 0;
    if (off + n > p->size) n = p->size - off;
    return (esp_partition_read(p, off, buf, n) == ESP_OK) ? n : 0;
  }
  File f = fmFsOpen(v, "r");
  if (!f) return 0;
  size_t r = 0;
  if (f.seek(off)) r = f.read(buf, n);
  f.close();
  return r;
}

static void fmAddEntry(const char* name, bool isDir, uint32_t size) {
  size_t bl = strlen(name);
  if (fmCount >= FM_MAX_ENTRIES || bl >= FM_NAME_LEN) { fmSkipped++; return; }
  FmEntry& e = fmEntries[fmCount++];
  strcpy(e.name, name);
  e.isDir = isDir;
  e.size = size;
}

static void fmLoadDir() {
  fmCount = 0;
  fmSkipped = 0;

  if (!fmIsSd(fmDir)) return;                         // проводник показывает только SD-карту

  File dir = fmFsOpen(fmDir);
  if (!dir) {
    if (fmIsSd(fmDir)) { fmSdUnmount(); fmSdErr = true; }   // карту вынули — при следующем входе смонтируем заново
    return;
  }
  if (!dir.isDirectory()) { dir.close(); return; }
  if (fmIsSd(fmDir)) fmSdErr = false;

  File f = dir.openNextFile();
  while (f) {
    const char* base = fmBaseName(f.name());
    if (strlen(base) > 0) {
      bool d = f.isDirectory();
      fmAddEntry(base, d, d ? 0 : (uint32_t)f.size());
    }
    f.close();
    f = dir.openNextFile();
  }
  dir.close();
  fmSortEntries();
}

static void fmClampSel() {
  int n = fmItemCount();
  if (n <= 0) { fmSel = 0; fmTop = 0; return; }
  if (fmSel >= n) fmSel = n - 1;
  if (fmSel < 0) fmSel = 0;
  if (fmSel < fmTop) fmTop = fmSel;
  if (fmSel >= fmTop + FM_ROWS) fmTop = fmSel - FM_ROWS + 1;
  if (fmTop < 0) fmTop = 0;
}

static void fmSelectByName(const char* name) {
  int n = fmItemCount();
  for (int i = 0; i < n; i++) {
    FmEntry* e = fmItem(i);
    if (e && strcmp(e->name, name) == 0) { fmSel = i; break; }
  }
  fmTop = 0;
  fmClampSel();
}

static void fmEnterDir(const char* path) {
  if (fmIsSd(path) && !fmSdMount()) { fmSetMsg("NO SD CARD"); return; }   // карты нет — остаёмся где были
  strncpy(fmDir, path, FM_PATH_LEN - 1);
  fmDir[FM_PATH_LEN - 1] = 0;
  fmLoadDir();
  fmSel = 0; fmTop = 0;
  fmClampSel();
  fmMarqStart = millis();
  fmDirty = true;
}

static void fmGoUp() {
  if (!fmHasUp()) return;
  char child[FM_NAME_LEN];
  strncpy(child, fmBaseName(fmDir), FM_NAME_LEN - 1);
  child[FM_NAME_LEN - 1] = 0;
  char parent[FM_PATH_LEN];
  strcpy(parent, fmDir);
  fmParentOf(parent);
  fmEnterDir(parent);
  fmSelectByName(child);          // курсор — на папку, из которой вышли
}

// ============================================================
// Удаление (рекурсивное для папок)
// ============================================================
static bool fmRemoveTree(const char* path, int depth) {
  File f = fmFsOpen(path);
  if (!f) return false;
  bool isDir = f.isDirectory();
  f.close();
  if (!isDir) return fmFsRemove(path);
  if (depth > 8) return false;

  for (int guard = 0; guard < 2000; guard++) {
    File d = fmFsOpen(path);
    if (!d) return false;
    File c = d.openNextFile();
    if (!c) { d.close(); break; }
    char child[FM_PATH_LEN];
    bool ok = fmJoin(child, sizeof(child), path, fmBaseName(c.name()));
    c.close();
    d.close();
    if (!ok) return false;
    if (!fmRemoveTree(child, depth + 1)) return false;
  }
  return fmFsRmdir(path);
}

// boot-логотип хранится копией во flash (LittleFS): удаление файла на SD его не затрагивает,
// но если удалили саму копию — откатываемся на встроенный логотип
static void fmAfterDelete() {
  if (blCacheMissing()) resetCustomBootLogo();
}

static void fmDoDelete() {
  bool ok = fmCanDelete(fmTarget) && fmRemoveTree(fmTarget, 0);
  if (ok && fmClipActive && fmUnder(fmClipPath, fmTarget)) fmClipActive = false;
  fmAfterDelete();
  fmLoadDir();
  fmClampSel();
  fmSetMsg(ok ? "DELETED" : "DELETE FAILED");
  fmPhase = FM_LIST;
  fmDirty = true;
}

// ============================================================
// Копирование / перенос (только SD-карта)
// ============================================================
static bool fmCancelOp = false;
static unsigned long fmOpDrawAt = 0;
static const char* fmOpTitle = "COPYING...";

static bool fmExists(const char* v) {
  char r[FM_PATH_LEN];
  if (!fmFsReal(v, r, sizeof(r))) return false;
  if (fmIsSd(v) && !fmSdMounted) return false;
  return fmFsOf(v).exists(r);
}

// экран прогресса (total == 0 — размер неизвестен, показываем счётчик байт)
static void fmOpProgress(const char* name, uint32_t done, uint32_t total) {
  fmBegin();
  fmHeader(fmOpTitle);
  char nm[FM_COLS * 4 + 1];
  fmTailText(nm, name);
  fmPrintAt(UI_PAD, UI_BODY_Y + 14, nm);
  uiBar(UI_PAD, UI_BODY_Y + 40, UI_W - 2 * UI_PAD, 14, total > 0 ? (float)((double)done / (double)total) : 0.0f, uiP.accent, uiP.panelHi);
  char sz[12];
  fmFmtSize(sz, sizeof(sz), done);
  fmInk = uiP.dim;
  fmPrintAt(UI_PAD, UI_BODY_Y + 64, sz);
  fmFooter("BACK: CANCEL");
  display.display();
}

static bool fmCopyFile(const char* src, const char* dst) {
  File in = fmFsOpen(src, "r");
  if (!in || in.isDirectory()) { if (in) in.close(); return false; }
  File out = fmFsOpen(dst, "w");
  if (!out) { in.close(); return false; }
  const size_t BUF = 1024;
  uint8_t* buf = (uint8_t*)malloc(BUF);
  if (!buf) { in.close(); out.close(); fmFsRemove(dst); return false; }
  uint32_t total = (uint32_t)in.size(), done = 0;
  bool ok = true;
  while (true) {
    size_t n = in.read(buf, BUF);
    if (n == 0) break;
    if (out.write(buf, n) != n) { ok = false; break; }          // карта заполнена / ошибка записи
    done += n;
    if (millis() - fmOpDrawAt > 250) {
      fmOpDrawAt = millis();
      fmOpProgress(fmBaseName(src), done, total);
      if (fmBtn(PIN_BTN_BACK)) { fmCancelOp = true; ok = false; break; }
    }
  }
  free(buf);
  in.close();
  out.close();
  if (!ok) fmFsRemove(dst);
  return ok;
}

// рекурсивное копирование файла или папки; dst не должен существовать
static bool fmCopyTree(const char* src, const char* dst, int depth) {
  File f = fmFsOpen(src);
  if (!f) return false;
  bool isDir = f.isDirectory();
  f.close();
  if (!isDir) return fmCopyFile(src, dst);
  if (depth > 6) return false;

  char rd[FM_PATH_LEN];
  if (!fmFsReal(dst, rd, sizeof(rd)) || !fmFsOf(dst).mkdir(rd)) return false;

  // сначала собираем имена и закрываем папку (у SD мало одновременно открытых файлов)
  char (*names)[FM_NAME_LEN] = (char (*)[FM_NAME_LEN])malloc((size_t)FM_MAX_ENTRIES * FM_NAME_LEN);
  if (!names) return false;
  int cnt = 0;
  bool ok = true;
  File d = fmFsOpen(src);
  if (!d) { free(names); return false; }
  File c = d.openNextFile();
  while (c) {
    const char* b = fmBaseName(c.name());
    size_t bl = strlen(b);
    if (bl > 0) {
      if (cnt < FM_MAX_ENTRIES && bl < FM_NAME_LEN) strcpy(names[cnt++], b);
      else ok = false;                                           // не поместилось — копия была бы неполной
    }
    c.close();
    c = d.openNextFile();
  }
  d.close();

  for (int i = 0; i < cnt && ok; i++) {
    char s2[FM_PATH_LEN], d2[FM_PATH_LEN];
    if (!fmJoin(s2, sizeof(s2), src, names[i]) || !fmJoin(d2, sizeof(d2), dst, names[i])) { ok = false; break; }
    ok = fmCopyTree(s2, d2, depth + 1);
    if (fmCancelOp) ok = false;
  }
  free(names);
  return ok;
}

// свободное имя в папке: "a.txt" -> "a_1.txt", "a_2.txt" ...
static bool fmUniqueDest(const char* dir, const char* name, char* out, size_t n) {
  if (!fmJoin(out, n, dir, name)) return false;
  if (!fmExists(out)) return true;
  const char* dot = strrchr(name, '.');
  bool hasExt = dot && dot != name && strlen(dot) <= 16;
  size_t bl = hasExt ? (size_t)(dot - name) : strlen(name);
  const char* ext = hasExt ? dot : "";
  size_t maxb = FM_NAME_LEN - 1 - strlen(ext) - 3;
  if (bl > maxb) { bl = maxb; while (bl > 0 && ((uint8_t)name[bl] & 0xC0) == 0x80) bl--; }
  for (int k = 1; k < 100; k++) {
    char cand[FM_NAME_LEN + 8];
    snprintf(cand, sizeof(cand), "%.*s_%d%s", (int)bl, name, k, ext);
    if (!fmJoin(out, n, dir, cand)) return false;
    if (!fmExists(out)) return true;
  }
  return false;
}

static void fmDoPaste() {
  if (!fmClipActive) return;
  if (!fmIsSd(fmDir) || !fmSdMounted) { fmSetMsg("NO SD CARD"); return; }
  if (!fmExists(fmClipPath)) { fmClipActive = false; fmClampSel(); fmSetMsg("SOURCE GONE"); return; }

  char parent[FM_PATH_LEN];
  strcpy(parent, fmClipPath);
  fmParentOf(parent);
  if (fmClipMove && strcmp(parent, fmDir) == 0) { fmSetMsg("SAME FOLDER"); return; }
  if (fmClipIsDir && fmUnder(fmDir, fmClipPath)) { fmSetMsg("INTO ITSELF"); return; }   // папку в себя нельзя

  char dst[FM_PATH_LEN];
  if (!fmUniqueDest(fmDir, fmBaseName(fmClipPath), dst, sizeof(dst))) { fmSetMsg("NAME ERROR"); return; }

  fmCancelOp = false;
  fmOpDrawAt = 0;
  bool ok;
  if (fmClipMove) {
    char rs[FM_PATH_LEN], rd[FM_PATH_LEN];
    ok = fmFsReal(fmClipPath, rs, sizeof(rs)) && fmFsReal(dst, rd, sizeof(rd)) && fmFsOf(dst).rename(rs, rd);
    if (!ok) {                                                  // запасной путь: копия + удаление
      fmOpTitle = "MOVING...";
      ok = fmCopyTree(fmClipPath, dst, 0);
      if (ok) ok = fmRemoveTree(fmClipPath, 0);
      else if (fmExists(dst)) fmRemoveTree(dst, 0);
    }
    fmAfterDelete();
  } else {
    fmOpTitle = "COPYING...";
    ok = fmCopyTree(fmClipPath, dst, 0);
    if (!ok && fmExists(dst)) fmRemoveTree(dst, 0);             // не оставляем недокопированное
  }
  if (ok && fmClipMove) fmClipActive = false;                   // после переноса буфер пуст; после копирования — можно вставить ещё раз

  fmLoadDir();
  if (ok) fmSelectByName(fmBaseName(dst)); else fmClampSel();
  fmSetMsg(ok ? (fmClipMove ? "MOVED" : "COPIED") : (fmCancelOp ? "CANCELLED" : (fmClipMove ? "MOVE FAILED" : "COPY FAILED")));
  fmPhase = FM_LIST;
  fmDirty = true;
}

// ============================================================
// Просмотр файла
// ============================================================
// ============================================================
// Видео
// ============================================================
// Цветное видео: файл начинается с "SNLC", байт 4 — fps, байты 5..7 — звук (0 = без звука, см. fmVidAudio выше),
// дальше кадры RGB565, старший байт первым: SNLD — 320x170 (108800 байт), прежний SNLC — 160x80 (25600 байт, показывается 1:1 по центру).
// Расширение любое из видео-расширений.
static bool fmIsColorVideo(const char* path, uint32_t size) {
  if (size < 8 + 7040) return false;
  if (!(fmEndsWithNoCase(path, ".vid") || fmEndsWithNoCase(path, ".snv") || fmEndsWithNoCase(path, ".snc") ||
        fmEndsWithNoCase(path, ".bin") || fmEndsWithNoCase(path, ".raw"))) return false;
  File f = fmFsOpen(path, "r");
  if (!f) return false;
  uint8_t h[4] = {0, 0, 0, 0};
  bool ok = (f.read(h, 4) == 4) && h[0] == 'S' && h[1] == 'N' && h[2] == 'L' && (h[3] == 'C' || h[3] == 'D' || h[3] == 'X' || h[3] == 'H');
  f.close();
  return ok;
}

static int fmBmpErr = 0;                                      // причина последней неудачи загрузки BMP

// Цветная картинка: .bmp (1/4/8/16/24/32 бит, любого размера) либо сырой RGB565 ровно 320x170 или прежний 160x80 (.565 / .rgb / .bin / .raw).
static bool fmIsColorImage(const char* path, uint32_t size) {
  if (fmEndsWithNoCase(path, ".bmp")) return size > 54;
  if (size != FM_CLR_BYTES && size != FM_CLR_LEG_BYTES) return false;
  return fmEndsWithNoCase(path, ".565") || fmEndsWithNoCase(path, ".rgb") ||
         fmEndsWithNoCase(path, ".bin")  || fmEndsWithNoCase(path, ".raw");
}


// Прежний кадр 160x80 кладётся в буфер 320x170 как есть, 1:1 по центру (без масштабирования).
static void fmExpandLegacy(const uint8_t* src, uint8_t* dst) {
  memset(dst, 0, FM_CLR_BYTES);
  const int ox = (FM_CLR_W - FM_CLR_LEG_W) / 2, oy = (FM_CLR_H - FM_CLR_LEG_H) / 2;
  for (int y = 0; y < FM_CLR_LEG_H; y++)
    memcpy(dst + ((size_t)(oy + y) * FM_CLR_W + ox) * 2, src + (size_t)y * FM_CLR_LEG_W * 2, FM_CLR_LEG_W * 2);
}

// Загружает цветную картинку в буфер 320x170 (RGB565, старший байт первым). Меньшие BMP — по центру на чёрном.
static bool fmLoadColorImage(const char* path, uint32_t size, uint8_t* out) {
  File f = fmFsOpen(path, "r");
  if (!f) return false;
  bool ok = false;
  if (!fmEndsWithNoCase(path, ".bmp")) {                      // сырые данные
    if (size == FM_CLR_BYTES) {
      ok = (f.read(out, FM_CLR_BYTES) == (int)FM_CLR_BYTES);
    } else if (size == FM_CLR_LEG_BYTES) {                    // прежний 160x80: читаем и удваиваем
      uint8_t* tmp = fmAllocBig(FM_CLR_LEG_BYTES);
      if (tmp) {
        ok = (f.read(tmp, FM_CLR_LEG_BYTES) == (int)FM_CLR_LEG_BYTES);
        if (ok) fmExpandLegacy(tmp, out);
        free(tmp);
      }
    }
  } else {                                                    // BMP любого размера: вписывается в 320x170 с сохранением пропорций
    fmBmpErr = bmpLoadRgb565(f, out);
    ok = (fmBmpErr == BMP_OK);
  }
  f.close();
  return ok;
}

static bool fmLooksLikeVideo(const char* path, uint32_t size) {
  if (fmIsColorVideo(path, size)) return true;
  if (fmIsColorImage(path, size)) return false;       // сырое фото 320x170 / 160x80 — не видео
  if (fmEndsWithNoCase(path, ".vid") || fmEndsWithNoCase(path, ".snv") || fmEndsWithNoCase(path, ".snc")) return true;
  if ((fmEndsWithNoCase(path, ".bin") || fmEndsWithNoCase(path, ".raw")) &&
      size >= 2 * FM_VID_FRAME && size % FM_VID_FRAME == 0) return true;
  return false;
}

static inline uint32_t fmVidRecPos(uint32_t i) { return fmVidRecBase + i * fmVidStride; }

// Читает с позиции pos кусок звука (fmVidSpc отсчётов) и кладёт его в кольцо PCM
static bool fmVidPushChunkAt(uint32_t pos) {
  if ((uint32_t)fmVid.position() != pos && !fmVid.seek(pos)) return false;
  if (fmVid.read((uint8_t*)fmVidABuf, fmVidAB) != (int)fmVidAB) return false;
  audioPcmPush(fmVidABuf, fmVidSpc, 1);
  return true;
}

// Показывает кадр idx. Со звуком запись читается целиком: сначала кусок звука (idx+K), сразу за ним кадр.
static bool fmVidReadFrame(uint32_t idx) {
  if (!fmVid || !fmVidBuf || idx >= fmVidFrames) return false;
  uint32_t pos = fmVidRecPos(idx);
  if (fmVidAudio) {
    if (!fmVidPushChunkAt(pos)) return false;
  } else if ((uint32_t)fmVid.position() != pos && !fmVid.seek(pos)) return false;   // без лишних seek
  if (fmVid.read(fmVidBuf, fmVidFrameBytes) != (int)fmVidFrameBytes) return false;
  fmVidCur = idx;
  fmVidDirty = true;
  return true;
}

// Переход вперёд на кадр target (> fmVidCur). Кадры между пропускаются, но звук пропущенных записей
// обязательно докладывается в кольцо (seek вперёд через кадр дешёвый), иначе звук «провалится».
static bool fmVidAdvance(uint32_t target) {
  if (fmVidAudio)
    for (uint32_t i = fmVidCur + 1; i < target; i++)
      if (!fmVidPushChunkAt(fmVidRecPos(i))) return false;
  return fmVidReadFrame(target);
}

static void fmVidExit(const char* msg) {
  fmCloseVideo();
  fmPhase = FM_LIST;
  fmDirty = true;
  if (msg) fmSetMsg(msg);
}

static void fmVidShowOverlay(const char* note) {
  fmVidNote = note;
  fmVidOverlayUntil = millis() + 2500;
  fmVidDirty = true;
}

// перейти на кадр idx и продолжить отсчёт времени с него
static void fmVidSeekTo(uint32_t idx) {
  if (idx >= fmVidFrames) idx = fmVidFrames ? fmVidFrames - 1 : 0;
  if (fmVidAudio) {
    // чистим кольцо и заново набираем запас: куски звука idx..idx+K-1 (кусок K+i лежит в записи i, первые K — до записей)
    if (audioMusicLock(600)) { audioMusicPrepare(); audioMusicUnlock(); }
    for (uint32_t j = 0; j < fmVidLead; j++) {
      uint32_t c = idx + j;
      uint32_t pos = (c < fmVidLead) ? (fmVidHdr + c * fmVidAB) : fmVidRecPos(c - fmVidLead);
      if (!fmVidPushChunkAt(pos)) { fmVidExit("READ ERROR"); return; }
    }
  }
  if (!fmVidReadFrame(idx)) { fmVidExit("READ ERROR"); return; }   // со звуком добавит кусок idx+K
  fmVidBase = idx;
  fmVidT0 = millis();
  fmVidEnded = false;
  if (fmVidAudio && !fmVidPaused) audioMusicPause(false);          // запас готов — звук пошёл
}

static void fmOpenVideo(const char* path, uint32_t size) {
  fmCloseVideo();
  fmVid = fmFsOpen(path, "r");
  if (!fmVid || fmVid.isDirectory()) { fmCloseVideo(); fmSetMsg("OPEN FAILED"); return; }
  fmVid.setBufferSize(4096);                      // крупнее буфер файла — меньше мелких обращений к карте

  fmVidHdr = 0;
  fmVidFps = FM_VID_DEF_FPS;
  uint8_t h[8] = {0};
  fmVidColor = false; fmVidLegacy = false; fmVidFrameBytes = FM_VID_FRAME;
  bool wantAudio = false;
  uint32_t spc = 0;
  if (size >= 8 && fmVid.read(h, 8) == 8 && h[0] == 'S' && h[1] == 'N' && h[2] == 'L' && (h[3] == 'V' || h[3] == 'C' || h[3] == 'D' || h[3] == 'X' || h[3] == 'H')) {
    fmVidHdr = 8;
    if (h[4] >= 1 && h[4] <= 60) fmVidFps = h[4];
    if (h[3] != 'V') {
      fmVidColor = true; fmVidLegacy = (h[3] == 'C');
      fmVidZ = (h[3] == 'X') ? 1 : (h[3] == 'H') ? 2 : 0;
      fmVidFrameBytes = fmVidZ == 1 ? FM_VIDZ_FULL_BYTES : fmVidZ == 2 ? FM_VIDZ_HALF_BYTES
                        : fmVidLegacy ? FM_CLR_LEG_BYTES : FM_CLR_BYTES;
      if (h[5] == 1) { wantAudio = true; spc = (uint32_t)h[6] | ((uint32_t)h[7] << 8); }
    }
  }

  // звук: проверяем параметры (частота 8..48 кГц, запас кольца PCM, размер буфера), иначе играем молча
  fmVidAudio = false;
  fmVidRecBase = fmVidHdr; fmVidStride = fmVidFrameBytes; fmVidAB = 0; fmVidLead = 0; fmVidSpc = 0;
  if (wantAudio) {
    uint32_t rate = spc * (uint32_t)fmVidFps;
    uint32_t K = (uint32_t)((fmVidFps + 2) / 4); if (K < 2) K = 2;
    if (spc >= 64 && spc <= FM_VID_AUDIO_MAXSPC && rate >= 8000 && rate <= 48000 && (K + 1) * spc + 256 <= (uint32_t)AUDIO_RING_FRAMES) {
      fmVidSpc = spc; fmVidAB = spc * 2; fmVidLead = K;
      fmVidRecBase = fmVidHdr + K * fmVidAB;
      fmVidStride = fmVidAB + fmVidFrameBytes;
      fmVidAudio = true;
    }
  }

  if (size <= fmVidRecBase || (size - fmVidRecBase) < fmVidStride) { fmCloseVideo(); fmSetMsg("BAD VIDEO"); return; }
  fmVidFrames = (size - fmVidRecBase) / fmVidStride;

  // сжатый кадр маленький — по возможности во внутренней ОЗУ, чтение с SD быстрее
  fmVidBuf = NULL;
  if (fmVidZ) fmVidBuf = (uint8_t*)heap_caps_malloc(fmVidFrameBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!fmVidBuf) fmVidBuf = fmVidColor ? fmAllocBig(fmVidFrameBytes) : (uint8_t*)malloc(fmVidFrameBytes);
  if (!fmVidBuf) { fmCloseVideo(); fmSetMsg("NO MEMORY"); return; }
  if (fmVidAudio) {
    fmVidABuf = (int16_t*)fmAllocBig(fmVidAB);
    if (!fmVidABuf) { fmCloseVideo(); fmSetMsg("NO MEMORY"); return; }   // без звука кадры лежат не подряд — файл не играем
  }

  strncpy(fmViewPath, path, FM_PATH_LEN - 1);
  fmViewPath[FM_PATH_LEN - 1] = 0;

  fmVidPaused = false; fmVidEnded = false; fmVidLoop = false;
  fmVidCur = 0; fmVidBase = 0;
  fmVidT0 = millis();
  if (fmVidAudio) {
    mp3Stop();                                   // музыка из MP3-плеера уступает место звуку видео
    audioMusicSetPump(nullptr);                  // декодер MP3 больше не подкачивает кольцо
    audioSetRate(fmVidSpc * (uint32_t)fmVidFps);
    fmVidSeekTo(0);                              // набирает запас звука, показывает кадр 0 и запускает звук
    if (fmVidFrames == 0) return;                // ошибка чтения — fmVidExit уже вернул список файлов
  } else if (!fmVidReadFrame(0)) { fmVidExit("READ ERROR"); return; }
  fmVidShowOverlay("");
  display.setFrameCap(0);                         // темп задаёт само видео, ждать 25 мс не нужно
  if (fmVidZ) {                                   // весь кадр меняется: быстрая шина и без сравнения строк
    display.setSpiHz(FM_VID_TFT_SPI_HZ);
    display.setDiff(false);
  }
  fmPhase = FM_VIDEO;
}

static void fmCloseView() {
  if (fmBmp) { free(fmBmp); fmBmp = NULL; }
  if (fmClr) { free(fmClr); fmClr = NULL; }
}

static int fmNextModeId() {
  for (int k = 1; k <= FM_V_COUNT; k++) {
    int m = (fmViewMode + k) % FM_V_COUNT;
    if (fmViewModes & (1 << m)) return m;
  }
  return fmViewMode;
}

static const char* fmModeName(int m) {
  return m == FM_V_TEXT ? "TXT" : (m == FM_V_HEX ? "HEX" : (m == FM_V_CLR ? "IMG" : "BMP"));
}

static void fmOpenView(const char* path) {
  if (fmIsSd(path) && fmEndsWithNoCase(path, ".zip")) { fmAskZip(path); return; }   // .zip — предложить распаковку
  if (fmIsSd(path) && fmEndsWithNoCase(path, ".bin") && fwLooksLikeApp(path)) { fwOpenFromFM(path); return; }   // образ прошивки — предложить установку
  if (fmIsFlash(path)) {                              // раздел флеш-памяти — только HEX
    const esp_partition_t* part = fmFindPart(fmBaseName(path));
    if (!part) { fmSetMsg("OPEN FAILED"); return; }
    fmCloseView();
    fmViewSize = (uint32_t)part->size;
    fmViewModes = (1 << FM_V_HEX);
    fmViewMode = FM_V_HEX;
    strncpy(fmViewPath, path, FM_PATH_LEN - 1);
    fmViewPath[FM_PATH_LEN - 1] = 0;
    fmViewPos = 0; fmViewMore = false;
    fmBannerUntil = millis() + 2500;
    fmPhase = FM_VIEW; fmDirty = true;
    return;
  }
  File f = fmFsOpen(path, "r");
  if (!f || f.isDirectory()) { if (f) f.close(); fmSetMsg("OPEN FAILED"); return; }

  fmCloseView();
  fmViewSize = (uint32_t)f.size();

  if (fmLooksLikeVideo(path, fmViewSize)) {           // видео — запускаем плеер
    f.close();
    fmOpenVideo(path, fmViewSize);
    return;
  }

  // текст или бинарник — по первым 256 байтам
  bool text = true;
  uint8_t buf[256];
  size_t n = f.read(buf, sizeof(buf));
  for (size_t i = 0; i < n; i++) {
    uint8_t b = buf[i];
    if (b < 9 || (b > 13 && b < 32) || b == 127) { text = false; break; }
  }
  f.close();

  fmViewModes = 0;
  if (text || fmViewSize == 0) fmViewModes |= (1 << FM_V_TEXT);
  if (fmViewSize > 0)          fmViewModes |= (1 << FM_V_HEX);

  if (fmViewSize == FM_BMP_BYTES || fmViewSize == FM_BMP2_BYTES) {   // монохром 128x64 (в 2x) или 320x170 (1:1) — можно показать картинкой
    fmBmpW = (fmViewSize == FM_BMP_BYTES) ? 128 : 320;
    fmBmpH = (fmViewSize == FM_BMP_BYTES) ? 64 : 170;
    fmBmp = (uint8_t*)malloc(fmViewSize);
    if (fmBmp) {
      File g = fmFsOpen(path, "r");
      bool ok = g && (g.read(fmBmp, fmViewSize) == (int)fmViewSize);
      if (g) g.close();
      if (ok) fmViewModes |= (1 << FM_V_BMP);
      else { free(fmBmp); fmBmp = NULL; }
    }
  }

  if (fmIsColorImage(path, fmViewSize)) {      // цветное фото — BMP или сырой RGB565
    fmClr = fmAllocBig(FM_CLR_BYTES);
    if (fmClr && fmLoadColorImage(path, fmViewSize, fmClr)) fmViewModes |= (1 << FM_V_CLR);
    else {
      if (fmClr) { free(fmClr); fmClr = NULL; }
      if (fmEndsWithNoCase(path, ".bmp")) fmSetMsg(bmpErrName(fmBmpErr));
    }
  }

  strncpy(fmViewPath, path, FM_PATH_LEN - 1);
  fmViewPath[FM_PATH_LEN - 1] = 0;

  if (fmViewModes & (1 << FM_V_CLR)) fmViewMode = FM_V_CLR;
  else if ((fmViewModes & (1 << FM_V_BMP)) && fmEndsWithNoCase(path, ".bin")) fmViewMode = FM_V_BMP;
  else if (fmViewModes & (1 << FM_V_TEXT)) fmViewMode = FM_V_TEXT;
  else fmViewMode = FM_V_HEX;

  fmViewPos = 0;
  fmViewMore = false;
  fmBannerUntil = millis() + 2500;
  fmPhase = FM_VIEW;
  fmDirty = true;
}

// Читает до rows строк текста (UTF-8), начиная со строки start (с переносом по FM_COLS).
// Каждая ячейка — код символа для fmDrawCell, строка завершается нулём.
static int fmReadText(const char* path, int start, int rows, uint16_t out[][FM_COLS + 1]) {
  File f = fmFsOpen(path, "r");
  if (!f) return 0;

  int line = 0, got = 0, col = 0;
  uint16_t cur[FM_COLS + 1];
  uint8_t buf[64];
  bool done = false;
  uint32_t cp = 0;     // накопленный код символа UTF-8
  int need = 0;        // сколько ещё продолжающих байт ждём

  #define FM_EMIT() do {     cur[col] = 0;     if (line >= start && got < rows) { memcpy(out[got], cur, (col + 1) * sizeof(uint16_t)); got++; }     line++; col = 0;     if (got >= rows) done = true;   } while (0)
  #define FM_PUT(code) do {     if (col >= FM_COLS) { FM_EMIT(); }     if (!done) cur[col++] = (code);   } while (0)

  while (!done) {
    size_t n = f.read(buf, sizeof(buf));
    if (n == 0) break;
    for (size_t i = 0; i < n && !done; i++) {
      uint8_t c = buf[i];
      if (need > 0) {                                   // ждём продолжение многобайтового символа
        if ((c & 0xC0) == 0x80) {
          cp = (cp << 6) | (c & 0x3F);
          if (--need == 0) { if (cp != 0xFEFF) FM_PUT(fmCellFor(cp)); }
          continue;
        }
        need = 0; FM_PUT('?');                           // обрыв последовательности
        if (done) break;
      }
      if (c == '\r') continue;
      if (c == '\n') { FM_EMIT(); continue; }
      if (c == '\t') c = ' ';
      if (c < 32 || c == 127) c = '.';
      if (c < 127)              { FM_PUT(c); }
      else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; need = 1; }
      else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; need = 2; }
      else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; need = 3; }
      else                      { FM_PUT('?'); }
    }
  }
  if (!done && col > 0) FM_EMIT();
  #undef FM_PUT
  #undef FM_EMIT

  f.close();
  return got;
}

// ============================================================
// Отрисовка
// ============================================================
// значок папки 11x11 в стиле значка файла, в цвет темы
static void fmDrawFolderIcon(int x, int y) {
  static const char* const art[11] = {
    "...........",
    " WWWW......",
    "W....WWWWW.",
    "W........W.",
    "W..WWWWWWWW",
    "W.WWWWWWWWW",
    "W.WWWWWWWW.",
    "WWWWWWWWWW.",
    "WWWWWWWWW..",
    "WWWWWWWWW..",
    "..........."};
  for (int j = 0; j < 11; j++)
    for (int i = 0; i < 11; i++)
      if (art[j][i] == 'W') display.drawPixel(x + i, y + j, uiP.accent);
}

// значок файла 11x13: красится в цвет темы
static void fmDrawFileIcon(int x, int y) {
  static const char* const art[13] = {
    "WWWWWWW....",
    "WWWWWWW.W..",
    "WWWWWWW.WW.",
    "WWWWWWW....",
    "WWWWWWWWWWW",
    "WW.......WW",
    "WWWWWWWWWWW",
    "WW.......WW",
    "WWWWWWWWWWW",
    "WW.....WWWW",
    "WWWWWWWWWWW",
    "WWWWWWWWWWW",
    "WWWWWWWWWWW"};
  for (int j = 0; j < 13; j++)
    for (int i = 0; i < 11; i++)
      if (art[j][i] == 'W') display.drawPixel(x + i, y + j, uiP.accent);
}

static void fmDrawList() {
  fmBegin();
  fmHeader(fmDir);

  int n = fmItemCount();
  const int y0 = UI_BODY_Y + 2;
  for (int row = 0; row < FM_ROWS; row++) {
    int i = fmTop + row;
    if (i >= n) break;
    FmEntry* e = fmItem(i);
    char nm[FM_NAME_LEN + 2];
    char sz[8];
    bool special = false, isDir = true;
    if (!e) {
      strcpy(nm, "..");
      sz[0] = 0;
    } else if (fmIsUploadRow(e)) {
      strcpy(nm, "UPLOAD");
      strcpy(sz, "WI-FI");
      special = true;
    } else if (fmIsPasteRow(e)) {
      strcpy(nm, "PASTE");
      strcpy(sz, fmClipMove ? "MOVE " : "COPY ");        // пробел в конце: без перевода, влезает в 5 символов
      special = true;
    } else {
      snprintf(nm, sizeof(nm), "%s%s", e->name, e->isDir ? "/" : "");
      isDir = e->isDir;
      if (e->isDir) strcpy(sz, "<DIR>");
      else fmFmtSize(sz, sizeof(sz), e->size);
    }
    if (fmU8Len(nm) > FM_NAME_SHOW) { char* cut = (char*)fmU8Skip(nm, FM_NAME_SHOW - 1); cut[0] = '~'; cut[1] = 0; }   // по символам, не по байтам
    const int y = y0 + row * UI_ROW_H;
    const bool sel = (i == fmSel);
    if (sel) {
      display.fillRoundRect(UI_PAD / 2, y, UI_W - UI_PAD - 8, UI_ROW_H - 1, 4, uiP.panelHi);
      display.fillRect(UI_PAD / 2, y + 3, 3, UI_ROW_H - 7, uiP.accent);
    }
    // цвета пункта: папки — второй акцент, файлы — основной текст, служебные строки — акцент
    const uint16_t icoCol = special ? uiP.ok : (isDir ? uiP.accent2 : (sel ? uiP.accent : uiP.dim));
    const int ix = UI_PAD + 6, iy = y + 4;
    if (isDir && !special) fmDrawFolderIcon(ix - 2, y + 2);
    else if (special)      { display.fillRect(ix, iy + 3, 8, 2, icoCol); display.fillRect(ix + 3, iy, 2, 8, icoCol); }   // «+»
    else                   fmDrawFileIcon(ix - 2, y + 1);
    fmInk = special ? uiP.ok : (isDir ? (sel ? uiP.fg : uiP.accent2) : (sel ? uiP.fg : uiP.dim));
    fmPrintAt(UI_PAD + 22, y + 4, nm);                          // имя — после иконки
    fmInk = sel ? uiP.accent2 : uiP.dim;
    fmPrintRight(y + 4, sz, UI_PAD + 12);                       // размер — у правого края
  }
  if (n > FM_ROWS) uiScrollbar(UI_W - 8, y0, FM_ROWS * UI_ROW_H - 2, n, fmSel, uiP.accent, uiP.panelHi);

  if (fmCount == 0) {                                  // пустая папка: метка после служебных строк
    int row = n - fmTop;
    if (row >= 0 && row < FM_ROWS) { fmInk = uiP.dim; fmPrintAt(UI_PAD, y0 + row * UI_ROW_H + 4, (fmIsSd(fmDir) && fmSdErr) ? "  (NO SD CARD)" : "  (EMPTY)"); }
  }

  // нижняя строка: сообщение или полный путь выбранного пункта
  fmMsgShown = (millis() < fmMsgUntil);
  fmMarqActive = false;
  const int fty = UI_H - UI_FTR_H + (UI_FTR_H - 8) / 2 + 1;
  display.fillRect(0, UI_H - UI_FTR_H, UI_W, UI_FTR_H, uiP.panel);
  display.drawFastHLine(0, UI_H - UI_FTR_H, UI_W, uiP.line);
  if (fmMsgShown) {
    fmInk = uiP.accent2;
    fmPrintAt(UI_PAD, fty, fmMsg);
  } else if (n > 0) {
    char full[FM_PATH_LEN];
    if (fmItemPath(full, sizeof(full), fmSel)) {
      fmMarqActive = fmU8Len(full) > FM_COLS;
      fmInk = uiP.dim;
      fmMarquee(UI_PAD, fty, full);
    }
  }
  if (fmSkipped > 0 && !fmMsgShown && n == 0) { fmInk = uiP.warn; fmPrintAt(UI_PAD, fty, "TOO MANY FILES"); }
  display.display();
}

static void fmFmtTime(char* out, size_t n, uint32_t sec) {
  snprintf(out, n, "%u:%02u", (unsigned)(sec / 60), (unsigned)(sec % 60));
}

// Кадр видео: цветной SNLD (320x170) — 1:1; прежний SNLC (160x80) и монохромный 128x64 — тоже 1:1, по центру
static void fmDrawVideo() {
  if (!fmVidColor) fmBegin();                       // цветной кадр и так закрывает весь экран
  else display.setTextSize(1);
  if (fmVidBuf) {
    if (fmVidZ)                    fmDecodeZ(fmVidBuf);
    else if (fmVidColor && fmVidLegacy) { display.fillScreen(0); display.blitRGB565BE(fmVidBuf, FM_CLR_LEG_W, FM_CLR_LEG_H, (UI_W - FM_CLR_LEG_W) / 2, (UI_H - FM_CLR_LEG_H) / 2); }   // старый кадр 160x80 — 1:1 по центру
    else if (fmVidColor)           display.blitRGB565BE(fmVidBuf, FM_CLR_W, FM_CLR_H, 0, 0);
    else                           display.drawBitmap((UI_W - 128) / 2, (UI_H - 64) / 2, fmVidBuf, 128, 64, uiP.fg);       // старый монохром 128x64 — 1:1 по центру
  }

  fmVidOverlayShown = (millis() < fmVidOverlayUntil) || fmVidPaused;
  if (fmVidOverlayShown) {                          // плашка: время, состояние и полоса прогресса
    const int oy = UI_H - 30;
    display.fillRect(0, oy, UI_W, 30, uiP.panel);
    display.drawFastHLine(0, oy, UI_W, uiP.accent);
    char a[12], b[12], line[24];
    fmFmtTime(a, sizeof(a), fmVidCur / fmVidFps);
    fmFmtTime(b, sizeof(b), fmVidFrames / fmVidFps);
    const char* st = fmVidEnded ? "END" : (fmVidPaused ? "PAUSE" : (fmVidNote[0] ? fmVidNote : (fmVidLoop ? "LOOP" : "PLAY")));
    snprintf(line, sizeof(line), "%s/%s %s", a, b, st);
    fmInk = uiP.fg;
    fmPrintAt(UI_PAD, oy + 6, line);
    float frac = fmVidFrames > 1 ? (float)fmVidCur / (float)(fmVidFrames - 1) : 1.0f;
    uiBar(UI_PAD, oy + 19, UI_W - 2 * UI_PAD, 5, frac, uiP.accent, uiP.panelHi);
  }
  display.display();
}

#define FM_MENU_N 6
static void fmDrawMenu() {
  fmBegin();
  fmHeader(fmTarget);

  const char* items[FM_MENU_N] = { "RENAME", "OPEN", "INFO", "COPY", "MOVE", "DELETE" };
  for (int i = 0; i < FM_MENU_N; i++) {
    const int y = UI_BODY_Y + 2 + i * 21;
    const bool sel = (i == fmMenuSel);
    if (sel) {
      display.fillRoundRect(UI_PAD, y, 190, 20, 6, uiP.panelHi);
      display.fillRect(UI_PAD, y + 4, 3, 13, uiP.accent);
    }
    uiText2(UI_PAD + 14, y + 3, items[i], sel ? uiP.fg : (i == 5 ? uiP.bad : uiP.dim));
  }
  display.fillCircle(UI_W - 70, UI_BODY_Y + 62, 30, uiP.panelHi);
  display.drawBitmap(UI_W - 70 - 13, UI_BODY_Y + 62 - 13, iconFile26, 26, 26, uiP.accent2);   // иконка 1:1
  uiFooter("OK:SELECT  BACK:CLOSE");
  display.display();
}

static void fmDrawConfirm() {
  fmBegin();
  fmHeader(fmTarget);
  fmInk = uiP.warn;
  uiText2(UI_PAD, UI_BODY_Y + 8, fmConfirmZip ? "EXTRACT ZIP?" : (fmTargetIsDir ? "DELETE FOLDER?" : "DELETE FILE?"), uiP.warn);

  char nm[FM_COLS * 4 + 1];
  fmTailText(nm, fmBaseName(fmTarget), 28);
  fmInk = uiP.fg;
  fmPrintAt(UI_PAD, UI_BODY_Y + 36, nm);

  if (!fmTargetIsDir && !fmIsFlash(fmTarget)) { display.fillCircle(UI_W - UI_PAD - 34, UI_BODY_Y + 72, 24, uiP.panelHi); display.drawBitmap(UI_W - UI_PAD - 34 - 13, UI_BODY_Y + 72 - 13, iconFile26, 26, 26, uiP.accent2); }

  fmInk = uiP.dim;
  if (fmConfirmZip) fmPrintAt(UI_PAD, UI_BODY_Y + 56, "INTO A NEW FOLDER");
  else if (fmTargetIsDir) { fmInk = uiP.bad; fmPrintAt(UI_PAD, UI_BODY_Y + 56, "WITH ALL CONTENTS!"); }
  uiText2(UI_PAD, UI_BODY_Y + 78, "SELECT: YES", uiP.ok);
  uiText2(UI_PAD, UI_BODY_Y + 100, "BACK:   NO", uiP.dim);
  display.display();
}

static void fmDrawInfo() {
  fmBegin();
  fmHeader("INFO");
  fmInk = uiP.fg;
  for (int i = 0; i < 3; i++) {
    if (fmU8Len(fmTarget) > (size_t)(i * FM_COLS)) fmPrintAt(UI_PAD, UI_BODY_Y + 6 + i * 14, fmTarget, i * FM_COLS);
  }
  char sz[10], line[48];
  if (fmTargetIsDir) snprintf(line, sizeof(line), "FOLDER");
  else { fmFmtSize(sz, sizeof(sz), fmTargetSize); snprintf(line, sizeof(line), "%s  %s", trs(fmIsFlash(fmTarget) ? "PART" : "FILE"), sz); }
  uiText2(UI_PAD, UI_BODY_Y + 58, line, uiP.accent2);

  fmInk = uiP.dim;
  const int ly = UI_BODY_Y + 86;
  if (fmIsFlash(fmTarget) && !fmTargetIsDir) {
    const esp_partition_t* part = fmFindPart(fmBaseName(fmTarget));
    if (part) snprintf(line, sizeof(line), "OFS: 0x%06lX", (unsigned long)part->address);
    else      snprintf(line, sizeof(line), "READ-ONLY");
    fmPrintAt(UI_PAD, ly, line);
  } else if (fmIsSd(fmTarget)) {
    char used[10], total[10];
    fmFmtBig(used, sizeof(used), fmSdMounted ? (uint64_t)SD.usedBytes() : 0);
    fmFmtBig(total, sizeof(total), fmSdMounted ? (uint64_t)SD.totalBytes() : 0);
    snprintf(line, sizeof(line), "SD: %s/%s", used, total);
    fmPrintAt(UI_PAD, ly, line);
    uint64_t tb = fmSdMounted ? (uint64_t)SD.totalBytes() : 0, ub = fmSdMounted ? (uint64_t)SD.usedBytes() : 0;
    if (tb) uiBar(UI_PAD, ly + 16, UI_W - 2 * UI_PAD, 8, (float)((double)ub / (double)tb), uiP.accent, uiP.panelHi);
  } else if (fmIsLfs(fmTarget)) {
    char used[10], total[10];
    fmFmtSize(used, sizeof(used), (uint32_t)LittleFS.usedBytes());
    fmFmtSize(total, sizeof(total), (uint32_t)LittleFS.totalBytes());
    snprintf(line, sizeof(line), "FS: %s/%s", used, total);
    fmPrintAt(UI_PAD, ly, line);
    size_t tb = LittleFS.totalBytes();
    if (tb) uiBar(UI_PAD, ly + 16, UI_W - 2 * UI_PAD, 8, (float)LittleFS.usedBytes() / (float)tb, uiP.accent, uiP.panelHi);
  }
  display.display();
}

static void fmDrawView() {
  fmBegin();

  // ----- картинка: цветная 320x170 или монохромная (128x64 в 2x / 320x170 1:1) -----
  if ((fmViewMode == FM_V_BMP && fmBmp) || (fmViewMode == FM_V_CLR && fmClr)) {
    if (fmViewMode == FM_V_CLR) display.blitRGB565BE(fmClr, FM_CLR_W, FM_CLR_H, 0, 0);
    else if (fmBmpW == 320)     display.drawBitmap(0, 0, fmBmp, 320, 170, uiP.fg);
    else                        display.drawBitmap((UI_W - 128) / 2, (UI_H - 64) / 2, fmBmp, 128, 64, uiP.fg);   // старый монохром 128x64 — 1:1 по центру
    fmBannerShown = (millis() < fmBannerUntil);
    if (fmBannerShown) {                       // плашка с путём — на пару секунд (UP/DOWN — показать снова)
      display.fillRect(0, UI_H - 16, UI_W, 16, uiP.panel);
      display.drawFastHLine(0, UI_H - 16, UI_W, uiP.accent);
      char tmp[FM_COLS * 4 + 1];
      fmTailText(tmp, fmViewPath);
      fmInk = uiP.fg;
      fmPrintAt(UI_PAD, UI_H - 12, tmp);
    }
    display.display();
    return;
  }
  fmBannerShown = false;

  fmHeader(fmViewPath);

  char foot[48];
  char left[24];
  fmInk = uiP.fg;
  const int ty0 = UI_BODY_Y + 2, tp = 13;

  if (fmViewMode == FM_V_TEXT) {
    uint16_t lines[FM_TROWS + 1][FM_COLS + 1];
    int n = fmReadText(fmViewPath, fmViewPos, FM_TROWS + 1, lines);
    fmViewMore = (n > FM_TROWS);
    if (fmViewSize == 0) { fmInk = uiP.dim; fmPrintAt(UI_PAD, ty0, "(EMPTY FILE)"); }
    for (int i = 0; i < n && i < FM_TROWS; i++) fmPrintCells(UI_PAD, ty0 + i * tp, lines[i]);
    snprintf(left, sizeof(left), "TXT L%d", fmViewPos + 1);
  } else {
    uint8_t b[FM_HEX_BPR * FM_TROWS];
    size_t n = 0;
    n = fmReadAt(fmViewPath, (uint32_t)fmViewPos * FM_HEX_BPR, b, sizeof(b));
    for (size_t r = 0; r * FM_HEX_BPR < n; r++) {
      char line[FM_COLS + 4];
      char asc[FM_HEX_BPR + 1];
      size_t cnt = n - r * FM_HEX_BPR; if (cnt > FM_HEX_BPR) cnt = FM_HEX_BPR;
      char hex[FM_HEX_BPR * 3 + 1];
      memset(hex, ' ', sizeof(hex)); hex[sizeof(hex) - 1] = 0;
      for (size_t k = 0; k < cnt; k++) {
        uint8_t v = b[r * FM_HEX_BPR + k];
        char two[3]; snprintf(two, sizeof(two), "%02X", v);
        hex[k * 3] = two[0]; hex[k * 3 + 1] = two[1];
        asc[k] = (v >= 32 && v < 127) ? (char)v : '.';
      }
      asc[cnt] = 0;
      snprintf(line, sizeof(line), "%06lX %s", (unsigned long)(((uint32_t)fmViewPos + r) * FM_HEX_BPR), hex);
      fmInk = uiP.dim;  fmPrintAt(UI_PAD, ty0 + r * tp, line);                       // адрес и hex — приглушённо
      fmInk = uiP.fg;   fmPrintAt(UI_PAD + (7 + FM_HEX_BPR * 3 + 1) * 6, ty0 + r * tp, asc);    // текст справа — ярко
    }
    fmViewMore = ((uint32_t)(fmViewPos + FM_TROWS) * FM_HEX_BPR < fmViewSize);
    unsigned pct = fmViewSize ? (unsigned)(((uint64_t)fmViewPos * FM_HEX_BPR * 100) / fmViewSize) : 0;
    if (pct > 100) pct = 100;
    snprintf(left, sizeof(left), "HEX %u%%", pct);
  }

  int nxt = fmNextModeId();
  if (nxt != fmViewMode) snprintf(foot, sizeof(foot), "%-9s SEL:%s", left, fmModeName(nxt));
  else                   snprintf(foot, sizeof(foot), "%s", left);
  fmFooter(foot);
  display.display();
}

static void fmDrawNoFs() {
  fmBegin();
  fmHeader("FILES");
  uiMessage("NO SD CARD", "SELECT: RETRY", uiP.warn);
  if (millis() < fmMsgUntil) fmFooter(fmMsg, true);
  else fmFooter("BACK: EXIT");
  display.display();
}

// ============================================================
// Wi-Fi загрузка файлов (веб-сервер)
// Строка "+ UPLOAD" в любой папке /littlefs поднимает точку доступа
// SNL-GAMING и страницу загрузки. Файлы (.h .txt .ino .json ... любые)
// сохраняются в выбранную папку, потом их можно открыть в проводнике.
// ============================================================
const char FM_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>SNL Files</title>
<style>
body{font-family:sans-serif;background:#111;color:#eee;max-width:480px;margin:0 auto;padding:12px}
h2{margin:6px 0}label{display:block;margin:12px 0 2px;font-size:14px;color:#bbb}
input[type=text]{width:100%;box-sizing:border-box;font-size:16px;padding:10px}
#dz{border:2px dashed #666;border-radius:8px;padding:30px 10px;text-align:center;margin:12px 0;color:#bbb}
#dz.on{border-color:#2a6;color:#fff}
#log div{border-bottom:1px solid #333;padding:6px 0;font-size:14px;word-break:break-all}
.small{font-size:13px;color:#aaa}
</style></head><body>
<h2>SNL GAMING - Файлы</h2>
<label>Папка на SD-карте: /sd/... (создаётся автоматически)</label>
<input type="text" id="dir" value="/">
<div id="dz">Нажмите или перетащите файлы сюда<br><span class="small">.h .txt .ino .json и любые другие</span></div>
<input type="file" id="f" multiple hidden>
<div id="log"></div>
<script>
const $=i=>document.getElementById(i);
fetch('/cur').then(r=>r.text()).then(t=>{$('dir').value=t}).catch(()=>{});
function add(t){const d=document.createElement('div');d.textContent=t;$('log').prepend(d);return d}
function up(file){return new Promise(res=>{
const d=add(file.name+' ...'),x=new XMLHttpRequest();
x.open('POST','/upload?dir='+encodeURIComponent($('dir').value));
x.upload.onprogress=e=>{if(e.lengthComputable)d.textContent=file.name+' '+Math.round(e.loaded*100/e.total)+'%'};
x.onload=()=>{d.textContent=file.name+': '+x.responseText;res()};
x.onerror=()=>{d.textContent=file.name+': ошибка связи';res()};
const fd=new FormData();fd.append('file',file,file.name);x.send(fd)})}
async function go(fs){for(const f of fs)await up(f)}
$('dz').onclick=()=>$('f').click();
$('f').onchange=e=>{go(e.target.files)};
['dragover','dragleave','drop'].forEach(n=>$('dz').addEventListener(n,e=>{e.preventDefault();
$('dz').className=n=='dragover'?'on':'';if(n=='drop')go(e.dataTransfer.files)}));
</script></body></html>)rawliteral";

static WebServer fmServer(80);
static bool fmSrvRoutes = false, fmSrvRunning = false, fmSrvAp = false;
static File fmUpFile;
static fs::FS* fmUpFs = &SD;           // пишем только на SD-карту
static bool fmUpActive = false, fmUpFail = false;
static char fmUpName[FM_NAME_LEN] = "";
static char fmUpPath[FM_PATH_LEN] = "";
static char fmUpErr[24] = "";
static uint32_t fmUpBytes = 0;
static int fmUpCount = 0, fmUpErrors = 0;
static char fmUpLast[64] = "";

static bool fmSanitizeName(const char* in, char* out, size_t n) {   // n = FM_NAME_LEN
  const char* b = in;
  for (const char* q = in; *q; q++) if (*q == '/' || *q == '\\') b = q + 1;   // только имя, без пути
  char tmp[96];
  size_t k = 0;
  for (; *b && k < sizeof(tmp) - 1; b++) {
    unsigned char c = (unsigned char)*b;
    // байты UTF-8 (>=0x80) пропускаем как есть: русские имена сохраняются
    bool ok = c >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '_' || c == '-' || c == ' ' || c == '(' || c == ')';
    tmp[k++] = ok ? (char)c : '_';
  }
  tmp[k] = 0;
  if (k == 0 || strcmp(tmp, ".") == 0 || strcmp(tmp, "..") == 0) return false;
  if (k >= n) {                                   // слишком длинное — режем, расширение сохраняем
    const char* dot = strrchr(tmp, '.');
    size_t el = (dot && strlen(dot) <= 8) ? strlen(dot) : 0;
    size_t bl = n - 1 - el;
    while (bl > 0 && ((uint8_t)tmp[bl] & 0xC0) == 0x80) bl--;   // не режем UTF-8 посередине
    memmove(tmp + bl, tmp + k - el, el + 1);
    k = bl + el;
  }
  memcpy(out, tmp, k + 1);
  return true;
}

// безопасный путь папки внутри LittleFS: "/", "/a/b" (без "..", без странных символов)
static void fmSanitizeDir(const char* in, char* out, size_t n) {
  strcpy(out, "/");
  int depth = 0;
  const char* p = in;
  while (*p && depth < 6) {
    while (*p == '/' || *p == '\\') p++;
    if (!*p) break;
    char comp[FM_NAME_LEN];
    size_t k = 0;
    while (*p && *p != '/' && *p != '\\' && k < sizeof(comp) - 1) {
      unsigned char c = (unsigned char)*p++;
      bool ok = c >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '_' || c == '-' || c == ' ' || c == '(' || c == ')';
      comp[k++] = ok ? (char)c : '_';
    }
    while (*p && *p != '/' && *p != '\\') p++;    // хвост слишком длинного имени
    comp[k] = 0;
    if (k == 0 || strcmp(comp, ".") == 0 || strcmp(comp, "..") == 0) continue;
    char next[FM_PATH_LEN];
    if (!fmJoin(next, sizeof(next), out, comp) || strlen(next) + 1 > n) break;
    strcpy(out, next);
    depth++;
  }
}

static bool fmMkdirs(fs::FS& fsx, const char* dir) {   // создаёт все папки пути
  if (strcmp(dir, "/") == 0) return true;
  char cur[FM_PATH_LEN];
  size_t len = strlen(dir);
  if (len >= sizeof(cur)) return false;
  for (size_t i = 1; i <= len; i++) {
    if (dir[i] == '/' || dir[i] == 0) {
      memcpy(cur, dir, i);
      cur[i] = 0;
      File t = fsx.open(cur);
      bool exists = (bool)t;
      bool isDir = exists && t.isDirectory();
      if (t) t.close();
      if (exists && !isDir) return false;
      if (!exists && !fsx.mkdir(cur)) return false;
    }
  }
  return true;
}

static void fmDrawServer() {
  if (snlQrOn && WiFi.status() == WL_CONNECTED) {
    uiRefreshPalette();
    snlQrDraw(("http://" + WiFi.localIP().toString()).c_str());
    return;
  }
  fmBegin();
  fmHeader("WI-FI UPLOAD");
  char line[64];
  uiCard(UI_PAD, UI_BODY_Y + 2, UI_W - 2 * UI_PAD, 48, false, uiP.line);
  snprintf(line, sizeof(line), "WiFi: %s", WiFi.SSID().c_str());
  fmInk = uiP.accent2; fmPrintAt(UI_PAD + 10, UI_BODY_Y + 10, line);
  snprintf(line, sizeof(line), "http://%s", WiFi.localIP().toString().c_str());
  fmInk = uiP.accent;  fmPrintAt(UI_PAD + 10, UI_BODY_Y + 30, line);

  char to[FM_PATH_LEN + 8];
  snprintf(to, sizeof(to), trs("TO: %s"), fmDir);
  char tail[FM_COLS * 4 + 1];
  fmTailText(tail, to);
  fmInk = uiP.dim;     fmPrintAt(UI_PAD, UI_BODY_Y + 64, tail);

  fmInk = uiP.fg;
  const int sy = UI_BODY_Y + 86;
  if (fmUpActive) {
    char sz[10];
    fmFmtSize(sz, sizeof(sz), fmUpBytes);
    char nm[48];
    fmU8Copy(nm, fmUpName, 28);                    // имя режем по символам, чтобы влез размер
    char full[96];
    snprintf(full, sizeof(full), "RX %s %s", nm, sz);
    fmInk = uiP.ok; fmPrintAt(UI_PAD, sy, full);
  } else if (fmUpLast[0]) {
    fmPrintAt(UI_PAD, sy, fmUpLast);
  } else if (WiFi.status() == WL_CONNECTED) {
    String lan = WiFi.localIP().toString();
    snprintf(line, sizeof(line), "LAN %s", lan.c_str());
    fmPrintAt(UI_PAD, sy, line);
  } else {
    fmInk = uiP.dim; fmPrintAt(UI_PAD, sy, "WAITING...");
  }
  uiFooter(trL("->: QR   BACK: СТОП", "->: QR   BACK: STOP"));
  display.display();
}

static void fmUploadFail(const char* why) {
  fmUpFail = true;
  strncpy(fmUpErr, why, sizeof(fmUpErr) - 1);
  fmUpErr[sizeof(fmUpErr) - 1] = 0;
}

// приём файла (вызывается WebServer по частям)
static void fmUploadData() {
  HTTPUpload& up = fmServer.upload();

  if (up.status == UPLOAD_FILE_START) {
    fmUpActive = true; fmUpFail = false; fmUpBytes = 0; fmUpErr[0] = 0;
    fmUpName[0] = 0; fmUpPath[0] = 0;
    if (fmUpFile) fmUpFile.close();

    char name[FM_NAME_LEN], dir[FM_PATH_LEN], path[FM_PATH_LEN];
    String dirArg = fmServer.hasArg("dir") ? fmServer.arg("dir") : String("/");
    if (!fmSanitizeName(up.filename.c_str(), name, sizeof(name))) { fmUploadFail("BAD NAME"); return; }
    fmSanitizeDir(dirArg.c_str(), dir, sizeof(dir));

    // всё, что загружается, попадает на SD-карту: "/x" -> "/sd/x"
    if (!fmIsSd(dir)) {
      char t[FM_PATH_LEN];
      snprintf(t, sizeof(t), "/sd%s", strcmp(dir, "/") == 0 ? "" : dir);
      strncpy(dir, t, sizeof(dir) - 1); dir[sizeof(dir) - 1] = 0;
    }
    char realDir[FM_PATH_LEN];
    if (!fmSdMounted && !fmSdMount()) { fmUploadFail("NO SD CARD"); return; }
    fmUpFs = &SD;
    fmFsReal(dir, realDir, sizeof(realDir));
    if (!fmMkdirs(*fmUpFs, realDir)) { fmUploadFail("MKDIR FAILED"); return; }
    if (!fmJoin(path, sizeof(path), realDir, name)) { fmUploadFail("PATH TOO LONG"); return; }

    fmUpFile = fmUpFs->open(path, "w");
    if (!fmUpFile) { fmUploadFail("OPEN FAILED"); return; }
    strcpy(fmUpName, name);
    strcpy(fmUpPath, path);
    fmDirty = true;

  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (fmUpActive && !fmUpFail && fmUpFile) {
      if (fmUpFile.write(up.buf, up.currentSize) != up.currentSize) fmUploadFail("NO SPACE");
      else fmUpBytes += up.currentSize;
    }
    if (millis() - fmLastDraw > 500) { fmLastDraw = millis(); fmDrawServer(); }   // прогресс на экране

  } else if (up.status == UPLOAD_FILE_END) {
    if (fmUpFile) fmUpFile.close();
    if (fmUpFail) {
      if (fmUpPath[0]) fmUpFs->remove(fmUpPath);
      fmUpErrors++;
      snprintf(fmUpLast, sizeof(fmUpLast), trs("FAIL: %s"), fmUpErr);
    } else {
      fmUpCount++;
      char sz[10];
      fmFmtSize(sz, sizeof(sz), fmUpBytes);
      char shortNm[48];
      fmU8Copy(shortNm, fmUpName, 10);
      snprintf(fmUpLast, sizeof(fmUpLast), "OK %s %s", shortNm, sz);
    }
    fmUpActive = false;
    fmDirty = true;

  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (fmUpFile) fmUpFile.close();
    if (fmUpPath[0]) fmUpFs->remove(fmUpPath);
    fmUpErrors++;
    strcpy(fmUpLast, "FAIL: ABORTED");
    fmUpActive = false;
    fmDirty = true;
  }
}

static void fmUploadDone() {                      // ответ браузеру после приёма файла
  if (fmUpFail || !fmUpPath[0]) {
    String m = String("ОШИБКА: ") + (fmUpErr[0] ? fmUpErr : "?");
    fmServer.send(500, "text/plain; charset=utf-8", m);
  } else {
    String m = String("OK -> ") + (fmUpFs == &SD ? "/sd" : "") + fmUpPath + " (" + String((unsigned long)fmUpBytes) + " байт)";
    fmServer.send(200, "text/plain; charset=utf-8", m);
  }
}

static void fmHandleRoot() { fmServer.send_P(200, "text/html; charset=utf-8", FM_PAGE); }

static void fmHandleCur() {                       // папка, открытая сейчас в проводнике (с префиксом /littlefs или /sd)
  fmServer.send(200, "text/plain", fmDir);
}

static bool fmStartServer() {                    // false — точка не поднялась (причина в wifiApErr)
  if (fmSrvRunning) return true;
  fmSrvAp = wifiApAcquire(WAP_FILES);           // точка уже раздаётся (веб-пульт)? — не перезапускаем, Wi-Fi не падает
  if (!fmSrvAp) return false;
  wrHttpPause();                                // порт 80 отдаём проводнику; веб-пульт вернётся при выходе
  if (!fmSrvRoutes) {
    fmServer.on("/", HTTP_GET, fmHandleRoot);
    fmServer.on("/cur", HTTP_GET, fmHandleCur);
    fmServer.on("/upload", HTTP_POST, fmUploadDone, fmUploadData);
    fmServer.onNotFound([]() { wifiCaptiveReply(fmServer); });
    fmSrvRoutes = true;
  }
  fmServer.begin();
  fmSrvRunning = true;
  return true;
}

static void fmStopServer() {
  if (!fmSrvRunning) return;
  if (fmUpFile) fmUpFile.close();
  fmServer.stop();
  fmSrvRunning = false;
  wrHttpResume();                               // вернуть порт веб-пульту, если он включён
  wifiApRelease(WAP_FILES);                     // гасит точку, только если ей больше никто не пользуется; STA не трогаем
  fmSrvAp = false;
}

static void fmStartUpload() {
  if (!fmCanUpload()) return;
  fmUpCount = 0; fmUpErrors = 0; fmUpLast[0] = 0; fmUpActive = false;
  if (!fmStartServer()) {                       // Wi-Fi не поднялся — остаёмся в списке и показываем причину
    fmSetMsg(wifiApErr[0] ? wifiApErr : "WIFI FAILED");
    return;
  }
  fmPhase = FM_SERVER;
  fmLastDraw = 0;
  fmDirty = true;
}

// ============================================================
// Обработка кнопок
// ============================================================
// ============================================================
// Распаковка .zip (только SD): SELECT / OPEN на файле .zip -> подтверждение ->
// все файлы падают в новую папку рядом с архивом (имя архива без .zip).
// Методы: stored и deflate; ZIP64 и шифрование пропускаются.
// Память: ~33 КБ, но НЕ одним куском — zxWorkAlloc набирает окно сегментами
// (4 КБ или 1 КБ), поэтому фрагментация кучи распаковке не мешает.
// ============================================================
struct FmZipOut { File f; uint32_t crc; uint32_t done, total; const char* name; };

static int  fmZxRead(void* c, uint8_t* b, size_t n) { return ((File*)c)->read(b, n); }
static bool fmZxSeek(void* c, uint32_t p)           { return ((File*)c)->seek(p); }
static bool fmZxWrite(void* c, const uint8_t* b, size_t n) {
  FmZipOut* o = (FmZipOut*)c;
  if (o->f.write(b, n) != n) return false;                       // карта заполнена / ошибка записи
  o->crc = zxCrc(o->crc, b, n);
  o->done += n;
  if (millis() - fmOpDrawAt > 250) {
    fmOpDrawAt = millis();
    fmOpProgress(o->name, o->done, o->total);
    if (fmBtn(PIN_BTN_BACK)) { fmCancelOp = true; return false; }
  }
  return true;
}

// имя из архива -> безопасный относительный путь (без "..", абсолютных путей и символов, запрещённых в FAT)
static bool fmZipCleanName(const char* in, char* out, size_t n) {
  size_t o = 0;
  const char* p = in;
  while (*p == '/' || *p == '\\') p++;
  while (*p) {
    char c = *p++;
    if (c == '\\') c = '/';
    if ((uint8_t)c < 32 || strchr(":*?\"<>|", c)) c = '_';
    if (c == '/' && (o == 0 || out[o - 1] == '/')) continue;     // двойные слэши
    if (o + 1 >= n) return false;
    out[o++] = c;
  }
  while (o > 0 && out[o - 1] == '/') o--;                          // хвостовой слэш у папок
  out[o] = 0;
  if (o == 0) return false;
  // запрещаем компоненты "." и ".."
  const char* s = out;
  while (*s) {
    const char* e = strchr(s, '/');
    size_t len = e ? (size_t)(e - s) : strlen(s);
    if ((len == 1 && s[0] == '.') || (len == 2 && s[0] == '.' && s[1] == '.')) return false;
    if (!e) break;
    s = e + 1;
  }
  return true;
}

static bool fmMkdirsVirtual(const char* vdir) {                    // создаёт папку по виртуальному пути (/sd/...)
  char r[FM_PATH_LEN];
  if (!fmFsReal(vdir, r, sizeof(r))) return false;
  return fmMkdirs(fmFsOf(vdir), r);
}

static void fmAskZip(const char* path) {
  strncpy(fmTarget, path, FM_PATH_LEN - 1);
  fmTarget[FM_PATH_LEN - 1] = 0;
  fmTargetIsDir = false;
  fmTargetSize = 0;
  fmConfirmZip = true;
  fmPhase = FM_CONFIRM;
  fmDirty = true;
}

// ------------------------------------------------------------
// Wi-Fi на время распаковки. Драйвер Wi-Fi + lwIP + буферы держат
// десятки килобайт, а распаковщику нужно окно 32 КБ. Гасим Wi-Fi
// только если памяти не хватило, и поднимаем обратно после.
// Возвращает true, если Wi-Fi был выключен (значит, его надо вернуть).
// ------------------------------------------------------------
static bool fmWifiSuspend() {
  if (WiFi.getMode() == WIFI_OFF) return false;       // уже выключен — освобождать нечего
  if (fmSrvRunning) return false;                     // веб-сервер проводника не трогаем
  if (wifiDnsUp) { wifiDns.stop(); wifiDnsUp = false; }   // мини-DNS точки: сокет уйдёт вместе с драйвером Wi-Fi
  WiFi.mode(WIFI_OFF);                                // esp_wifi_stop + esp_wifi_deinit + удаление netif
  delay(120);                                         // стек успевает вернуть память куче
  return true;
}

static void fmWifiResume() {
  WiFi.mode(WIFI_STA);
  startSavedWifi();                                   // подключение к сохранённой сети
  if (wifiApUsers) wifiApAcquire(0);                  // веб-пульту точка нужна — возвращаем (клиенты переподключатся)
  wrRequestRefresh();                                 // и перезапускаем его сервер
}

static void fmDoUnzip() {
  fmPhase = FM_LIST; fmDirty = true;

  char parent[FM_PATH_LEN];
  strcpy(parent, fmTarget);
  fmParentOf(parent);
  char base[FM_NAME_LEN];
  const char* bn = fmBaseName(fmTarget);
  size_t bl = strlen(bn) - 4;                                       // без ".zip"
  if (bl > FM_NAME_LEN - 10) { bl = FM_NAME_LEN - 10; while (bl > 0 && ((uint8_t)bn[bl] & 0xC0) == 0x80) bl--; }
  memcpy(base, bn, bl); base[bl] = 0;
  if (bl == 0) strcpy(base, "unzipped");
  char dest[FM_PATH_LEN];
  if (!fmUniqueDest(parent, base, dest, sizeof(dest))) { fmSetMsg("UNZIP FAILED"); return; }

  File zf = fmFsOpen(fmTarget, "r");
  if (!zf) { fmSetMsg("OPEN FAILED"); return; }
  ZxIO io = { &zf, fmZxRead, fmZxSeek, (uint32_t)zf.size() };
  ZxArchive z;
  if (!zxOpen(z, io)) { zf.close(); fmSetMsg("BAD ZIP"); return; }

  // Перед распаковкой отдаём куче всё, что можно: буфер видео и картинки (по 1 КБ).
  if (fmVidBuf) { free(fmVidBuf); fmVidBuf = NULL; }
  if (fmBmp)    { free(fmBmp);    fmBmp = NULL; }
  if (fmClr)    { free(fmClr);    fmClr = NULL; }

  bool wifiOff = false;
  ZxWork* w = zxWorkAlloc();
  if (!w) { delay(20); w = zxWorkAlloc(); }          // куча могла чуть освободиться
  if (!w) {                                          // всё ещё мало: на время распаковки гасим Wi-Fi
    wifiOff = fmWifiSuspend();
    if (wifiOff) w = zxWorkAlloc();
  }
  if (!w) {
    char m[21];                                      // что осталось — видно сразу на экране
    unsigned freeK = (unsigned)(ESP.getFreeHeap() / 1024);
    unsigned maxK  = (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024);
    snprintf(m, sizeof(m), "NO MEM %u/%uK", freeK, maxK);
    zf.close();
    if (wifiOff) fmWifiResume();
    fmSetMsg(m);
    return;
  }

  uint32_t total = 0;                                                // сколько всего распаковывать (для полосы)
  { ZxArchive z2 = z; ZxEntry e2; while (zxNext(z2, e2)) if (!e2.isDir) total += e2.usize; }

  fmCancelOp = false; fmOpDrawAt = 0; fmOpTitle = "UNZIPPING...";
  bool madeDest = fmMkdirsVirtual(dest);
  int okN = 0, failN = 0;
  uint32_t done = 0;
  char lastParent[FM_PATH_LEN] = "";
  ZxEntry e;
  while (madeDest && zxNext(z, e)) {
    char clean[FM_PATH_LEN], full[FM_PATH_LEN];
    if (e.nameTooLong || !fmZipCleanName(e.name, clean, sizeof(clean)) ||
        !fmJoin(full, sizeof(full), dest, clean)) { if (!e.isDir) failN++; continue; }
    if (e.isDir) { fmMkdirsVirtual(full); continue; }

    char par[FM_PATH_LEN];
    strcpy(par, full);
    fmParentOf(par);
    if (strcmp(par, lastParent) != 0) {
      if (!fmMkdirsVirtual(par)) { failN++; continue; }
      strcpy(lastParent, par);
    }
    File out = fmFsOpen(full, "w");
    if (!out) { failN++; continue; }
    FmZipOut o;
    o.f = out; o.crc = 0; o.done = done; o.total = total; o.name = fmBaseName(full);
    fmOpProgress(o.name, done, total);
    int r = zxExtract(z, e, w, fmZxWrite, &o);
    o.f.close();
    done = o.done;
    if (r == ZX_OK && o.crc != e.crc) r = ZX_E_CRC;
    if (r != ZX_OK) {
      fmFsRemove(full);                                              // битый / недописанный файл не оставляем
      if (fmCancelOp) break;
      failN++;
    } else okN++;
  }
  zxWorkFree(w);
  zf.close();
  if (wifiOff) fmWifiResume();                       // Wi-Fi обратно, если гасили

  fmLoadDir();
  if (fmCancelOp) { fmSetMsg("CANCELLED"); }
  else if (!madeDest || okN == 0) { fmFsRmdir(dest); fmSetMsg(failN ? "UNZIP FAILED" : "EMPTY ZIP"); }
  else {
    if (failN) { char m[21]; snprintf(m, sizeof(m), trs("ERR FILES: %d"), failN); fmEnterDir(dest); fmSetMsg(m); }
    else { fmEnterDir(dest); fmSetMsg("UNZIPPED"); }
    return;
  }
  fmSelectByName(fmBaseName(dest));
}

static void fmOpenMenuFor(int idx) {
  FmEntry* e = fmItem(idx);
  if (e && fmIsPasteRow(e)) {            // RIGHT на "+ PASTE" — отменить копирование/перенос
    fmClipActive = false; fmClampSel(); fmSetMsg("CLIPBOARD CLEARED"); return;
  }
  if (!e || fmIsUploadRow(e)) return;   // для ".." и строки UPLOAD меню не нужно
  if (!fmItemPath(fmTarget, sizeof(fmTarget), idx)) { fmSetMsg("PATH TOO LONG"); return; }
  fmTargetIsDir = e->isDir;
  fmTargetSize  = e->size;
  fmMenuSel = 0;
  fmPhase = FM_MENU;
  fmDirty = true;
}

static void fmActivate(int idx) {       // SELECT в списке
  FmEntry* e = fmItem(idx);
  if (!e) { fmGoUp(); return; }
  if (fmIsUploadRow(e)) { fmStartUpload(); return; }
  if (fmIsPasteRow(e)) { fmDoPaste(); return; }
  char path[FM_PATH_LEN];
  if (!fmJoin(path, sizeof(path), fmDir, e->name)) { fmSetMsg("PATH TOO LONG"); return; }
  if (e->isDir) fmEnterDir(path);
  else          fmOpenView(path);
}

static void fmRunList() {
  const int ph = fmPhase;
  unsigned long now = millis();
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    int n = fmItemCount();
    if (fmBtn(PIN_BTN_UP)) {
      lastButtonPress = now;
      if (n > 0) { fmSel = (fmSel - 1 + n) % n; fmClampSel(); fmMarqStart = now; fmDirty = true; }
    } else if (fmBtn(PIN_BTN_DOWN)) {
      lastButtonPress = now;
      if (n > 0) { fmSel = (fmSel + 1) % n; fmClampSel(); fmMarqStart = now; fmDirty = true; }
    } else if (fmBtn(PIN_BTN_OK)) {
      lastButtonPress = now;
      if (n > 0) fmActivate(fmSel);
    } else if (fmBtn(PIN_BTN_RIGHT)) {
      lastButtonPress = now;
      if (n > 0) fmOpenMenuFor(fmSel);
    } else if (fmBtn(PIN_BTN_LEFT)) {
      lastButtonPress = now;
      fmGoUp();
    } else if (fmBtn(PIN_BTN_BACK)) {
      lastButtonPress = now;
      if (fmHasUp()) fmGoUp();
      else { fmCloseView(); fmCloseVideo(); fmSdUnmount(); changeState(APPS_MENU); return; }
    }
  }

  if (fmPhase != ph) { fmDirty = true; return; }   // экран сменился — рисуем его на следующем проходе
  if (fmMsgShown && millis() >= fmMsgUntil) fmDirty = true;      // сообщение погасло
  if (fmDirty || (fmMarqActive && millis() - fmLastDraw > 250)) {
    fmDirty = false;
    fmLastDraw = millis();
    fmDrawList();
  }
}

static void fmRunMenu() {
  const int ph = fmPhase;
  unsigned long now = millis();
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (fmBtn(PIN_BTN_UP)) {
      lastButtonPress = now; fmMenuSel = (fmMenuSel + FM_MENU_N - 1) % FM_MENU_N; fmDirty = true;
    } else if (fmBtn(PIN_BTN_DOWN)) {
      lastButtonPress = now; fmMenuSel = (fmMenuSel + 1) % FM_MENU_N; fmDirty = true;
    } else if (fmBtn(PIN_BTN_OK)) {
      lastButtonPress = now;
      if (fmMenuSel == 0) {                       // RENAME
        char real[FM_PATH_LEN];
        if (!fmCanDelete(fmTarget) || !fmFsReal(fmTarget, real, sizeof(real))) { fmSetMsg("READ-ONLY"); fmPhase = FM_LIST; }
        else { rnBegin(fmFsOf(fmTarget), real); fmPhase = FM_RENAME; }
      } else if (fmMenuSel == 1) {                // OPEN
        if (fmTargetIsDir) { fmPhase = FM_LIST; fmEnterDir(fmTarget); }
        else               { fmPhase = FM_LIST; fmOpenView(fmTarget); }
      } else if (fmMenuSel == 2) {                // INFO
        fmPhase = FM_INFO; fmDirty = true;
      } else if (fmMenuSel == 3 || fmMenuSel == 4) { // COPY / MOVE
        bool mv = (fmMenuSel == 4);
        if (!fmIsSd(fmTarget) || (mv && !fmCanDelete(fmTarget))) { fmSetMsg("READ-ONLY"); fmPhase = FM_LIST; }
        else {
          strcpy(fmClipPath, fmTarget);
          fmClipIsDir = fmTargetIsDir; fmClipMove = mv; fmClipActive = true;
          fmPhase = FM_LIST; fmDirty = true;
          fmSetMsg("PICK FOLDER > PASTE");
        }
      } else {                                    // DELETE
        if (fmCanDelete(fmTarget)) { fmPhase = FM_CONFIRM; fmDirty = true; }
        else { fmSetMsg("READ-ONLY"); fmPhase = FM_LIST; }
      }
    } else if (fmBtn(PIN_BTN_BACK) || fmBtn(PIN_BTN_LEFT)) {
      lastButtonPress = now; fmPhase = FM_LIST; fmDirty = true;
    }
  }
  if (fmPhase != ph) { fmDirty = true; return; }   // экран сменился — рисуем его на следующем проходе
  if (fmDirty) { fmDirty = false; fmDrawMenu(); }
}

static void fmRunConfirm() {
  const int ph = fmPhase;
  unsigned long now = millis();
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (fmBtn(PIN_BTN_OK)) {
      lastButtonPress = now;
      if (fmConfirmZip) { fmConfirmZip = false; fmDoUnzip(); }
      else fmDoDelete();
      return;
    } else if (fmBtn(PIN_BTN_BACK) || fmBtn(PIN_BTN_LEFT)) {
      lastButtonPress = now; fmConfirmZip = false; fmPhase = FM_LIST; fmDirty = true;
    }
  }
  if (fmPhase != ph) { fmDirty = true; return; }   // экран сменился — рисуем его на следующем проходе
  if (fmDirty) { fmDirty = false; fmDrawConfirm(); }
}

static void fmRunInfo() {
  const int ph = fmPhase;
  unsigned long now = millis();
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (fmBtn(PIN_BTN_BACK) || fmBtn(PIN_BTN_OK) || fmBtn(PIN_BTN_LEFT)) {
      lastButtonPress = now; fmPhase = FM_LIST; fmDirty = true;
    }
  }
  if (fmPhase != ph) { fmDirty = true; return; }   // экран сменился — рисуем его на следующем проходе
  if (fmDirty) { fmDirty = false; fmDrawInfo(); }
}

static void fmRunView() {
  const int ph = fmPhase;
  unsigned long now = millis();
  const bool slow = (now - lastButtonPress > DEBOUNCE_DELAY);   // BACK / SELECT
  const bool fast = (now - lastButtonPress > 110);              // прокрутка — быстрее
  if (fast) {
    if (slow && fmBtn(PIN_BTN_BACK)) {
      lastButtonPress = now;
      fmCloseView();
      fmPhase = FM_LIST; fmDirty = true;
      return;
    } else if (slow && fmBtn(PIN_BTN_OK)) {
      lastButtonPress = now;
      int nxt = fmNextModeId();
      if (nxt != fmViewMode) {
        fmViewMode = nxt; fmViewPos = 0;
        fmBannerUntil = millis() + 2500;
        fmDirty = true;
      }
    } else if (fmViewMode == FM_V_BMP || fmViewMode == FM_V_CLR) {
      if (fmBtn(PIN_BTN_UP) || fmBtn(PIN_BTN_DOWN)) {
        lastButtonPress = now; fmBannerUntil = millis() + 2500; fmDirty = true;
      }
    } else if (fmBtn(PIN_BTN_UP)) {
      lastButtonPress = now;
      if (fmViewPos > 0) { fmViewPos--; fmDirty = true; }
    } else if (fmBtn(PIN_BTN_DOWN)) {
      lastButtonPress = now;
      if (fmViewMore) { fmViewPos++; fmDirty = true; }
    } else if (fmBtn(PIN_BTN_LEFT)) {
      lastButtonPress = now;
      if (fmViewPos > 0) { fmViewPos -= FM_TROWS; if (fmViewPos < 0) fmViewPos = 0; fmDirty = true; }
    } else if (fmBtn(PIN_BTN_RIGHT)) {
      lastButtonPress = now;
      if (fmViewMore) { fmViewPos += FM_TROWS; fmDirty = true; }
    }
  }

  if (fmPhase != ph) { fmDirty = true; return; }   // экран сменился — рисуем его на следующем проходе
  if (fmBannerShown && millis() >= fmBannerUntil) fmDirty = true;   // плашка с путём пропадает
  if (fmDirty || (fmBannerShown && millis() - fmLastDraw > 250)) {
    fmDirty = false;
    fmLastDraw = millis();
    fmDrawView();
  }
}

static void fmRunVideo() {
  unsigned long now = millis();
  const bool slow = (now - lastButtonPress > DEBOUNCE_DELAY);
  const bool fast = (now - lastButtonPress > 150);

  if (slow && fmBtn(PIN_BTN_BACK)) {
    lastButtonPress = now;
    fmVidExit(NULL);
    return;
  } else if (slow && fmBtn(PIN_BTN_OK)) {
    lastButtonPress = now;
    if (fmVidEnded) {                               // после конца — заново
      fmVidPaused = false;
      fmVidSeekTo(0);
    } else {
      fmVidPaused = !fmVidPaused;
      if (fmVidAudio) audioMusicPause(fmVidPaused);                      // часы — звук: пауза и продолжение без пересчёта
      else if (!fmVidPaused) { fmVidBase = fmVidCur; fmVidT0 = millis(); }   // без звука продолжаем с текущего кадра
    }
    fmVidShowOverlay("");
  } else if (slow && fmBtn(PIN_BTN_UP)) {
    lastButtonPress = now;
    fmVidLoop = !fmVidLoop;
    fmVidShowOverlay(fmVidLoop ? "LOOP ON" : "LOOP OFF");
  } else if (slow && fmBtn(PIN_BTN_DOWN)) {
    lastButtonPress = now;
    if (fmVidAudio) {                               // DOWN — громкость по кругу: 0, 6, 12, 18, 24, 30
      int v = audioGetMusicVolume();
      v = (v >= AUDIO_VOL_MAX) ? 0 : ((v / 6) + 1) * 6;
      if (v > AUDIO_VOL_MAX) v = AUDIO_VOL_MAX;
      audioSetMusicVolume(v);
      snprintf(fmVidVolTxt, sizeof(fmVidVolTxt), trs("VOL %d"), v);
      fmVidShowOverlay(fmVidVolTxt);
    } else fmVidShowOverlay("");
  } else if (fast && fmBtn(PIN_BTN_LEFT)) {
    lastButtonPress = now;
    uint32_t step = (uint32_t)fmVidFps * FM_VID_SEEK_SEC;
    fmVidSeekTo(fmVidCur > step ? fmVidCur - step : 0);
    if (fmPhase != FM_VIDEO) return;
    fmVidShowOverlay("<<");
  } else if (fast && fmBtn(PIN_BTN_RIGHT)) {
    lastButtonPress = now;
    fmVidSeekTo(fmVidCur + (uint32_t)fmVidFps * FM_VID_SEEK_SEC);
    if (fmPhase != FM_VIDEO) return;
    fmVidShowOverlay(">>");
  }

  // Смена кадров. Со звуком часы — аудио-поток (сколько отсчётов уже ушло в усилитель, минус задержка DMA),
  // без звука — millis(). Кадры, которые не успели, пропускаются, темп держится.
  if (!fmVidPaused && !fmVidEnded) {
    uint32_t target;
    if (fmVidAudio) {
      // audioFramesPlayed растёт блоками по 256 отсчётов (до 32 мс) — внутри блока досчитываем по micros()
      static uint32_t seen = 0, seenUs = 0;
      uint32_t pl = audioFramesPlayed;
      if (pl != seen) { seen = pl; seenUs = micros(); }
      uint32_t extra = (uint32_t)((uint64_t)(uint32_t)(micros() - seenUs) * (fmVidSpc * (uint32_t)fmVidFps) / 1000000ULL);
      pl += extra > AUDIO_BLOCK_FRAMES ? AUDIO_BLOCK_FRAMES : extra;
      pl = (pl > FM_VID_AUDIO_LAT) ? pl - FM_VID_AUDIO_LAT : 0;
      target = fmVidBase + pl / fmVidSpc;
    } else {
      target = fmVidBase + (uint32_t)(((uint64_t)(millis() - fmVidT0) * fmVidFps) / 1000);
    }
    if (target >= fmVidFrames) {
      if (fmVidLoop) {
        fmVidSeekTo(0);
        if (fmPhase != FM_VIDEO) return;
      } else {
        fmVidPaused = true; fmVidEnded = true;      // остаёмся на последнем кадре
        if (fmVidAudio) audioMusicPause(true);
        fmVidShowOverlay("");
      }
    } else if (target > fmVidCur) {
      if (!fmVidAdvance(target)) { fmVidExit("READ ERROR"); return; }   // карта пропала
    }
  }

  if (fmVidOverlayShown && !fmVidPaused && millis() >= fmVidOverlayUntil) fmVidDirty = true;   // плашка гаснет
  if (fmVidDirty) {
    fmVidDirty = false;
    fmDrawVideo();
  }
}

static void fmRunNoFs() {
  const int ph = fmPhase;
  unsigned long now = millis();
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (fmBtn(PIN_BTN_OK)) {
      lastButtonPress = now;
      if (fmSdMount()) { fmPhase = FM_LIST; fmEnterDir(FM_ROOT); }
      else fmSetMsg("NO SD CARD");
      fmDirty = true;
    } else if (fmBtn(PIN_BTN_BACK)) {
      lastButtonPress = now;
      fmSdUnmount();
      changeState(APPS_MENU);
      return;
    }
  }
  if (fmPhase != ph) { fmDirty = true; return; }   // экран сменился — рисуем его на следующем проходе
  if (fmDirty || (millis() < fmMsgUntil)) { fmDirty = false; fmDrawNoFs(); }
}

static void fmRunServer() {
  if (fmSrvRunning) fmServer.handleClient();
  unsigned long now = millis();

  if (now - lastButtonPress > DEBOUNCE_DELAY && fmBtn(PIN_BTN_BACK)) {
    lastButtonPress = now;
    fmStopServer();
    fmLoadDir();                                  // показать только что загруженные файлы
    fmClampSel();
    fmPhase = FM_LIST;
    fmDirty = true;
    return;
  }

  if (snlQrToggle()) fmDirty = true;

  if (fmDirty || now - fmLastDraw > 400) {
    fmDirty = false;
    fmLastDraw = now;
    fmDrawServer();
  }
}

// ============================================================
// Точки входа
// ============================================================
void initFileManager() {
  fmFromDesk = false;
  fmStopServer();
  fmCloseView();
  fmCloseVideo();
  fmSdUnmount();
  fmSdErr = false;
  fmPhase = FM_LIST;
  strcpy(fmDir, FM_ROOT);
  fmSel = 0; fmTop = 0; fmMenuSel = 0;
  fmClipActive = false;
  fmMsg[0] = 0; fmMsgUntil = 0; fmMsgShown = false; fmBannerShown = false;
  fmMarqStart = millis();
  fmDirty = true;
  if (!fmSdMount()) { fmPhase = FM_NOFS; return; }     // сразу открываем SD-карту
  fmLoadDir();
}

void runFileManager() {
  if (fmFromDesk && fmPhase == FM_LIST) {
    fmFromDesk = false;
    while (digitalRead(PIN_BTN_BACK) == LOW) { delay(10); feedLoopWDT(); }
    changeState(MAIN_MENU);
    lastButtonPress = millis();
    return;
  }
  // Остальные экраны проводника рисуют сразу в 160x80; модуль установки прошивки — по-старому (128x64 с подгонкой).
  switch (fmPhase) {
    case FM_MENU:    fmRunMenu();    break;
    case FM_CONFIRM: fmRunConfirm(); break;
    case FM_INFO:    fmRunInfo();    break;
    case FM_VIEW:    fmRunView();    break;
    case FM_NOFS:    fmRunNoFs();    break;
    case FM_SERVER:  fmRunServer();  break;
    case FM_VIDEO:   fmRunVideo();   break;
    case FM_FW:      fwRun();        break;
    case FM_RENAME: {
      const int r = rnStep();
      if (r) {
        fmPhase = FM_LIST; fmDirty = true; lastButtonPress = millis();
        if (r == 1) { fmClipActive = false; fmLoadDir(); fmSelectByName(rnNewName()); }
      }
    } break;
    default:         fmRunList();    break;
  }
}

#endif
