#pragma once
// ============================================================================
//  NES / DENDY: игры .nes из папки /roms на SD. Ядро - nes_core.h. Со звуком (APU).
//  Управление: стрелки - крестовина, OK - A, BACK - B, BOOT - меню (Start/Select/выход).
//  Картинка всегда на весь экран 320x170 (по 8 строк сверху и снизу обрезаны, как на ТВ).
// ============================================================================
#include "nes_core.h"

void startSavedWifi();
static void mp3Stop();

#define NES_MAX_ROMS 128
#define NES_NAME_LEN 128
enum { NES_LIST, NES_PLAY, NES_MENU };
static char (*nesNames)[NES_NAME_LEN] = nullptr;
static int nesCount = 0, nesSel = 0, nesMode = NES_LIST, nesMenuSel = 1;
static const char* nesMsg = "";
static bool nesWait = true;
static Nes* nesSys = nullptr;
static uint8_t* nesRom = nullptr;
static char nesSav[NES_NAME_LEN + 16];
static int nesHoldKey = 0, nesHoldFrames = 0;   // Start/Select из меню «нажимаются» на несколько кадров
static uint16_t nesColors[64];                  // палитра RGB565
static uint16_t nesSwapped[64];                 // та же палитра в порядке байтов экрана
static bool nesDraw = true;
static bool nesWide = false;                    // картинка на всю ширину (включает Mario)
static uint32_t nesUnder = 0;                   // сколько раз звуковой буфер опустел (диагностика)
#define NES_AUDIO_TARGET 1650                   // сколько отсчётов держим в буфере (~75 мс)

static bool nesPress(uint8_t pin) {
  if (millis() - lastButtonPress <= DEBOUNCE_DELAY || digitalRead(pin) != LOW) return false;
  lastButtonPress = millis();
  return true;
}

static void nesMakePalette() {
  static const uint32_t rgb[64] = {
    0x666666,0x002A88,0x1412A7,0x3B00A4,0x5C007E,0x6E0040,0x6C0600,0x561D00,0x333500,0x0B4800,0x005200,0x004F08,0x00404D,0x000000,0x000000,0x000000,
    0xADADAD,0x155FD9,0x4240FF,0x7527FE,0xA01ACC,0xB71E7B,0xB53120,0x994E00,0x6B6D00,0x388700,0x0C9300,0x008F32,0x007C8D,0x000000,0x000000,0x000000,
    0xFFFEFF,0x64B0FF,0x9290FF,0xC676FF,0xF36AFF,0xFE6ECC,0xFE8170,0xEA9E22,0xBCBE00,0x88D800,0x5CE430,0x45E082,0x48CDDE,0x4F4F4F,0x000000,0x000000,
    0xFFFEFF,0xC0DFFF,0xD3D2FF,0xE8C8FF,0xFBC2FF,0xFEC4EA,0xFECCC5,0xF7D8A5,0xE4E594,0xCFEF96,0xBDF4AB,0xB3F3CC,0xB5EBF2,0xB8B8B8,0x000000,0x000000};
  for (int k = 0; k < 64; k++) {
    const uint16_t c = ((rgb[k] >> 8) & 0xF800) | ((rgb[k] >> 5) & 0x07E0) | ((rgb[k] >> 3) & 0x1F);
    nesColors[k] = c;
    nesSwapped[k] = __builtin_bswap16(c);
  }
}

// 256x224 -> 256x170 по центру: по горизонтали точка в точку (без «кривых» столбцов),
// по вертикали строки не выбрасываются, а смешиваются с соседними - текст и спрайты не рвутся
static __attribute__((optimize("O3"))) void nesLine(int line, const uint8_t* px) {
  const int src = line - 8;
  if (!nesDraw || src < 0 || src >= 224) return;
  static uint8_t buf[2][256];
  static uint16_t row[320];        // поля по бокам всегда чёрные
  static int y = 0;
  if (src == 0) y = 0;
  uint8_t* cur = buf[src & 1];
  const uint8_t* prev = buf[(src & 1) ^ 1];
  memcpy(cur, px, 256);
  while (y < 170) {
    const int p = (2 * y + 1) * 224 - 170;      // позиция в исходных строках x340
    const int s0 = p / 340, f = p % 340;
    if (src < (f < 85 ? s0 : s0 + 1)) break;
    if (f < 85 || f > 255) {
      for (int x = 0; x < 256; x++) row[32 + x] = nesSwapped[cur[x]];
    } else {                                     // смешиваем только там, где цвета разные
      for (int x = 0; x < 256; x++) {
        const uint8_t a = cur[x], b = prev[x];
        row[32 + x] = a == b ? nesSwapped[a] : __builtin_bswap16((uint16_t)(((nesColors[a] & 0xF7DE) >> 1) + ((nesColors[b] & 0xF7DE) >> 1)));
      }
    }
    if (nesWide) {                               // растягиваем 256 -> 320 на всю ширину
      static uint16_t wide[320];
      for (int x = 0; x < 320; x++) wide[x] = row[32 + x * 4 / 5];
      display.blitRow(y++, wide);
    } else display.blitRow(y++, row);
  }
}

static void nesStore() {
  if (!nesSys || !nesSys->battery || !nesSys->ramDirty) return;
  File f = SD.open(nesSav, FILE_WRITE);
  if (f) { if (f.write(nesSys->prgRam, 0x2000) == 0x2000) nesSys->ramDirty = false; f.close(); }
}

// после игры и при выходе из Dendy подключаем Wi-Fi (если пользователь его не выключал)
static void nesWifiBack() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.disconnect(false, false);               // сначала сбрасываем зависшую попытку, иначе begin() игнорируется
  delay(100);
  startSavedWifi();
}

// звук APU идёт через общий аудио-движок как поток PCM (громкость - «музыка»)
static void nesAudioOn() {
  mp3Stop();                                   // MP3 / радио и игра делят выход
  if (!audioMusicLock(800)) return;
  audioMusicHalt();
  audioMusicSetPump(nullptr);
  audioSetRate(NES_SAMPLE_RATE);
  audioMusicPrepare();
  audioSoloClip = true;                        // не показывать значок плеера
  audioMusicUnlock();
}
static void nesAudioOff() {
  if (!nesSys || !audioMusicLock(600)) return;
  audioMusicHalt();
  audioSoloClip = false;
  audioMusicUnlock();
}
static void nesAudioPush() {
  Nes& s = *nesSys;
  const uint32_t fill = audioRingFill();
  if (!fill) {                                 // запас ~70 мс, чтобы звук не щёлкал
    static const int16_t zero[256] = {0};
    for (int k = 0; k < 6; k++) audioPcmPush(zero, 256, 1);
    nesUnder++;
  }
  if (fill < NES_SAMPLE_RATE / 5) audioPcmPush(s.apuOut, s.apuLen, 1);   // задержка не растёт выше 200 мс
  s.apuLen = 0;
  // плавная подстройка (до 3%): буфер пустеет - делаем чуть больше отсчётов, переполняется - чуть меньше
  int err = NES_AUDIO_TARGET - (int)audioRingFill();
  err = constrain(err, -NES_AUDIO_TARGET, NES_AUDIO_TARGET);
  s.smpPer = NES_SMP_PER - (int)(NES_SMP_PER * 3 / 100) * err / NES_AUDIO_TARGET;
  audioMusicPause(false);
}

static void nesUnload() {
  if (!nesSys && !nesRom) return;
  display.waitAsync();
  nesAudioOff();
  nesStore();
  free(nesRom); free(nesSys);
  nesRom = nullptr; nesSys = nullptr;
  display.setSpiHz(TFT_SPI_HZ);
  display.setFrameCap(16);
  display.setDiff(true);
  display.invalidate();
}
static void nesExit() {
  nesUnload();
  free(nesNames); nesNames = nullptr; nesCount = 0;
  nesWifiBack();
}
static void initNes() {
  nesUnload();
  free(nesNames); nesNames = nullptr; nesCount = 0;
  nesMakePalette();
  nesMode = NES_LIST; nesSel = 0; nesWait = true; nesMsg = "PUT .NES FILES IN /roms";
  if (!snlSdMount()) { nesMsg = "NO SD CARD"; return; }
  nesNames = (char(*)[NES_NAME_LEN])ps_malloc(NES_MAX_ROMS * NES_NAME_LEN);
  File dir = SD.open("/roms");
  if (!nesNames || !dir) return;
  for (File f = dir.openNextFile(); f && nesCount < NES_MAX_ROMS; f = dir.openNextFile()) {
    String n = f.name();
    const int slash = n.lastIndexOf('/');
    if (slash >= 0) n = n.substring(slash + 1);
    String low = n; low.toLowerCase();
    if (!f.isDirectory() && low.endsWith(".nes") && !n.startsWith("._") && n.length() < NES_NAME_LEN)
      strcpy(nesNames[nesCount++], n.c_str());
    f.close();
  }
  dir.close();
}
static void nesLoad() {
  char path[NES_NAME_LEN + 16];
  snprintf(path, sizeof(path), "/roms/%s", nesNames[nesSel]);
  File f = SD.open(path, FILE_READ);
  if (!f) { nesMsg = "CANNOT OPEN FILE"; return; }
  const size_t size = f.size();
  // маленький ROM кладём во внутреннюю ОЗУ (заметно быстрее PSRAM), оставляя запас 40 КБ системе
  nesRom = nullptr;
  if (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) > size + 40 * 1024)
    nesRom = (uint8_t*)heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!nesRom) nesRom = (uint8_t*)ps_malloc(size);
  const bool ok = nesRom && f.read(nesRom, size) == (int)size;
  f.close();
  // во внутренней ОЗУ эмуляция быстрее; не влезло - берём PSRAM
  Nes* sys = (Nes*)heap_caps_malloc(sizeof(Nes), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!sys) sys = (Nes*)ps_malloc(sizeof(Nes));
  if (!ok || !sys) { free(sys); free(nesRom); nesRom = nullptr; nesMsg = "NOT ENOUGH MEMORY"; return; }
  if (!sys->load(nesRom, size)) { free(sys); free(nesRom); nesRom = nullptr; nesMsg = "UNSUPPORTED ROM / MAPPER"; return; }
  nesAudioOn();
  nesSys = sys;
  strcpy(nesSav, path);
  strcpy(strrchr(nesSav, '.'), ".sav");
  if (nesSys->battery && SD.exists(nesSav)) {
    File s = SD.open(nesSav, FILE_READ);
    if (s) { s.read(nesSys->prgRam, 0x2000); s.close(); }
  }
  nesHoldFrames = 0;
  nesMode = NES_PLAY; nesWait = true;
  display.setSpiHz(DOOM_TFT_SPI_HZ);       // мусор на экране - уберите эту строку
  display.setFrameCap(0);
  display.setDiff(false);                  // в игре меняется весь кадр: сравнение строк только тормозит
  display.fillScreen(0x0000);
}

static void nesPlay() {
  if (digitalRead(PIN_BTN_BOOT) == LOW) {
    display.waitAsync(); nesStore(); audioMusicPause(true); nesMode = NES_MENU; nesMenuSel = 1; nesWait = true; lastButtonPress = millis(); return;
  }
  if (nesWait && !pwAnyBtn()) nesWait = false;
  uint8_t pad = 0;
  if (!nesWait) {
    const uint8_t pins[6] = {PIN_BTN_OK, PIN_BTN_BACK, PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT};
    const uint8_t bits[6] = {0x01, 0x02, 0x10, 0x20, 0x40, 0x80};
    for (int k = 0; k < 6; k++) if (digitalRead(pins[k]) == LOW) pad |= bits[k];
  }
  if (nesHoldFrames > 0) { nesHoldFrames--; pad |= nesHoldKey == 1 ? 0x08 : 0x04; }
  nesSys->pad = pad;
  wrLow = true;                                // в браузер идёт облегчённая картинка
  // темп задаёт звук: если буфер пустеет, чаще пропускаем кадры на экране
  static uint8_t n = 0;
  const bool low = audioRingFill() < NES_SAMPLE_RATE / 20;
  n++;
  nesDraw = !display.asyncBusy() && (!low || (n & 1));   // рисуем, когда экран свободен
  nesSys->frame(nesDraw ? nesLine : nullptr);   // на пропущенном кадре картинку не считаем
  nesAudioPush();
  if (nesDraw) display.presentAsync();
  const uint32_t t0 = millis();
  while (audioRingFill() > NES_AUDIO_TARGET && millis() - t0 < 40) { wrNesTick(); delay(1); }
  if (!(n & 15)) delay(1);                  // изредка даём поработать системным задачам
  lastButtonPress = millis();
  // в мониторе порта: скорость эмуляции (норма ~60) и число провалов звука
  static uint32_t frames = 0, statAt = 0;
  frames++;
  if (millis() - statAt >= 3000) {
    Serial.printf("[NES] fps=%u underruns=%u\n", (unsigned)(frames * 1000 / (millis() - statAt)), (unsigned)nesUnder);
    frames = 0; nesUnder = 0; statAt = millis();
  }
}

// строка списка; выбранное длинное имя крутится по кругу
static void nesName(const char* file, int x, int y, int w, bool selected) {
  char name[NES_NAME_LEN];
  strcpy(name, file);
  char* dot = strrchr(name, '.');
  if (dot) *dot = 0;
  static int lastSel = -1;
  static uint32_t t0 = 0;
  const int tw = trLen(name) * 6;
  int shift = 0;
  if (selected) {
    if (lastSel != nesSel) { lastSel = nesSel; t0 = millis(); }
    const uint32_t el = millis() - t0;
    if (tw > w && el > 700) shift = ((el - 700) / 30) % (tw + 36);
  }
  display.setTextWrap(false);
  display.setClipRect(x, y - 1, w, 10);
  display.setCursor(x - shift, y); display.printRaw(name);
  if (shift) { display.setCursor(x - shift + tw + 36, y); display.printRaw(name); }
  display.clearClipRect();
  display.setTextWrap(true);
}

static void runNes() {
  if (nesMode == NES_PLAY) { nesPlay(); return; }
  wrLow = false;                               // в меню нужен чёткий текст
  if (nesWait && !pwAnyBtn() && digitalRead(PIN_BTN_BOOT) != LOW) { nesWait = false; lastButtonPress = millis(); }
  if (!nesWait) {
    const bool menu = nesMode == NES_MENU;
    const int cnt = menu ? 5 : nesCount;
    if (menu) {                                  // ◄► — громкость игры из любого пункта
      const int d = nesPress(PIN_BTN_RIGHT) ? 1 : (nesPress(PIN_BTN_LEFT) ? -1 : 0);
      if (d) audioSetMusicVolume(audioGetMusicVolume() + d);
    }
    int& sel = menu ? nesMenuSel : nesSel;
    if (nesPress(PIN_BTN_UP) && cnt) sel = (sel + cnt - 1) % cnt;
    else if (nesPress(PIN_BTN_DOWN) && cnt) sel = (sel + 1) % cnt;
    else if (nesPress(PIN_BTN_BACK)) {
      if (!menu) { changeState(FUN_MENU); return; }
      mp3SaveSettings(); nesMode = NES_PLAY; nesWait = true; display.setFrameCap(0); return;
    } else if (nesPress(PIN_BTN_OK)) {
      if (!menu) { if (cnt) nesLoad(); if (nesMode == NES_PLAY) return; }
      else if (sel == 3) {}                      // строка громкости: только ◄►
      else if (sel == 4) { mp3SaveSettings(); nesUnload(); nesWifiBack(); nesMode = NES_LIST; nesWait = true; return; }
      else {
        mp3SaveSettings();
        if (sel) { nesHoldKey = sel; nesHoldFrames = 8; }
        nesMode = NES_PLAY; nesWait = true; return;
      }
    }
  }
  uiRefreshPalette(); uiClear();
  uiHeader("DENDY", uiP.accent);
  static const char* const items[5] = {"RESUME", "START", "SELECT", "VOLUME", "EXIT GAME"};
  const bool m = nesMode == NES_MENU;
  const int cnt = m ? 5 : nesCount, sel = m ? nesMenuSel : nesSel;
  const int top = sel > 6 ? sel - 6 : 0;
  for (int i = top; i < cnt && i < top + 7; i++) {
    const int y = UI_HDR_H + 8 + (i - top) * 15;
    if (i == sel) display.fillRoundRect(6, y - 4, UI_W - 12, 15, 4, uiP.panelHi);
    display.setTextSize(1); display.setTextColor(uiP.fg);
    if (m) {
      display.setCursor(14, y); display.printRaw(trs(items[i]));
      if (i == 3) {
        const int v = audioGetMusicVolume();
        uiBar(90, y, 170, 7, (float)v / AUDIO_VOL_MAX, uiP.accent, uiP.line);
        char b[8]; snprintf(b, sizeof(b), "%d", v);
        uiTextR(UI_W - 14, y, b, uiP.fg);
      }
    }
    else nesName(nesNames[i], 14, y, UI_W - 28, i == sel);
  }
  if (!m && !cnt) uiTextC(UI_W / 2, 90, nesMsg, uiP.warn);
  else if (!m && strcmp(nesMsg, "PUT .NES FILES IN /roms")) uiTextC(UI_W / 2, 140, nesMsg, uiP.bad);
  uiFooter(m ? "^v:SELECT <>:VOLUME OK" : "^v:SELECT OK:START BACK");
  display.display();
}
