#ifndef _bootlogo_h
#define _bootlogo_h
// ============================================================================
//  bootlogo.h — логотип загрузки и экран Настройки -> Интерфейс -> BOOT LOGO (320x170, цвета темы).
//  Источник картинок — папка /pictures на SD:
//    * .bin  — монохромный рисунок из PAINT: 320x170 (6800 байт, 1:1) или прежний 128x64 (1024 байта, в двойном размере); рисуется цветом темы;
//    * .bmp  — ЦВЕТНОЕ фото любого размера (1/4/8/16/24/32 бит): вписывается в 320x170 с сохранением пропорций,
//              хранится во flash готовым кадром RGB565 (106 КБ) и показывается на загрузке в настоящих цветах.
// ============================================================================

#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <SPI.h>
#include <SD.h>
#include "bmp_loader.h"

void changeState(int state);
void startSavedWifi();

// из filemanager.h (подключается позже)
static bool fmSdMount();
static void fmSdUnmount();

#define BOOT_LOGO_BYTES_OLD  1024                      // монохромный 128x64
#define BOOT_LOGO_BYTES      6800                      // монохромный 320x170 (размер буфера)
#define BOOT_LOGO_DIR        "/pictures"
#define BOOT_LOGO_CACHE      "/bootlogo_sd.bin"      // монохромный логотип 128x64
#define BOOT_LOGO_CACHE_CLR  "/bootlogo_clr.565"     // цветной логотип: кадр 320x170 RGB565 (108800 байт)

// Точка доступа — используется также проводником и PAINT
const char BL_AP_SSID[] = SNL_AP_SSID;

// Иконка пункта меню (26x26)
const unsigned char iconBootLogo[] PROGMEM = { 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x87, 0xff, 0xf8, 0x40, 0x84, 0x00, 0x08, 0x40, 0x84, 0x00, 0x08, 0x40, 0x84, 0x00, 0xc8, 0x40, 0x84, 0x01, 0xe8, 0x40, 0x84, 0x00, 0xc8, 0x40, 0x84, 0x20, 0x08, 0x40, 0x84, 0x50, 0x08, 0x40, 0x84, 0x49, 0x08, 0x40, 0x84, 0x8a, 0x88, 0x40, 0x85, 0x04, 0x48, 0x40, 0x85, 0x00, 0x28, 0x40, 0x86, 0x00, 0x18, 0x40, 0x87, 0xff, 0xf8, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00 };


uint8_t customBootLogo[BOOT_LOGO_BYTES];
int customBootLogoW = 128;             // ширина монохромного логотипа: 128 (из 1024 байт) или 320 (из 6800)
bool customBootLogoLoaded = false;     // выбран пользовательский логотип (любого вида)
bool customBootLogoColor  = false;     // ...и он цветной (BMP)
uint8_t* bootLogoClr = nullptr;        // кадр цветного логотипа; держим только на время загрузки (см. freeBootLogoColor)
bool blFsReady = false;

Preferences bootLogoPrefs;
bool bootLogoPrefsReady = false;
char bootLogoName[32] = "";     // имя файла с SD, из которого взят текущий логотип

void initBootLogoPrefs() {
  if (!bootLogoPrefsReady) {
    bootLogoPrefs.begin("bootlogo", false);
    bootLogoPrefsReady = true;
  }
}

bool blMountFs(bool formatIfNeeded) {
  if (blFsReady) return true;
  blFsReady = LittleFS.begin(formatIfNeeded);
  return blFsReady;
}

void freeBootLogoColor() {
  if (bootLogoClr) { free(bootLogoClr); bootLogoClr = nullptr; }
}

// Загружает сохранённый логотип (копию во flash). Вызывается при старте; loadPixels=false — только имя и вид
// (экран настроек): тогда 106 КБ цветного кадра в память не берутся.
void loadCustomBootLogo(bool loadPixels = true) {
  initBootLogoPrefs();

  customBootLogoLoaded = false;
  customBootLogoColor = false;
  freeBootLogoColor();
  bootLogoName[0] = 0;

  String nm = bootLogoPrefs.getString("name", "");
  if (nm.length() == 0 || nm.length() >= sizeof(bootLogoName)) return;
  if (!blMountFs(false)) return;
  const bool clr = bootLogoPrefs.getInt("kind", 0) == 1;

  File f = LittleFS.open(clr ? BOOT_LOGO_CACHE_CLR : BOOT_LOGO_CACHE, "r");
  if (!f) return;

  if (clr) {
    if (f.size() == BMP_OUT_BYTES) {
      bool ok = true;
      if (loadPixels) {
        bootLogoClr = bmpAlloc(BMP_OUT_BYTES);
        ok = bootLogoClr && f.read(bootLogoClr, BMP_OUT_BYTES) == (int)BMP_OUT_BYTES;
        if (!ok) freeBootLogoColor();
      }
      if (ok) { customBootLogoLoaded = true; customBootLogoColor = true; strcpy(bootLogoName, nm.c_str()); }
    }
  } else if ((f.size() == BOOT_LOGO_BYTES || f.size() == BOOT_LOGO_BYTES_OLD) && f.read(customBootLogo, f.size()) == (int)f.size()) {
    customBootLogoW = (f.size() == BOOT_LOGO_BYTES) ? 320 : 128;
    customBootLogoLoaded = true;
    strcpy(bootLogoName, nm.c_str());
  }
  f.close();
}

void resetCustomBootLogo() {
  customBootLogoLoaded = false;
  customBootLogoColor = false;
  freeBootLogoColor();
  bootLogoName[0] = 0;
  initBootLogoPrefs();
  bootLogoPrefs.remove("name");
  bootLogoPrefs.remove("kind");
  if (blMountFs(false)) { LittleFS.remove(BOOT_LOGO_CACHE); LittleFS.remove(BOOT_LOGO_CACHE_CLR); }
}

// Файл-копия логотипа во flash пропала (например, удалена в проводнике) — вызывает проводник после удаления
static bool blCacheMissing() {
  if (!customBootLogoLoaded || !blFsReady) return false;
  return !LittleFS.exists(customBootLogoColor ? BOOT_LOGO_CACHE_CLR : BOOT_LOGO_CACHE);
}

// Встроенный логотип: картинка snlgaming по центру, в цветах выбранной темы
#include "bootlogo_default.h"
static bool wallBlit();            // из notepad.h
static bool wallFlag(int i);
static void drawDefaultBootLogo() {
  uiPalValid = false;              // настройки темы читаются позже первого расчёта палитры — пересчитываем
  uiRefreshPalette();
  const int x = (UI_W - BL_DEF_W) / 2, y = (UI_H - BL_DEF_H) / 2;
  if (!(wallFlag(1) && wallBlit())) display.fillScreen(uiP.bg);   // выбранные обои, а без них фон темы
  else                                           // тонкий контур, чтобы логотип не терялся на обоях
    for (int dy = -2; dy <= 2; dy += 2)
      for (int dx = -2; dx <= 2; dx += 2)
        if (dx || dy) display.drawBitmap(x + dx, y + dy, blDefaultBits, BL_DEF_W, BL_DEF_H, uiP.bg);
  display.drawBitmap(x, y, blDefaultBits, BL_DEF_W, BL_DEF_H, uiP.accent);
}

// Рисует текущий boot-логотип (выбранный или встроенный)
void drawBootLogo(uint16_t color) {
  if (customBootLogoColor && bootLogoClr) display.blitRGB565BE(bootLogoClr, BMP_OUT_W, BMP_OUT_H, 0, 0);   // цветное фото 1:1
  // монохромный рисунок: 320x170 из PAINT — 1:1; прежний 128x64 — 1:1 по центру (без масштабирования)
  else if (customBootLogoLoaded && customBootLogoW == 320) display.drawBitmap(0, 0, customBootLogo, 320, 170, color);   // рисунок из PAINT — 1:1
  else if (customBootLogoLoaded)          display.drawBitmap((UI_W - 128) / 2, (UI_H - 64) / 2, customBootLogo, 128, 64, color);
  else                                    drawDefaultBootLogo();
}

// ---------- работа с папкой /pictures на SD ----------
#define BL_ROWS   8      // строк на экране
#define BL_CACHE  16     // сколько имён держим в памяти (остальные подгружаются при прокрутке)

static bool blIsBmpName(const char* n) { size_t l = strlen(n); return l > 4 && strcasecmp(n + l - 4, ".bmp") == 0; }

// простые имена *.bin / *.bmp без папок и спецсимволов
static bool blValidName(const char* n) {
  size_t l = strlen(n);
  if (l < 5 || l > 31 || n[0] == '.') return false;
  for (size_t i = 0; i < l; i++) {
    char c = n[i];
    bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '_' || c == '-';
    if (!ok) return false;
  }
  return strcasecmp(n + l - 4, ".bin") == 0 || strcasecmp(n + l - 4, ".bmp") == 0;
}

static const char* blBaseName(const char* full) {
  const char* s = strrchr(full, '/');
  return s ? s + 1 : full;
}

static bool blEntryOk(File& f, const char* nm) {
  if (f.isDirectory() || !blValidName(nm)) return false;
  return blIsBmpName(nm) ? f.size() > 54 : (f.size() == BOOT_LOGO_BYTES || f.size() == BOOT_LOGO_BYTES_OLD);
}

static bool blOpenSd(const char* name, File& f) {
  char path[64];
  snprintf(path, sizeof(path), "%s/%s", BOOT_LOGO_DIR, name);
  f = SD.open(path, "r");
  return (bool)f;
}

static int blReadSd(const char* name, uint8_t* out) {          // монохромный .bin: возвращает размер (1024 / 6800) или 0
  File f;
  if (!blOpenSd(name, f)) return 0;
  const size_t sz = f.size();
  bool ok = !f.isDirectory() && (sz == BOOT_LOGO_BYTES || sz == BOOT_LOGO_BYTES_OLD) && f.read(out, sz) == (int)sz;
  f.close();
  return ok ? (int)sz : 0;
}

// ---------- экран BOOT LOGO ----------
#define BL_MENU    0
#define BL_SELECT  1
#define BL_PREVIEW 3
#define BL_CONFIRM 4

int blPhase = BL_MENU;
int blSel = 0;                    // в меню — пункт; в списке — номер файла
unsigned long blLastDraw = 0;
bool blDirty = true;
const char* blItems[2] = { "CHOOSE FROM SD", "RESET TO DEFAULT" };

const char* blMsg = "";
unsigned long blMsgUntil = 0;
bool blMsgShown = false;

bool blSdOk = false;
int  blCount = 0;                 // сколько подходящих файлов в /pictures
int  blTop = 0;                   // номер первого видимого файла
int  blFirst = 0;                 // номер файла blNames[0]
int  blCached = 0;                // сколько имён сейчас в blNames
int  blActiveIdx = -1;            // номер файла, который сейчас стоит на загрузке
char blNames[BL_CACHE][32];

static void blSetMsg(const char* m, unsigned long ms) {
  blMsg = m;
  blMsgUntil = millis() + ms;
  blDirty = true;
}

// имя текущего логотипа для экрана (без расширения, не длиннее 16 символов)
static const char* blCurrentName() {
  static char name[18];
  if (!customBootLogoLoaded || !bootLogoName[0]) return "DEFAULT";
  size_t l = strlen(bootLogoName);
  if (l > 4) l -= 4;
  if (l > 16) l = 16;
  memcpy(name, bootLogoName, l);
  name[l] = 0;
  return name;
}

// считаем файлы и ищем тот, что сейчас активен
static int blScanCount() {
  blActiveIdx = -1;
  File dir = SD.open(BOOT_LOGO_DIR);
  if (!dir) return 0;
  int n = 0;
  if (dir.isDirectory()) {
    for (int guard = 0; guard < 20000; guard++) {
      File f = dir.openNextFile();
      if (!f) break;
      const char* nm = blBaseName(f.name());
      if (blEntryOk(f, nm)) {
        if (customBootLogoLoaded && strcmp(nm, bootLogoName) == 0) blActiveIdx = n;
        n++;
      }
      f.close();
    }
  }
  dir.close();
  return n;
}

// загружаем в blNames до BL_CACHE имён, начиная с файла номер first
static void blLoadWindow(int first) {
  blFirst = first;
  blCached = 0;
  File dir = SD.open(BOOT_LOGO_DIR);
  if (!dir) return;
  if (dir.isDirectory()) {
    int idx = 0;
    for (int guard = 0; guard < 20000 && blCached < BL_CACHE; guard++) {
      File f = dir.openNextFile();
      if (!f) break;
      const char* nm = blBaseName(f.name());
      if (blEntryOk(f, nm)) {
        if (idx >= first) {
          strncpy(blNames[blCached], nm, 31);
          blNames[blCached][31] = 0;
          blCached++;
        }
        idx++;
      }
      f.close();
    }
  }
  dir.close();
}

// прокрутка: подгоняем blTop под выбор и при необходимости подгружаем имена
static void blEnsureWindow() {
  if (blSel < blTop) blTop = blSel;
  if (blSel >= blTop + BL_ROWS) blTop = blSel - BL_ROWS + 1;
  int maxTop = blCount - BL_ROWS;
  if (maxTop < 0) maxTop = 0;
  if (blTop > maxTop) blTop = maxTop;
  if (blTop < 0) blTop = 0;

  int needEnd = blTop + BL_ROWS;
  if (needEnd > blCount) needEnd = blCount;
  if (blTop < blFirst || needEnd > blFirst + blCached) {
    int first = blTop - (BL_CACHE - BL_ROWS) / 2;
    int maxFirst = blCount - BL_CACHE;
    if (maxFirst < 0) maxFirst = 0;
    if (first > maxFirst) first = maxFirst;
    if (first < 0) first = 0;
    blLoadWindow(first);
  }
}

// ---------- рисование (320x170, палитра темы) ----------
static void blHeader(const char* title, const char* right = NULL) {
  uiHeader(title, uiP.accent);
  if (right) {
    const int iw = uiStatusIconsWidth();
    uiTextR(UI_W - UI_PAD - iw - (iw ? 12 : 0), (UI_HDR_H - 8) / 2 + 1, right, uiWin95() ? 0xFFDF : uiP.dim);
  }
}

static void blBegin() {
  uiRefreshPalette();
  uiClear();
}

// Индикатор «читаю / конвертирую» с полосой прогресса (pct < 0 — без полосы)
static void blBusyScreen(const char* title, int pct) {
  blBegin();
  blHeader("BOOT LOGO");
  uiText2C(UI_W / 2, UI_BODY_Y + 30, title, uiP.fg);
  if (pct >= 0) {
    uiBar(40, UI_BODY_Y + 62, UI_W - 80, 12, pct / 100.0f, uiP.accent, uiP.panelHi);
    char b[12]; snprintf(b, sizeof(b), "%d%%", pct);
    uiTextC(UI_W / 2, UI_BODY_Y + 82, b, uiP.dim);
  }
  uiFooter("BACK: CANCEL");
  display.display();
}

static void blEnterSelect() {
  blBusyScreen("READING SD...", -1);

  blSdOk = fmSdMount();
  blCount = 0; blCached = 0; blFirst = 0; blTop = 0; blActiveIdx = -1;
  if (blSdOk) blCount = blScanCount();
  blSel = (blActiveIdx > 0) ? blActiveIdx : 0;
  if (blCount > 0) blEnsureWindow();
  blPhase = BL_SELECT;
  blDirty = true;
}

static void blLeaveSelect() {
  fmSdUnmount();                  // освобождаем SD-шину для динамика
  blSdOk = false;
  blPhase = BL_MENU;
  blSel = 0;
  blDirty = true;
}

void initBootLogoMenu() {
  loadCustomBootLogo(false);
  blPhase = BL_MENU;
  blSel = 0;
  blDirty = true;
  blMsg = "";
  blMsgUntil = 0;
  blMsgShown = false;
}

static bool blCancelNow() { return digitalRead(PIN_BTN_BACK) == LOW; }
static void blProgressCb(int pct) { blBusyScreen("CONVERTING...", pct); }

// Записывает файл-копию во flash
static bool blWriteCache(const char* path, const uint8_t* data, size_t n) {
  if (!blMountFs(true)) return false;
  File o = LittleFS.open(path, "w");
  if (!o) return false;
  bool ok = (o.write(data, n) == n);
  o.close();
  return ok;
}

// Копирует файл с SD во flash и делает его загрузочным экраном. Возвращает BMP_OK или причину.
static int blApplyFromSd(const char* name) {
  const bool bmp = blIsBmpName(name);
  File f;
  if (!blOpenSd(name, f)) return BMP_E_OPEN;

  uint8_t* buf = nullptr;
  int rc = BMP_OK;
  if (bmp) {
    buf = bmpAlloc(BMP_OUT_BYTES);
    if (!buf) { f.close(); return BMP_E_MEM; }
    blBusyScreen("CONVERTING...", 0);
    rc = bmpLoadRgb565(f, buf, blCancelNow, blProgressCb);
    f.close();
    if (rc != BMP_OK) { free(buf); return rc; }
  } else {
    uint8_t* tmp = (uint8_t*)malloc(BOOT_LOGO_BYTES);
    if (!tmp) { f.close(); return BMP_E_MEM; }
    const size_t sz = f.size();
    bool ok = !f.isDirectory() && (sz == BOOT_LOGO_BYTES || sz == BOOT_LOGO_BYTES_OLD) && f.read(tmp, sz) == (int)sz;
    f.close();
    if (!ok) { free(tmp); return BMP_E_READ; }
    memcpy(customBootLogo, tmp, sz);
    customBootLogoW = (sz == BOOT_LOGO_BYTES) ? 320 : 128;
    free(tmp);
  }

  const char* path = bmp ? BOOT_LOGO_CACHE_CLR : BOOT_LOGO_CACHE;
  bool ok = bmp ? blWriteCache(path, buf, BMP_OUT_BYTES) : blWriteCache(path, customBootLogo, customBootLogoW == 320 ? BOOT_LOGO_BYTES : BOOT_LOGO_BYTES_OLD);
  if (buf) free(buf);
  if (!ok) {                       // старая копия уже могла быть затёрта — откатываемся на встроенный
    resetCustomBootLogo();
    return BMP_E_READ;
  }

  LittleFS.remove(bmp ? BOOT_LOGO_CACHE : BOOT_LOGO_CACHE_CLR);     // копия другого вида больше не нужна
  customBootLogoLoaded = true;
  customBootLogoColor = bmp;
  strncpy(bootLogoName, name, sizeof(bootLogoName) - 1);
  bootLogoName[sizeof(bootLogoName) - 1] = 0;
  initBootLogoPrefs();
  bootLogoPrefs.putString("name", bootLogoName);
  bootLogoPrefs.putInt("kind", bmp ? 1 : 0);
  return BMP_OK;
}

// Короткая подпись результата для сообщения
static const char* blResultMsg(int rc) {
  switch (rc) {
    case BMP_OK:            return "LOGO SET";
    case BMP_E_CANCEL:      return "CANCELLED";
    case BMP_E_FORMAT:      return "NOT A BMP";
    case BMP_E_UNSUPPORTED: return "BMP UNSUPPORTED";
    case BMP_E_MEM:         return "NO MEMORY";
    default:                return "COPY FAILED";
  }
}

static void blFooterMsg(const char* hint) {
  if (millis() < blMsgUntil) {
    display.fillRect(0, UI_H - UI_FTR_H, UI_W, UI_FTR_H, uiP.panel);
    display.drawFastHLine(0, UI_H - UI_FTR_H, UI_W, uiP.line);
    uiTextC(UI_W / 2, UI_H - UI_FTR_H + (UI_FTR_H - 8) / 2 + 1, blMsg, uiP.accent2);
    blMsgShown = true;
  } else {
    uiFooter(hint);
  }
}

static void blDrawMenu() {
  blBegin();
  blHeader("BOOT LOGO");

  // карточка «сейчас»: имя и вид логотипа
  uiCard(UI_PAD, UI_BODY_Y + 4, UI_W - 2 * UI_PAD, 26, false, uiP.accent);
  uiText(UI_PAD + 8, UI_BODY_Y + 13, "NOW: ", uiP.dim);
  char nm[40];
  snprintf(nm, sizeof(nm), "%s", blCurrentName());
  uiText(UI_PAD + 8 + uiTextW("NOW: "), UI_BODY_Y + 13, nm, uiP.fg);
  if (customBootLogoLoaded) uiTextR(UI_W - UI_PAD - 10, UI_BODY_Y + 13, customBootLogoColor ? "BMP" : "BIN", uiP.accent2);

  for (int i = 0; i < 2; i++) {
    const int y = UI_BODY_Y + 42 + i * 26;
    const bool sel = (i == blSel);
    display.fillRoundRect(UI_PAD, y, UI_W - 2 * UI_PAD, 22, 5, sel ? uiP.panelHi : uiP.panel);
    if (sel) display.fillRect(UI_PAD, y + 4, 3, 14, uiP.accent);
    uiText(UI_PAD + 12, y + 7, blItems[i], sel ? uiP.fg : uiP.dim);
  }
  blFooterMsg("FILES: SD /pictures");
  display.display();
}

static void blDrawSelect() {
  blBegin();
  char cnt[14] = "";
  if (blSdOk && blCount > 0) snprintf(cnt, sizeof(cnt), "%d/%d", blSel + 1, blCount);
  blHeader("SD PICTURES", cnt[0] ? cnt : NULL);

  if (!blSdOk) {
    uiMessage("NO SD CARD", "BACK: EXIT", uiP.warn);
  } else if (blCount == 0) {
    uiText(UI_PAD + 4, UI_BODY_Y + 10, "NO PICTURES IN", uiP.fg);
    uiText(UI_PAD + 4, UI_BODY_Y + 26, BOOT_LOGO_DIR, uiP.accent2);
    uiText(UI_PAD + 4, UI_BODY_Y + 50, "DRAW SOME IN PAINT", uiP.dim);
    uiText(UI_PAD + 4, UI_BODY_Y + 66, "OR PUT .BMP PHOTOS", uiP.dim);
  } else {
    for (int row = 0; row < BL_ROWS; row++) {
      int idx = blTop + row;
      int ci = idx - blFirst;
      if (idx >= blCount || ci < 0 || ci >= blCached) break;

      const char* full = blNames[ci];
      size_t l = strlen(full) - 4;                 // без расширения
      if (l > 30) l = 30;
      char nm[36];
      memcpy(nm, full, l);
      nm[l] = 0;

      const bool sel = (idx == blSel);
      const bool active = customBootLogoLoaded && strcmp(full, bootLogoName) == 0;
      const int y = UI_BODY_Y + 2 + row * UI_ROW_H;
      if (sel) {
        display.fillRoundRect(UI_PAD / 2, y, UI_W - UI_PAD - 8, UI_ROW_H - 1, 4, uiP.panelHi);
        display.fillRect(UI_PAD / 2, y + 3, 3, UI_ROW_H - 7, uiP.accent);
      }
      uiText(UI_PAD + 6, y + 4, nm, sel ? uiP.fg : uiP.dim);
      uiTextR(UI_W - 30, y + 4, blIsBmpName(full) ? "BMP" : "BIN", blIsBmpName(full) ? uiP.accent2 : uiP.dim);
      if (active) display.fillCircle(UI_W - 56, y + 7, 3, uiP.ok);
    }
    uiScrollbar(UI_W - 8, UI_BODY_Y + 2, BL_ROWS * UI_ROW_H - 2, blCount, blSel, uiP.accent, uiP.panelHi);
  }
  if (blSdOk && blCount > 0) blFooterMsg("OK:SET  >:VIEW");
  else uiFooter("BACK: EXIT");
  display.display();
}

static void blDrawPreview() {
  const char* name = blNames[blSel - blFirst];
  blBegin();
  bool ok = false;
  const char* why = "READ ERROR";
  if (blIsBmpName(name)) {
    uint8_t* buf = bmpAlloc(BMP_OUT_BYTES);
    File f;
    if (!buf) why = "NO MEMORY";
    else if (blOpenSd(name, f)) {
      int rc = bmpLoadRgb565(f, buf);
      f.close();
      ok = (rc == BMP_OK);
      if (!ok) why = bmpErrName(rc);
    }
    if (ok) display.blitRGB565BE(buf, BMP_OUT_W, BMP_OUT_H, 0, 0);
    if (buf) free(buf);
  } else {
    uint8_t* tmp = (uint8_t*)malloc(BOOT_LOGO_BYTES);
    const int sz = tmp ? blReadSd(name, tmp) : 0;
    ok = (sz > 0);
    if (ok && sz == BOOT_LOGO_BYTES) display.drawBitmap(0, 0, tmp, 320, 170, uiP.fg);
    else if (ok)                     display.drawBitmap((UI_W - 128) / 2, (UI_H - 64) / 2, tmp, 128, 64, uiP.fg);
    if (tmp) free(tmp);
  }
  if (!ok) uiMessage(why, "BACK: EXIT", uiP.bad);
  display.display();
}

static void blDrawConfirm() {
  blBegin();
  blHeader("BOOT LOGO");
  uiText2C(UI_W / 2, UI_BODY_Y + 24, "USE DEFAULT LOGO?", uiP.fg);
  uiText2C(UI_W / 2, UI_BODY_Y + 64, "SELECT: YES", uiP.ok);
  uiText2C(UI_W / 2, UI_BODY_Y + 88, "BACK:   NO", uiP.dim);
  display.display();
}

void runBootLogoSettings() {
  bool canPress = (millis() - lastButtonPress > DEBOUNCE_DELAY);

  // убрать сообщение, когда оно истекло
  if (blMsgShown && millis() >= blMsgUntil) {
    blMsgShown = false;
    blDirty = true;
  }

  if (blPhase == BL_SELECT) {
    if (canPress) {
      if (blSdOk && blCount > 0 && digitalRead(PIN_BTN_UP) == LOW) {
        blSel = (blSel - 1 + blCount) % blCount;
        blEnsureWindow();
        blDirty = true;
        lastButtonPress = millis();
      } else if (blSdOk && blCount > 0 && digitalRead(PIN_BTN_DOWN) == LOW) {
        blSel = (blSel + 1) % blCount;
        blEnsureWindow();
        blDirty = true;
        lastButtonPress = millis();
      } else if (blSdOk && blCount > 0 && digitalRead(PIN_BTN_RIGHT) == LOW) {
        // предпросмотр выбранной картинки
        blPhase = BL_PREVIEW;
        blDirty = true;
        lastButtonPress = millis();
        return;
      } else if (blSdOk && blCount > 0 && digitalRead(PIN_BTN_OK) == LOW) {
        lastButtonPress = millis();
        int rc = blApplyFromSd(blNames[blSel - blFirst]);
        lastButtonPress = millis();
        if (rc == BMP_OK) {
          blLeaveSelect();
          blSetMsg(blResultMsg(rc), 2000);
        } else {
          blDirty = true;
          blSetMsg(blResultMsg(rc), 2000);
        }
        return;
      } else if (digitalRead(PIN_BTN_BACK) == LOW) {
        lastButtonPress = millis();
        blLeaveSelect();
        return;
      }
    }

    if (blDirty) {
      blDirty = false;
      blDrawSelect();
    }
    return;
  }

  if (blPhase == BL_PREVIEW) {
    if (canPress) {
      if (digitalRead(PIN_BTN_OK) == LOW) {
        // выбрать именно эту картинку
        lastButtonPress = millis();
        int rc = blApplyFromSd(blNames[blSel - blFirst]);
        lastButtonPress = millis();
        if (rc == BMP_OK) {
          blLeaveSelect();
          blSetMsg(blResultMsg(rc), 2000);
        } else {
          blPhase = BL_SELECT;
          blSetMsg(blResultMsg(rc), 2000);
        }
        return;
      }
      if (digitalRead(PIN_BTN_BACK) == LOW || digitalRead(PIN_BTN_UP) == LOW || digitalRead(PIN_BTN_DOWN) == LOW ||
          digitalRead(PIN_BTN_LEFT) == LOW || digitalRead(PIN_BTN_RIGHT) == LOW) {
        blPhase = BL_SELECT;
        blDirty = true;
        lastButtonPress = millis();
        return;
      }
    }

    if (blDirty) {
      blDirty = false;
      blDrawPreview();
    }
    return;
  }

  if (blPhase == BL_CONFIRM) {
    if (canPress) {
      if (digitalRead(PIN_BTN_OK) == LOW) {
        resetCustomBootLogo();
        blPhase = BL_MENU;
        blSetMsg("DEFAULT ACTIVE", 2000);
        lastButtonPress = millis();
        return;
      }

      if (digitalRead(PIN_BTN_BACK) == LOW) {
        blPhase = BL_MENU;
        blDirty = true;
        lastButtonPress = millis();
        return;
      }
    }

    if (blDirty) {
      blDirty = false;
      blDrawConfirm();
    }
    return;
  }

  // ----- BL_MENU -----
  if (canPress) {
    if (digitalRead(PIN_BTN_UP) == LOW || digitalRead(PIN_BTN_DOWN) == LOW) {
      blSel = (blSel + 1) % 2;
      blDirty = true;
      lastButtonPress = millis();
    } else if (digitalRead(PIN_BTN_OK) == LOW) {
      lastButtonPress = millis();
      blDirty = true;

      if (blSel == 0) {
        blEnterSelect();
      } else {
        blPhase = BL_CONFIRM;
      }
      return;
    } else if (digitalRead(PIN_BTN_BACK) == LOW) {
      lastButtonPress = millis();
      changeState(SETTINGS_MENU);
      return;
    }
  }

  if (blDirty) {
    blDirty = false;
    blLastDraw = millis();
    blDrawMenu();
  }
}

#endif
