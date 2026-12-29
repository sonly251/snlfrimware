#ifndef _netapps_h
#define _netapps_h

#include <WiFi.h>
#include <time.h>
#include <string.h>
#include <Preferences.h>

// объявления функций основного скетча
void changeState(int state);
static void wifiBigGlyph(int cx, int cy, uint16_t c);

// 26x26 иконки для меню приложений/настроек
const unsigned char iconClock[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x7f, 0x80, 0x40, 
 0x81, 0x80, 0x60, 0x40, 0x82, 0x00, 0x10, 0x40, 0x84, 0x00, 0x08, 0x40, 0x88, 0x00, 0x24, 0x40, 
 0x88, 0x00, 0x44, 0x40, 0x90, 0x00, 0x82, 0x40, 0x90, 0x01, 0x02, 0x40, 0x90, 0x02, 0x02, 0x40, 
 0x90, 0x0c, 0x02, 0x40, 0x90, 0x0c, 0x02, 0x40, 0x90, 0x02, 0x02, 0x40, 0x90, 0x01, 0x02, 0x40, 
 0x90, 0x00, 0x82, 0x40, 0x88, 0x00, 0x44, 0x40, 0x88, 0x00, 0x04, 0x40, 0x84, 0x00, 0x08, 0x40, 
 0x82, 0x00, 0x10, 0x40, 0x81, 0x80, 0x60, 0x40, 0x80, 0x7f, 0x80, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};
const unsigned char iconWifi[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0xff, 0xc0, 0x40, 0x83, 0xff, 0xf0, 0x40, 
 0x8f, 0xff, 0xfc, 0x40, 0x9f, 0xc0, 0xfe, 0x40, 0xbf, 0x3f, 0x3f, 0x40, 0xbc, 0xff, 0xcf, 0x40, 
 0x9b, 0xff, 0xf6, 0x40, 0x87, 0xff, 0xf8, 0x40, 0x87, 0x80, 0x78, 0x40, 0x87, 0x3f, 0x38, 0x40, 
 0x80, 0x7f, 0x80, 0x40, 0x80, 0xff, 0xc0, 0x40, 0x80, 0xe1, 0xc0, 0x40, 0x80, 0x0c, 0x00, 0x40, 
 0x80, 0x1e, 0x00, 0x40, 0x80, 0x1e, 0x00, 0x40, 0x80, 0x0c, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// ===================== ЧАСЫ =====================
#define CLOCK_CITY_COUNT 8

const char* const CLOCK_CITY_NAMES[CLOCK_CITY_COUNT] = {
  "NOVOSIBIRSK",
  "MOSCOW",
  "LONDON",
  "NEW YORK",
  "TOKYO",
  "DUBAI",
  "BEIJING",
  "LOS ANGELES"
};

const char* const CLOCK_TIMEZONES[CLOCK_CITY_COUNT] = {
  "NOVT-7",
  "MSK-3",
  "GMT0BST,M3.5.0/1,M10.5.0/2",
  "EST5EDT,M3.2.0,M11.1.0",
  "JST-9",
  "GST-4",
  "CST-8",
  "PST8PDT,M3.2.0,M11.1.0"
};

Preferences netPrefs;
bool netPrefsReady = false;
bool clockNtpSynced = false;
unsigned long clockNtpTryAt = 0;

// -1 = город ещё ни разу не выбирали.
int clockCityIndex = -1;
bool clockCityMenu = false;
int clockCityMenuIndex = -1;

void applyClockTimezone() {
  if (clockCityIndex < 0 || clockCityIndex >= CLOCK_CITY_COUNT) {
    clockCityIndex = 0;
  }

  setenv("TZ", CLOCK_TIMEZONES[clockCityIndex], 1);
  tzset();
  clockNtpSynced = false;
  clockNtpTryAt = 0;
}

void initNetworkStorage();
void initWifiSetup();

void initClock() {
  initNetworkStorage();

  int savedCity = netPrefs.getInt("clock_city", -1);
  if (savedCity < 0 || savedCity >= CLOCK_CITY_COUNT) {
    clockCityIndex = -1;
    clockCityMenu = true;       // первый вход — обязательно выбор города
  } else {
    clockCityIndex = savedCity;
    clockCityMenu = false;      // город уже выбран — сразу показываем часы
  }

  applyClockTimezone();
}

void saveClockCity(int index) {
  if (index < 0 || index >= CLOCK_CITY_COUNT) return;
  initNetworkStorage();
  clockCityIndex = index;
  netPrefs.putInt("clock_city", clockCityIndex);
  clockCityMenu = false;
  applyClockTimezone();
}

// Выбор города: список в стиле остальных меню (320x170, цвета темы)
static void drawClockCityList(int sel) {
  uiRefreshPalette();
  uiClear();
  uiHeader("SELECT CITY", uiP.accent);
  const int rows = UI_LIST_ROWS;
  int first = sel - rows / 2;
  if (first > CLOCK_CITY_COUNT - rows) first = CLOCK_CITY_COUNT - rows;
  if (first < 0) first = 0;
  for (int r = 0; r < rows; r++) {
    int idx = first + r;
    if (idx >= CLOCK_CITY_COUNT) break;
    uiRow(UI_BODY_Y + 2 + r * UI_ROW_H, idx == sel, CLOCK_CITY_NAMES[idx], idx == clockCityIndex ? "*" : "", uiP.ok);
  }
  if (CLOCK_CITY_COUNT > rows) uiScrollbar(UI_W - 8, UI_BODY_Y + 2, rows * UI_ROW_H - 2, CLOCK_CITY_COUNT, sel, uiP.accent, uiP.panelHi);
  uiFooter("OK: SELECT   BACK");
  display.display();
}


void runClockCityMenu() {
  if (clockCityMenuIndex < 0 || clockCityMenuIndex >= CLOCK_CITY_COUNT) {
    clockCityMenuIndex = (clockCityIndex >= 0 && clockCityIndex < CLOCK_CITY_COUNT)
                           ? clockCityIndex
                           : 0;
  }

  int &menuIndex = clockCityMenuIndex;

  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_UP) == LOW) {
      menuIndex = (menuIndex - 1 + CLOCK_CITY_COUNT) % CLOCK_CITY_COUNT;
      lastButtonPress = millis();
    } else if (digitalRead(PIN_BTN_DOWN) == LOW) {
      menuIndex = (menuIndex + 1) % CLOCK_CITY_COUNT;
      lastButtonPress = millis();
    } else if (digitalRead(PIN_BTN_OK) == LOW) {
      saveClockCity(menuIndex);
      clockCityMenuIndex = menuIndex;
      lastButtonPress = millis();
      return;
    } else if (digitalRead(PIN_BTN_BACK) == LOW) {
      // Если город уже был выбран — возвращаемся к часам.
      // При первом входе без выбора — обратно в Apps.
      if (clockCityIndex >= 0) {
        clockCityMenu = false;
      } else {
        changeState(APPS_MENU);
      }
      lastButtonPress = millis();
      return;
    }
  }
  drawClockCityList(menuIndex);
}

#define WIFI_SAVED_SSID_MAX 32
#define WIFI_SAVED_PASS_MAX 63
#define WIFI_SAVED_NETWORKS 5

#include "clock_digits.h"

void runClock() {
  // Первый вход после прошивки/сброса — выбор города.
  if (clockCityMenu) {
    runClockCityMenu();
    return;
  }

  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    // UP внутри Clock открывает выбор города.
    if (digitalRead(PIN_BTN_UP) == LOW) {
      clockCityMenu = true;
      clockCityMenuIndex = (clockCityIndex >= 0 && clockCityIndex < CLOCK_CITY_COUNT)
                           ? clockCityIndex
                           : 0;
      lastButtonPress = millis();
      return;
    }

    if (digitalRead(PIN_BTN_BACK) == LOW) {
      changeState(APPS_MENU);
      lastButtonPress = millis();
      return;
    }

    // Без сети OK открывает подключение к Wi-Fi
    if (digitalRead(PIN_BTN_OK) == LOW && WiFi.status() != WL_CONNECTED) {
      lastButtonPress = millis();
      initWifiSetup();
      changeState(WIFI_SETUP);
      return;
    }
  }

  uiRefreshPalette();
  uiClear();
  uiHeader(CLOCK_CITY_NAMES[clockCityIndex], uiP.accent);

  if (WiFi.status() != WL_CONNECTED) {
    wifiBigGlyph(UI_W / 2, UI_BODY_Y + 36, uiP.dim);
    display.drawLine(UI_W / 2 - 20, UI_BODY_Y + 58, UI_W / 2 + 20, UI_BODY_Y + 16, uiP.bad);
    display.drawLine(UI_W / 2 - 19, UI_BODY_Y + 58, UI_W / 2 + 21, UI_BODY_Y + 16, uiP.bad);
    uiText2C(UI_W / 2, UI_BODY_Y + 76, "WiFi: OFFLINE", uiP.fg);
    uiTextC(UI_W / 2, UI_BODY_Y + 102, "CONNECT WiFi", uiP.dim);
    uiFooter("OK: WIFI  UP: CITY  BACK");
    display.display();
    return;
  }

  if (!clockNtpSynced && millis() - clockNtpTryAt > 500) {
    configTzTime(CLOCK_TIMEZONES[clockCityIndex],
                 "pool.ntp.org", "time.nist.gov", "time.google.com");
    clockNtpTryAt = millis();
    clockNtpSynced = true;
  }

  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 100)) {
    uiText2C(UI_W / 2, UI_BODY_Y + 52, "SYNC...", uiP.dim);
  } else {
    char timeStr[9];
    char hm[6], ss[4];
    char dateStr[17];
    strftime(timeStr, sizeof(timeStr), "%H:%M:%S", &timeinfo);
    strftime(hm, sizeof(hm), "%H:%M", &timeinfo);
    strftime(ss, sizeof(ss), "%S", &timeinfo);
    strftime(dateStr, sizeof(dateStr), "%d.%m.%Y", &timeinfo);
    (void)timeStr; (void)hm; (void)ss;

    static const char* const wdEn[7] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
    static const char* const wdRu[7] = {"ВС", "ПН", "ВТ", "СР", "ЧТ", "ПТ", "СБ"};
    // карточка с крупными круглыми цифрами
    display.fillRoundRect(10, UI_BODY_Y + 3, UI_W - 20, 82, 12, uiP.panel);
    display.drawRoundRect(10, UI_BODY_Y + 3, UI_W - 20, 82, 12, uiP.accent);
    const int dy = UI_BODY_Y + 14;
    clockDigit(33,  dy + 2, 28, 56, 4.5f, timeinfo.tm_hour / 10, uiP.fg, uiP.panel);
    clockDigit(78,  dy + 2, 28, 56, 4.5f, timeinfo.tm_hour % 10, uiP.fg, uiP.panel);
    const uint16_t dots = (millis() / 500) % 2 ? uiP.accent : uiP.panelHi;
    display.fillCircle(120, dy + 18, 4, dots); display.fillCircle(120, dy + 42, 4, dots);
    clockDigit(135, dy + 2, 28, 56, 4.5f, timeinfo.tm_min / 10, uiP.fg, uiP.panel);
    clockDigit(180, dy + 2, 28, 56, 4.5f, timeinfo.tm_min % 10, uiP.fg, uiP.panel);
    clockDigit(231, dy + 29, 14, 28, 2.5f, timeinfo.tm_sec / 10, uiP.accent, uiP.panel);
    clockDigit(255, dy + 29, 14, 28, 2.5f, timeinfo.tm_sec % 10, uiP.accent, uiP.panel);
    uiText(228, dy + 4, dateStr, uiP.dim);
    // неделя: сегодняшний день подсвечен
    for (int k = 0; k < 7; k++) {
      const int d = (k + 1) % 7, x = 12 + k * 43;
      const bool today = d == timeinfo.tm_wday;
      display.fillRoundRect(x, UI_BODY_Y + 90, 38, 17, 6, today ? uiP.accent : uiP.panel);
      uiTextC(x + 19, UI_BODY_Y + 95, langRU ? wdRu[d] : wdEn[d], today ? uiP.bg : uiP.dim);
    }
    uiBar(12, UI_BODY_Y + 111, UI_W - 24, 4, timeinfo.tm_sec / 59.0f, uiP.accent, uiP.panelHi);
  }
  uiFooter("UP: CITY   BACK: EXIT");
  display.display();
}

void initNetworkStorage() {
  if (!netPrefsReady) {
    netPrefs.begin("netapps", false);
    netPrefsReady = true;
  }
}

String getSavedWifiSSID(int index) {
  initNetworkStorage();
  if (index < 0 || index >= WIFI_SAVED_NETWORKS) return "";
  String key = "n" + String(index) + "_ssid";
  return netPrefs.getString(key.c_str(), "");
}

String getSavedWifiPass(int index) {
  initNetworkStorage();
  if (index < 0 || index >= WIFI_SAVED_NETWORKS) return "";
  String key = "n" + String(index) + "_pass";
  return netPrefs.getString(key.c_str(), "");
}

int getSavedWifiCount() {
  initNetworkStorage();
  int count = netPrefs.getInt("wifi_count", 0);
  if (count < 0) count = 0;
  if (count > WIFI_SAVED_NETWORKS) count = WIFI_SAVED_NETWORKS;

  if (count == 0) {
    String oldSsid = netPrefs.getString("ssid", "");
    if (oldSsid.length()) {
      String oldPass = netPrefs.getString("pass", "");
      netPrefs.putString("n0_ssid", oldSsid);
      netPrefs.putString("n0_pass", oldPass);
      netPrefs.putInt("wifi_count", 1);
      count = 1;
    }
  }
  return count;
}

void saveWifiCredentials(const char *ssid, const char *pass) {
  initNetworkStorage();

  String newSsid = String(ssid);
  String newPass = String(pass);
  if (!newSsid.length()) return;

  String ssids[WIFI_SAVED_NETWORKS];
  String passes[WIFI_SAVED_NETWORKS];
  int count = getSavedWifiCount();
  int out = 0;

  for (int i = 0; i < count && out < WIFI_SAVED_NETWORKS; i++) {
    String s = getSavedWifiSSID(i);
    String p = getSavedWifiPass(i);
    if (s.length() && s != newSsid) {
      ssids[out] = s;
      passes[out] = p;
      out++;
    }
  }

  netPrefs.putString("n0_ssid", newSsid);
  netPrefs.putString("n0_pass", newPass);

  int newCount = 1;
  for (int i = 0; i < out && newCount < WIFI_SAVED_NETWORKS; i++) {
    String sk = "n" + String(newCount) + "_ssid";
    String pk = "n" + String(newCount) + "_pass";
    netPrefs.putString(sk.c_str(), ssids[i]);
    netPrefs.putString(pk.c_str(), passes[i]);
    newCount++;
  }

  netPrefs.putInt("wifi_count", newCount);
  netPrefs.putBool("wifi_off", false);
}

bool isWifiDisabledByUser() {
  initNetworkStorage();
  return netPrefs.getBool("wifi_off", false);
}

void setWifiDisabledByUser(bool disabled) {
  initNetworkStorage();
  netPrefs.putBool("wifi_off", disabled);
}

// Включает STA-часть, НЕ выключая точку доступа: WiFi.mode(WIFI_STA) при работающей AP гасит её
// (веб-пульт/Paint/загрузка файлов отваливаются). Если AP есть — режим AP_STA.
static void wifiEnsureSta() {
  wifi_mode_t m = WiFi.getMode();
  if (!(m & WIFI_MODE_STA)) WiFi.mode((m & WIFI_MODE_AP) ? WIFI_AP_STA : WIFI_STA);
  wifi_country_t cc = {};                      // разрешаем каналы 1-13: по умолчанию 12-13 находятся плохо
  memcpy(cc.cc, "RU", 3); cc.schan = 1; cc.nchan = 13; cc.policy = WIFI_COUNTRY_POLICY_MANUAL;
  esp_wifi_set_country(&cc);
}

static unsigned long netWifiTryMs = 0;   // время последней попытки подключения
static int netWifiNext = 0;              // какую сохранённую сеть пробовать следующей
static int netWifiGood = 0;              // последняя сеть, к которой удалось подключиться

// Подключение из меню Wi-Fi: сначала сбрасываем висящую попытку, иначе begin() молча отклоняется
static volatile uint8_t netWifiReason = 0;   // код причины последнего отказа
static bool netWifiRetried = false;

static void wifiConnectNow(const char* ssid, const char* pass) {
  static bool hooked = false;
  if (!hooked) {
    hooked = true;
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
      const uint8_t r = info.wifi_sta_disconnected.reason;
      if (r != 8) netWifiReason = r;           // 8 = отключились сами
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  }
  wifiEnsureSta();
  WiFi.persistent(false);
  WiFi.disconnect(false, false);
  delay(100);
  netWifiReason = 0;
  WiFi.begin(ssid, pass);
}

void startSavedWifiIndex(int index) {
  String ssid = getSavedWifiSSID(index);
  String pass = getSavedWifiPass(index);
  if (!ssid.length()) return;

  setWifiDisabledByUser(false);
  // Уже подключены к этой сети — ничего не переподключаем (иначе Wi-Fi моргает)
  if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == ssid) return;
  wifiEnsureSta();
  // При поднятой точке доступа не даём драйверу бесконечно сканировать каналы - повторы делает netKeepAlive()
  WiFi.setAutoReconnect(!(WiFi.getMode() & WIFI_MODE_AP));
  WiFi.persistent(false);
  netWifiTryMs = millis();
  netWifiNext = index + 1;
  WiFi.begin(ssid.c_str(), pass.c_str());
}

// Отключает только клиента роутера. Если работает точка доступа (веб-пульт, Paint, проводник) — она остаётся,
// иначе после выключения Wi-Fi из веб-пульта сам пульт пропадал.
void wrRequestRefresh();

static void wifiStaOff() {
  const wifi_mode_t m = WiFi.getMode();
  if (m != WIFI_MODE_AP) wrRequestRefresh();   // режим меняется — веб-пульт перезапустит точку и сервер
  if (m & WIFI_MODE_AP) {
    WiFi.disconnect(false, false);
    WiFi.mode(WIFI_AP);
  } else {
    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);
  }
}

void startSavedWifi() {
  if (isWifiDisabledByUser()) {
    wifiStaOff();
    return;
  }

  int count = getSavedWifiCount();
  if (count <= 0) return;
  startSavedWifiIndex(netWifiGood < count ? netWifiGood : 0);
}

void disableWifiCompletely() {
  setWifiDisabledByUser(true);
  WiFi.setAutoReconnect(false);
  wifiStaOff();
}

// ===================== WI-FI SETUP =====================
uint8_t wifiKbLayout = 1;
bool wifiKbCaps = true;
void wifiKeyAt(int y, int x, char out[3]) { sharedKbKey(wifiKbLayout, wifiKbCaps, y, x, out); }
int wifiPhase = 0;
// 6 = сканирование/список найденных Wi-Fi
int wifiScanCount = 0;
bool wifiScanning = false;               // идёт асинхронный скан
unsigned long wifiScanStartMs = 0;
int wifiScanIndex = 0;
float wifiScanCursorY = 0.0f;
int wifiScanTop = 0;
int wifiSavedIndex = 0;
int wifiTopMenuIndex = 0;
#define WIFI_SSID_MAX 32
#define WIFI_PASS_MAX 63
char wifiSSIDInput[WIFI_SSID_MAX + 1] = {0};
char wifiPassInput[WIFI_PASS_MAX + 1] = {0};
int wifiCursorX = 0, wifiCursorY = 0;
float wifiTopCursorY = 0.0f;
float wifiSavedCursorY = 0.0f;
float wifiSmoothX = 0.0f, wifiSmoothY = 0.0f;
int wifiTargetX = 0, wifiTargetY = 0;
unsigned long wifiLastAnim = 0;
unsigned long wifiConnectStart = 0;
String wifiResultMsg = "";

void initWifiSetup() {
  wifiPhase = 4;
  wifiKbLayout = langRU ? 0 : 1; wifiKbCaps = true;
  wifiSavedIndex = 0;
  wifiScanCount = 0;
  wifiScanning = false;
  wifiScanIndex = 0;
  wifiScanCursorY = 0.0f;
  wifiScanTop = 0;
  wifiTopMenuIndex = 0;
  wifiSSIDInput[0] = '\0';
  wifiPassInput[0] = '\0';
  wifiCursorX = 0;
  wifiCursorY = 0;
  wifiTargetX = 0;
  wifiTargetY = 0;
  wifiSmoothX = 0.0f;
  wifiSmoothY = 0.0f;
  wifiTopCursorY = 0.0f;
  wifiSavedCursorY = 0.0f;
  wifiLastAnim = millis();
}

// ---------- списки Wi-Fi (160x80, цвета темы): плавная плашка, иконки сигнала и замка ----------
static float wifiListY = 16.0f;
static int wifiListKind = -1;
static unsigned long wifiListAnimT = 0;

// Большой значок Wi-Fi из трёх дуг и точки (рисуется векторно, радиус по центру нижней точки)
static void wifiBigGlyph(int cx, int cy, uint16_t c) {
  for (int r = 14; r <= 34; r += 10) {
    for (int dr = 0; dr < 3; dr++)
      for (int a = -42; a <= 42; a++) {
        float an = (a - 90) * DEG_TO_RAD;
        display.drawPixel(cx + (int)lroundf(cosf(an) * (r + dr)), cy + 14 + (int)lroundf(sinf(an) * (r + dr)), c);
      }
  }
  display.fillCircle(cx, cy + 14, 4, c);
}

static void wifiGlyphLock(int x, int y, uint16_t c) {            // 7x10
  display.drawRoundRect(x + 1, y, 5, 6, 2, c);
  display.fillRect(x, y + 4, 7, 6, c);
}
static void wifiGlyphBars(int x, int y, int bars, uint16_t on, uint16_t off) {   // 4 столбика 16x12
  for (int i = 0; i < 4; i++) display.fillRect(x + i * 4, y + 11 - i * 3, 3, 2 + i * 3, i < bars ? on : off);
}
static int wifiRssiBars(int rssi) { return rssi > -55 ? 4 : (rssi > -65 ? 3 : (rssi > -75 ? 2 : 1)); }

#define WIFI_ROWS 6
#define WIFI_ROW_H 20
#define WIFI_LIST_Y (UI_BODY_Y + 4)
static void wifiListRow(int kind, int idx, int y, bool sel) {
  static const char* menuItems[3] = {"JOIN SAVED WIFI", "ADD NETWORK", "DISABLE WIFI"};
  const uint16_t ink = sel ? uiP.fg : uiP.dim;
  const uint16_t mark = sel ? uiP.accent : uiP.dim;
  char label[48];
  if (kind == 0) {
    snprintf(label, sizeof(label), "%s", menuItems[idx]);
  } else if (kind == 1) {
    String ssid = getSavedWifiSSID(idx);
    if (ssid.length() > 30) ssid = ssid.substring(0, 30);
    snprintf(label, sizeof(label), "%s", ssid.c_str());
  } else {
    String ssid = WiFi.SSID(idx);
    if (!ssid.length()) ssid = "<HIDDEN>";
    if (ssid.length() > 28) ssid = ssid.substring(0, 28);
    snprintf(label, sizeof(label), "%s", ssid.c_str());
  }
  // иконка слева
  if (kind == 0) {
    if (idx == 0) uiGlyphWifi(UI_PAD + 4, y + 3, mark);
    else if (idx == 1) { display.fillRect(UI_PAD + 6, y + 9, 10, 2, mark); display.fillRect(UI_PAD + 10, y + 5, 2, 10, mark); }
    else { uiGlyphWifi(UI_PAD + 4, y + 3, mark); for (int i = -2; i <= 2; i++)                 // ровная черта под 45° с отбивкой фоном
        display.drawLine(UI_PAD + 4 + i, y + 2, UI_PAD + 18 + i, y + 16, (i < -1 || i > 0) ? (sel ? uiP.panelHi : uiP.bg) : uiP.bad); }
  } else {
    uiGlyphWifi(UI_PAD + 4, y + 3, mark);
  }
  uiText(UI_PAD + 28, y + 6, label, ink);
  // справа: текущая сеть / сила сигнала + замок
  if (kind == 1) {
    if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == getSavedWifiSSID(idx))
      display.fillCircle(UI_W - 30, y + 10, 4, uiP.ok);
  } else if (kind == 2) {
    wifiGlyphBars(UI_W - 36, y + 4, wifiRssiBars(WiFi.RSSI(idx)), sel ? uiP.accent : uiP.dim, uiP.line);
    if (WiFi.encryptionType(idx) != WIFI_AUTH_OPEN) wifiGlyphLock(UI_W - 52, y + 5, uiP.warn);
  }
}

static void wifiDrawList(const char* title, int count, int sel, int kind) {
  uiRefreshPalette();
  const int rows = WIFI_ROWS;
  const int page = sel / rows;
  int target = WIFI_LIST_Y + (sel % rows) * WIFI_ROW_H;
  if (wifiListKind != kind) { wifiListKind = kind; wifiListY = (float)target; }
  if (millis() - wifiListAnimT > 16) {
    wifiListAnimT = millis();
    wifiListY += (target - wifiListY) * 0.35f;
  }

  uiClear();
  uiHeader(title, uiP.accent);
  const int pages = (count + rows - 1) / rows;
  if (pages > 1) {
    char pg[12];
    snprintf(pg, sizeof(pg), "%d/%d", page + 1, pages);
    // правый край индикатора — левее всего блока иконок (SD/Wi-Fi/музыка) с зазором
    const int iw = uiStatusIconsWidth();
    uiTextR(UI_W - UI_PAD - (iw ? iw + 12 : 0), (UI_HDR_H - 8) / 2 + 1, pg, uiP.dim);
  }

  if (count <= 0) {
    wifiBigGlyph(UI_W / 2, UI_BODY_Y + 24, uiP.dim);
    uiText2C(UI_W / 2, UI_BODY_Y + 80, kind == 2 ? "NO NETWORKS" : "NO SAVED WIFI", uiP.fg);
    uiFooter("BACK");
    display.display();
    return;
  }

  for (int i = 0; i < rows; i++) {
    int idx = page * rows + i;
    if (idx >= count) break;
    wifiListRow(kind, idx, WIFI_LIST_Y + i * WIFI_ROW_H, false);
  }
  // плашка-подсветка и выбранная строка поверх неё
  const int hy = (int)lroundf(wifiListY);
  display.fillRoundRect(UI_PAD / 2, hy, UI_W - UI_PAD - 10, WIFI_ROW_H - 2, 5, uiP.panelHi);
  display.fillRect(UI_PAD / 2, hy + 4, 3, WIFI_ROW_H - 10, uiP.accent);
  wifiListRow(kind, sel, WIFI_LIST_Y + (sel % rows) * WIFI_ROW_H, true);
  if (count > rows) uiScrollbar(UI_W - 8, WIFI_LIST_Y, rows * WIFI_ROW_H - 2, count, sel, uiP.accent, uiP.panelHi);

  if (kind == 0) {
    char st[40];
    if (WiFi.status() == WL_CONNECTED) snprintf(st, sizeof(st), "%s", WiFi.SSID().c_str());
    else snprintf(st, sizeof(st), "%s", "WiFi: OFFLINE");
    uiFooter(st);
  } else {
    uiFooter("OK: SELECT   BACK");
  }
  display.display();
}

static uint8_t wifiRoleAt(int y, int x) { return sharedKbRole(y, x); }

void runWifiSetup() {
  // ---------------- INPUT ----------------
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_BACK) == LOW) {
      if (wifiPhase == 5) {
        wifiPhase = 4;
        wifiSavedIndex = 0;
      } else if (wifiPhase == 6) {
        WiFi.scanDelete();
        wifiScanning = false;
        wifiScanCount = 0;
        wifiPhase = 4;
        wifiScanIndex = 0;
        wifiScanTop = 0;
        wifiScanCursorY = 0.0f;
      } else if (wifiPhase == 4 || wifiPhase == 3 || wifiPhase == 2) {
        changeState(SETTINGS_MENU);
      } else if (wifiPhase == 1) {
        // После выбора сети BACK возвращает к списку найденных сетей.
        wifiPhase = 6;
        wifiPassInput[0] = '\0';
        wifiKbLayout = langRU ? 0 : 1; wifiKbCaps = true;
        wifiCursorX = wifiCursorY = 0;
        wifiTargetX = wifiTargetY = 0;
        wifiSmoothX = 0.0f;
        wifiSmoothY = 0.0f;
      } else {
        wifiPhase = 4;
      }
      lastButtonPress = millis();
      return;
    }

    if (wifiPhase == 3) {
      if (digitalRead(PIN_BTN_OK) == LOW) {
        // Возврат в меню с курсором наверху.
        wifiTopMenuIndex = 0;
        wifiTopCursorY = 0.0f;
        wifiPhase = 4;
        lastButtonPress = millis();
      }
    } else if (wifiPhase == 4) {
      bool moved = false;
      if (digitalRead(PIN_BTN_UP) == LOW) {
        wifiTopMenuIndex = (wifiTopMenuIndex > 0) ? wifiTopMenuIndex - 1 : 2; moved = true;
      }
      if (digitalRead(PIN_BTN_DOWN) == LOW) {
        wifiTopMenuIndex = (wifiTopMenuIndex < 2) ? wifiTopMenuIndex + 1 : 0; moved = true;
      }
      if (moved) lastButtonPress = millis();

      if (digitalRead(PIN_BTN_OK) == LOW) {
        if (wifiTopMenuIndex == 0) {
          wifiPhase = 5;
          wifiSavedIndex = 0;
          wifiSavedCursorY = 0.0f;
        } else if (wifiTopMenuIndex == 1) {
          // Сканируем сети и показываем найденные SSID.
          wifiPhase = 6;
          wifiScanIndex = 0;
          wifiScanTop = 0;
          wifiScanCursorY = 0.0f;
          wifiSSIDInput[0] = '\0';
          wifiPassInput[0] = '\0';
          setWifiDisabledByUser(false);
          // Скан НЕ рвёт текущее соединение и не гасит точку доступа веб-пульта:
          // режим только дополняется STA, disconnect не вызываем, скан асинхронный (loop и сервер продолжают работать).
          wifiEnsureSta();
          if (WiFi.status() != WL_CONNECTED) WiFi.disconnect(false, false);   // не подключены — рвать нечего, но скану не мешает попытка коннекта
          WiFi.scanDelete();
          wifiScanCount = 0;
          wifiScanning = true;
          wifiScanStartMs = millis();
          WiFi.scanNetworks(true, true, false, 150);
        } else {
          disableWifiCompletely();
          wifiResultMsg = "WiFi disabled.";
          // После disable — курсор плавно едет наверх.
          wifiTopMenuIndex = 0;
          wifiPhase = 3;
        }
        lastButtonPress = millis();
      }
    } else if (wifiPhase == 6) {
      if (wifiScanning) {
        // ждём результатов скана
      } else if (wifiScanCount <= 0) {
        wifiPhase = 4;
      } else {
        bool moved = false;
        if (digitalRead(PIN_BTN_UP) == LOW) {
          wifiScanIndex = (wifiScanIndex > 0) ? wifiScanIndex - 1 : wifiScanCount - 1; moved = true;
        }
        if (digitalRead(PIN_BTN_DOWN) == LOW) {
          wifiScanIndex = (wifiScanIndex < wifiScanCount - 1) ? wifiScanIndex + 1 : 0; moved = true;
        }
        if (moved) {
          if (wifiScanIndex < wifiScanTop) wifiScanTop = wifiScanIndex;
          if (wifiScanIndex >= wifiScanTop + 4) wifiScanTop = wifiScanIndex - 3;
          lastButtonPress = millis();
        }

        if (digitalRead(PIN_BTN_OK) == LOW) {
          String ssid = WiFi.SSID(wifiScanIndex);
          ssid.toCharArray(wifiSSIDInput, WIFI_SSID_MAX + 1);
          wifiPassInput[0] = '\0';
          wifiKbLayout = langRU ? 0 : 1; wifiKbCaps = true;
          wifiCursorX = wifiCursorY = 0;
          wifiTargetX = wifiTargetY = 0;
          wifiSmoothX = 0.0f;
          wifiSmoothY = 0.0f;
          // Открытую сеть подключаем без пароля, защищённую — через ввод пароля.
          bool openNetwork = (WiFi.encryptionType(wifiScanIndex) == WIFI_AUTH_OPEN);
          WiFi.scanDelete();
          if (openNetwork) {
            netWifiRetried = false;
            wifiConnectNow(wifiSSIDInput, "");
            wifiConnectStart = millis();
            wifiPhase = 2;
          } else {
            wifiPhase = 1;
          }
          lastButtonPress = millis();
        }
      }
    } else if (wifiPhase == 5) {
      int savedCount = getSavedWifiCount();
      if (savedCount <= 0) {
        wifiPhase = 4;
      } else {
        bool moved = false;
        if (digitalRead(PIN_BTN_UP) == LOW) {
          wifiSavedIndex = (wifiSavedIndex > 0) ? wifiSavedIndex - 1 : savedCount - 1; moved = true;
        }
        if (digitalRead(PIN_BTN_DOWN) == LOW) {
          wifiSavedIndex = (wifiSavedIndex < savedCount - 1) ? wifiSavedIndex + 1 : 0; moved = true;
        }
        if (moved) lastButtonPress = millis();

        if (digitalRead(PIN_BTN_OK) == LOW) {
          String ssid = getSavedWifiSSID(wifiSavedIndex);
          String pass = getSavedWifiPass(wifiSavedIndex);
          ssid.toCharArray(wifiSSIDInput, WIFI_SSID_MAX + 1);
          pass.toCharArray(wifiPassInput, WIFI_PASS_MAX + 1);
          setWifiDisabledByUser(false);
          WiFi.setAutoReconnect(true);
          netWifiRetried = false;
          wifiConnectNow(wifiSSIDInput, wifiPassInput);
          wifiConnectStart = millis();
          wifiPhase = 2;
          lastButtonPress = millis();
        }
      }
    } else if (wifiPhase == 0 || wifiPhase == 1) {
      bool moved = false;
      if (digitalRead(PIN_BTN_UP) == LOW && wifiTargetY > 0) { wifiTargetY--; moved = true; }
      if (digitalRead(PIN_BTN_DOWN) == LOW && wifiTargetY < 4) { wifiTargetY++; moved = true; }
      if (digitalRead(PIN_BTN_LEFT) == LOW && sharedKbMove(wifiTargetY, wifiTargetX, -1) != wifiTargetX) { wifiTargetX = sharedKbMove(wifiTargetY, wifiTargetX, -1); moved = true; }
      if (digitalRead(PIN_BTN_RIGHT) == LOW && sharedKbMove(wifiTargetY, wifiTargetX, 1) != wifiTargetX) { wifiTargetX = sharedKbMove(wifiTargetY, wifiTargetX, 1); moved = true; }

      if (moved) {
        wifiCursorX = wifiTargetX;
        wifiCursorY = wifiTargetY;
        lastButtonPress = millis();
      }

      if (digitalRead(PIN_BTN_OK) == LOW) {
        char sel[3] = {0}; wifiKeyAt(wifiTargetY, wifiTargetX, sel);
        char *field = (wifiPhase == 0) ? wifiSSIDInput : wifiPassInput;
        size_t maxLen = (wifiPhase == 0) ? WIFI_SSID_MAX : WIFI_PASS_MAX;
        size_t len = strlen(field);

        const uint8_t role = wifiRoleAt(wifiTargetY, wifiTargetX);
        if (role == 1) {
          sharedKbBackspace(field);
        } else if (role == 2) {
          wifiKbLayout = (wifiKbLayout + 1) % 3;
        } else if (role == 4) {
          wifiKbCaps = !wifiKbCaps;
        } else if (role == 3) {
          if (wifiPhase == 0 && wifiSSIDInput[0] != '\0') {
            wifiPhase = 1;
            wifiKbLayout = langRU ? 0 : 1; wifiKbCaps = true;
            wifiCursorX = wifiCursorY = 0;
            wifiTargetX = wifiTargetY = 0;
            wifiSmoothX = 0.0f;
            wifiSmoothY = 0.0f;
          } else if (wifiPhase == 1) {
            wifiSSIDInput[WIFI_SSID_MAX] = '\0';
            wifiPassInput[WIFI_PASS_MAX] = '\0';
            netWifiRetried = false;
            wifiConnectNow(wifiSSIDInput, wifiPassInput);
            wifiConnectStart = millis();
            wifiPhase = 2;
          }
        } else if (len + strlen(sel) <= maxLen) {
          memcpy(field + len, sel, strlen(sel) + 1);
          if (wifiKbCaps && wifiKbLayout != 2) wifiKbCaps = false;
        }
        lastButtonPress = millis();
      }
    }
  }

  // ---------------- SCAN POLL ----------------
  if (wifiScanning) {
    int16_t sc = WiFi.scanComplete();
    if (sc >= 0) {
      wifiScanCount = sc;
      wifiScanning = false;
    } else if (sc == WIFI_SCAN_FAILED || millis() - wifiScanStartMs > 12000) {
      WiFi.scanDelete();
      wifiScanCount = 0;
      wifiScanning = false;
    }
  }

  // ---------------- CONNECTION STATE ----------------
  if (wifiPhase == 2) {
    if (WiFi.status() == WL_CONNECTED) {
      saveWifiCredentials(wifiSSIDInput, wifiPassInput);
      wifiResultMsg = String("Connected\nIP: ") + WiFi.localIP().toString();
      wifiPhase = 3;
      clockNtpSynced = false;
    } else if (!netWifiRetried && millis() - wifiConnectStart > 7000) {
      netWifiRetried = true;                 // вторая попытка: первое рукопожатие часто срывается
      wifiConnectNow(wifiSSIDInput, wifiPassInput);
    } else if (millis() - wifiConnectStart > 15000) {
      const int mode = (int)WiFi.getMode();
      WiFi.disconnect(true);
      wifiResultMsg = String("Connection failed.\nMode ") + mode + ", RAM " + (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024) +
                      "K\nReason code: " + netWifiReason +
                      (netWifiReason == 201 ? " (not found)" : (netWifiReason == 15 || netWifiReason == 202) ? " (password?)" : "");
      wifiPhase = 3;
    }
  }

  // ---------------- SMOOTH CURSORS ----------------
  // Плавное движение плашки клавиатуры (в клетках 19x10)
  if (millis() - wifiLastAnim > 16) {
    wifiLastAnim = millis();
    wifiSmoothX += (wifiTargetX - wifiSmoothX) * 0.30f;
    wifiSmoothY += (wifiTargetY - wifiSmoothY) * 0.30f;
  }

  // ---------------- DRAW ----------------
  uiRefreshPalette();

  if (wifiPhase == 3) {
    uiClear();
    uiHeader("WIFI", uiP.accent);
    const bool okRes = (WiFi.status() == WL_CONNECTED);
    int y = UI_BODY_Y + 8;
    int start = 0;
    // иконка результата
    const bool offRes = wifiResultMsg.startsWith("WiFi disabled");
    const int ry = UI_BODY_Y + 30;
    display.fillCircle(UI_W / 2, ry, 20, okRes ? uiP.ok : (offRes ? uiP.dim : uiP.bad));
    if (offRes) { display.fillRect(UI_W / 2 - 9, ry - 2, 18, 4, uiP.bg); }
    else if (okRes) { for (int d = 0; d < 4; d++) { display.drawLine(UI_W / 2 - 10, ry + d, UI_W / 2 - 3, ry + 7 + d, uiP.bg); display.drawLine(UI_W / 2 - 3, ry + 7 + d, UI_W / 2 + 10, ry - 7 + d, uiP.bg); } }
    else { for (int d = 0; d < 4; d++) { display.drawLine(UI_W / 2 - 8 + d, ry - 8, UI_W / 2 + 8 + d, ry + 8, uiP.bg); display.drawLine(UI_W / 2 + 8 + d, ry - 8, UI_W / 2 - 8 + d, ry + 8, uiP.bg); } }
    y = UI_BODY_Y + 62;
    const int firstY = y;
    for (int i = 0; i <= (int)wifiResultMsg.length(); i++) {
      if (i == (int)wifiResultMsg.length() || wifiResultMsg[i] == '\n') {
        String ln = wifiResultMsg.substring(start, i);
        if (y == firstY) uiText2C(UI_W / 2, y, ln.c_str(), uiP.fg);
        else             uiTextC(UI_W / 2, y, ln.c_str(), uiP.dim);
        y += (y == firstY) ? 24 : 13;
        start = i + 1;
      }
    }
    uiFooter("OK: MENU");
    display.display();
    return;
  }

  if (wifiPhase == 2) {
    uiClear();
    uiHeader("WIFI", uiP.accent);
    // вращающаяся «радуга» из дуг: три точки бегут по кругу
    const int cx = UI_W / 2, cy = UI_BODY_Y + 40;
    for (int i = 0; i < 8; i++) {
      float ang = (millis() / 120.0f) + i * 0.785f;
      int dx = (int)lroundf(cosf(ang) * 22), dy = (int)lroundf(sinf(ang) * 22);
      display.fillCircle(cx + dx, cy + dy, 3, uiMix(uiP.panelHi, uiP.accent, i / 7.0f));
    }
    char ssid[34];
    snprintf(ssid, sizeof(ssid), "%.20s", wifiSSIDInput);
    uiText2C(UI_W / 2, UI_BODY_Y + 84, ssid, uiP.fg);
    int dots = (millis() / 350) % 4;
    char c[16] = "Connecting";
    for (int i = 0; i < dots; i++) strcat(c, ".");
    uiTextC(UI_W / 2, UI_BODY_Y + 110, c, uiP.dim);
    uiFooter("BACK: EXIT");
    display.display();
    return;
  }

  // ---------- СПИСКИ ----------
  if (wifiPhase == 4) {
    wifiDrawList("WIFI", 3, wifiTopMenuIndex, 0);
    return;
  }
  if (wifiPhase == 6) {
    if (wifiScanning) {                                  // асинхронный скан: крутилка вместо зависшего экрана
      uiClear();
      uiHeader("SELECT WIFI", uiP.accent);
      const int cx = UI_W / 2, cy = UI_BODY_Y + 46;
      for (int i = 0; i < 8; i++) {
        float ang = (millis() / 120.0f) + i * 0.785f;
        int dx = (int)lroundf(cosf(ang) * 22), dy = (int)lroundf(sinf(ang) * 22);
        display.fillCircle(cx + dx, cy + dy, 3, uiMix(uiP.panelHi, uiP.accent, i / 7.0f));
      }
      int dots = (millis() / 350) % 4;
      char c[16] = "Scanning";
      for (int i = 0; i < dots; i++) strcat(c, ".");
      uiText2C(UI_W / 2, UI_BODY_Y + 92, c, uiP.dim);
      uiFooter("BACK: EXIT");
      display.display();
      return;
    }
    if (wifiScanCount <= 0) { wifiDrawList("SELECT WIFI", 0, 0, 2); return; }
    wifiDrawList("SELECT WIFI", wifiScanCount, wifiScanIndex, 2);
    return;
  }
  if (wifiPhase == 5) {
    wifiDrawList("SAVED NETWORKS", getSavedWifiCount(), wifiSavedIndex, 1);
    return;
  }

  // ---------------- KEYBOARD ----------------
  const char* modeTag = wifiKbLayout == 0 ? "РУ" : (wifiKbLayout == 1 ? "EN" : "123");
  uiKbDraw("WIFI", wifiPhase == 0 ? "SSID " : "PASS ", wifiPhase == 0 ? wifiSSIDInput : wifiPassInput,
           wifiPhase == 1, wifiKeyAt, wifiRoleAt, wifiSmoothX, wifiSmoothY, wifiTargetX, wifiTargetY, modeTag);
  display.display();
}

#endif