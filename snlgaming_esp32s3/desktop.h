#pragma once
// ============================================================================
//  РАБОЧИЙ СТОЛ в стиле Windows 95: значки с подписями, «Пуск», панель задач, окна папок,
//  файлы и папки на SD (/desktop), «Корзина» (/recycle), контекстное меню.
//  Управление: крестовина — мышь; OK — щелчок; удержать OK — контекстное меню;
//  BACK — меню объекта под стрелкой, иначе закрыть / на уровень вверх; OK + ВНИЗ — шторка.
//  Открытый подсписок «Пуска» определяется currentState, поэтому выход из приложения и BACK
//  работают так же, как в остальных видах меню.
// ============================================================================
#define DT_TASK_H   18
#define DT_TASK_Y   (UI_H - DT_TASK_H)
#define DT_CW       64                  // ячейка значка
#define DT_CH       50
#define DT_DESK_MAX 15                  // ячеек на столе: 5 x 3
#define DT_MAX      64                  // объектов в папке
#define DT_ROW      14
#define DT_HOLD_MS  450                 // удержание OK = «правая кнопка»
#define DT_DIR      SNL_SYS_DIR "/desktop"
#define DT_BIN      SNL_SYS_DIR "/recycle"
#define DT_INDEX    DT_BIN "/.index"      // строки «имя в корзине <TAB> откуда удалён»

// цвета Windows 95
#define W_BLACK 0x0001
#define W_WHITE 0xFFDF
#define W_FACE  uiRGB(192, 192, 192)
#define W_SHAD  uiRGB(128, 128, 128)
#define W_NAVY  uiRGB(0, 0, 128)
#define W_TEAL  uiRGB(0, 128, 128)
#define W_YEL   uiRGB(255, 220, 96)
#define W_OLIVE uiRGB(128, 128, 0)

struct DtItem { char name[64]; bool dir; };
enum { DW_NONE, DW_FOLDER, DW_BIN };
enum { DA_OPEN, DA_NEWDIR, DA_NEWTXT, DA_CUT, DA_PASTE, DA_RENAME, DA_DELETE, DA_REFRESH, DA_RESTORE, DA_PURGE, DA_EMPTY, DA_RUN, DA_RUNWIN, DA_ADDAPP, DA_DELAPP };

static float   dtX = 160, dtY = 76;                 // остриё стрелки
static DtItem *dtDesk = nullptr, *dtWinIt = nullptr;
static int     dtDeskN = 0, dtWinN = 0, dtScroll = 0;
static int     dtWin = DW_NONE;
static String  dtWinPath = "/";
static bool    dtStart = false, dtDirty = true, dtBinFull = false, dtNoSd = false;
static String  dtClip;                              // «вырезанный» объект
static bool    dtRenaming = false;
static const char* dtMsg = nullptr;
static uint32_t dtMsgUntil = 0;
// контекстное меню и окно подтверждения
static bool    dtCtx = false;
static int     dtCtxX, dtCtxY, dtCtxN;
static uint8_t dtCtxAct[5];
static String  dtTarget;                            // объект меню
static String  dtCtxDir;                            // папка, где открыто меню
static int     dtTargetKind;                        // 0 пусто, 1 файл/папка, 2 компьютер, 3 корзина, 4 объект корзины
static int     dtAsk = -1;                          // DA_PURGE / DA_EMPTY

static const char* dtT(const char* ru, const char* en) { return langRU ? ru : en; }
static void dtSay(const char* m) { dtMsg = m; dtMsgUntil = millis() + 2000; }
static String dtJoin(const String& d, const char* n) { return (d == "/" ? d : d + "/") + n; }
static String dtBase(const String& p) { return p.substring(p.lastIndexOf('/') + 1); }
static bool dtSystem(const String& p) { return p == SNL_SYS_DIR || p == DT_DIR || p == DT_BIN; }

static void dtRaw(int x, int y, const char* s, uint16_t col) {
  display.setTextSize(1); display.setTextColor(col); display.setCursor(x, y); display.printRaw(s);
}

// ---------------- файлы ----------------
static int dtScan(const String& dir, DtItem* out) {
  int n = 0;
  File d = SD.open(dir);
  if (!d || !d.isDirectory()) return 0;
  for (File f = d.openNextFile(); f && n < DT_MAX; f = d.openNextFile()) {
    const char* b = fmBaseName(f.name());
    if (b[0] == '.' || strlen(b) >= sizeof(out->name)) continue;
    if (dir == "/" && !strcmp(b, "System Volume Information")) continue;
    if (dir == SNL_SYS_DIR && !strcmp(b, "recycle")) continue;       // корзина открывается своим значком
    strcpy(out[n].name, b);
    out[n].dir = f.isDirectory();
    n++;
  }
  for (int i = 1; i < n; i++) {                     // сначала папки, дальше по имени
    DtItem k = out[i]; int j = i - 1;
    while (j >= 0 && (out[j].dir < k.dir || (out[j].dir == k.dir && strcasecmp(out[j].name, k.name) > 0))) { out[j + 1] = out[j]; j--; }
    out[j + 1] = k;
  }
  return n;
}

static void dtReload() {
  dtDirty = false;
  dtDeskN = dtWinN = 0; dtBinFull = false;
  if (!dtDesk)  dtDesk  = (DtItem*)ps_malloc(sizeof(DtItem) * DT_MAX);
  if (!dtWinIt) dtWinIt = (DtItem*)ps_malloc(sizeof(DtItem) * DT_MAX);
  dtNoSd = !dtDesk || !dtWinIt || !snlSdMount();
  sdMounted = uiSdKnown = !dtNoSd; sdChecked = true;
  if (dtNoSd) return;
  if (!SD.exists(DT_DIR)) SD.mkdir(DT_DIR);
  if (!SD.exists(DT_BIN)) SD.mkdir(DT_BIN);
  dtDeskN = dtScan(DT_DIR, dtDesk);
  dtWinN = dtScan(DT_BIN, dtWinIt);
  dtBinFull = dtWinN > 0;
  if (dtWin == DW_FOLDER) {
    if (!SD.exists(dtWinPath)) dtWinPath = "/";
    dtWinN = dtScan(dtWinPath, dtWinIt);
  }
  snlSdUnmount();
}

// свободное имя: «Имя», «Имя (2)», «Имя (3)» …
static String dtUnique(const String& dir, const String& name) {
  const int dot = name.lastIndexOf('.');
  const String stem = dot > 0 ? name.substring(0, dot) : name, ext = dot > 0 ? name.substring(dot) : String();
  String p = dtJoin(dir, name.c_str());
  for (int i = 2; SD.exists(p) && i < 100; i++) p = dtJoin(dir, (stem + " (" + String(i) + ")" + ext).c_str());
  return p;
}

static bool dtRemoveTree(const String& p, int depth) {
  File f = SD.open(p);
  if (!f) return false;
  if (!f.isDirectory()) { f.close(); return SD.remove(p); }
  if (depth > 8) return false;
  for (int guard = 0; guard < 2000; guard++) {
    File c = f.openNextFile();
    if (!c) break;
    const String child = dtJoin(p, fmBaseName(c.name()));
    c.close();
    if (!dtRemoveTree(child, depth + 1)) return false;
    f.close(); f = SD.open(p);                       // после удаления читаем папку заново
  }
  f.close();
  return SD.rmdir(p);
}

// убирает запись из индекса корзины и возвращает исходный путь
static String dtIndexTake(const String& name) {
  String from, rest;
  File f = SD.open(DT_INDEX);
  while (f && f.available()) {
    const String line = f.readStringUntil('\n');
    const int tab = line.indexOf('\t');
    if (tab > 0 && line.substring(0, tab) == name) from = line.substring(tab + 1);
    else if (line.length()) rest += line + "\n";
  }
  if (f) f.close();
  File w = SD.open(DT_INDEX, FILE_WRITE);
  if (w) { w.print(rest); w.close(); }
  return from;
}

static void dtRecycle(const String& p) {
  const String to = dtUnique(DT_BIN, dtBase(p));
  if (!SD.rename(p, to)) { dtSay(dtT("Не удалось удалить", "Delete failed")); return; }
  File f = SD.open(DT_INDEX, FILE_APPEND);
  if (f) { f.print(dtBase(to) + "\t" + p + "\n"); f.close(); }
}

static void dtRestore(const String& p) {
  String from = dtIndexTake(dtBase(p));
  String dir = from.length() ? from.substring(0, from.lastIndexOf('/')) : String(DT_DIR);
  if (!dir.length()) dir = "/";
  if (!SD.exists(dir)) dir = DT_DIR;                 // исходной папки нет — на стол
  SD.rename(p, dtUnique(dir, from.length() ? dtBase(from) : dtBase(p)));
}

// ---------------- открытие ----------------
static void dtOpenFile(const String& path) {
  String low = path; low.toLowerCase();
  if (low.endsWith(".txt")) {
    if (!snlSdMount()) return;
    npKeysInit();
    npOpen(path, false);
    if (!npText.length()) npMode = 2;                // пустой документ — сразу клавиатура
    npFromDesk = true;
    changeState(NOTEPAD);
  } else {
    initFileManager();
    if (fmPhase == FM_NOFS) { dtSay(dtT("Нет SD-карты", "No SD card")); return; }
    const String v = String(FM_SD_PREFIX) + path;
    const String dir = v.substring(0, v.lastIndexOf('/'));
    fmEnterDir(dir.c_str());
    fmSelectByName(dtBase(path).c_str());
    changeState(FILE_MANAGER);
    fmOpenView(v.c_str());
    fmFromDesk = true;
  }
}

static void dtOpenFolder(const String& p) { dtWin = DW_FOLDER; dtWinPath = p; dtScroll = 0; dtDirty = true; }
static void dtOpenBin() { dtWin = DW_BIN; dtScroll = 0; dtDirty = true; }

static void dtAction(int a) {
  const String here = dtCtxDir;
  dtCtx = false;
  if (a == DA_OPEN) {
    if (dtTargetKind == 2) dtOpenFolder("/");
    else if (dtTargetKind == 3) dtOpenBin();
    else {
      if (!snlSdMount()) return;
      File f = SD.open(dtTarget); const bool dir = f && f.isDirectory(); f.close();
      if (dir) dtOpenFolder(dtTarget); else dtOpenFile(dtTarget);
    }
    return;
  }
  if (a == DA_PURGE || a == DA_EMPTY) { dtAsk = a; return; }
  if (a == DA_REFRESH) { dtDirty = true; return; }
  if (a == DA_CUT) { dtClip = dtTarget; dtSay(dtT("Вырезано", "Cut")); return; }
  if (!snlSdMount()) { dtSay(dtT("Нет SD-карты", "No SD card")); return; }
  if (a == DA_NEWDIR) SD.mkdir(dtUnique(here, dtT("Новая папка", "New folder")));
  else if (a == DA_NEWTXT) {
    File f = SD.open(dtUnique(here, dtT("Документ.txt", "Document.txt")), FILE_WRITE);
    if (f) f.close(); else dtSay(dtT("Не удалось создать", "Create failed"));
  }
  else if (a == DA_PASTE) {
    if (here == dtClip || here.startsWith(dtClip + "/")) dtSay(dtT("Нельзя внутрь себя", "Cannot paste into itself"));
    else if (SD.rename(dtClip, dtUnique(here, dtBase(dtClip)))) dtClip = "";
    else dtSay(dtT("Не удалось вставить", "Paste failed"));
  }
  else if (a == DA_DELETE) dtRecycle(dtTarget);
  else if (a == DA_RESTORE) dtRestore(dtTarget);
  else if (a == DA_RENAME) { rnBegin(SD, dtTarget.c_str()); dtRenaming = true; return; }   // карта нужна до конца ввода
  snlSdUnmount();
  dtDirty = true;
}

static void dtConfirmed() {
  if (snlSdMount()) {
    if (dtAsk == DA_PURGE) { if (dtRemoveTree(dtTarget, 0)) dtIndexTake(dtBase(dtTarget)); }
    else { dtRemoveTree(DT_BIN, 0); SD.mkdir(DT_BIN); }
    snlSdUnmount();
  }
  dtAsk = -1; dtDirty = true;
}

// ---------------- рисование ----------------
static void dtBevel(int x, int y, int w, int h, bool down = false) {
  display.fillRect(x, y, w, h, W_FACE);
  display.drawFastHLine(x, y, w, down ? W_BLACK : W_WHITE);
  display.drawFastVLine(x, y, h, down ? W_BLACK : W_WHITE);
  display.drawFastHLine(x, y + h - 1, w, down ? W_WHITE : W_BLACK);
  display.drawFastVLine(x + w - 1, y, h, down ? W_WHITE : W_BLACK);
  display.drawFastHLine(x + 1, down ? y + 1 : y + h - 2, w - 2, W_SHAD);
  display.drawFastVLine(down ? x + 1 : x + w - 2, y + 1, h - 2, W_SHAD);
}

enum { DI_FOLDER, DI_TEXT, DI_PIC, DI_FILE, DI_PC, DI_BIN };
static int dtIconOf(const DtItem& it) {
  if (it.dir) return DI_FOLDER;
  if (fmEndsWithNoCase(it.name, ".txt")) return DI_TEXT;
  if (fmEndsWithNoCase(it.name, ".bmp")) return DI_PIC;
  return DI_FILE;
}
static void dtIcon(int k, int x, int y) {            // 28 x 28
  if (k == DI_FOLDER) {
    display.fillRect(x + 2, y + 5, 10, 4, W_YEL);
    display.drawRect(x + 2, y + 5, 10, 4, W_OLIVE);
    display.fillRect(x + 2, y + 8, 24, 17, W_YEL);
    display.drawRect(x + 2, y + 8, 24, 17, W_OLIVE);
    display.drawFastHLine(x + 3, y + 9, 22, W_WHITE);
    display.drawFastHLine(x + 3, y + 25, 24, W_BLACK);
    display.drawFastVLine(x + 26, y + 9, 17, W_BLACK);
  } else if (k == DI_PC) {
    dtBevel(x + 3, y + 1, 22, 18);
    display.fillRect(x + 6, y + 4, 16, 11, W_TEAL);
    display.drawFastHLine(x + 6, y + 4, 16, W_BLACK);
    display.fillRect(x + 11, y + 19, 6, 2, W_SHAD);
    dtBevel(x + 1, y + 21, 26, 7);
    display.fillRect(x + 18, y + 23, 5, 2, W_BLACK);
  } else if (k == DI_BIN) {
    dtBevel(x + 4, y + 7, 20, 4);
    display.fillRect(x + 6, y + 11, 16, 16, W_FACE);
    display.drawRect(x + 6, y + 11, 16, 16, W_BLACK);
    for (int i = 0; i < 3; i++) display.drawFastVLine(x + 10 + i * 4, y + 13, 12, W_SHAD);
  } else {                                           // лист с загнутым углом
    for (int j = 0; j < 25; j++) {                   // срез угла — ступеньками под 45°
      const int w = j < 6 ? 12 + j : 18;
      display.drawFastHLine(x + 5, y + 1 + j, w, W_WHITE);
      display.drawPixel(x + 5 + w - 1, y + 1 + j, W_BLACK);
    }
    display.drawFastHLine(x + 5, y + 1, 12, W_BLACK);
    display.drawFastHLine(x + 5, y + 26, 18, W_BLACK);
    display.drawFastVLine(x + 5, y + 1, 26, W_BLACK);
    display.drawFastVLine(x + 16, y + 1, 7, W_BLACK);      // отогнутый уголок
    display.drawFastHLine(x + 16, y + 7, 7, W_BLACK);
    for (int j = 1; j < 6; j++) display.drawFastHLine(x + 17, y + 1 + j, j, W_FACE);
    display.drawFastVLine(x + 23, y + 9, 19, W_SHAD);      // тень
    display.drawFastHLine(x + 7, y + 27, 16, W_SHAD);
    if (k == DI_TEXT) {
      static const uint8_t len[6] = {7, 12, 10, 12, 12, 6};
      for (int i = 0; i < 6; i++) display.drawFastHLine(x + 8, y + 6 + i * 3 + (i > 0), len[i], i ? W_SHAD : W_NAVY);
    }
    else if (k == DI_PIC) {
      display.fillRect(x + 8, y + 10, 12, 12, uiRGB(128, 200, 255));
      display.fillTriangle(x + 8, y + 21, x + 13, y + 14, x + 19, y + 21, uiRGB(0, 128, 0));
      display.fillRect(x + 16, y + 11, 3, 3, W_YEL);
    } else display.drawRect(x + 9, y + 11, 10, 10, W_SHAD);
  }
}

// подпись под значком: до двух строк по 10 букв
static void dtLabel(int cx, int y, const char* s, uint16_t ink, bool hover) {
  for (int line = 0; line < 2 && *s; line++) {
    char buf[48]; int b = 0, ch = 0;
    int limit = 10, n = 0, space = 0;                // первая строка переносится по пробелу
    for (const char* p = s; *p && n <= 10; p++) if (((uint8_t)*p & 0xC0) != 0x80) { if (*p == ' ') space = n; n++; }
    if (line == 0 && n > 10 && space) limit = space;
    while (*s && ch < limit && b < (int)sizeof(buf) - 5) {
      do buf[b++] = *s++; while (((uint8_t)*s & 0xC0) == 0x80);
      ch++;
    }
    if (line == 1 && *s && b) { while (b > 1 && ((uint8_t)buf[b - 1] & 0xC0) == 0x80) b--; buf[b - 1] = '~'; }
    buf[b] = 0;
    if (*s == ' ') s++;
    const int w = ch * 6, x = cx - w / 2;
    if (hover) display.fillRect(x - 1, y + line * 9, w + 1, 9, W_NAVY);
    dtRaw(x, y + line * 9, buf, hover ? W_WHITE : ink);
  }
}
static void dtCell(int x, int y, int icon, const char* name, uint16_t ink, bool hover) {
  dtIcon(icon, x + (DT_CW - 28) / 2, y + 1);
  dtLabel(x + DT_CW / 2, y + 31, name, ink, hover);
}

// Ровная стрелка: прямой левый край, диагональ 45°, симметричный хвост
static void dtDrawPointer(int x, int y) {
  static const char* const A[15] = {
    "X", "XX", "X.X", "X..X", "X...X", "X....X", "X.....X", "X......X", "X.......X",
    "X....XXXXX", "X..X..X", "X.X X..X", "XX  X..X", "X    X..X", "      XX" };
  for (int j = 0; j < 15; j++)
    for (int i = 0; A[j][i]; i++)
      if (A[j][i] != ' ') display.drawPixel(x + i, y + j, A[j][i] == 'X' ? W_BLACK : W_WHITE);
}

// ---------------- списки «Пуска» ----------------
struct DtList { const char* const* names; int count, x, y, w, rows, colW; };
static DtList dtLayout(const char* const* names, int count, int x, int y, int cols) {
  DtList l = { names, count, x, y, 0, (count + cols - 1) / cols, 0 };
  char buf[48]; int maxCh = 6;
  for (int i = 0; i < count; i++) { menuPlainName(names[i], buf, sizeof(buf)); const int n = (int)trLen(trs(buf)); if (n > maxCh) maxCh = n; }
  l.colW = maxCh * 6 + 14;
  if (l.colW * cols > UI_W - 6) l.colW = (UI_W - 6) / cols;
  l.w = l.colW * cols + 4;
  if (l.x + l.w > UI_W) l.x = UI_W - l.w;
  if (l.y + l.rows * DT_ROW + 4 > DT_TASK_Y) l.y = DT_TASK_Y - l.rows * DT_ROW - 4;
  return l;
}
static bool dtIn(int px, int py, int x, int y, int w, int h) { return px >= x && px < x + w && py >= y && py < y + h; }
static bool dtInside(const DtList& l, int px, int py) { return l.count && dtIn(px, py, l.x, l.y, l.w, l.rows * DT_ROW + 4); }
static int dtHit(const DtList& l, int px, int py) {
  if (!dtInside(l, px, py) || py < l.y + 2 || px < l.x + 2) return -1;
  const int r = (py - l.y - 2) / DT_ROW, i = (px - l.x - 2) / l.colW * l.rows + r;
  return (r < l.rows && i < l.count) ? i : -1;
}
static void dtDrawList(const DtList& l, int hover, int opened) {
  dtBevel(l.x, l.y, l.w, l.rows * DT_ROW + 4);
  char buf[48];
  for (int i = 0; i < l.count; i++) {
    const int x = l.x + 2 + (i / l.rows) * l.colW, y = l.y + 2 + (i % l.rows) * DT_ROW;
    const bool on = (i == hover || i == opened);
    if (on) display.fillRect(x, y, l.colW, DT_ROW, W_NAVY);
    menuPlainName(l.names[i], buf, sizeof(buf));
    uiText(x + 6, y + 3, buf, on ? W_WHITE : W_BLACK);
  }
}

#include "dtwin.h"

// ---------- значки на столе: сетка 5 x 3, положение хранится во флеше ----------
// group: 0 утилиты, 1 развлечения, 2 игры, 3 системные (0 — компьютер, 1 — корзина),
//        4 разделы «Пуска», 5 настройки, 6 интерфейс
struct DtApp { uint8_t group, idx; int16_t x, y; };
#define DT_APPS_MAX 15
static DtApp dtApps[DT_APPS_MAX];
static int dtAppN = 0, dtGrab = -1, dtAppSel = -1;
static int16_t dtOldX = 0, dtOldY = 0;
static int dtHovG = 0;
static int dtAncX = -1, dtAncY = 0;                     // значок, из которого открыт раздел
static bool dtFromDesk = false;                         // программа запущена значком со стола
static int dtAppAt(int px, int py) {
  for (int i = dtAppN - 1; i >= 0; i--) if (dtIn(px, py, dtApps[i].x, dtApps[i].y, DT_CW, DT_CH)) return i;
  return -1;
}
static void dtAppsSave() {
  Preferences p; p.begin("dtapps", false);
  p.putInt("n2", dtAppN); p.putBytes("a2", dtApps, sizeof(dtApps)); p.end();
}
static bool dtAppPut(int group, int idx) {              // в первую свободную ячейку
  for (int i = 0; i < dtAppN; i++) if (dtApps[i].group == group && dtApps[i].idx == idx) return false;
  if (dtAppN >= DT_APPS_MAX - (group == 3 ? 0 : 1)) return false;   // одна ячейка остаётся файлам
  for (int k = 0; k < 15; k++) {
    // системные — слева, программы — справа
    const int c = group == 3 ? k / 3 : 4 - k / 3, r = k % 3;
    if (dtAppAt(c * DT_CW + 1, r * DT_CH + 1) >= 0) continue;
    dtApps[dtAppN++] = { (uint8_t)group, (uint8_t)idx, (int16_t)(c * DT_CW), (int16_t)(r * DT_CH) };
    return true;
  }
  return false;
}
static void dtAppsLoad() {
  static bool done = false; if (done) return; done = true;
  Preferences p; p.begin("dtapps", true);
  if (p.getBytes("a2", dtApps, sizeof(dtApps)) == sizeof(dtApps)) dtAppN = constrain((int)p.getInt("n2", 0), 0, DT_APPS_MAX);
  p.end();
  for (int i = 0; i < dtAppN; i++)                     // ярлык старого пункта PACMAN ARCADE -> PACMAN
    if (dtApps[i].group == 2 && dtApps[i].idx >= GAMES_ITEMS) dtApps[i].idx = 10;
  dtAppPut(3, 0); dtAppPut(3, 1);
}
static void dtAppAdd(int group, int idx) { if (dtAppPut(group, idx)) dtAppsSave(); }
static void dtAppDel(int i) {
  if (i < 0 || i >= dtAppN || dtApps[i].group == 3) return;
  for (; i < dtAppN - 1; i++) dtApps[i] = dtApps[i + 1];
  dtAppN--; dtAppsSave();
}
static void dtAppSnap(int i) {                          // ровно в ячейку; занятую — меняем местами
  const int c = constrain((dtApps[i].x + DT_CW / 2) / DT_CW, 0, 4), r = constrain((dtApps[i].y + DT_CH / 2) / DT_CH, 0, 2);
  const int16_t x = c * DT_CW, y = r * DT_CH;
  for (int j = 0; j < dtAppN; j++) if (j != i && dtApps[j].x == x && dtApps[j].y == y) { dtApps[j].x = dtOldX; dtApps[j].y = dtOldY; }
  dtApps[i].x = x; dtApps[i].y = y;
}
// номер свободной ячейки по порядку (туда ставятся файлы), -1 — ячейка занята значком
static int dtFreeSlot(int cell) {
  int k = 0;
  for (int i = 0; i <= cell; i++) {
    const bool busy = dtAppAt(i / 3 * DT_CW + 1, i % 3 * DT_CH + 1) >= 0;
    if (i == cell) return busy ? -1 : k;
    if (!busy) k++;
  }
  return -1;
}
static void dtAppOpen(const DtApp& a) {
  dtStart = false; dtAncX = -1;
  if ((a.group == 4 && a.idx != 2) || (a.group == 5 && a.idx == 0)) { dtAncX = a.x; dtAncY = a.y; }
  if (a.group == 4) { changeState(a.idx == 0 ? GAMES_MENU : a.idx == 1 ? SETTINGS_MENU : a.idx == 2 ? PET_MENU : a.idx == 3 ? UTILS_MENU : FUN_MENU); return; }
  dtFromDesk = !(a.group == 5 && a.idx == 0);           // «Интерфейс» — это само меню
  if (a.group == 0) utilsOpen(a.idx);
  else if (a.group == 1) funOpen(a.idx);
  else if (a.group == 2) { gamesIndex = a.idx; gamesOpen(a.idx); }
  else if (a.group == 5) settingsOpen(a.idx);
  else if (a.group == 6) interfaceOpen(a.idx);
}
static void dtAppDraw(int i, bool hover) {
  const DtApp& a = dtApps[i];
  if (a.group == 3) { dtCell(a.x, a.y, a.idx ? DI_BIN : DI_PC, a.idx ? dtT("Корзина", "Recycle Bin") : dtT("Мой компьютер", "My Computer"), W_WHITE, hover); return; }
  const unsigned char* const* ic = a.group == 0 ? utilsIcons : a.group == 1 ? funIcons : a.group == 2 ? gamesIcons : a.group == 4 ? menuIcons : a.group == 5 ? settingsIcons : interfaceIcons;
  String n = a.group == 0 ? String(utilsNames[a.idx]) : a.group == 1 ? String(funNames[a.idx]) : a.group == 2 ? String(gamesNames[a.idx]) :
             a.group == 4 ? String(menuNames[a.idx]) : a.group == 5 ? String(settingsNames[a.idx]) : String(interfaceNames[a.idx]);
  n.replace("<", ""); n.replace(">", ""); n.trim();
  const int idv = iconVecId(ic[a.idx]);                 // те же цветные значки, что в стиле «Сетка»
  if (idv != IV_NONE) iconVecDraw(idv, a.x + DT_CW / 2, a.y + 15, 30);
  else {                                                 // цветного нет — обычный рисунок на кнопке
    dtBevel(a.x + 17, a.y, 30, 30);
    if (ic[a.idx]) display.drawBitmap(a.x + 19, a.y + 2, ic[a.idx], 26, 26, W_BLACK);
  }
  dtLabel(a.x + DT_CW / 2, a.y + 31, n.c_str(), W_WHITE, hover);
}

// ---------------- главный кадр ----------------
static void runDesktop() {
  if (dtFromDesk) {
    dtFromDesk = false; dtStart = false;
    if (currentState != MAIN_MENU) { changeState(MAIN_MENU); return; }
  }
  dtAppsLoad();
  static uint32_t lastMs = 0, moveSince = 0, okSince = 0, clockAt = 0;
  static bool okPrev = true, backPrev = true, okLong = false, waitRelease = true, panelWas = false;
  static char clockStr[6] = "--:--";

  const uint32_t now = millis();
  const bool up = digitalRead(PIN_BTN_UP) == LOW, down = digitalRead(PIN_BTN_DOWN) == LOW;
  const bool left = digitalRead(PIN_BTN_LEFT) == LOW, right = digitalRead(PIN_BTN_RIGHT) == LOW;
  const bool ok = digitalRead(PIN_BTN_OK) == LOW, back = digitalRead(PIN_BTN_BACK) == LOW;
  float dt = (now - lastMs) / 1000.0f;
  if (now - lastMs > 250) {                          // вернулись на стол
    waClose(); waHover = WA_NONE;
    dt = 0.02f; okPrev = ok; okLong = true; backPrev = true; waitRelease = true; moveSince = 0; dtDirty = true;
  }
  if (dt > 0.05f) dt = 0.05f;
  lastMs = now;

  if (dtRenaming) {                                  // экран переименования
    lastMs = millis();
    if (rnStep()) { dtRenaming = false; snlSdUnmount(); dtDirty = true; lastMs = 0; }
    lastButtonPress = millis();
    return;
  }
  if (dtDirty) dtReload();

  // ---------- списки «Пуска» ----------
  if (currentState == INTERFACE_MENU) interfaceNames[3] = langRU ? "< LANGUAGE: RU >" : "< LANGUAGE: EN >";
  if (currentState == MAIN_MENU) dtAncX = -1;
  const bool start = dtStart || currentState != MAIN_MENU;
  DtList st = {}, lst = {}, sub = {};
  int owner = -1;
  if (start) {
    st = dtLayout(menuNames, MENU_ITEMS, 2, DT_TASK_Y, 1);
    int sx = st.x + st.w - 2;
    if (dtAncX >= 0) { sx = dtAncX + DT_CW - 8; st.y = dtAncY; }   // список начинается у значка
    switch (currentState) {
      case GAMES_MENU:     owner = 0; lst = dtLayout(gamesNames, GAMES_ITEMS, sx, st.y, 2); break;
      case SETTINGS_MENU:
      case INTERFACE_MENU: owner = 1; lst = dtLayout(settingsNames, SETTINGS_ITEMS, sx, st.y + (dtAncX < 0 ? DT_ROW : 0), 1); break;
      case UTILS_MENU:     owner = 3; lst = dtLayout(utilsNames, UTILS_ITEMS, sx, st.y, 2); break;
      case FUN_MENU:       owner = 4; lst = dtLayout(funNames, FUN_ITEMS, sx, st.y, 1); break;
      default: break;
    }
    if (dtAncX >= 0) {
      if (lst.count && lst.x < sx) lst.x = max(0, dtAncX + 8 - lst.w);   // не влезло справа — открываем слева
      st = {};                                          // корень «Пуска» не показываем
    }
    if (currentState == INTERFACE_MENU) sub = dtLayout(interfaceNames, INTERFACE_ITEMS, lst.x + lst.w - 2, lst.y, 1);
    if (dtAncX >= 0 && sub.count && sub.x < lst.x + lst.w - 2) sub.x = max(0, lst.x - sub.w + 2);
  }

  // ---------- шторка и стрелка ----------
  if (waApp && !waPaused) {                          // все кнопки — у программы в окне
    okPrev = ok; okLong = true; moveSince = 0;
    if (ok || up || down || left || right) lastButtonPress = now;
  } else if (mainStatusPanelOpen) {
    handleStatusPanelInput();
    panelWas = true; okPrev = ok; okLong = true; backPrev = back;
  } else {
    if (panelWas) { panelWas = false; waitRelease = true; }
    if (waitRelease && !up && !down && !left && !right) waitRelease = false;
    dtAppsLoad();
    const bool onApp = dtGrab >= 0 || (dtWin == DW_NONE && !dtStart && currentState == MAIN_MENU && dtAppAt((int)dtX, (int)dtY) >= 0);
    if (ok && down && !onApp && !waitRelease && !waApp && !dtCtx && dtAsk < 0) {   // OK + ВНИЗ — шторка
      mainStatusPanelOpen = true; mainStatusPanelInputReady = false;
      lastButtonPress = now;
      okPrev = true; okLong = true;                    // этот OK уже не щелчок
    }
    if (!waitRelease && !mainStatusPanelOpen && !(ok && down && !onApp) && (up || down || left || right)) {
      if (!moveSince) { moveSince = now; dtX += (int)right - (int)left; dtY += (int)down - (int)up; }
      const float k = (now - moveSince) / 600.0f;
      const float v = 80.0f + 180.0f * (k > 1 ? 1 : k);   // сначала точно, потом быстро
      dtX += ((int)right - (int)left) * v * dt;
      dtY += ((int)down - (int)up) * v * dt;
    } else moveSince = 0;
    dtX = constrain(dtX, 0.0f, (float)(UI_W - 1));
    dtY = constrain(dtY, 0.0f, (float)(UI_H - 1));
  }
  const int px = (int)dtX, py = (int)dtY;

  // ---------- что под стрелкой ----------
  const int wx = 18, wy = 3, ww = 284, wh = 147, gx = wx + 6, gy = wy + 33;
  const bool inWin = dtWin != DW_NONE && dtIn(px, py, wx, wy, ww, wh);
  int hDesk = -1, hWin = -1;
  if (!inWin && px < 5 * DT_CW && py < 3 * DT_CH) {
    const int cell = px / DT_CW * 3 + py / DT_CH;     // значки идут столбцами
    const int at = dtAppAt(px, py), k = dtFreeSlot(cell), freeN = DT_DESK_MAX - dtAppN;
    if (at >= 0) { if (dtApps[at].group == 3) hDesk = dtApps[at].idx; }
    else if (k >= 0 && k < dtDeskN) hDesk = (dtDeskN > freeN && k == freeN - 1) ? 100 : 2 + k;
  }
  if (inWin && dtIn(px, py, gx, gy, 4 * DT_CW, 2 * DT_CH)) {
    const int i = (dtScroll + (py - gy) / DT_CH) * 4 + (px - gx) / DT_CW;
    if (i < dtWinN) hWin = i;
  }
  const int hst = dtHit(st, px, py), hm = dtHit(lst, px, py), hs = dtHit(sub, px, py);
  const int cw = 112, chh = dtCtxN * DT_ROW + 4;
  const int hc = dtCtx && dtIn(px, py, dtCtxX, dtCtxY, cw, chh) && py >= dtCtxY + 2 ? (py - dtCtxY - 2) / DT_ROW : -1;

  // ---------- щелчок, долгое нажатие, BACK ----------
  bool click = false, hold = false;
  if (!mainStatusPanelOpen && (!waApp || waPaused)) {
    if (ok && !okPrev) { okSince = now; okLong = false; }
    if (ok && !okLong && !waApp && !start && !dtCtx && dtAsk < 0 && now - okSince >= DT_HOLD_MS) { okLong = true; hold = true; }
    if (!ok && okPrev && !okLong) click = true;
    okPrev = ok;
  }
  const bool backHit = !mainStatusPanelOpen && back && !backPrev && now - lastButtonPress > DEBOUNCE_DELAY;
  backPrev = back;
  if (ok) lastButtonPress = now;

  if (waApp) {
    if (backHit) { waPaused = !waPaused; waPrev = waKeys(); waitRelease = true; lastButtonPress = now; return; }
    if (!waPaused) waStep();
    else if (click) {                                // курсор: крестик закрывает, щелчок по окну продолжает
      if (dtIn(px, py, WA_X + 147, WA_Y + 2, 18, 14)) waClose();
      else if (dtIn(px, py, WA_X, WA_Y, 166, 99)) { waPaused = false; waPrev = waKeys(); }
      return;
    }
  } else if (backHit && waHover && !dtCtx) {          // BACK на пункте «Пуска» — список действий
    dtCtx = true; dtCtxN = 1; dtCtxAct[0] = DA_ADDAPP;
    waSelState = dtHovG; waSelIdx = waIdx; waHover = WA_NONE;
    dtCtxX = min(px, UI_W - 112); dtCtxY = min(py, DT_TASK_Y - (2 * DT_ROW + 4));
    lastButtonPress = now;
    return;
  }
  int pg = -1, pi = -1;                                // что под курсором в «Пуске»
  if (!dtCtx && start) {
    if (hs >= 0) { pg = 6; pi = hs; }
    else if (hm >= 0) {
      pg = currentState == UTILS_MENU ? 0 : currentState == FUN_MENU ? 1 : currentState == GAMES_MENU ? 2 :
           (currentState == SETTINGS_MENU || currentState == INTERFACE_MENU) ? 5 : -1;
      pi = hm;
    } else if (hst >= 0 && hst < MENU_ITEMS) { pg = 4; pi = hst; }
  }
  waHover = pg >= 0 ? 99 : WA_NONE;
  waIdx = pi;
  if (pg >= 0) dtHovG = pg;

  // BACK над объектом открывает то же меню, что и удержание OK
  const bool deskFree = !inWin && !start && !dtCtx && dtAsk < 0 && currentState == MAIN_MENU;
  const int hAny = deskFree ? dtAppAt(px, py) : -1;
  const int hApp = hAny >= 0 && dtApps[hAny].group != 3 ? hAny : -1;   // значки программ (не системные)
  const bool backMenu = !waApp && backHit && !start && !dtCtx && dtAsk < 0 && (hWin >= 0 || hDesk >= 0 || !inWin) && py < DT_TASK_Y;
  if (backHit && !backMenu) {
    if (dtAsk >= 0) dtAsk = -1;
    else if (dtCtx) {
      dtCtx = false;
      if (dtCtxAct[0] == DA_ADDAPP) {                    // 2-й BACK — сразу на стол, без зацикливания
        dtStart = false;
        if (currentState != MAIN_MENU) changeState(MAIN_MENU);
      }
    }
    else if (dtStart) dtStart = false;
    else if (dtWin == DW_FOLDER && dtWinPath != "/") {
      const int s = dtWinPath.lastIndexOf('/');
      dtOpenFolder(s ? dtWinPath.substring(0, s) : String("/"));
    } else { dtWin = DW_NONE; dtDirty = true; }
    return;
  }

  if (backMenu && !start && dtAsk < 0 && py < DT_TASK_Y) {       // контекстное меню
    dtCtxN = 0; dtTarget = ""; dtTargetKind = 0;
    const bool more = hDesk == 100;
    dtCtxDir = inWin && dtWin == DW_FOLDER ? dtWinPath : String(DT_DIR);
    auto add = [](uint8_t a) { if (dtCtxN < 5) dtCtxAct[dtCtxN++] = a; };
    if (hApp >= 0) { dtAppSel = hApp; add(DA_DELAPP); }
    else if (inWin && dtWin == DW_BIN) {
      if (hWin >= 0) { dtTarget = dtJoin(DT_BIN, dtWinIt[hWin].name); dtTargetKind = 4; add(DA_RESTORE); add(DA_PURGE); }
      else if (dtWinN) add(DA_EMPTY);
    } else if (hWin >= 0 || (hDesk >= 2 && !more)) {
      dtTarget = hWin >= 0 ? dtJoin(dtWinPath, dtWinIt[hWin].name) : dtJoin(DT_DIR, dtDesk[hDesk - 2].name);
      dtTargetKind = 1; add(DA_OPEN);
      if (!dtSystem(dtTarget)) { add(DA_CUT); add(DA_RENAME); add(DA_DELETE); }
    } else if (hDesk == 0) { dtTargetKind = 2; add(DA_OPEN); }
    else if (hDesk == 1) { dtTargetKind = 3; add(DA_OPEN); if (dtBinFull) add(DA_EMPTY); }
    else if (!more) { add(DA_NEWDIR); add(DA_NEWTXT); if (dtClip.length()) add(DA_PASTE); add(DA_REFRESH); }
    if (dtCtxN) {
      dtCtx = true;
      dtCtxX = min(px, UI_W - 112);
      dtCtxY = min(py, DT_TASK_Y - (dtCtxN * DT_ROW + 4));
    }
    return;
  }

  static int grabX = 0, grabY = 0, downX = 0, downY = 0;
  static bool dragged = false;
  if (!ok) {
    if (dtGrab >= 0 && dragged) { dtAppSnap(dtGrab); dtAppsSave(); }
    dtGrab = -1;
  } else if (dtGrab < 0 && hAny >= 0 && !okLong) {
    dtGrab = hAny; dtOldX = dtApps[hAny].x; dtOldY = dtApps[hAny].y; grabX = px - dtApps[hAny].x; grabY = py - dtApps[hAny].y; downX = px; downY = py; dragged = false;
  }
  if (dtGrab >= 0 && (dragged || abs(px - downX) + abs(py - downY) > 3)) {
    dragged = true; okLong = true;                       // после переноса это не щелчок
    dtApps[dtGrab].x = constrain(px - grabX, 0, UI_W - DT_CW);
    dtApps[dtGrab].y = constrain(py - grabY, 0, 2 * DT_CH);
  }

  if (click && hApp >= 0) { dtAppOpen(dtApps[hApp]); return; }

  if (click) {
    if (dtAsk >= 0) {
      if (dtIn(px, py, 92, 88, 60, 18)) dtConfirmed();
      else if (dtIn(px, py, 168, 88, 60, 18)) dtAsk = -1;
      return;
    }
    if (dtCtx) {
      if (hc < 0 || hc >= dtCtxN) dtCtx = false;
      else if (dtCtxAct[hc] == DA_ADDAPP) {
        dtCtx = false; dtStart = false;
        dtAppAdd(waSelState, waSelIdx);
        if (currentState != MAIN_MENU) changeState(MAIN_MENU);
      } else if (dtCtxAct[hc] == DA_DELAPP) { dtCtx = false; dtAppDel(dtAppSel); }
      else if (dtCtxAct[hc] >= DA_RUN) { dtCtx = false; dtStart = false; waRun(dtCtxAct[hc] == DA_RUNWIN); }
      else dtAction(dtCtxAct[hc]);
      return;
    }
    if (dtIn(px, py, 2, DT_TASK_Y + 2, 50, DT_TASK_H - 3)) {  // «Пуск»
      dtStart = !start;
      if (start && currentState != MAIN_MENU) changeState(MAIN_MENU);
      return;
    }
    if (dtInside(sub, px, py)) { if (hs >= 0) { dtStart = hs == 3 && dtAncX < 0; if (dtAncX >= 0 && hs != 3) dtFromDesk = true; interfaceOpen(hs); } return; }
    if (dtInside(lst, px, py)) {
      if (hm < 0) return;
      if (currentState == SETTINGS_MENU || currentState == INTERFACE_MENU) {
        if (hm == 0) { dtStart = dtAncX < 0; changeState(currentState == INTERFACE_MENU ? SETTINGS_MENU : INTERFACE_MENU); return; }
        dtStart = false; dtFromDesk = dtAncX >= 0; settingsOpen(hm); return;
      }
      dtStart = false; dtFromDesk = dtAncX >= 0;
      if (currentState == GAMES_MENU) { gamesIndex = hm; gamesOpen(hm); }
      else if (currentState == UTILS_MENU) utilsOpen(hm);
      else funOpen(hm);
      return;
    }
    if (dtInside(st, px, py)) {
      if (hst < 0) return;
      static const int TARGET[MENU_ITEMS] = { GAMES_MENU, SETTINGS_MENU, PET_MENU, UTILS_MENU, FUN_MENU };
      menuIndex = hst;
      dtStart = hst != 2;
      changeState(hst == owner ? MAIN_MENU : TARGET[hst]);
      return;
    }
    if (start) { dtStart = false; if (currentState != MAIN_MENU) changeState(MAIN_MENU); return; }
    if (inWin) {
      if (dtIn(px, py, wx + ww - 17, wy + 3, 14, 12)) { dtWin = DW_NONE; dtDirty = true; }
      else if (dtWin == DW_FOLDER && dtWinPath != "/" && dtIn(px, py, wx + 5, wy + 18, 22, 13)) {
        const int s = dtWinPath.lastIndexOf('/');
        dtOpenFolder(s ? dtWinPath.substring(0, s) : String("/"));
      }
      else if (dtIn(px, py, wx + ww - 18, gy, 14, 20)) { if (dtScroll > 0) dtScroll--; }
      else if (dtIn(px, py, wx + ww - 18, gy + 2 * DT_CH - 20, 14, 20)) { if ((dtScroll + 2) * 4 < dtWinN) dtScroll++; }
      else if (hWin >= 0) {
        if (dtWin == DW_BIN) dtSay(dtT("Удерживайте OK", "Hold OK"));
        else {
          const String p = dtJoin(dtWinPath, dtWinIt[hWin].name);
          if (dtWinIt[hWin].dir) dtOpenFolder(p); else dtOpenFile(p);
        }
      }
      return;
    }
    if (hDesk == 0) dtOpenFolder("/");
    else if (hDesk == 1) dtOpenBin();
    else if (hDesk >= 2) {
      if (hDesk == 100) dtOpenFolder(DT_DIR);
      else if (dtDesk[hDesk - 2].dir) dtOpenFolder(dtJoin(DT_DIR, dtDesk[hDesk - 2].name));
      else dtOpenFile(dtJoin(DT_DIR, dtDesk[hDesk - 2].name));
    }
    return;
  }

  // ---------- отрисовка ----------
  if (now - clockAt > 500) {
    clockAt = now;
    struct tm t;
    if (getLocalTime(&t, 0)) strftime(clockStr, sizeof(clockStr), "%H:%M", &t);
  }
  uiRefreshPalette();
  if (!uiBgHook || !uiBgHook()) display.fillScreen(W_TEAL);      // обои, если выбраны, остаются

  for (int cell = 0; cell < DT_DESK_MAX; cell++) {       // файлы — в свободные ячейки
    const int k = dtFreeSlot(cell), freeN = DT_DESK_MAX - dtAppN;
    if (k < 0 || k >= dtDeskN) continue;
    const int x = cell / 3 * DT_CW, y = cell % 3 * DT_CH;
    const bool more = dtDeskN > freeN && k == freeN - 1;
    const bool h = hDesk == (more ? 100 : 2 + k) && !start && !dtCtx;
    if (more) dtCell(x, y, DI_FOLDER, dtT("Ещё...", "More..."), W_WHITE, h);
    else dtCell(x, y, dtIconOf(dtDesk[k]), dtDesk[k].name, W_WHITE, h);
  }
  for (int i = 0; i < dtAppN; i++) dtAppDraw(i, (i == hAny && !dtCtx) || i == dtGrab);

  if (dtWin != DW_NONE) {
    dtBevel(wx, wy, ww, wh);
    display.fillRect(wx + 3, wy + 3, ww - 6, 13, W_NAVY);
    const String title = dtWin == DW_BIN ? String(dtT("Корзина", "Recycle Bin"))
                       : dtWinPath == "/" ? String(dtT("Мой компьютер", "My Computer"))
                       : dtWinPath == DT_DIR ? String(dtT("Рабочий стол", "Desktop")) : dtBase(dtWinPath);
    display.setClipRect(wx + 4, wy + 3, ww - 26, 13);
    dtRaw(wx + 7, wy + 6, title.c_str(), W_WHITE);
    display.clearClipRect();
    dtBevel(wx + ww - 17, wy + 4, 13, 11);
    display.drawLine(wx + ww - 14, wy + 7, wx + ww - 9, wy + 12, W_BLACK);
    display.drawLine(wx + ww - 9, wy + 7, wx + ww - 14, wy + 12, W_BLACK);
    const bool canUp = dtWin == DW_FOLDER && dtWinPath != "/";
    dtBevel(wx + 5, wy + 18, 22, 13);
    display.fillTriangle(wx + 16, wy + 21, wx + 12, wy + 26, wx + 20, wy + 26, canUp ? W_BLACK : W_SHAD);
    display.setClipRect(wx + 32, wy + 18, ww - 40, 13);
    dtRaw(wx + 32, wy + 21, dtWin == DW_BIN ? DT_BIN : dtWinPath.c_str(), W_BLACK);
    display.clearClipRect();
    display.fillRect(gx - 2, gy - 1, ww - 8, 2 * DT_CH + 2, W_WHITE);
    for (int k = 0; k < 8; k++) {
      const int i = dtScroll * 4 + k;
      if (i >= dtWinN) break;
      dtCell(gx + k % 4 * DT_CW, gy + k / 4 * DT_CH, dtIconOf(dtWinIt[i]), dtWinIt[i].name, W_BLACK, i == hWin && !dtCtx);
    }
    if (!dtWinN) uiText(wx + 100, gy + 45, dtNoSd ? dtT("Нет SD-карты", "No SD card") : dtT("Папка пуста", "Folder is empty"), W_SHAD);
    if (dtWinN > 8) {
      dtBevel(wx + ww - 18, gy, 14, 20);
      dtBevel(wx + ww - 18, gy + 2 * DT_CH - 20, 14, 20);
      display.fillTriangle(wx + ww - 11, gy + 7, wx + ww - 14, gy + 12, wx + ww - 8, gy + 12, W_BLACK);
      display.fillTriangle(wx + ww - 11, gy + 92, wx + ww - 14, gy + 87, wx + ww - 8, gy + 87, W_BLACK);
    }
    char s[40];
    snprintf(s, sizeof(s), "%s: %d", dtT("Объектов", "Objects"), dtWinN);
    dtRaw(wx + 7, wy + wh - 11, s, W_BLACK);
  }

  // панель задач
  display.fillRect(0, DT_TASK_Y, UI_W, DT_TASK_H, W_FACE);
  display.drawFastHLine(0, DT_TASK_Y, UI_W, W_WHITE);
  dtBevel(2, DT_TASK_Y + 2, 50, DT_TASK_H - 3, start);
  display.fillRect(7, DT_TASK_Y + 6, 7, 7, W_NAVY);
  display.fillRect(9, DT_TASK_Y + 8, 3, 3, W_YEL);
  uiText(19, DT_TASK_Y + 6, dtT("Пуск", "Start"), W_BLACK);
  dtBevel(UI_W - 86, DT_TASK_Y + 2, 84, DT_TASK_H - 3, true);
  dtRaw(UI_W - 36, DT_TASK_Y + 6, clockStr, W_BLACK);
  if (!dtNoSd) dtRaw(UI_W - 82, DT_TASK_Y + 6, "SD", W_NAVY);
  if (WiFi.status() == WL_CONNECTED) for (int i = 0; i < 3; i++) display.fillRect(UI_W - 66 + i * 4, DT_TASK_Y + 11 - i * 3, 3, 2 + i * 3, W_BLACK);
  if (audioMusicState() == AM_PLAYING) { display.fillRect(UI_W - 45, DT_TASK_Y + 6, 2, 7, W_BLACK); display.fillRect(UI_W - 48, DT_TASK_Y + 11, 4, 3, W_BLACK); }
  if (dtMsg && now < dtMsgUntil) uiText(60, DT_TASK_Y + 6, dtMsg, W_BLACK);

  if (st.count) dtDrawList(st, hst, owner);
  if (lst.count) dtDrawList(lst, hm, currentState == INTERFACE_MENU ? 0 : -1);
  if (sub.count) dtDrawList(sub, hs, -1);

  if (dtCtx) {
    static const char* const RU[] = { "Открыть", "Создать папку", "Создать документ", "Вырезать", "Вставить", "Переименовать", "Удалить", "Обновить", "Восстановить", "Удалить совсем", "Очистить", "Открыть", "Открыть в окне", "На рабочий стол", "Убрать со стола" };
    static const char* const EN[] = { "Open", "New folder", "New document", "Cut", "Paste", "Rename", "Delete", "Refresh", "Restore", "Delete forever", "Empty bin", "Open", "Open in window", "Add to desktop", "Remove icon" };
    dtBevel(dtCtxX, dtCtxY, cw, chh);
    for (int i = 0; i < dtCtxN; i++) {
      const int y = dtCtxY + 2 + i * DT_ROW;
      if (i == hc) display.fillRect(dtCtxX + 2, y, cw - 4, DT_ROW, W_NAVY);
      uiText(dtCtxX + 8, y + 3, langRU ? RU[dtCtxAct[i]] : EN[dtCtxAct[i]], i == hc ? W_WHITE : W_BLACK);
    }
  }
  if (dtAsk >= 0) {
    dtBevel(60, 46, 200, 70);
    display.fillRect(63, 49, 194, 13, W_NAVY);
    uiText(67, 52, dtT("Подтверждение", "Confirm"), W_WHITE);
    uiText(72, 70, dtAsk == DA_EMPTY ? dtT("Очистить корзину?", "Empty the Recycle Bin?") : dtT("Удалить навсегда?", "Delete permanently?"), W_BLACK);
    dtBevel(92, 88, 60, 18);  uiText(dtT("Да", "Yes")[0] == 'Y' ? 113 : 116, 93, dtT("Да", "Yes"), W_BLACK);
    dtBevel(168, 88, 60, 18); uiText(dtT("Нет", "No")[0] == 'N' ? 192 : 189, 93, dtT("Нет", "No"), W_BLACK);
  }

  if (waApp) waDraw();
  drawStatusPanel();
  if (!mainStatusPanelOpen && (!waApp || waPaused)) dtDrawPointer(px, py);
  display.display();
}
