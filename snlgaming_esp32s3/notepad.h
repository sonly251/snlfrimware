// Блокнот (/texts/*.txt на SD) и обои меню (/pictures/*.bmp)
#pragma once
#include <Preferences.h>

#define NP_MAX_FILES 40
#define NP_MAX_TEXT  4000
#define NP_COLS      50
#define NP_ROWS      9

static String npList[NP_MAX_FILES];
static int    npCount, npSel, npTop, npMode;      // 0 список, 1 просмотр, 2 клавиатура
static String npText, npPath;
static bool   npDirty, npReadOnly;
static const char* npErr = nullptr;
static UiKey  npK[6];
static int    npKx, npKy, npLayout;
static bool   npCaps;

static bool npFromDesk = false;                  // открыт с рабочего стола: BACK возвращает на стол

static const int npPins[6] = { PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_OK, PIN_BTN_BACK };
static void npKeysInit() { for (int i = 0; i < 6; i++) uiKeyInit(npK[i], npPins[i]); }
static bool npHit(int i) {
  const bool h = uiKey(npK[i], npPins[i], i < 4) != UI_KEY_NONE;
  if (h) lastButtonPress = millis();
  return h;
}
static void npLeave(int state) {                 // то же нажатие BACK не должно закрыть и меню
  while (digitalRead(PIN_BTN_BACK) == LOW) { delay(10); feedLoopWDT(); }
  changeState(state);
  lastButtonPress = millis();
}
static void npRaw(int x, int y, const char* s, uint16_t col) {   // без автоперевода
  display.setTextSize(1); display.setTextColor(col); display.setCursor(x, y); display.printRaw(s);
}

// ---------- переименование (блокнот и проводник) ----------
static fs::FS* rnFs;
static String rnOld, rnDir, rnName, rnExt;
static const char* rnErr = nullptr;

static const char* rnNewName() { static String s; s = rnName + rnExt; return s.c_str(); }

static void rnBegin(fs::FS& fs, const char* path) {
  rnFs = &fs; rnOld = path; rnErr = nullptr;
  const int slash = rnOld.lastIndexOf('/');
  rnDir = rnOld.substring(0, slash + 1);
  rnName = rnOld.substring(slash + 1); rnExt = "";
  File f = fs.open(path);
  const bool isDir = f && f.isDirectory();
  f.close();
  const int dot = rnName.lastIndexOf('.');
  if (!isDir && dot > 0) { rnExt = rnName.substring(dot); rnName.remove(dot); }   // расширение сохраняется
  npKx = npKy = 0; npCaps = false; npLayout = 1;
  npKeysInit();
}

static void rnKeyAt(int y, int x, char out[3]) { sharedKbKey(npLayout, npCaps, y, x, out); }

static int rnStep() {
  if (npHit(0) && npKy > 0) npKy--;
  if (npHit(1) && npKy < 4) npKy++;
  if (npHit(2)) npKx = sharedKbMove(npKy, npKx, -1);
  if (npHit(3)) npKx = sharedKbMove(npKy, npKx, 1);
  int done = npHit(5) ? 2 : 0;
  if (!done && npHit(4)) {
    char s[3] = {0};
    rnKeyAt(npKy, npKx, s);
    const uint8_t r = sharedKbRole(npKy, npKx);
    if (r == 1) {
      int n = rnName.length();
      if (n) { do n--; while (n > 0 && ((uint8_t)rnName[n] & 0xC0) == 0x80); rnName.remove(n); }
    }
    else if (r == 2) npLayout = (npLayout + 1) % 3;
    else if (r == 4) npCaps = !npCaps;
    else if (r == 3) {                             // OK на клавиатуре — переименовать
      const String to = rnDir + rnNewName();
      bool bad = !rnName.length() || rnName == "." || rnName == "..";
      for (const char* c = "\\/:*?\"<>|"; *c; c++) if (rnName.indexOf(*c) >= 0) bad = true;
      if (bad) rnErr = trL("ПЛОХОЕ ИМЯ", "BAD NAME");
      else if (to == rnOld) done = 2;
      else if (rnFs->exists(to)) rnErr = trL("ИМЯ ЗАНЯТО", "NAME TAKEN");
      else if (rnFs->rename(rnOld, to)) done = 1;
      else rnErr = trL("НЕ УДАЛОСЬ", "FAILED");
    }
    else if (rnName.length() < 40) { rnName += s; rnErr = nullptr; }
  }
  if (done) {
    while (digitalRead(PIN_BTN_BACK) == LOW) { delay(10); feedLoopWDT(); }
    return done;
  }
  uiRefreshPalette();
  uiKbDraw(rnErr ? rnErr : trL("ПЕРЕИМЕНОВАТЬ", "RENAME"), "> ", rnName.c_str(), false, rnKeyAt, sharedKbRole,
           npKx, npKy, npKx, npKy, npLayout == 0 ? "РУ" : (npLayout == 1 ? "EN" : "123"));
  display.display();
  return 0;
}

static void npScan(const char* dir, const char* ext) {
  npCount = 0; npErr = nullptr;
  if (!snlSdMount()) { npErr = trL("НЕТ SD-КАРТЫ", "NO SD CARD"); return; }
  if (!SD.exists(dir)) SD.mkdir(dir);
  File d = SD.open(dir);
  if (!d) { npErr = trL("НЕ ОТКРЫТЬ ПАПКУ", "CANNOT OPEN FOLDER"); return; }
  for (File f = d.openNextFile(); f && npCount < NP_MAX_FILES; f = d.openNextFile()) {
    String n = f.name();
    n = n.substring(n.lastIndexOf('/') + 1);
    String low = n; low.toLowerCase();
    if (!f.isDirectory() && low.endsWith(ext) && !n.startsWith(".")) npList[npCount++] = n;
  }
}

// список с плашкой-действием сверху (номер 0)
static void npDrawList(const char* title, const char* top, const char* hint = "OK / BACK") {
  uiRefreshPalette(); uiClear();
  uiHeader(title, uiP.accent);
  display.fillRoundRect(6, UI_BODY_Y + 3, UI_W - 12, 20, 5, npSel == 0 ? uiP.accent : uiP.panelHi);
  npRaw(14, UI_BODY_Y + 9, top, npSel == 0 ? uiP.bg : uiP.fg);
  if (npSel > 0) {
    if (npSel - 1 < npTop) npTop = npSel - 1;
    if (npSel - 1 >= npTop + 6) npTop = npSel - 6;
  } else npTop = 0;
  for (int k = 0; k < 6 && npTop + k < npCount; k++) {
    const int i = npTop + k, y = UI_BODY_Y + 27 + k * 15;
    if (npSel == i + 1) display.fillRoundRect(6, y - 3, UI_W - 12, 14, 4, uiP.panelHi);
    npRaw(14, y, npList[i].c_str(), npSel == i + 1 ? uiP.fg : uiP.dim);
  }
  if (npErr) uiTextC(UI_W / 2, UI_BODY_Y + 70, npErr, uiP.bad);
  uiFooter(hint);
  display.display();
}

// перенос строк с учётом UTF-8; рисует строки [from, from+NP_ROWS), возвращает их общее число
static int npWrap(int from) {
  String line; int col = 0, row = 0;
  auto flush = [&]() {
    if (row >= from && row < from + NP_ROWS) npRaw(6, UI_BODY_Y + 4 + (row - from) * 13, line.c_str(), uiP.fg);
    line = ""; col = 0; row++;
  };
  for (unsigned i = 0; i < npText.length(); i++) {
    const char c = npText[i];
    if (c == '\r') continue;
    if (c == '\n') { flush(); continue; }
    if (((uint8_t)c & 0xC0) != 0x80) { if (col >= NP_COLS) flush(); col++; }
    line += c;
  }
  flush();
  return row;
}

static void npSave() {
  if (!npDirty || npReadOnly) return;
  File f = snlSdMount() ? SD.open(npPath, FILE_WRITE) : File();
  if (!f || f.print(npText) != npText.length()) { npErr = trL("ОШИБКА ЗАПИСИ", "WRITE ERROR"); return; }
  f.close();
  npDirty = false; npErr = nullptr;
}

static void npOpen(const String& path, bool isNew) {
  npPath = path; npText = ""; npDirty = isNew; npReadOnly = false; npTop = 0; npErr = nullptr;
  if (!isNew) {
    File f = SD.open(path);
    if (!f) { npErr = trL("НЕ ОТКРЫТЬ ФАЙЛ", "CANNOT OPEN FILE"); return; }
    npReadOnly = f.size() > NP_MAX_TEXT;           // большой файл только читаем, чтобы не обрезать
    while (f.available() && npText.length() < NP_MAX_TEXT) npText += (char)f.read();
  }
  npMode = isNew ? 2 : 1;
  npKx = npKy = 0; npCaps = true; npLayout = langRU ? 0 : 1;
}

void initNotepad() {
  npFromDesk = false;
  npMode = 0; npSel = 0; npTop = 0;
  npScan("/texts", ".txt");
  npKeysInit();
}

static void npKeyAt(int y, int x, char out[3]) { sharedKbKey(npLayout, npCaps, y, x, out); }
static uint8_t npRole(int y, int x) { return sharedKbRole(y, x); }

static void runNotepad() {
  if (npMode == 3) {                               // переименование
    const int r = rnStep();
    if (r) {
      const String name = rnNewName();
      initNotepad();
      if (r == 1) for (int i = 0; i < npCount; i++) if (npList[i] == name) npSel = i + 1;
    }
    return;
  }
  if (npMode == 0) {
    if (npHit(3) && npSel > 0 && !npErr) { rnBegin(SD, ("/texts/" + npList[npSel - 1]).c_str()); npMode = 3; return; }
    if (npHit(0) && npSel > 0) npSel--;
    if (npHit(1) && npSel < npCount) npSel++;
    if (npHit(5)) { npLeave(UTILS_MENU); return; }
    if (npHit(4) && !npErr) {
      if (npSel > 0) npOpen("/texts/" + npList[npSel - 1], false);
      else {
        int n = 1; String p;
        do p = "/texts/note" + String(n++) + ".txt"; while (SD.exists(p));
        npOpen(p, true);
      }
    }
    if (npMode == 0) npDrawList(trL("БЛОКНОТ", "NOTEPAD"), trL("+ Новый текстовый документ", "+ New text document"), trL("OK  >:ИМЯ  BACK", "OK  >:RENAME  BACK"));
    return;
  }
  if (npMode == 1) {
    if (npHit(0) && npTop > 0) npTop--;
    const bool dn = npHit(1);
    if (npHit(5)) { npSave(); if (!npDirty) { if (npFromDesk) npLeave(MAIN_MENU); else initNotepad(); return; } npDirty = false; }  // второй BACK — выйти без записи
    if (npHit(4) && !npReadOnly) { npMode = 2; return; }
    uiRefreshPalette(); uiClear();
    uiHeader(trL("БЛОКНОТ", "NOTEPAD"), uiP.accent);
    const int rows = npWrap(npTop);
    if (dn && npTop < rows - NP_ROWS) npTop++;
    if (npErr) uiTextC(UI_W / 2, UI_BODY_Y + 110, npErr, uiP.bad);
    uiFooter(npReadOnly ? trL("ТОЛЬКО ЧТЕНИЕ", "READ ONLY") : trL("OK: ПИСАТЬ  BACK", "OK: EDIT  BACK"));
    display.display();
    return;
  }
  if (npHit(0) && npKy > 0) npKy--;
  if (npHit(1) && npKy < 4) npKy++;
  if (npHit(2)) npKx = sharedKbMove(npKy, npKx, -1);
  if (npHit(3)) npKx = sharedKbMove(npKy, npKx, 1);
  if (npHit(5)) {                                  // BACK: сохранить и показать текст
    npSave(); npMode = 1;
    npTop = 0;
    return;
  }
  if (npHit(4)) {
    char s[3] = {0};
    npKeyAt(npKy, npKx, s);
    const uint8_t r = npRole(npKy, npKx);
    if (r == 1) {
      int n = npText.length();
      if (n) { do n--; while (n > 0 && ((uint8_t)npText[n] & 0xC0) == 0x80); npText.remove(n); npDirty = true; }
    }
    else if (r == 2) npLayout = (npLayout + 1) % 3;
    else if (r == 4) npCaps = !npCaps;
    else if (npText.length() + 3 < NP_MAX_TEXT) {
      if (r == 3) npText += '\n';                  // OK на клавиатуре — новая строка
      else { npText += s; if (npCaps && npLayout != 2) npCaps = false; }
      npDirty = true;
    }
  }
  uiRefreshPalette();
  uiKbDraw(trL("БЛОКНОТ", "NOTEPAD"), "> ", npText.c_str() + npText.lastIndexOf('\n') + 1, false,
           npKeyAt, npRole, npKx, npKy, npKx, npKy, npLayout == 0 ? "РУ" : (npLayout == 1 ? "EN" : "123"));
  display.display();
}

// ---------- обои ----------
static uint8_t* wallBuf = nullptr;
static bool wallOn = false, wallTried = false;

static bool wallLoad(const String& path) {
  if (!wallBuf) wallBuf = (uint8_t*)ps_malloc(BMP_OUT_BYTES);
  if (!wallBuf || !snlSdMount()) return false;
  File f = SD.open(path);
  wallOn = f && bmpLoadRgb565(f, wallBuf) == BMP_OK;
  return wallOn;
}

static bool wallBlit();

// где ещё показывать обои: 0 — часы-заставка, 1 — экран загрузки (хранится в NVS)
static bool wallFlagVal[2] = { true, true };
static bool wallFlagsRead = false;
static bool wallFlag(int i) {
  if (!wallFlagsRead) {
    wallFlagsRead = true;
    Preferences p; p.begin("snlwall", true);
    wallFlagVal[0] = p.getBool("clk", true);
    wallFlagVal[1] = p.getBool("boot", true);
    p.end();
  }
  return wallFlagVal[i];
}
static void wallFlagToggle(int i) {
  wallFlagVal[i] = !wallFlag(i);
  Preferences p; p.begin("snlwall", false); p.putBool(i ? "boot" : "clk", wallFlagVal[i]); p.end();
}

static bool wallDraw() {                           // фон всех меню; вызывается из uiClear()
  if (!isIdleMenuState(currentState)) return false;
  return wallBlit();
}

static bool wallBlit() {                           // обои без проверки экрана (нужно и заставке загрузки)
  if (!wallTried) {
    wallTried = true;
    Preferences p; p.begin("snlwall", true);
    const String path = p.getString("path", "");
    p.end();
    if (path.length()) wallLoad(path);
  }
  if (!wallOn) return false;
  memcpy(display.getBuffer(), wallBuf, BMP_OUT_BYTES);
  return true;
}

static bool snlWallHook() { return wallDraw(); }

void initWallpaper() {
  npSel = 0; npTop = 0;
  npScan("/pictures", ".bmp");
  npKeysInit();
}

static void runWallpaper() {
  if (npHit(0) && npSel > 0) npSel--;
  if (npHit(1) && npSel < npCount) npSel++;
  if (npHit(5)) { npLeave(INTERFACE_MENU); return; }
  if (npHit(4)) {
    const String path = npSel ? "/pictures/" + npList[npSel - 1] : String();
    if (!npSel) wallOn = false;
    else if (!wallLoad(path)) npErr = trL("НЕ УДАЛОСЬ ОТКРЫТЬ BMP", "CANNOT OPEN BMP");
    if (!npSel || wallOn) {
      Preferences p; p.begin("snlwall", false); p.putString("path", path); p.end();
      wallTried = true;
      changeState(INTERFACE_MENU);
      return;
    }
  }
  if (npHit(2)) wallFlagToggle(0);                 // влево: часы
  if (npHit(3)) wallFlagToggle(1);                 // вправо: загрузка
  char hint[96];
  snprintf(hint, sizeof(hint), "<-%s:%s  ->%s:%s  OK/BACK",
           trL("ЧАСЫ", "CLOCK"), wallFlag(0) ? trL("ДА", "ON") : trL("НЕТ", "OFF"),
           trL("ЗАГРУЗКА", "BOOT"), wallFlag(1) ? trL("ДА", "ON") : trL("НЕТ", "OFF"));
  npDrawList(trL("ОБОИ", "WALLPAPER"), trL("Без обоев", "No wallpaper"), hint);
}
