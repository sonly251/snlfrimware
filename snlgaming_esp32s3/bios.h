#ifndef _snl_bios_h
#define _snl_bios_h
// ============================================================================
//  SNL BIOS SETUP UTILITY  (в стиле AMI BIOS 2.51: синий фон, вкладки Main / Advanced / Power / Boot / Exit)
//
//  Вход: во время загрузки (логотип) нажать BACK три раза.
//  Управление:  UP/DOWN — пункт,  LEFT/RIGHT — изменить значение (или сменить вкладку, если пункт не редактируется),
//               OK — войти в подменю / выполнить / сменить поле времени и даты,  BACK — назад / выход.
//               UP на первом пункте — фокус на строку вкладок (там LEFT/RIGHT переключают вкладки).
//  Все изменения хранятся в рабочей копии и применяются только по "Exit Saving Changes" (как в настоящем BIOS).
//  Advanced -> Memory -> Records: сброс рекордов игр по одному (OK на игре -> подтверждение). Сброс выполняется сразу, не через Save.
// ============================================================================
#include <esp_system.h>
#include <sys/time.h>

// ---- EEPROM (размер 64 байта, занято 0..32) ----
#define EE_BIOS_SIG   40     // подпись: 0xB5 — настройки BIOS уже записывались
#define EE_BIOS_CPU   41     // 0 = 80, 1 = 160, 2 = 240 МГц
#define EE_BIOS_WDT   42     // сторожевой таймер loop(): 1 = включён
#define EE_BIOS_WEB   43     // веб-пульт стартует при включении
#define EE_BIOS_LOGO  44     // показывать логотип при загрузке
#define EE_BIOS_BDEV  45     // 0 Main Menu, 1 Games, 2 Utilities, 3 Settings
#define BIOS_SIG_VAL  0xB5
#define BIOS_VER      SNL_FW_VERSION

void saveTheme();
void saveSettings();
void initFwMenu();
void initBootLogoMenu();
void startSavedWifi();
void freeBootLogoColor();
static void applyBrightnessLevel(uint8_t lvl);
extern int tetrisHighScore;      // объявлен ниже bios.h в основном скетче

// ---------------------------------------------------------------- палитра AMI
#define BIOS_BG     C565(0, 0, 170)
#define BIOS_BAR    C565(0, 0, 110)
#define BIOS_TXT    C565(176, 176, 255)
#define BIOS_HI     C565(255, 255, 255)
#define BIOS_SEL    C565(176, 176, 255)
#define BIOS_SELTXT C565(0, 0, 130)
#define BIOS_DIM    C565(110, 110, 210)
#define BIOS_YEL    C565(255, 255, 85)
#define BIOS_BOX    C565(190, 190, 190)

// ---------------------------------------------------------------- значения
enum { BV_LANG, BV_TZ, BV_CPU, BV_WDT, BV_WEB, BV_BRIGHT, BV_THEME, BV_SHADE, BV_DARK, BV_MENU, BV_IDLE,
       BV_SFX, BV_MUSIC, BV_MP3MODE, BV_BMUSIC, BV_BSPEED, BV_LOGO, BV_BDEV, BV_N };

struct BiosVal { const char* const* names; int8_t mn, mx; const char* sfx; int8_t def; };

static const char* const BN_ENDIS[]  = { "Disabled", "Enabled" };
static const char* const BN_LANG[]   = { "English", "Russian" };
static const char* const BN_CPU[]    = { "80 MHz", "160 MHz", "240 MHz" };
static const char* const BN_THEME[]  = { "Green", "Blue", "Red", "Orange", "Purple", "Cyan", "Pink", "Gray",
                                         "Yellow", "Lime", "Mint", "Sky", "Indigo", "Violet", "Rose", "Coral" };
static const char* const BN_SHADE[]  = { "Standard", "Soft", "Vivid", "Deep", "Warm", "Cool" };
static const char* const BN_DARK[]   = { "Dark", "Light" };
static const char* const BN_MENU[]   = { "Grid", "Carousel", "List", "Side", "Windows 95" };
static const char* const BN_IDLE[]   = { "Disabled", "15 sec", "30 sec", "1 min", "2 min", "5 min" };
static const uint8_t     BIOS_IDLE_UNITS[] = { 0, 3, 6, 12, 24, 60 };   // шаги по 5 с (как EE_IDLE)
static const char* const BN_MP3[]    = { "All", "One", "Random" };
static const char* const BN_BDEV[]   = { "Main Menu", "Games", "Utilities", "Settings" };

static const BiosVal BIOS_VALS[BV_N] = {
  /* LANG   */ { BN_LANG,  0, 1, nullptr, 0 },
  /* TZ     */ { CLOCK_CITY_NAMES, 0, CLOCK_CITY_COUNT - 1, nullptr, 0 },
  /* CPU    */ { BN_CPU,   0, 2, nullptr, 2 },
  /* WDT    */ { BN_ENDIS, 0, 1, nullptr, 1 },
  /* WEB    */ { BN_ENDIS, 0, 1, nullptr, 0 },
  /* BRIGHT */ { nullptr,  1, 10, nullptr, 10 },
  /* THEME  */ { BN_THEME, 0, THEME_COUNT - 1, nullptr, 0 },
  /* SHADE  */ { BN_SHADE, 0, THEME_SHADES - 1, nullptr, 0 },
  /* DARK   */ { BN_DARK,  0, 1, nullptr, 0 },
  /* MENU   */ { BN_MENU,  0, 4, nullptr, 0 },
  /* IDLE   */ { BN_IDLE,  0, 5, nullptr, 1 },
  /* SFX    */ { nullptr,  0, 50, nullptr, 33 },
  /* MUSIC  */ { nullptr,  0, 50, nullptr, 33 },
  /* MP3MODE*/ { BN_MP3,   0, 2, nullptr, 0 },
  /* BMUSIC */ { BN_ENDIS, 0, 1, nullptr, 1 },
  /* BSPEED */ { nullptr,  1, 10, nullptr, 3 },
  /* LOGO   */ { BN_ENDIS, 0, 1, nullptr, 1 },
  /* BDEV   */ { BN_BDEV,  0, 3, nullptr, 0 },
};

static int8_t biosV[BV_N];      // рабочая копия (то, что правит пользователь)
static int8_t biosS[BV_N];      // значения на момент входа / последнего сохранения (для Discard)

// ---------------------------------------------------------------- страницы
enum { BK_VAL, BK_SUB, BK_ACT, BK_INFO, BK_TIME, BK_DATE, BK_REC };
enum { PG_MAIN, PG_ADV, PG_POWER, PG_BOOT, PG_EXIT, PG_SYSINFO, PG_CPU, PG_DISPLAY, PG_AUDIO, PG_PERIPH, PG_MEMORY, PG_RECORDS, PG_PWREC, PG_COUNT };
enum { A_SAVE = 1, A_EXIT, A_DEFAULTS, A_DISCARD, A_REBOOT, A_OFF, A_CMOS, A_SLEEP, A_FW, A_LOGO, A_REC, A_PWREC };
enum { IN_SD, IN_DISP, IN_AUDIO, IN_BIOS, IN_FW, IN_CHIP, IN_CPU, IN_FLASH, IN_PSRAM, IN_HEAP, IN_PFREE, IN_MAC, IN_SDK,
       IN_RESET, IN_UP, IN_TEMP, IN_RES, IN_WIFI, IN_BLE, IN_CORES, IN_SUPPLY, IN_FSPEED, IN_DEVID, IN_PWSTAT };

struct BiosItem { uint8_t kind; const char* label; int8_t arg; const char* help; };
struct BiosPage { const char* title; const BiosItem* items; uint8_t n; };

static const BiosItem PI_MAIN[] = {
  { BK_TIME, "System Time",  0,        "Set the system time" },
  { BK_DATE, "System Date",  0,        "Set the system date" },
  { BK_VAL,  "Time Zone",    BV_TZ,    "City used for local time" },
  { BK_VAL,  "Language",     BV_LANG,  "Interface language" },
  { BK_INFO, "SD Card Slot", IN_SD,    "Storage card status" },
  { BK_INFO, "Display",      IN_DISP,  "Display controller" },
  { BK_INFO, "Audio",        IN_AUDIO, "Audio amplifier" },
  { BK_SUB,  "System Information", PG_SYSINFO, "Hardware information" },
};
static const BiosItem PI_ADV[] = {
  { BK_SUB, "CPU Configuration",     PG_CPU,     "CPU speed and watchdog" },
  { BK_SUB, "Display Configuration", PG_DISPLAY, "Theme and menu style" },
  { BK_SUB, "Audio Configuration",   PG_AUDIO,   "Volume and music" },
  { BK_SUB, "Peripheral Config",     PG_PERIPH,  "Wi-Fi and web remote" },
  { BK_SUB, "Memory",                PG_MEMORY,  "Records and memory info" },
  { BK_SUB, "Password Recovery",     PG_PWREC,   "Reset a forgotten password" },
};
static const BiosItem PI_POWER[] = {
  { BK_VAL,  "Brightness",  BV_BRIGHT, "Backlight level 1-10" },
  { BK_VAL,  "Screensaver", BV_IDLE,   "Idle time before clock" },
  { BK_INFO, "Temperature", IN_TEMP,   "Chip temperature" },
  { BK_INFO, "Power Supply",IN_SUPPLY, "Power source" },
  { BK_ACT,  "Suspend (Sleep)", A_SLEEP, "Deep sleep, wake: OK" },
};
static const BiosItem PI_BOOT[] = {
  { BK_VAL, "1st Boot Dev", BV_BDEV,   "Screen shown after boot" },
  { BK_VAL, "Boot Delay",      BV_BSPEED, "Logo time, 1 = fast" },
  { BK_VAL, "Logo Screen",     BV_LOGO,   "Show logo at boot" },
  { BK_VAL, "Boot Music",      BV_BMUSIC, "Melody at boot" },
  { BK_ACT, "Select Boot Logo",A_LOGO,    "Pick logo from SD card" },
  { BK_ACT, "Firmware Update", A_FW,      "Flash firmware from SD" },
};
static const BiosItem PI_EXIT[] = {
  { BK_ACT, "Exit Saving Changes",     A_SAVE,     "Save and continue boot" },
  { BK_ACT, "Exit Discarding Changes", A_EXIT,     "Continue boot, no save" },
  { BK_ACT, "Load Setup Defaults",     A_DEFAULTS, "Optimal default values" },
  { BK_ACT, "Discard Changes",         A_DISCARD,  "Restore saved values" },
  { BK_ACT, "Reboot System",           A_REBOOT,   "Restart the device" },
  { BK_ACT, "Power Off",               A_OFF,      "Deep sleep, wake: OK" },
  { BK_ACT, "Clear CMOS (Reset)",      A_CMOS,     "Erase all settings" },
};
static const BiosItem PI_SYSINFO[] = {
  { BK_INFO, "BIOS",      IN_BIOS,   "SNL BIOS version" },
  { BK_INFO, "Firmware",  IN_FW,     "Firmware version" },
  { BK_INFO, "Chip",      IN_CHIP,   "SoC model / revision" },
  { BK_INFO, "Cores",     IN_CORES,  "CPU cores" },
  { BK_INFO, "CPU Clock", IN_CPU,    "Current CPU speed" },
  { BK_INFO, "Flash",     IN_FLASH,  "Flash memory size" },
  { BK_INFO, "Flash Clk", IN_FSPEED, "Flash bus speed" },
  { BK_INFO, "PSRAM",     IN_PSRAM,  "External RAM size" },
  { BK_INFO, "Free PSRAM",IN_PFREE,  "Free external RAM" },
  { BK_INFO, "Free Heap", IN_HEAP,   "Free internal RAM" },
  { BK_INFO, "MAC",       IN_MAC,    "Wi-Fi MAC address" },
  { BK_INFO, "SDK",       IN_SDK,    "ESP-IDF version" },
  { BK_INFO, "Last Reset",IN_RESET,  "Reason of last reset" },
  { BK_INFO, "Uptime",    IN_UP,     "Time since power on" },
  { BK_INFO, "Ind. No.",  IN_DEVID,  "Individual number (recovery)" },
};
static const BiosItem PI_CPU[] = {
  { BK_VAL,  "CPU Speed",      BV_CPU,   "Applied on save" },
  { BK_VAL,  "Watchdog Timer", BV_WDT,   "Reboot if firmware hangs" },
  { BK_INFO, "CPU Clock",      IN_CPU,   "Current CPU speed" },
  { BK_INFO, "Cores",          IN_CORES, "CPU cores" },
  { BK_INFO, "Temperature",    IN_TEMP,  "Chip temperature" },
};
static const BiosItem PI_DISPLAY[] = {
  { BK_VAL,  "Theme Color", BV_THEME, "Interface accent color" },
  { BK_VAL,  "Theme Shade", BV_SHADE, "Shade of the color" },
  { BK_VAL,  "Theme Mode",  BV_DARK,  "Dark or light interface" },
  { BK_VAL,  "Menu Style",  BV_MENU,  "Main menu layout" },
  { BK_VAL,  "Brightness",  BV_BRIGHT,"Backlight level 1-10" },
  { BK_INFO, "Panel",       IN_DISP,  "Display controller" },
  { BK_INFO, "Resolution",  IN_RES,   "Pixels" },
};
static const BiosItem PI_AUDIO[] = {
  { BK_VAL,  "Sound Volume", BV_SFX,    "All sound 0-50" },
  { BK_VAL,  "Play Mode",    BV_MP3MODE,"MP3 repeat mode" },
  { BK_VAL,  "Boot Music",   BV_BMUSIC, "Melody at boot" },
  { BK_INFO, "Amplifier",    IN_AUDIO,  "Audio amplifier" },
};
static const BiosItem PI_PERIPH[] = {
  { BK_VAL,  "Web Remote",  BV_WEB,  "Start web remote at boot" },
  { BK_INFO, "Wi-Fi",       IN_WIFI, "Wireless LAN" },
  { BK_INFO, "Bluetooth",   IN_BLE,  "Bluetooth LE" },
  { BK_INFO, "SD Card Slot",IN_SD,   "Storage card status" },
};
static const BiosItem PI_MEMORY[] = {
  { BK_SUB,  "Records",      PG_RECORDS, "Reset game records" },
  { BK_INFO, "Free Heap",    IN_HEAP,    "Free internal RAM" },
  { BK_INFO, "PSRAM",        IN_PSRAM,   "External RAM size" },
  { BK_INFO, "Free PSRAM",   IN_PFREE,   "Free external RAM" },
};
static const BiosItem PI_PWREC[] = {
  { BK_INFO, "Password",         IN_PWSTAT, "Password protection state" },
  { BK_ACT,  "Recover Password", A_PWREC,   "Enter Ind. No. to reset it" },
};
// arg = индекс в BIOS_RECS. Порядок такой же, как на экране «Рекорды».
static const BiosItem PI_RECORDS[] = {
  { BK_REC, "Snake",    0,  "OK: reset this record" },
  { BK_REC, "Pong",     1,  "OK: reset this record" },
  { BK_REC, "Racing",   2,  "OK: reset this record" },
  { BK_REC, "Dino",     3,  "OK: reset this record" },
  { BK_REC, "Apple Dash", 4,  "OK: reset this record" },
  { BK_REC, "Flappy",   5,  "OK: reset this record" },
  { BK_REC, "Arkanoid", 6,  "OK: reset this record" },
  { BK_REC, "Tanks",    7,  "OK: reset this record" },
  { BK_REC, "Tetris",   8,  "OK: reset this record" },
  { BK_REC, "Freeride", 9, "OK: reset this record" },
  { BK_REC, "Pacman",   10, "OK: reset this record" },
  { BK_REC, "Tower",    11, "OK: reset this record" },
  { BK_REC, "Mario",    12, "OK: reset this record" },
};

// Где лежит каждый рекорд: переменная в ОЗУ + ячейки EEPROM (hi = -1 -> рекорд занимает 1 байт, иначе 2 байта).
struct BiosRec { int* var; uint8_t lo; int8_t hi; };
static const BiosRec BIOS_RECS[] = {
  { &highSnake,      EE_SNAKE,        -1 },
  { &highPong,       EE_PONG,         EE_PONG_HI },
  { &highCar,        EE_CAR,          -1 },
  { &highDino,       EE_DINO,         EE_DINO_HI },
  { &highShooter,    EE_SHOOTER,      EE_SHOOTER_HI },
  { &highFlappy,     EE_FLAPPY,       EE_FLAPPY_HI },
  { &highArkanoid,   EE_ARKANOID,     EE_ARKANOID_HI },
  { &highTanks,      EE_TANKS,        -1 },
  { &tetrisHighScore,EE_TETRIS_HIGH,  EE_TETRIS_HI },
  { &highFreeride,   EE_FREERIDE_LO,  EE_FREERIDE_HI },
  { &highPacman,     EE_PACMAN_LO,    EE_PACMAN_HI },
  { &highTower,      EE_TOWER,        -1 },
  { &highMario,      EE_MARIO_LO,     EE_MARIO_HI },
};
static_assert(sizeof(PI_RECORDS) / sizeof(PI_RECORDS[0]) == sizeof(BIOS_RECS) / sizeof(BIOS_RECS[0]), "records tables differ");

#define BP(t, a) { t, a, (uint8_t)(sizeof(a) / sizeof(a[0])) }
static const BiosPage BIOS_PAGES[PG_COUNT] = {
  BP("Main", PI_MAIN), BP("Advanced", PI_ADV), BP("Power", PI_POWER), BP("Boot", PI_BOOT), BP("Exit", PI_EXIT),
  BP("System Information", PI_SYSINFO), BP("CPU Configuration", PI_CPU), BP("Display Configuration", PI_DISPLAY),
  BP("Audio Configuration", PI_AUDIO), BP("Peripheral Config", PI_PERIPH),
  BP("Memory", PI_MEMORY), BP("Records", PI_RECORDS), BP("Password Recovery", PI_PWREC),
};

// ---------------------------------------------------------------- состояние
static bool     biosActive = false;
static int      biosTab = 0;                 // 0..4
static int      biosPage = PG_MAIN;          // текущая страница (корневая = биос-вкладка)
static int      biosSel = 0, biosScroll = 0;
static int8_t   biosStkPage[2], biosStkSel[2];   // стек: из каких страниц/пунктов вошли в подменю (до 2 уровней)
static int8_t   biosDepth = 0;               // глубина вложенности (0 = корневая вкладка)
static int      biosRecIdx = 0;              // какой рекорд сбрасываем (диалог A_REC)
static char     biosDlgL2[24] = "";          // вторая строка диалога сброса рекорда
static bool     biosTabFocus = false;
static int      biosDlg = 0;                 // активный диалог (код действия) или 0
static int      biosDlgBtn = 0;              // 0 = Ok, 1 = Cancel
static int      biosField = 0;               // выбранное поле времени/даты
static bool     biosDtEdited = false;
static int      biosDt[6];                   // y, mo, d, h, mi, s
static char     biosSdText[16] = "";
static bool     biosNeedDraw = true;
static unsigned long biosLastDraw = 0;
static unsigned long biosMsgUntil = 0;
static char     biosMsg[28] = "";

struct BiosKey { bool down; unsigned long t; };
static BiosKey bkUp, bkDn, bkLf, bkRt, bkOk, bkBk;

static bool biosPress(uint8_t pin, BiosKey& k, bool repeat) {
  bool d = (digitalRead(pin) == LOW);
  unsigned long now = millis();
  if (d && !k.down) { k.down = true; k.t = now + 380; return true; }
  if (d && k.down && repeat && now >= k.t) { k.t = now + 70; return true; }
  if (!d) k.down = false;
  return false;
}

// ---------------------------------------------------------------- загрузка / применение
static int biosIdleIndex(uint8_t units) {
  int best = 0, bd = 999;
  for (int i = 0; i < 6; i++) { int d = abs((int)BIOS_IDLE_UNITS[i] - (int)units); if (d < bd) { bd = d; best = i; } }
  return best;
}

static bool biosSigOk() { return EEPROM.read(EE_BIOS_SIG) == BIOS_SIG_VAL; }

static void biosDefaults(int8_t* v) {
  for (int i = 0; i < BV_N; i++) v[i] = BIOS_VALS[i].def;
  v[BV_TZ] = (clockCityIndex >= 0) ? clockCityIndex : 0;      // часовой пояс при сбросе не меняем
}

static void biosLoad(int8_t* v) {
  v[BV_LANG]   = langRU ? 1 : 0;
  v[BV_TZ]     = (clockCityIndex >= 0 && clockCityIndex < CLOCK_CITY_COUNT) ? clockCityIndex : 0;
  uint32_t mhz = getCpuFrequencyMhz();
  v[BV_CPU]    = mhz <= 80 ? 0 : (mhz <= 160 ? 1 : 2);
  bool sig = biosSigOk();
  v[BV_WDT]    = sig ? (EEPROM.read(EE_BIOS_WDT) ? 1 : 0)  : 1;
  v[BV_WEB]    = sig ? (EEPROM.read(EE_BIOS_WEB) ? 1 : 0)  : 0;
  v[BV_LOGO]   = sig ? (EEPROM.read(EE_BIOS_LOGO) ? 1 : 0) : 1;
  uint8_t bd   = EEPROM.read(EE_BIOS_BDEV);
  v[BV_BDEV]   = (sig && bd <= 3) ? bd : 0;
  v[BV_BRIGHT] = brightLevel;
  v[BV_THEME]  = themeId;
  v[BV_SHADE]  = themeShade;
  v[BV_DARK]   = userWhite ? 1 : 0;
  v[BV_MENU]   = menuStyle;
  v[BV_IDLE]   = biosIdleIndex(idleUnits);
  v[BV_SFX]    = audioGetSfxVolume();
  v[BV_MUSIC]  = audioGetMusicVolume();
  v[BV_MP3MODE]= mp3Mode;
  v[BV_BMUSIC] = bootMusic ? 1 : 0;
  v[BV_BSPEED] = bootSpeed;
}


static int biosDim(int y, int m) {
  static const uint8_t d[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
  return d[(m - 1) % 12];
}

static void biosReadClock() {
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  biosDt[0] = t.tm_year + 1900; biosDt[1] = t.tm_mon + 1; biosDt[2] = t.tm_mday;
  biosDt[3] = t.tm_hour;        biosDt[4] = t.tm_min;     biosDt[5] = t.tm_sec;
}

// Применить рабочую копию к системе и записать в EEPROM / Preferences
static void biosApply() {
  const int8_t* v = biosV;
  langRU = (v[BV_LANG] == 1);
  EEPROM.write(EE_LANG, langRU ? 1 : 0);

  if (v[BV_TZ] != biosS[BV_TZ] || clockCityIndex < 0) saveClockCity(v[BV_TZ]);   // меняет TZ -> время ниже задаём уже в нём

  EEPROM.write(EE_BIOS_CPU, v[BV_CPU]);
  static const uint8_t mhz[3] = {80, 160, 240};
  if (getCpuFrequencyMhz() != mhz[v[BV_CPU]]) setCpuFrequencyMhz(mhz[v[BV_CPU]]);
  EEPROM.write(EE_BIOS_WDT, v[BV_WDT]);
  if (v[BV_WDT]) enableLoopWDT(); else disableLoopWDT();
  EEPROM.write(EE_BIOS_WEB, v[BV_WEB]);
  EEPROM.write(EE_BIOS_LOGO, v[BV_LOGO]);
  EEPROM.write(EE_BIOS_BDEV, v[BV_BDEV]);

  brightLevel = v[BV_BRIGHT];
  EEPROM.write(EE_BRIGHT, brightLevel);
  applyBrightnessLevel(brightLevel);

  if (ctOn && (themeId != v[BV_THEME] || themeShade != v[BV_SHADE] || userWhite != (v[BV_DARK] == 1))) ctSetOn(false);
  themeId = v[BV_THEME];
  themeShade = v[BV_SHADE];
  userWhite = (v[BV_DARK] == 1);
  saveTheme();                                    // тема + режим -> EEPROM
  themeSync();
  menuStyle = v[BV_MENU];
  EEPROM.write(EE_MENU_STYLE, menuStyle);
  idleUnits = BIOS_IDLE_UNITS[v[BV_IDLE]];
  EEPROM.write(EE_IDLE, idleUnits);

  audioSetSfxVolume(v[BV_SFX]);
  mp3Mode = v[BV_MP3MODE];
  mp3SaveSettings();                              // громкости и режим плеера

  bootMusic = (v[BV_BMUSIC] == 1);
  bootSpeed = v[BV_BSPEED];
  saveSettings();

  if (biosDtEdited) {                             // время/дата в локальном поясе
    struct tm t = {};
    t.tm_year = biosDt[0] - 1900; t.tm_mon = biosDt[1] - 1; t.tm_mday = biosDt[2];
    t.tm_hour = biosDt[3]; t.tm_min = biosDt[4]; t.tm_sec = biosDt[5]; t.tm_isdst = -1;
    time_t tt = mktime(&t);
    struct timeval tv = { tt, 0 };
    settimeofday(&tv, nullptr);
    biosDtEdited = false;
  }

  EEPROM.write(EE_BIOS_SIG, BIOS_SIG_VAL);
  EEPROM.commit();
  memcpy(biosS, biosV, sizeof(biosS));
}

// Вызывается из setup(): применяет то, что должно действовать с самого старта
static void biosBoot() {
  if (!biosSigOk()) return;
  uint8_t c = EEPROM.read(EE_BIOS_CPU);
  static const uint8_t mhz[3] = {80, 160, 240};
  if (c <= 2 && getCpuFrequencyMhz() != mhz[c]) setCpuFrequencyMhz(mhz[c]);
  if (EEPROM.read(EE_BIOS_WDT) == 0) disableLoopWDT();
}
static bool biosWebAutostart() { return biosSigOk() && EEPROM.read(EE_BIOS_WEB) == 1; }
static bool biosLogoEnabled()  { return !biosSigOk() || EEPROM.read(EE_BIOS_LOGO) != 0; }
static int  biosBootTarget() {
  uint8_t d = biosSigOk() ? EEPROM.read(EE_BIOS_BDEV) : 0;
  switch (d) { case 1: return GAMES_MENU; case 2: return UTILS_MENU; case 3: return SETTINGS_MENU; default: return MAIN_MENU; }
}

// ---------------------------------------------------------------- тексты инфо-пунктов
static void biosInfo(int id, char* o, size_t n) {
  switch (id) {
    case IN_SD:     snprintf(o, n, "%s", biosSdText[0] ? biosSdText : "N/A"); break;
    case IN_DISP:   snprintf(o, n, "ST7735S"); break;
    case IN_AUDIO:  snprintf(o, n, "MAX98357A"); break;
    case IN_BIOS:   snprintf(o, n, "SNL " BIOS_VER); break;
    case IN_FW:     snprintf(o, n, SNL_FW_VERSION); break;
    case IN_CHIP:   snprintf(o, n, "%s r%d", ESP.getChipModel(), (int)ESP.getChipRevision()); break;
    case IN_CORES:  snprintf(o, n, "%d", (int)ESP.getChipCores()); break;
    case IN_CPU:    snprintf(o, n, "%u MHz", (unsigned)getCpuFrequencyMhz()); break;
    case IN_FLASH:  snprintf(o, n, "%u MB", (unsigned)(ESP.getFlashChipSize() / 1048576UL)); break;
    case IN_FSPEED: snprintf(o, n, "%u MHz", (unsigned)(ESP.getFlashChipSpeed() / 1000000UL)); break;
    case IN_PSRAM:  snprintf(o, n, "%u MB", (unsigned)(ESP.getPsramSize() / 1048576UL)); break;
    case IN_PFREE:  snprintf(o, n, "%u KB", (unsigned)(ESP.getFreePsram() / 1024UL)); break;
    case IN_HEAP:   snprintf(o, n, "%u KB", (unsigned)(ESP.getFreeHeap() / 1024UL)); break;
    case IN_MAC: {
      uint64_t m = ESP.getEfuseMac();
      snprintf(o, n, "%02X:%02X:%02X:%02X:%02X:%02X", (unsigned)(m & 0xFF), (unsigned)((m >> 8) & 0xFF), (unsigned)((m >> 16) & 0xFF),
               (unsigned)((m >> 24) & 0xFF), (unsigned)((m >> 32) & 0xFF), (unsigned)((m >> 40) & 0xFF));
      break;
    }
    case IN_SDK: {
      String s = ESP.getSdkVersion();
      if (s.length() > 12) s = s.substring(0, 12);
      snprintf(o, n, "%s", s.c_str());
      break;
    }
    case IN_RESET: {
      const char* r = "Unknown";
      switch (esp_reset_reason()) {
        case ESP_RST_POWERON:   r = "Power-on"; break;
        case ESP_RST_SW:        r = "Software"; break;
        case ESP_RST_PANIC:     r = "Panic"; break;
        case ESP_RST_INT_WDT:   r = "Int WDT"; break;
        case ESP_RST_TASK_WDT:  r = "Task WDT"; break;
        case ESP_RST_WDT:       r = "WDT"; break;
        case ESP_RST_DEEPSLEEP: r = "Wake-up"; break;
        case ESP_RST_BROWNOUT:  r = "Brownout"; break;
        case ESP_RST_USB:       r = "USB"; break;
        default: break;
      }
      snprintf(o, n, "%s @%u", r, (unsigned)snlPrevStage);
      break;
    }
    case IN_UP: {
      unsigned long s = millis() / 1000UL;
      snprintf(o, n, "%02lu:%02lu:%02lu", s / 3600UL, (s / 60UL) % 60UL, s % 60UL);
      break;
    }
    case IN_TEMP:   snprintf(o, n, "%.1f C", temperatureRead()); break;
    case IN_RES:    snprintf(o, n, "160x80"); break;
    case IN_WIFI:   snprintf(o, n, "%s", WiFi.status() == WL_CONNECTED ? "Connected" : "ESP32-S3"); break;
    case IN_BLE:    snprintf(o, n, "BLE HID"); break;
    case IN_SUPPLY: snprintf(o, n, "USB 5V"); break;
    case IN_DEVID:  pwIdText(o, n); break;
    case IN_PWSTAT: snprintf(o, n, "%s", pwEnabled ? "Enabled" : "Disabled"); break;
    default:        o[0] = 0; break;
  }
}

// ---------------------------------------------------------------- рисование
static void bTxt(int x, int y, const char* s, uint16_t c) {
  display.setTextSize(1);
  display.setTextColor(c);
  display.setCursor(x, y);
  const bool ru = langRU;
  langRU = false;                 // BIOS всегда на английском
  display.print(s);
  langRU = ru;
}
static int bW(const char* s) { return (int)strlen(s) * 6; }

static void biosValText(int vid, char* o, size_t n) {
  const BiosVal& d = BIOS_VALS[vid];
  int v = biosV[vid];
  if (d.names) snprintf(o, n, "%s", d.names[v - d.mn]);
  else snprintf(o, n, "%d", v);
}

static const char* const BIOS_DOW[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};

static void biosDrawDialog() {
  const char* l1 = ""; const char* l2 = "";
  switch (biosDlg) {
    case A_SAVE:     l1 = "Save configuration";   l2 = "changes and continue?"; break;
    case A_EXIT:     l1 = "Exit without saving";  l2 = "changes?"; break;
    case A_DEFAULTS: l1 = "Load Setup Defaults?"; l2 = ""; break;
    case A_DISCARD:  l1 = "Discard changes and";  l2 = "restore saved values?"; break;
    case A_REBOOT:   l1 = "Reboot the system";    l2 = "now?"; break;
    case A_OFF:      l1 = "Power off the system"; l2 = "now?"; break;
    case A_CMOS:     l1 = "Erase all settings";   l2 = "and reboot?"; break;
    case A_SLEEP:    l1 = "Suspend the system";   l2 = "now?"; break;
    case A_FW:       l1 = "Leave SETUP? Unsaved"; l2 = "changes are lost."; break;
    case A_LOGO:     l1 = "Leave SETUP? Unsaved"; l2 = "changes are lost."; break;
    case A_REC:      l1 = "Reset record of";
                     snprintf(biosDlgL2, sizeof(biosDlgL2), "%s?", BIOS_PAGES[PG_RECORDS].items[biosRecIdx].label);
                     l2 = biosDlgL2; break;
  }
  const int w = 224, h = 72, x = (UI_W - w) / 2, y = 44;
  display.fillRect(x + 4, y + 4, w, h, BLACK);                 // тень
  display.fillRect(x, y, w, h, BIOS_BOX);
  display.drawRect(x, y, w, h, BIOS_HI);
  display.drawRect(x + 3, y + 3, w - 6, h - 6, C565(90, 90, 90));
  bTxt(x + (w - bW(l1)) / 2, y + 14, l1, BLACK);
  if (l2[0]) bTxt(x + (w - bW(l2)) / 2, y + 28, l2, BLACK);
  const char* b0 = "[Ok]"; const char* b1 = "[Cancel]";
  int bx0 = x + 36, bx1 = x + w - 36 - bW(b1);
  int by = y + h - 22;
  if (biosDlgBtn == 0) display.fillRect(bx0 - 3, by - 2, bW(b0) + 6, 12, BIOS_BG);
  else                 display.fillRect(bx1 - 3, by - 2, bW(b1) + 6, 12, BIOS_BG);
  bTxt(bx0, by, b0, biosDlgBtn == 0 ? BIOS_HI : BLACK);
  bTxt(bx1, by, b1, biosDlgBtn == 1 ? BIOS_HI : BLACK);
}

// Геометрия BIOS на 320x170: заголовок 14, вкладки 14, рамка с 10 строками по 12 px, нижняя строка 14
#define BIOS_TITLE_H 14
#define BIOS_TAB_Y   14
#define BIOS_FRAME_Y 28
#define BIOS_ROW_H   12
#define BIOS_ROWS    10
#define BIOS_FRAME_H (BIOS_ROWS * BIOS_ROW_H + 6)
#define BIOS_LIST_Y  (BIOS_FRAME_Y + 3)
#define BIOS_VX      (UI_W - 14)               // правый край значений
static void biosDraw() {
  const BiosPage& pg = BIOS_PAGES[biosPage];
  display.fillScreen(BIOS_BG);

  // --- заголовок ---
  display.fillRect(0, 0, UI_W, BIOS_TITLE_H, BIOS_BAR);
  const char* title = "BIOS SETUP UTILITY";
  bTxt((UI_W - bW(title)) / 2, 3, title, BIOS_HI);

  // --- вкладки / заголовок подменю ---
  if (biosPage < 5) {
    int x = 0;
    for (int t = 0; t < 5; t++) {
      const char* nm = BIOS_PAGES[t].title;
      int w = bW(nm) + 14;
      if (t == biosTab) {
        display.fillRect(x, BIOS_TAB_Y, w, 14, biosTabFocus ? BIOS_HI : BIOS_SEL);
        bTxt(x + 7, BIOS_TAB_Y + 3, nm, BIOS_SELTXT);
      } else {
        bTxt(x + 7, BIOS_TAB_Y + 3, nm, BIOS_TXT);
      }
      x += w;
    }
  } else {
    display.fillRect(0, BIOS_TAB_Y, UI_W, 14, BIOS_BG);
    bTxt((UI_W - bW(pg.title)) / 2, BIOS_TAB_Y + 3, pg.title, BIOS_YEL);
  }

  // --- рамка ---
  display.drawRect(0, BIOS_FRAME_Y, UI_W, BIOS_FRAME_H, BIOS_TXT);

  // --- пункты ---
  const int ROWS = BIOS_ROWS;
  if (biosSel < biosScroll) biosScroll = biosSel;
  if (biosSel >= biosScroll + ROWS) biosScroll = biosSel - ROWS + 1;
  if (biosScroll < 0) biosScroll = 0;

  if (!biosDtEdited) biosReadClock();

  for (int r = 0; r < ROWS; r++) {
    int idx = biosScroll + r;
    if (idx >= pg.n) break;
    const BiosItem& it = pg.items[idx];
    int y = BIOS_LIST_Y + r * BIOS_ROW_H + 1;
    bool sel = (idx == biosSel) && !biosTabFocus;
    uint16_t lc = sel ? BIOS_HI : BIOS_TXT;

    int lx = 10;
    if (it.kind == BK_SUB) {                                   // маркер подменю ▶
      display.fillTriangle(8, y, 8, y + 8, 14, y + 4, sel ? BIOS_HI : BIOS_TXT);
      lx = 20;
    }
    bTxt(lx, y, it.label, lc);

    char vb[32] = "";
    if (it.kind == BK_VAL) {
      biosValText(it.arg, vb, sizeof(vb));
      char full[36]; snprintf(full, sizeof(full), "[%s]", vb);
      int vx = BIOS_VX - bW(full);
      if (sel) display.fillRect(vx - 2, y - 2, bW(full) + 4, 11, BIOS_SEL);
      bTxt(vx, y, full, sel ? BIOS_SELTXT : BIOS_HI);
    } else if (it.kind == BK_INFO) {
      biosInfo(it.arg, vb, sizeof(vb));
      char full[36]; snprintf(full, sizeof(full), "[%s]", vb);
      bTxt(BIOS_VX - bW(full), y, full, BIOS_TXT);
    } else if (it.kind == BK_REC) {
      int rv = *BIOS_RECS[it.arg].var;
      snprintf(vb, sizeof(vb), "%d", rv);
      char full[36]; snprintf(full, sizeof(full), "[%s]", vb);
      int vx = BIOS_VX - bW(full);
      if (sel) { display.fillRect(vx - 2, y - 2, bW(full) + 4, 11, BIOS_SEL); bTxt(vx, y, full, BIOS_SELTXT); }
      else       bTxt(vx, y, full, rv > 0 ? BIOS_YEL : BIOS_DIM);
    } else if (it.kind == BK_TIME || it.kind == BK_DATE) {
      char full[16];
      if (it.kind == BK_TIME) snprintf(full, sizeof(full), "[%02d:%02d:%02d]", biosDt[3], biosDt[4], biosDt[5]);
      else                    snprintf(full, sizeof(full), "[%02d/%02d/%04d]", biosDt[1], biosDt[2], biosDt[0]);
      int vx = BIOS_VX - bW(full);
      bTxt(vx, y, full, BIOS_HI);
      if (sel) {                                               // подсвечиваем выбранное поле
        int off, len;                                          // позиция в строке (с учётом "[")
        if (it.kind == BK_TIME) { off = 1 + biosField * 3; len = 2; }
        else if (biosField == 0) { off = 1; len = 2; }
        else if (biosField == 1) { off = 4; len = 2; }
        else                     { off = 7; len = 4; }
        int fx = vx + off * 6;
        display.fillRect(fx - 1, y - 2, len * 6 + 1, 11, BIOS_SEL);
        char seg[6]; memcpy(seg, full + off, len); seg[len] = 0;
        bTxt(fx, y, seg, BIOS_SELTXT);
      }
    }
  }

  // --- полоса прокрутки ---
  if (pg.n > ROWS) {
    int trackH = ROWS * BIOS_ROW_H, th = trackH * ROWS / pg.n; if (th < 8) th = 8;
    int ty = BIOS_LIST_Y + (trackH - th) * biosScroll / (pg.n - ROWS);
    display.fillRect(UI_W - 6, BIOS_LIST_Y, 3, trackH, C565(0, 0, 120));
    display.fillRect(UI_W - 6, ty, 3, th, BIOS_TXT);
  }

  // --- нижняя строка: подсказка к пункту ---
  display.fillRect(0, UI_H - 14, UI_W, 14, BIOS_BAR);
  char hb[40];
  if (millis() < biosMsgUntil) {
    snprintf(hb, sizeof(hb), "%s", biosMsg);
    bTxt((UI_W - bW(hb)) / 2, UI_H - 11, hb, BIOS_YEL);
  } else {
    const char* keys = "UP/DN:SELECT  L/R:CHANGE  OK:ENTER  BACK:EXIT";
    bTxt((UI_W - bW(keys)) / 2, UI_H - 11, keys, BIOS_DIM);
  }

  if (biosDlg) biosDrawDialog();
  display.display();
}

// ---------------------------------------------------------------- вход / выход
static void biosFlash(const char* m) { snprintf(biosMsg, sizeof(biosMsg), "%s", m); biosMsgUntil = millis() + 1500; }

// ---------------------------------------------------------------- Password Recovery: ввод индивидуального номера
// Экранная клавиатура (та же раскладка, что в Настройках), но в цветах BIOS. Номер видно при вводе.
static bool biosKbOn = false;

static void biosSyncKeys() {                     // после выхода из клавиатуры «зажатые» кнопки не должны сработать в BIOS
  bkUp.down = digitalRead(PIN_BTN_UP) == LOW;    bkDn.down = digitalRead(PIN_BTN_DOWN) == LOW;
  bkLf.down = digitalRead(PIN_BTN_LEFT) == LOW;  bkRt.down = digitalRead(PIN_BTN_RIGHT) == LOW;
  bkOk.down = digitalRead(PIN_BTN_OK) == LOW;    bkBk.down = digitalRead(PIN_BTN_BACK) == LOW;
}

static void biosKbOpen() { pwKbOpen(); biosKbOn = true; biosNeedDraw = true; }

// подпись клавиши BIOS: одиночный символ — размер 2, остальное — размер 1
static void biosKbLabel(int kx, int ky, int kw, const char* lbl, uint16_t col) {
  const int n = sharedKbChars(lbl);
  const int sz = (n <= 1) ? 2 : 1;
  display.setTextSize(sz); display.setTextColor(col);
  display.setCursor(kx + (kw - n * 6 * sz) / 2, ky + (KB_KH - 8 * sz) / 2);
  display.printRaw(lbl);
  display.setTextSize(1);
}

static void biosKbDraw() {
  display.fillScreen(BIOS_BG);
  display.fillRect(0, 0, UI_W, BIOS_TITLE_H, BIOS_BAR);
  const bool msg = millis() < biosMsgUntil;
  const char* title = msg ? biosMsg : "Enter Individual No.";
  bTxt((UI_W - bW(title)) / 2, 3, title, msg ? BIOS_YEL : BIOS_HI);

  display.fillRect(KB_X0 - 2, 20, UI_W - 2 * KB_X0 + 4, 20, BIOS_BAR);
  display.drawRect(KB_X0 - 2, 20, UI_W - 2 * KB_X0 + 4, 20, BIOS_TXT);
  const int n = pwKb.len, from = n > 48 ? n - 48 : 0;
  bTxt(KB_X0 + 4, 26, pwKb.text + from, BIOS_HI);
  if ((millis() / 500) % 2 == 0) display.fillRect(KB_X0 + 4 + (n - from) * 6, 25, 2, 9, BIOS_YEL);

  auto label = [&](int y, int x, char* lbl) {
    const uint8_t r = pwKeyRole(y, x);
    lbl[0] = 0;
    if (r == 1) strcpy(lbl, "DEL");
    else if (r == 2) strcpy(lbl, pwKb.layout == 0 ? "РУ" : (pwKb.layout == 1 ? "EN" : "123"));
    else if (r == 3) strcpy(lbl, "OK");
    else if (r == 4) strcpy(lbl, "Aa");
    else if (r == 5) strcpy(lbl, "SPACE");
    else pwKeyAt(y, x, lbl);
  };
  for (int y = 0; y < 5; y++)
    for (int x = 0; x < KB_COLS; x++) {
      int x0, w; sharedKbSpan(y, x, x0, w);
      if (x != x0) continue;
      int cx, cy, cw; uiKbRect(y, x, cx, cy, cw);
      const uint8_t r = pwKeyRole(y, x);
      char lbl[8]; label(y, x, lbl);
      if (r) display.fillRect(cx, cy, cw, KB_KH, BIOS_BAR);
      biosKbLabel(cx, cy, cw, lbl, r == 3 ? BIOS_YEL : (r ? BIOS_HI : BIOS_TXT));
    }
  int px, py, pw; uiKbRect(pwKb.cy, pwKb.cx, px, py, pw);
  display.fillRect(px, py, pw, KB_KH, BIOS_SEL);
  char lb[8]; label(pwKb.cy, pwKb.cx, lb);
  biosKbLabel(px, py, pw, lb, BIOS_SELTXT);
  display.display();
}

static void biosKbRun() {
  int ev = pwKbStep(false, 14);                  // BACK = отмена
  if (ev == PWKB_CANCEL) { biosKbOn = false; pwKbClearText(); biosSyncKeys(); biosNeedDraw = true; return; }
  if (ev == PWKB_OK && pwKb.len > 0) {
    int r = pwRecoverTry(pwKb.text);
    if (r == 0) {                                // номер верный: пароль снят
      pwKbClearText();
      biosFlash("Password reset");
      biosKbDraw();                              // на секунду показываем результат и выходим из BIOS
      delay(1000);
      biosKbOn = false;
      biosActive = false;
      applyBrightnessLevel(brightLevel);
      startSavedWifi();
      lastButtonPress = millis();
      changeState(MAIN_MENU);                    // после ввода номера всегда главное меню (1st Boot Dev не важен)
      return;
    }
    if (r == 2) { char b[28]; snprintf(b, sizeof(b), "Wait %d s", pwSecsLeft(pwRecBlockUntil)); biosFlash(b); }
    else biosFlash("Wrong number");
    pwKbClearText();
  }
  if (millis() - biosLastDraw > 30) { biosLastDraw = millis(); biosKbDraw(); }
  delay(8);
}

static void biosEnter() {
  biosActive = true;
  biosKbOn = false;
  biosTab = 0; biosPage = PG_MAIN; biosSel = 0; biosScroll = 0; biosTabFocus = false;
  biosDlg = 0; biosField = 0; biosDtEdited = false; biosMsgUntil = 0; biosDepth = 0;
  biosLoad(biosV);
  memcpy(biosS, biosV, sizeof(biosS));
  biosReadClock();

  // Состояние SD-карты (монтируем на секунду и отпускаем — GPIO динамика делит шину с SD)
  snprintf(biosSdText, sizeof(biosSdText), "Not Detected");
  if (fmSdMount()) {
    uint64_t sz = SD.cardSize();
    if (sz >= 1024ULL * 1048576ULL) snprintf(biosSdText, sizeof(biosSdText), "%.1f GB", (double)sz / (1024.0 * 1048576.0));
    else                            snprintf(biosSdText, sizeof(biosSdText), "%u MB", (unsigned)(sz / 1048576ULL));
    fmSdUnmount();
  }

  bkUp.down = digitalRead(PIN_BTN_UP) == LOW;    bkDn.down = digitalRead(PIN_BTN_DOWN) == LOW;
  bkLf.down = digitalRead(PIN_BTN_LEFT) == LOW;  bkRt.down = digitalRead(PIN_BTN_RIGHT) == LOW;
  bkOk.down = digitalRead(PIN_BTN_OK) == LOW;    bkBk.down = digitalRead(PIN_BTN_BACK) == LOW;
  biosNeedDraw = true;
}

static void biosLeave() {                         // продолжить загрузку
  biosActive = false;
  applyBrightnessLevel(brightLevel);
  startSavedWifi();
  lastButtonPress = millis();
  changeState(biosBootTarget());
}

static void biosPowerOff() {
  ledForceOff();                                          // WS2812 хранит цвет, пока есть питание, — гасим до сна
  display.setPanelPower(false);
  while (digitalRead(PIN_BTN_OK) == LOW) delay(10);
  delay(200);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_WAKE, 0);
  rtc_gpio_pullup_en((gpio_num_t)PIN_WAKE);
  rtc_gpio_pulldown_dis((gpio_num_t)PIN_WAKE);
  esp_deep_sleep_start();
}

static void biosRunAction(int a) {
  switch (a) {
    case A_SAVE:     biosApply(); biosLeave(); break;
    case A_EXIT:     biosLeave(); break;
    case A_DEFAULTS: {
      int8_t keepTz = biosV[BV_TZ];
      biosDefaults(biosV);
      biosV[BV_TZ] = keepTz;
      applyBrightnessLevel(biosV[BV_BRIGHT]);
      biosFlash("Defaults loaded");
      break;
    }
    case A_DISCARD:
      memcpy(biosV, biosS, sizeof(biosV));
      biosDtEdited = false;
      applyBrightnessLevel(brightLevel);
      biosFlash("Changes discarded");
      break;
    case A_REBOOT:   ESP.restart(); break;
    case A_OFF:
    case A_SLEEP:    biosPowerOff(); break;
    case A_CMOS: {                                // «Clear CMOS»: пользовательские настройки -> 0xFF, рекорды не трогаем
      static const uint8_t keys[] = { EE_THEME, EE_BOOT_MUSIC, EE_BOOT_SPEED, EE_BRIGHT, EE_LANG, EE_MENU_STYLE, EE_IDLE,
                                      EE_MP3_VOL, EE_SFX_VOL, EE_MP3_MODE, EE_THEME_HUE, EE_THEME_SHADE, EE_BIOS_SIG, EE_BIOS_CPU,
                                      EE_BIOS_WDT, EE_BIOS_WEB, EE_BIOS_LOGO, EE_BIOS_BDEV,
                                      EE_CUSTOM_ON };
      for (size_t i = 0; i < sizeof(keys); i++) EEPROM.write(keys[i], 0xFF);
      EEPROM.commit();
      delay(100);
      ESP.restart();
      break;
    }
    case A_REC: {                                 // сброс ОДНОГО рекорда: ОЗУ + EEPROM, сразу (без Save)
      const BiosRec& r = BIOS_RECS[biosRecIdx];
      *r.var = 0;
      if (r.var == &highMario) marSaveRecord();
      EEPROM.write(r.lo, 0);
      if (r.hi >= 0) EEPROM.write(r.hi, 0);
      EEPROM.commit();
      biosFlash("Record reset");
      break;
    }
    case A_FW:       if (pwIsLocked()) { biosFlash("Locked by password"); break; }   // из BIOS нельзя обойти блокировку
                     biosActive = false; initFwMenu(); changeState(FW_UPDATE); break;
    case A_LOGO:     if (pwIsLocked()) { biosFlash("Locked by password"); break; }
                     biosActive = false; initBootLogoMenu(); changeState(BOOT_LOGO_SETTINGS); break;
  }
  biosNeedDraw = true;
}

// ---------------------------------------------------------------- изменение значения
static void biosChangeVal(int vid, int dir, bool wrap) {
  const BiosVal& d = BIOS_VALS[vid];
  int v = biosV[vid] + dir;
  if (v > d.mx) v = wrap ? d.mn : d.mx;
  if (v < d.mn) v = wrap ? d.mx : d.mn;
  if (v == biosV[vid]) return;
  biosV[vid] = v;
  if (vid == BV_BRIGHT) applyBrightnessLevel(v);                              // живой предпросмотр
}

static void biosChangeDt(bool isTime, int dir) {
  if (!biosDtEdited) { biosReadClock(); biosDtEdited = true; }
  if (isTime) {
    static const int mx[3] = {23, 59, 59};
    int f = biosField % 3;
    int v = biosDt[3 + f] + dir;
    if (v < 0) v = mx[f];
    else if (v > mx[f]) v = 0;
    biosDt[3 + f] = v;
  } else {
    int f = biosField % 3;                        // 0 = месяц, 1 = день, 2 = год
    if (f == 0) { biosDt[1] += dir; if (biosDt[1] < 1) biosDt[1] = 12; if (biosDt[1] > 12) biosDt[1] = 1; }
    else if (f == 1) { biosDt[2] += dir; int m = biosDim(biosDt[0], biosDt[1]); if (biosDt[2] < 1) biosDt[2] = m; if (biosDt[2] > m) biosDt[2] = 1; }
    else { biosDt[0] += dir; if (biosDt[0] < 1970) biosDt[0] = 2099; if (biosDt[0] > 2099) biosDt[0] = 1970; }
    int m = biosDim(biosDt[0], biosDt[1]);
    if (biosDt[2] > m) biosDt[2] = m;
  }
}


static void biosOpenDlg(int a, int defBtn) { biosDlg = a; biosDlgBtn = defBtn; }

static void biosSetTab(int t) {
  biosTab = (t + 5) % 5;
  biosPage = biosTab; biosDepth = 0;
  biosSel = 0; biosScroll = 0; biosField = 0;
}

// ---------------------------------------------------------------- главный цикл
void runBios() {
  if (!biosActive) biosEnter();
  if (biosKbOn) { biosKbRun(); return; }          // Password Recovery: экранная клавиатура

  bool up = biosPress(PIN_BTN_UP, bkUp, true),     dn = biosPress(PIN_BTN_DOWN, bkDn, true);
  bool lf = biosPress(PIN_BTN_LEFT, bkLf, true),   rt = biosPress(PIN_BTN_RIGHT, bkRt, true);
  bool ok = biosPress(PIN_BTN_OK, bkOk, false),    bk = biosPress(PIN_BTN_BACK, bkBk, false);
  bool any = up || dn || lf || rt || ok || bk;
  if (any) biosNeedDraw = true;

  const BiosPage& pg = BIOS_PAGES[biosPage];

  if (biosDlg) {                                                             // диалог подтверждения
    if (lf || rt || up || dn) biosDlgBtn ^= 1;
    if (bk) biosDlg = 0;
    else if (ok) {
      int a = biosDlg; biosDlg = 0;
      if (biosDlgBtn == 0) biosRunAction(a);
    }
  } else if (biosTabFocus) {                                                 // фокус на строке вкладок
    if (lf) biosSetTab(biosTab - 1);
    if (rt) biosSetTab(biosTab + 1);
    if (dn || ok) biosTabFocus = false;
    if (bk) biosOpenDlg(A_EXIT, 1);
  } else {
    const BiosItem& it = pg.items[biosSel];
    if (dn && biosSel < pg.n - 1) { biosSel++; biosField = 0; }
    if (up) {
      if (biosSel > 0) { biosSel--; biosField = 0; }
      else if (biosPage < 5) biosTabFocus = true;
    }
    if (lf || rt) {
      int dir = rt ? 1 : -1;
      if (it.kind == BK_VAL)       biosChangeVal(it.arg, dir, !(BIOS_VALS[it.arg].names == nullptr));
      else if (it.kind == BK_TIME) biosChangeDt(true, dir);
      else if (it.kind == BK_DATE) biosChangeDt(false, dir);
      else if (biosPage < 5)       biosSetTab(biosTab + dir);
    }
    if (ok) {
      if (it.kind == BK_SUB) {
        if (biosDepth < 2) { biosStkPage[biosDepth] = biosPage; biosStkSel[biosDepth] = biosSel; biosDepth++; }
        biosPage = it.arg; biosSel = 0; biosScroll = 0;
      }
      else if (it.kind == BK_REC) {
        if (*BIOS_RECS[it.arg].var == 0) biosFlash("Record is empty");
        else { biosRecIdx = it.arg; biosOpenDlg(A_REC, 1); }        // по умолчанию выбран Cancel
      }
      else if (it.kind == BK_VAL)   biosChangeVal(it.arg, 1, true);
      else if (it.kind == BK_TIME || it.kind == BK_DATE) biosField = (biosField + 1) % 3;
      else if (it.kind == BK_ACT) {
        int a = it.arg;
        if (a == A_PWREC) {
          if (!pwEnabled) biosFlash("Password is not set");
          else biosKbOpen();
        }
        else if ((a == A_FW || a == A_LOGO) && pwIsLocked()) biosFlash("Locked by password");
        else if (a == A_DEFAULTS || a == A_DISCARD || a == A_SAVE) biosOpenDlg(a, 0);
        else biosOpenDlg(a, a == A_CMOS || a == A_OFF || a == A_SLEEP ? 1 : 0);
      }
    }
    if (bk) {
      if (biosPage >= 5) {
        if (biosDepth > 0) biosDepth--;
        biosPage = biosStkPage[biosDepth]; biosSel = biosStkSel[biosDepth]; biosScroll = 0; biosField = 0;
      }
      else biosOpenDlg(A_EXIT, 1);
    }
  }

  if (!biosActive) return;                                                   // действие увело из BIOS
  if (biosNeedDraw || millis() - biosLastDraw > 250) {                       // 4 раза в секунду: тикают часы и uptime
    biosNeedDraw = false;
    biosLastDraw = millis();
    biosDraw();
  }
  delay(8);
}

#endif
