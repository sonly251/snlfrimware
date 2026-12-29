#ifndef _fwupdate_h
#define _fwupdate_h

#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "mbedtls/sha256.h"
#include <Preferences.h>

#define FW_NAME_SELF   "SNL-GAMING"     // как эта прошивка называется в списке слотов
#define FW_DIR         "/firmware"      // папка на SD (реальный путь, не виртуальный)
#define FW_CHUNK       4096
#define FW_MAX_FILES   24
#define FW_FNAME_LEN   40

// ---------- коды ошибок проверки образа ----------
enum {
  FWE_OK = 0, FWE_READ, FWE_NOT_IMAGE, FWE_MERGED, FWE_CHIP, FWE_NOT_APP,
  FWE_TRUNC, FWE_BIG, FWE_SUM, FWE_SHA, FWE_NO_SLOT, FWE_EMPTY, FWE_CANCEL
};

static const char* fwErrText(int e) {
  switch (e) {
    case FWE_READ:      return "READ ERROR";
    case FWE_NOT_IMAGE: return "NOT A FIRMWARE FILE";
    case FWE_MERGED:    return "USE .INO.BIN FILE";
    case FWE_CHIP:      return "NOT FOR ESP32";
    case FWE_NOT_APP:   return "NOT AN APP IMAGE";
    case FWE_TRUNC:     return "FILE IS TRUNCATED";
    case FWE_BIG:       return "TOO BIG FOR SLOT";
    case FWE_SUM:       return "BAD CHECKSUM";
    case FWE_SHA:       return "BAD SHA-256";
    case FWE_NO_SLOT:   return "NO 2ND FW SLOT";
    case FWE_EMPTY:     return "SLOT IS EMPTY";
    case FWE_CANCEL:    return "CANCELLED";
    default:            return "OK";
  }
}

// Иконка пункта FIRMWARE в Настройках (26x26)
const unsigned char iconFirmware[] PROGMEM = {
0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x0c, 0x00, 0x40, 0x81, 0x12, 0x20, 0x40, 0x82, 0x92, 0x50, 0x40, 0x84, 0x61, 0x88, 0x40, 
 0x82, 0x00, 0x10, 0x40, 0x81, 0x0c, 0x20, 0x40, 0x81, 0x33, 0x20, 0x40, 0x86, 0x20, 0x18, 0x40, 
 0x88, 0x71, 0x04, 0x40, 0x88, 0x23, 0x84, 0x40, 0x86, 0x01, 0x18, 0x40, 0x81, 0x33, 0x20, 0x40, 
 0x81, 0x0c, 0x20, 0x40, 0x82, 0x00, 0x10, 0x40, 0x84, 0x61, 0x88, 0x40, 0x82, 0x92, 0x50, 0x40, 
 0x81, 0x12, 0x20, 0x40, 0x80, 0x0c, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// ---------- источник данных: файл на SD или раздел флеша ----------
typedef bool (*FwReadFn)(void* ctx, uint32_t off, void* buf, size_t n);

static bool fwFileRd(void* c, uint32_t off, void* b, size_t n) {
  File* f = (File*)c;
  if (!f->seek(off)) return false;
  return f->read((uint8_t*)b, n) == n;
}
static bool fwPartRd(void* c, uint32_t off, void* b, size_t n) {
  return esp_partition_read((const esp_partition_t*)c, off, b, n) == ESP_OK;
}

struct FwImg {
  bool     ok;            // образ разобран (заголовок + описание приложения)
  uint32_t len;           // полная длина образа: заголовок, сегменты, checksum, sha256
  uint32_t csPos;         // позиция байта checksum
  bool     hasHash;       // в конце образа добавлен SHA-256
  uint8_t  segs;
  uint8_t  elf[32];       // SHA-256 ELF-файла: уникальный отпечаток сборки
  uint32_t segOff[16];    // начало данных каждого сегмента
  uint32_t segLen[16];
};

static uint32_t fwLe32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

// Разбор заголовка образа ESP32. avail — сколько байт доступно (размер файла / раздела).
static int fwScan(FwReadFn rd, void* ctx, uint32_t avail, FwImg& im) {
  memset(&im, 0, sizeof(im));
  uint8_t h[24];
  if (avail < 64) return FWE_NOT_IMAGE;
  if (!rd(ctx, 0, h, sizeof(h))) return FWE_READ;
  if (h[0] != 0xE9) return (avail >= 0x100000UL) ? FWE_MERGED : FWE_NOT_IMAGE;
  if (h[1] == 0 || h[1] > 16) return FWE_NOT_IMAGE;
  if ((h[12] | (h[13] << 8)) != 0x0000) return FWE_CHIP;          // 0 = ESP32
  im.segs = h[1];
  im.hasHash = (h[23] == 1);

  uint32_t pos = 24;
  for (int i = 0; i < im.segs; i++) {
    uint8_t sh[8];
    if (pos + 8 > avail) return FWE_TRUNC;
    if (!rd(ctx, pos, sh, 8)) return FWE_READ;
    uint32_t dl = fwLe32(sh + 4);
    if (dl > 0x400000UL || pos + 8 + dl > avail) return FWE_TRUNC;
    im.segOff[i] = pos + 8;
    im.segLen[i] = dl;
    pos += 8 + dl;
  }
  im.csPos = pos | 15;                                          // checksum — последний байт 16-байтного блока
  im.len = im.csPos + 1 + (im.hasHash ? 32 : 0);
  if (im.len > avail) return FWE_TRUNC;

  uint8_t ad[4];                                                // описание приложения: сразу за первым сегментом-заголовком
  if (!rd(ctx, 32, ad, 4)) return FWE_READ;
  if (fwLe32(ad) != 0xABCD5432UL) return FWE_NOT_APP;
  if (!rd(ctx, 176, im.elf, 32)) return FWE_READ;
  im.ok = true;
  return FWE_OK;
}

// Полная проверка: XOR-контрольная сумма и SHA-256 (как у загрузчика). prog(done,total) может вернуть false = отмена.
typedef bool (*FwProgFn)(uint32_t done, uint32_t total);

static int fwVerify(FwReadFn rd, void* ctx, const FwImg& im, FwProgFn prog) {
  uint8_t* buf = (uint8_t*)malloc(FW_CHUNK);
  if (!buf) return FWE_READ;
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  uint8_t x = 0xEF;
  int res = FWE_OK;
  uint32_t total = im.csPos + 1, done = 0;
  uint32_t pos = 0;
  int seg = 0;
  unsigned lastDraw = 0;

  while (pos < total && res == FWE_OK) {
    feedLoopWDT();
    // данные сегмента участвуют в XOR, всё остальное — только в SHA
    bool inSeg = false;
    uint32_t regionEnd = total;
    if (seg < im.segs) {
      if (pos < im.segOff[seg]) regionEnd = im.segOff[seg];
      else if (pos < im.segOff[seg] + im.segLen[seg]) { inSeg = true; regionEnd = im.segOff[seg] + im.segLen[seg]; }
      else { seg++; continue; }
    }
    uint32_t n = regionEnd - pos;
    if (n > FW_CHUNK) n = FW_CHUNK;
    if (n == 0) { seg++; continue; }
    if (!rd(ctx, pos, buf, n)) { res = FWE_READ; break; }
    mbedtls_sha256_update(&sha, buf, n);
    if (inSeg) for (uint32_t i = 0; i < n; i++) x ^= buf[i];   // байт checksum в XOR не входит
    pos += n; done += n;
    if (prog && (done - lastDraw >= 65536UL || pos >= total)) {
      lastDraw = done;
      if (!prog(done, total)) { res = FWE_CANCEL; break; }
    }
    yield();
  }

  if (res == FWE_OK) {
    uint8_t cs = 0;
    if (!rd(ctx, im.csPos, &cs, 1)) res = FWE_READ;
    else if (cs != x) res = FWE_SUM;
  }
  if (res == FWE_OK && im.hasHash) {
    uint8_t calc[32], stored[32];
    mbedtls_sha256_finish(&sha, calc);
    if (!rd(ctx, im.csPos + 1, stored, 32)) res = FWE_READ;
    else if (memcmp(calc, stored, 32) != 0) res = FWE_SHA;
  }
  mbedtls_sha256_free(&sha);
  free(buf);
  return res;
}

// ---------- слоты прошивки ----------
static const esp_partition_t* fwRunning() { return esp_ota_get_running_partition(); }

// неактивный слот, или NULL, если он один (старая таблица разделов huge_app)
static const esp_partition_t* fwOther() {
  const esp_partition_t* run = fwRunning();
  const esp_partition_t* o = esp_ota_get_next_update_partition(NULL);
  if (!run || !o || o == run || o->address == run->address) return NULL;
  return o;
}

static int fwSlotIdx(const esp_partition_t* p) {            // 0 = ota_0 (A), 1 = ota_1 (B)
  if (!p) return -1;
  return (p->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_1) ? 1 : 0;
}

// ---------- метаданные: что лежит в слотах (имя запоминаем при установке) ----------
static Preferences fwPrefs;
static bool fwPrefsOpen = false;
static void fwPrefsBegin() { if (!fwPrefsOpen) { fwPrefs.begin("fwmeta", false); fwPrefsOpen = true; } }

static void fwSetName(int slot, const char* name) {
  if (slot < 0 || slot > 1) return;
  fwPrefsBegin();
  char key[4] = { 'n', (char)('0' + slot), 0 };
  char cut[FW_FNAME_LEN];
  strncpy(cut, name, sizeof(cut) - 1); cut[sizeof(cut) - 1] = 0;
  if (fwPrefs.getString(key, "") != String(cut)) fwPrefs.putString(key, cut);
}
static String fwGetName(int slot) {
  if (slot < 0 || slot > 1) return String("");
  fwPrefsBegin();
  char key[4] = { 'n', (char)('0' + slot), 0 };
  return fwPrefs.getString(key, "");
}

// ---------- откат: «непроверенная» прошивка подтверждается после нескольких секунд работы ----------
// Прошивка, поставленная через OTA, при первой загрузке имеет статус PENDING_VERIFY. Если она
// перезагрузится, не подтвердив себя, загрузчик вернёт прошивку из соседнего слота.
// Подтверждаем не сразу, а когда loop() уже поработал (см. fwTick); verifyRollbackLater()
// говорит ядру Arduino не подтверждать автоматически.
extern "C" bool verifyRollbackLater() { return true; }

static bool fwValidated = false;

static void fwMarkValid() {
  const esp_partition_t* run = fwRunning();
  esp_ota_img_states_t st;
  if (run && esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY)
    esp_ota_mark_app_valid_cancel_rollback();
  fwValidated = true;
}

// Вызывать из setup(): записывает, какая прошивка работает в текущем слоте.
static void fwBoot() {
  fwSetName(fwSlotIdx(fwRunning()), FW_NAME_SELF);
}

// Вызывать из loop(): подтверждает прошивку через 4 с стабильной работы.
static void fwTick() {
  if (fwValidated) return;
  if (millis() > 4000) fwMarkValid();
}

// ============================================================
// Экран
// ============================================================
enum { FWP_MENU = 0, FWP_LIST, FWP_CHECK, FWP_CONFIRM, FWP_WORK, FWP_DONE, FWP_INFO, FWP_SWITCH };

static int  fwPhase = FWP_MENU;
static int  fwMenuSel = 0;
static bool fwDirty = true;
static bool fwEmbedded = false;         // запущено из проводника (возврат в его список)

struct FwFile { char name[FW_FNAME_LEN]; uint32_t size; };
static FwFile* fwFiles = NULL;
static int  fwFileCount = 0, fwSel = 0, fwTop = 0;
static char fwPath[FM_PATH_LEN];        // реальный путь выбранного файла на SD
static char fwShortName[FW_FNAME_LEN];
static uint32_t fwFileSize = 0;
static FwImg fwImg;
static int  fwErr = FWE_OK;
static bool fwSame = false;             // файл совпадает с работающей прошивкой
static const char* fwWorkTitle = "";
static bool fwDoneOk = false;
static const esp_partition_t* fwDoneSlot = NULL;
static FwImg fwOtherImg;
static int  fwOtherErr = FWE_EMPTY;

#define FW_MENU_N 4
#define FW_LIST_ROWS 8



static void fwFreeList() {
  if (fwFiles) { free(fwFiles); fwFiles = NULL; }
  fwFileCount = 0;
}

static void fwLeave() {
  fwFreeList();
  if (fwEmbedded) { fwEmbedded = false; fmPhase = FM_LIST; fmDirty = true; return; }
  fwPhase = FWP_MENU; fwDirty = true;
  changeState(SETTINGS_MENU);
}

// Выход из экрана FIRMWARE (changeState вызывает при уходе из состояния)
static void fwExit() {
  fwFreeList();
  fmSdUnmount();
}

void initFwMenu() {
  fwEmbedded = false;
  fwPhase = FWP_MENU; fwMenuSel = 0; fwDirty = true;
}

// ---------- общие куски отрисовки ----------
static void fwBarScreen(const char* title, const char* line1, uint32_t done, uint32_t total, const char* foot) {
  fmBegin();
  fmHeader(title);
  if (line1 && line1[0]) { char t[FM_COLS * 4 + 1]; fmTailText(t, line1, FM_COLS - 2); fmInk = uiP.fg; fmPrintAt(UI_PAD, UI_BODY_Y + 14, t); }
  const float frac = total > 0 ? (float)((double)done / (double)total) : 0.0f;
  uiBar(UI_PAD, UI_BODY_Y + 44, UI_W - 2 * UI_PAD, 16, frac, uiP.accent, uiP.panelHi);
  char sz[12], tt[12], ln[48];
  fmFmtSize(sz, sizeof(sz), done);
  fmFmtSize(tt, sizeof(tt), total);
  snprintf(ln, sizeof(ln), "%s / %s  %d%%", sz, tt, total ? (int)((uint64_t)done * 100 / total) : 0);
  uiTextC(UI_W / 2, UI_BODY_Y + 72, ln, uiP.dim);
  uiFooter(foot && foot[0] ? foot : "");
  display.display();
}

static bool fwCancelPressed() {
  return digitalRead(PIN_BTN_BACK) == LOW;
}

// колбэк проверки: рисует прогресс, BACK — отмена
static bool fwVerifyProg(uint32_t done, uint32_t total) {
  fwBarScreen(fwWorkTitle, fwShortName, done, total, "BACK: CANCEL");
  return !fwCancelPressed();
}

// ---------- сканирование папки /firmware ----------
static void fwScanDir() {
  fwFreeList();
  fwFiles = (FwFile*)malloc(sizeof(FwFile) * FW_MAX_FILES);
  if (!fwFiles) return;
  if (!fmSdMounted && !fmSdMount()) return;
  if (!SD.exists(FW_DIR)) SD.mkdir(FW_DIR);
  File d = SD.open(FW_DIR);
  if (!d || !d.isDirectory()) { if (d) d.close(); return; }
  File f = d.openNextFile();
  while (f && fwFileCount < FW_MAX_FILES) {
    if (!f.isDirectory()) {
      const char* nm = f.name();
      const char* b = strrchr(nm, '/');
      if (b) nm = b + 1;
      if (fmEndsWithNoCase(nm, ".bin") && strlen(nm) < FW_FNAME_LEN) {
        FwFile& e = fwFiles[fwFileCount++];
        strcpy(e.name, nm);
        e.size = (uint32_t)f.size();
      }
    }
    f.close();
    f = d.openNextFile();
  }
  if (f) f.close();
  d.close();
  for (int i = 1; i < fwFileCount; i++) {                      // сортировка по имени
    FwFile t = fwFiles[i];
    int j = i - 1;
    while (j >= 0 && strcasecmp(fwFiles[j].name, t.name) > 0) { fwFiles[j + 1] = fwFiles[j]; j--; }
    fwFiles[j + 1] = t;
  }
}

// ---------- проверка выбранного файла ----------
static void fwCheckFile() {
  fwErr = FWE_OK; fwSame = false;
  const esp_partition_t* o = fwOther();
  if (!o) { fwErr = FWE_NO_SLOT; return; }
  if (!fmSdMounted && !fmSdMount()) { fwErr = FWE_READ; return; }
  File f = SD.open(fwPath, "r");
  if (!f || f.isDirectory()) { if (f) f.close(); fwErr = FWE_READ; return; }
  fwFileSize = (uint32_t)f.size();
  fwErr = fwScan(fwFileRd, &f, fwFileSize, fwImg);
  if (fwErr == FWE_OK && fwImg.len > o->size) fwErr = FWE_BIG;
  if (fwErr == FWE_OK) {
    fwWorkTitle = "CHECKING FILE";
    fwVerifyProg(0, fwImg.len);
    fwErr = fwVerify(fwFileRd, &f, fwImg, fwVerifyProg);
  }
  f.close();
  if (fwErr == FWE_OK) {                                       // тот же образ, что уже работает?
    FwImg cur;
    const esp_partition_t* run = fwRunning();
    if (run && fwScan(fwPartRd, (void*)run, run->size, cur) == FWE_OK && memcmp(cur.elf, fwImg.elf, 32) == 0) fwSame = true;
  }
}

static void fwSetPathFromReal(const char* real) {
  strncpy(fwPath, real, sizeof(fwPath) - 1);
  fwPath[sizeof(fwPath) - 1] = 0;
  const char* b = strrchr(fwPath, '/');
  strncpy(fwShortName, b ? b + 1 : fwPath, sizeof(fwShortName) - 1);
  fwShortName[sizeof(fwShortName) - 1] = 0;
}

// ---------- вызов из проводника: SELECT на файле .bin ----------
static bool fwLooksLikeApp(const char* vpath) {
  File f = fmFsOpen(vpath, "r");
  if (!f || f.isDirectory()) { if (f) f.close(); return false; }
  uint32_t sz = (uint32_t)f.size();
  bool ok = false;
  if (sz >= 64 * 1024UL) {
    uint8_t h[36];
    if (f.read(h, sizeof(h)) == (int)sizeof(h)) ok = (h[0] == 0xE9 && fwLe32(h + 32) == 0xABCD5432UL);
  }
  f.close();
  return ok;
}

static void fwOpenFromFM(const char* vpath) {
  char real[FM_PATH_LEN];
  if (!fmFsReal(vpath, real, sizeof(real))) { fmSetMsg("OPEN FAILED"); return; }
  fwEmbedded = true;
  fwSetPathFromReal(real);
  fwWorkTitle = "CHECKING FILE";
  fwCheckFile();
  fwPhase = FWP_CONFIRM; fwDirty = true;
  fmPhase = FM_FW; fmDirty = true;
}

// ---------- установка ----------
static void fwInstall() {
  fwMarkValid();                                               // иначе esp_ota_begin откажет (PENDING_VERIFY)
  const esp_partition_t* o = fwOther();
  fwDoneOk = false; fwDoneSlot = NULL; fwErr = FWE_OK;
  if (!o) { fwErr = FWE_NO_SLOT; fwPhase = FWP_DONE; fwDirty = true; return; }
  File f = SD.open(fwPath, "r");
  if (!f) { fwErr = FWE_READ; fwPhase = FWP_DONE; fwDirty = true; return; }
  uint8_t* buf = (uint8_t*)malloc(FW_CHUNK);
  if (!buf) { f.close(); fwErr = FWE_READ; fwPhase = FWP_DONE; fwDirty = true; return; }

  esp_ota_handle_t h = 0;
  if (esp_ota_begin(o, OTA_WITH_SEQUENTIAL_WRITES, &h) != ESP_OK) {
    free(buf); f.close(); fwErr = FWE_READ; fwPhase = FWP_DONE; fwDirty = true; return;
  }
  fwWorkTitle = "INSTALLING";
  fwPhase = FWP_WORK;
  uint32_t pos = 0, lastDraw = 0;
  fwBarScreen("INSTALLING", fwShortName, 0, fwImg.len, "DO NOT POWER OFF!");
  while (pos < fwImg.len) {
    feedLoopWDT();
    uint32_t n = fwImg.len - pos;
    if (n > FW_CHUNK) n = FW_CHUNK;
    if (!fwFileRd(&f, pos, buf, n) || esp_ota_write(h, buf, n) != ESP_OK) { fwErr = FWE_READ; break; }
    pos += n;
    if (pos - lastDraw >= 32768UL || pos >= fwImg.len) {
      lastDraw = pos;
      fwBarScreen("INSTALLING", fwShortName, pos, fwImg.len, "DO NOT POWER OFF!");
    }
    yield();
  }
  f.close();
  free(buf);
  if (fwErr != FWE_OK) { esp_ota_abort(h); fwPhase = FWP_DONE; fwDirty = true; return; }
  if (esp_ota_end(h) != ESP_OK) { fwErr = FWE_SHA; fwPhase = FWP_DONE; fwDirty = true; return; }

  fwSetName(fwSlotIdx(o), fwShortName);
  fwDoneOk = true; fwDoneSlot = o;
  fwPhase = FWP_DONE; fwDirty = true;
}

// ---------- резервная копия работающей прошивки на SD ----------
static void fwBackup() {
  const esp_partition_t* run = fwRunning();
  fwFreeList();
  fwDoneOk = false; fwErr = FWE_OK; fwDoneSlot = NULL;
  fwWorkTitle = "BACKUP";
  FwImg im;
  int e = run ? fwScan(fwPartRd, (void*)run, run->size, im) : FWE_EMPTY;
  if (e != FWE_OK) { fwErr = e; fwPhase = FWP_DONE; fwDirty = true; return; }
  if (!fmSdMounted && !fmSdMount()) { fwErr = FWE_READ; fwPhase = FWP_DONE; fwDirty = true; return; }
  if (!SD.exists(FW_DIR)) SD.mkdir(FW_DIR);

  char name[FW_FNAME_LEN];                                     // backup_A.bin, backup_A_1.bin ...
  char path[FM_PATH_LEN];
  const char slotCh = fwSlotIdx(run) ? 'B' : 'A';
  for (int n = 0; n < 100; n++) {
    if (n == 0) snprintf(name, sizeof(name), "backup_%c.bin", slotCh);
    else        snprintf(name, sizeof(name), "backup_%c_%d.bin", slotCh, n);
    snprintf(path, sizeof(path), FW_DIR "/%s", name);
    if (!SD.exists(path)) break;
  }
  strncpy(fwShortName, name, sizeof(fwShortName) - 1); fwShortName[sizeof(fwShortName) - 1] = 0;

  File out = SD.open(path, FILE_WRITE);
  uint8_t* buf = (uint8_t*)malloc(FW_CHUNK);
  if (!out || !buf) { if (out) out.close(); if (buf) free(buf); fwErr = FWE_READ; fwPhase = FWP_DONE; fwDirty = true; return; }
  uint32_t pos = 0, lastDraw = 0;
  fwPhase = FWP_WORK;
  fwBarScreen("BACKUP", fwShortName, 0, im.len, "");
  while (pos < im.len) {
    feedLoopWDT();
    uint32_t n = im.len - pos;
    if (n > FW_CHUNK) n = FW_CHUNK;
    if (!fwPartRd((void*)run, pos, buf, n) || out.write(buf, n) != n) { fwErr = FWE_READ; break; }
    pos += n;
    if (pos - lastDraw >= 65536UL || pos >= im.len) { lastDraw = pos; fwBarScreen("BACKUP", fwShortName, pos, im.len, ""); }
    yield();
  }
  out.close();
  free(buf);
  if (fwErr != FWE_OK) { SD.remove(path); fwPhase = FWP_DONE; fwDirty = true; return; }
  fwDoneOk = true; fwDoneSlot = NULL;
  fwPhase = FWP_DONE; fwDirty = true;
}

// ---------- переключение на прошивку во втором слоте ----------
static void fwPrepareSwitch() {
  fwOtherErr = FWE_NO_SLOT;
  const esp_partition_t* o = fwOther();
  if (!o) return;
  fwOtherErr = fwScan(fwPartRd, (void*)o, o->size, fwOtherImg);
  if (fwOtherErr == FWE_NOT_IMAGE || fwOtherErr == FWE_MERGED) fwOtherErr = FWE_EMPTY;
  if (fwOtherErr == FWE_OK) {
    fwWorkTitle = "CHECKING SLOT";
    fwShortName[0] = 0;
    fwOtherErr = fwVerify(fwPartRd, (void*)o, fwOtherImg, fwVerifyProg);
  }
}

static void fwDoSwitch() {
  const esp_partition_t* o = fwOther();
  if (!o || fwOtherErr != FWE_OK) return;
  fwMarkValid();
  if (esp_ota_set_boot_partition(o) == ESP_OK) {
    fmBegin(); fmHeader("FIRMWARE");
    uiText2C(UI_W / 2, UI_BODY_Y + 50, "REBOOTING...", uiP.fg);
    display.display();
    delay(600);
    ESP.restart();
  }
  fwErr = FWE_READ; fwDoneOk = false; fwPhase = FWP_DONE; fwDirty = true;
}

// ============================================================
// Отрисовка экранов
// ============================================================
static void fwDrawMenu() {
  fmBegin();
  fmHeader("FIRMWARE");
  static const char* items[FW_MENU_N] = { "INSTALL FROM SD", "BACKUP CURRENT", "SWITCH FIRMWARE", "SLOT INFO" };
  for (int i = 0; i < FW_MENU_N; i++) uiRow(UI_BODY_Y + 4 + i * 22, i == fwMenuSel, items[i], NULL, uiP.dim);
  char st[40];
  String nm = fwGetName(fwSlotIdx(fwRunning()));
  snprintf(st, sizeof(st), "%s %s %.12s", "RUNNING:", fwSlotIdx(fwRunning()) ? "B" : "A", nm.c_str());
  uiFooter(st);
  display.display();
}

static void fwDrawList() {
  fmBegin();
  fmHeader("SELECT FIRMWARE");
  if (!fmSdMounted) {
    uiMessage("NO SD CARD", "", uiP.bad);
  } else if (fwFileCount == 0) {
    uiMessage("NO .BIN IN /firmware", "OR OPEN .BIN IN FILES", uiP.warn);
  } else {
    const int rows = FW_LIST_ROWS;
    for (int row = 0; row < rows; row++) {
      int i = fwTop + row;
      if (i >= fwFileCount) break;
      char nm[FW_FNAME_LEN];
      strncpy(nm, fwFiles[i].name, sizeof(nm) - 1); nm[sizeof(nm) - 1] = 0;
      if (fmU8Len(nm) > 36) { char* cut = (char*)fmU8Skip(nm, 35); cut[0] = '~'; cut[1] = 0; }
      char sz[10]; fmFmtSize(sz, sizeof(sz), fwFiles[i].size);
      uiRow(UI_BODY_Y + 2 + row * UI_ROW_H, i == fwSel, nm, sz, uiP.accent2);
    }
    if (fwFileCount > rows) uiScrollbar(UI_W - 8, UI_BODY_Y + 2, rows * UI_ROW_H - 2, fwFileCount, fwSel, uiP.accent, uiP.panelHi);
  }
  uiFooter(fwFileCount > 0 ? "OK: SELECT   BACK: MENU" : "BACK: MENU");
  display.display();
}

static void fwDrawConfirm() {
  fmBegin();
  fmHeader("INSTALL FIRMWARE");
  char tmp[FM_COLS * 4 + 1];
  fmTailText(tmp, fwShortName, FM_COLS - 2);
  fmInk = uiP.fg;
  fmPrintAt(UI_PAD, UI_BODY_Y + 6, tmp);

  const esp_partition_t* o = fwOther();
  char sz[10];
  fmFmtSize(sz, sizeof(sz), fwFileSize);
  char ln[40];
  snprintf(ln, sizeof(ln), trs("SIZE: %s   SLOT: %s"), sz, o ? (fwSlotIdx(o) ? "B" : "A") : "?");
  uiText(UI_PAD, UI_BODY_Y + 26, ln, uiP.dim);

  if (fwErr == FWE_OK) {
    char id[24];
    snprintf(id, sizeof(id), "ID: %02X%02X%02X%02X", fwImg.elf[0], fwImg.elf[1], fwImg.elf[2], fwImg.elf[3]);
    uiText(UI_PAD, UI_BODY_Y + 44, id, uiP.dim);
    display.fillRoundRect(UI_PAD, UI_BODY_Y + 66, UI_W - 2 * UI_PAD, 26, 7, uiP.panel);
    display.drawRoundRect(UI_PAD, UI_BODY_Y + 66, UI_W - 2 * UI_PAD, 26, 7, fwSame ? uiP.warn : uiP.ok);
    uiText2C(UI_W / 2, UI_BODY_Y + 71, fwSame ? "SAME AS CURRENT FW" : "IMAGE CHECK: OK", fwSame ? uiP.warn : uiP.ok);
    uiFooter("OK: INSTALL   BACK: CANCEL");
  } else {
    display.fillRoundRect(UI_PAD, UI_BODY_Y + 60, UI_W - 2 * UI_PAD, 28, 7, uiP.panel);
    display.drawRoundRect(UI_PAD, UI_BODY_Y + 60, UI_W - 2 * UI_PAD, 28, 7, uiP.bad);
    uiTextC(UI_W / 2, UI_BODY_Y + 70, fwErrText(fwErr), uiP.bad);
    uiFooter("BACK: CANCEL");
  }
  display.display();
}

static void fwDrawDone() {
  fmBegin();
  fmHeader("FIRMWARE");
  const bool good = fwDoneOk;
  const int ry = UI_BODY_Y + 26;
  display.fillCircle(UI_W / 2, ry, 20, good ? uiP.ok : uiP.bad);
  if (good) { for (int d = 0; d < 4; d++) { display.drawLine(UI_W / 2 - 10, ry + d, UI_W / 2 - 3, ry + 7 + d, uiP.bg); display.drawLine(UI_W / 2 - 3, ry + 7 + d, UI_W / 2 + 10, ry - 7 + d, uiP.bg); } }
  else { for (int d = 0; d < 4; d++) { display.drawLine(UI_W / 2 - 8 + d, ry - 8, UI_W / 2 + 8 + d, ry + 8, uiP.bg); display.drawLine(UI_W / 2 + 8 + d, ry - 8, UI_W / 2 - 8 + d, ry + 8, uiP.bg); } }
  if (fwDoneOk && fwDoneSlot) {
    uiText2C(UI_W / 2, UI_BODY_Y + 62, "INSTALLED OK!", uiP.fg);
    uiTextC(UI_W / 2, UI_BODY_Y + 88, "REBOOT TO RUN IT", uiP.dim);
    uiFooter("OK: REBOOT NOW   BACK: LATER");
  } else if (fwDoneOk) {
    uiText2C(UI_W / 2, UI_BODY_Y + 58, "BACKUP SAVED:", uiP.fg);
    char t[FM_COLS * 4 + 1]; fmTailText(t, fwShortName, FM_COLS - 2);
    uiTextC(UI_W / 2, UI_BODY_Y + 84, t, uiP.accent2);
    uiTextC(UI_W / 2, UI_BODY_Y + 98, "IN /firmware", uiP.dim);
    uiFooter("BACK: MENU");
  } else {
    uiText2C(UI_W / 2, UI_BODY_Y + 58, "FAILED:", uiP.fg);
    uiTextC(UI_W / 2, UI_BODY_Y + 84, fwErrText(fwErr), uiP.bad);
    uiTextC(UI_W / 2, UI_BODY_Y + 98, "OLD FIRMWARE IS SAFE", uiP.dim);
    uiFooter("BACK: MENU");
  }
  display.display();
}

// Карточка слота: y — верх карточки (высота 56)
static void fwDrawSlotLine(int y, const esp_partition_t* p, bool running, bool bootNext) {
  display.fillRoundRect(UI_PAD, y, UI_W - 2 * UI_PAD, 56, 8, uiP.panel);
  if (!p) { display.drawRoundRect(UI_PAD, y, UI_W - 2 * UI_PAD, 56, 8, uiP.line); uiText(UI_PAD + 12, y + 24, "-", uiP.dim); return; }
  FwImg im;
  int e = fwScan(fwPartRd, (void*)p, p->size, im);
  display.drawRoundRect(UI_PAD, y, UI_W - 2 * UI_PAD, 56, 8, running ? uiP.accent : uiP.line);
  char head[32];
  snprintf(head, sizeof(head), "%s: %s%s", fwSlotIdx(p) ? "B" : "A",
           running ? "RUNNING" : (e == FWE_OK ? "READY" : "EMPTY"), (bootNext && !running) ? " NEXT" : "");
  uiText2(UI_PAD + 12, y + 6, head, running ? uiP.accent : (e == FWE_OK ? uiP.ok : uiP.dim));
  if (e == FWE_OK) {
    String nm = fwGetName(fwSlotIdx(p));
    char nb[26];
    snprintf(nb, sizeof(nb), "%.24s", nm.length() ? nm.c_str() : "(UNKNOWN)");
    uiText(UI_PAD + 12, y + 28, nb, uiP.fg);
    char sz[10]; fmFmtSize(sz, sizeof(sz), im.len);
    char l2[32];
    snprintf(l2, sizeof(l2), "%s  ID:%02X%02X%02X%02X", sz, im.elf[0], im.elf[1], im.elf[2], im.elf[3]);
    uiText(UI_PAD + 12, y + 41, l2, uiP.dim);
  }
}

static void fwDrawInfo() {
  fmBegin();
  fmHeader("SLOT INFO");
  const esp_partition_t* run = fwRunning();
  const esp_partition_t* boot = esp_ota_get_boot_partition();
  const esp_partition_t* o = fwOther();
  const esp_partition_t* a = (fwSlotIdx(run) == 0) ? run : o;
  const esp_partition_t* b = (fwSlotIdx(run) == 1) ? run : o;
  if (!o) {
    uiMessage("ONLY ONE FW SLOT", "FLASH WITH partitions.csv", uiP.warn);
  } else {
    fwDrawSlotLine(UI_BODY_Y + 4, a, a == run, a == boot);
    fwDrawSlotLine(UI_BODY_Y + 68, b, b == run, b == boot);
  }
  uiFooter("BACK");
  display.display();
}

static void fwDrawSwitch() {
  fmBegin();
  fmHeader("SWITCH FIRMWARE");
  const esp_partition_t* o = fwOther();
  if (fwOtherErr == FWE_OK && o) {
    char ln[32];
    snprintf(ln, sizeof(ln), trs("OTHER SLOT: %s"), fwSlotIdx(o) ? "B" : "A");
    uiText(UI_PAD, UI_BODY_Y + 8, ln, uiP.dim);
    String nm = fwGetName(fwSlotIdx(o));
    char nb[26];
    snprintf(nb, sizeof(nb), "%.24s", nm.length() ? nm.c_str() : "(UNKNOWN)");
    display.fillRoundRect(UI_PAD, UI_BODY_Y + 30, UI_W - 2 * UI_PAD, 28, 8, uiP.panel);
    display.drawRoundRect(UI_PAD, UI_BODY_Y + 30, UI_W - 2 * UI_PAD, 28, 8, uiP.accent);
    uiText2C(UI_W / 2, UI_BODY_Y + 36, nb, uiP.fg);
    char id[24];
    snprintf(id, sizeof(id), "ID: %02X%02X%02X%02X", fwOtherImg.elf[0], fwOtherImg.elf[1], fwOtherImg.elf[2], fwOtherImg.elf[3]);
    uiTextC(UI_W / 2, UI_BODY_Y + 76, id, uiP.dim);
    uiFooter("OK: BOOT IT   BACK: CANCEL");
  } else {
    uiMessage(fwErrText(fwOtherErr), "", uiP.warn);
    uiFooter("BACK: MENU");
  }
  display.display();
}

// ============================================================
// Обработка кнопок
// ============================================================
static void fwRunMenu() {
  unsigned long now = millis();
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (fmBtn(PIN_BTN_UP))        { lastButtonPress = now; fwMenuSel = (fwMenuSel + FW_MENU_N - 1) % FW_MENU_N; fwDirty = true; }
    else if (fmBtn(PIN_BTN_DOWN)) { lastButtonPress = now; fwMenuSel = (fwMenuSel + 1) % FW_MENU_N; fwDirty = true; }
    else if (fmBtn(PIN_BTN_BACK) || fmBtn(PIN_BTN_LEFT)) { lastButtonPress = now; fwLeave(); return; }
    else if (fmBtn(PIN_BTN_OK) || fmBtn(PIN_BTN_RIGHT)) {
      lastButtonPress = now;
      switch (fwMenuSel) {
        case 0:
          if (!fwOther()) { fwErr = FWE_NO_SLOT; fwDoneOk = false; fwDoneSlot = NULL; fwPhase = FWP_DONE; break; }
          fwScanDir(); fwSel = 0; fwTop = 0; fwPhase = FWP_LIST; break;
        case 1: fwBackup(); break;
        case 2: fwPrepareSwitch(); fwPhase = FWP_SWITCH; break;
        case 3: fwPhase = FWP_INFO; break;
      }
      fwDirty = true;
    }
  }
  if (fwDirty && fwPhase == FWP_MENU) { fwDirty = false; fwDrawMenu(); }
}

static void fwRunList() {
  unsigned long now = millis();
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (fmBtn(PIN_BTN_UP) && fwFileCount > 0) {
      lastButtonPress = now; fwSel = (fwSel + fwFileCount - 1) % fwFileCount; fwDirty = true;
    } else if (fmBtn(PIN_BTN_DOWN) && fwFileCount > 0) {
      lastButtonPress = now; fwSel = (fwSel + 1) % fwFileCount; fwDirty = true;
    } else if (fmBtn(PIN_BTN_BACK) || fmBtn(PIN_BTN_LEFT)) {
      lastButtonPress = now; fwFreeList(); fwPhase = FWP_MENU; fwDirty = true; return;
    } else if (fmBtn(PIN_BTN_OK) && fwFileCount > 0) {
      lastButtonPress = now;
      char real[FM_PATH_LEN];
      snprintf(real, sizeof(real), FW_DIR "/%s", fwFiles[fwSel].name);
      fwSetPathFromReal(real);
      fwWorkTitle = "CHECKING FILE";
      fwCheckFile();
      fwPhase = FWP_CONFIRM; fwDirty = true;
      return;
    }
    if (fwSel < fwTop) fwTop = fwSel;
    if (fwSel >= fwTop + FW_LIST_ROWS) fwTop = fwSel - FW_LIST_ROWS + 1;
  }
  if (fwDirty && fwPhase == FWP_LIST) { fwDirty = false; fwDrawList(); }
}

static void fwRunConfirm() {
  unsigned long now = millis();
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (fmBtn(PIN_BTN_BACK) || fmBtn(PIN_BTN_LEFT)) {
      lastButtonPress = now;
      if (fwEmbedded) { fwLeave(); return; }
      fwPhase = FWP_LIST; fwDirty = true; return;
    } else if (fmBtn(PIN_BTN_OK) && fwErr == FWE_OK) {
      lastButtonPress = now;
      fwInstall();
      return;
    }
  }
  if (fwDirty && fwPhase == FWP_CONFIRM) { fwDirty = false; fwDrawConfirm(); }
}

static void fwRunDone() {
  unsigned long now = millis();
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (fmBtn(PIN_BTN_OK) && fwDoneOk && fwDoneSlot) {
      lastButtonPress = now;
      if (esp_ota_set_boot_partition(fwDoneSlot) == ESP_OK) {
        fmBegin(); fmHeader("FIRMWARE");
        uiText2C(UI_W / 2, UI_BODY_Y + 50, "REBOOTING...", uiP.fg);
        display.display();
        delay(600);
        ESP.restart();
      }
      fwErr = FWE_READ; fwDoneOk = false; fwDirty = true;
    } else if (fmBtn(PIN_BTN_BACK) || fmBtn(PIN_BTN_LEFT) || fmBtn(PIN_BTN_OK)) {
      lastButtonPress = now;
      if (fwEmbedded) { fwLeave(); return; }
      fwPhase = FWP_MENU; fwDirty = true; return;
    }
  }
  if (fwDirty && fwPhase == FWP_DONE) { fwDirty = false; fwDrawDone(); }
}

static void fwRunInfo() {
  unsigned long now = millis();
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (fmBtn(PIN_BTN_BACK) || fmBtn(PIN_BTN_LEFT) || fmBtn(PIN_BTN_OK)) {
      lastButtonPress = now; fwPhase = FWP_MENU; fwDirty = true; return;
    }
  }
  if (fwDirty && fwPhase == FWP_INFO) { fwDirty = false; fwDrawInfo(); }
}

static void fwRunSwitch() {
  unsigned long now = millis();
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (fmBtn(PIN_BTN_BACK) || fmBtn(PIN_BTN_LEFT)) {
      lastButtonPress = now; fwPhase = FWP_MENU; fwDirty = true; return;
    } else if (fmBtn(PIN_BTN_OK) && fwOtherErr == FWE_OK) {
      lastButtonPress = now; fwDoSwitch(); return;
    }
  }
  if (fwDirty && fwPhase == FWP_SWITCH) { fwDirty = false; fwDrawSwitch(); }
}

// Единая точка входа: состояние FW_UPDATE и фаза FM_FW в проводнике вызывают её.
static void fwRun() {
  switch (fwPhase) {
    case FWP_LIST:    fwRunList();    break;
    case FWP_CONFIRM: fwRunConfirm(); break;
    case FWP_DONE:    fwRunDone();    break;
    case FWP_INFO:    fwRunInfo();    break;
    case FWP_SWITCH:  fwRunSwitch();  break;
    default:          fwRunMenu();    break;
  }
}

void runFirmware() { fwRun(); }

#endif
