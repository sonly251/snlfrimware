#ifndef _snl_ledapp_h
#define _snl_ledapp_h
// ============================================================================
//  ledapp.h — приложение «LED» (Утилиты -> LED): управление встроенным RGB-светодиодом (WS2812, GPIO48).
//
//  • 11 режимов: OFF, SOLID, BREATHE, RAINBOW, STROBE, POLICE, CANDLE, HEART, SOS, DISCO, WIFI.
//    WIFI — светодиод как индикатор сети: зелёная вспышка = подключено, синий двойной = точка доступа,
//    жёлтый = ищет сеть, тусклый красный = Wi-Fi выключен.
//  • Цвет (72 оттенка + белый), яркость 1..10, скорость 1..10, строка SCREEN — погасить экран (светодиод остаётся, любая кнопка включает экран).
//  • Эффект работает В ФОНЕ: из приложения можно выйти (BACK), светодиод продолжит светиться.
//    Фоновую работу обеспечивает ledService() — вызывается из loop() и не блокирует его.
//  • Перед сном (light sleep из меню) светодиод гасится: ledForceOff().
//  • Команда в консоли:  snldo led [off|on|<режим>|<цвет>|hue N|bri N|speed N|list]
//
//  Управление в приложении: UP/DOWN — строка, LEFT/RIGHT — значение, OK — вкл/выкл (запоминает режим), BACK — выход.
//  Настройки лежат в EEPROM по адресам 46..51 (свободны: BIOS занимает 40..45, EEPROM.begin(64)).
//  Если при сборке «rgbLedWrite не объявлена» — добавьте в начало скетча  #define SNL_LED_USE_NEOPIXEL 1.
// ============================================================================

#include <Arduino.h>
#include <EEPROM.h>
#include <WiFi.h>
#include <math.h>

#ifndef PIN_RGB_LED
#define PIN_RGB_LED 48
#endif

// ---- EEPROM ----
#define EE_LED_MODE   46    // режим 0..10
#define EE_LED_COLOR  47    // 0..71 = оттенок*5°, 72 = белый
#define EE_LED_BRI    48    // 1..10
#define EE_LED_SPD    49    // 1..10
#define EE_LED_BOOT   50    // (не используется, оставлен для совместимости)
#define EE_LED_SIG    51    // 0xC7 — настройки LED уже записывались
#define EE_LED_PIN    52    // пин светодиода, если выбран командой `snldo led pin N` (0xFF/0 = PIN_RGB_LED)

enum LedMode : uint8_t { LM_OFF, LM_SOLID, LM_BREATHE, LM_RAINBOW, LM_STROBE, LM_POLICE, LM_CANDLE, LM_HEART,
                         LM_SOS, LM_DISCO, LM_WIFI, LM_COUNT };
static const char* const LED_MODE_NAMES[LM_COUNT] = {"OFF", "SOLID", "BREATHE", "RAINBOW", "STROBE", "POLICE",
                                                      "CANDLE", "HEART", "SOS", "DISCO", "WIFI"};
#define LED_WHITE_IDX 72
#define LED_ROWS 5

static uint8_t  ledMode = LM_OFF, ledLastOn = LM_SOLID;
static uint8_t  ledPin = PIN_RGB_LED;
static uint8_t  ledColorIdx = 24, ledBri = 6, ledSpd = 5;
static bool     ledDirty = false;
static uint32_t ledDirtyAt = 0;
static uint32_t ledLastTick = 0, ledHwRefresh = 0;
static uint8_t  ledHw[3] = {0, 0, 0};          // что сейчас на светодиоде
static uint8_t  ledPrev[3] = {0, 0, 0};        // цвет эффекта без учёта яркости (для превью на экране)

// ---------------------------------------------------------------- железо
static inline void ledHwWrite(uint8_t r, uint8_t g, uint8_t b) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3 && !defined(SNL_LED_USE_NEOPIXEL)
  rgbLedWrite(ledPin, r, g, b);
#else
  neopixelWrite(ledPin, r, g, b);
#endif
  ledHw[0] = r; ledHw[1] = g; ledHw[2] = b;
  ledHwRefresh = millis();
}

// Погасить сразу (перед сном и т.п.). Служба сама продолжит после пробуждения.
static void ledForceOff() { ledHwWrite(0, 0, 0); }

// ---------------------------------------------------------------- цвет
static void ledHsv(uint16_t h, uint8_t& r, uint8_t& g, uint8_t& b) {      // S = V = 1
  h %= 360;
  uint8_t region = h / 60, x = (uint8_t)((h % 60) * 255 / 60);
  switch (region) {
    case 0:  r = 255;     g = x;       b = 0;       break;
    case 1:  r = 255 - x; g = 255;     b = 0;       break;
    case 2:  r = 0;       g = 255;     b = x;       break;
    case 3:  r = 0;       g = 255 - x; b = 255;     break;
    case 4:  r = x;       g = 0;       b = 255;     break;
    default: r = 255;     g = 0;       b = 255 - x; break;
  }
}
static void ledPickedColor(uint8_t& r, uint8_t& g, uint8_t& b) {
  if (ledColorIdx >= LED_WHITE_IDX) { r = g = b = 255; return; }
  ledHsv((uint16_t)ledColorIdx * 5, r, g, b);
}
static inline float ledBump(float x, float c, float w) {                  // треугольный импульс 0..1
  float d = fabsf(x - c);
  return d >= w ? 0.0f : 1.0f - d / w;
}
// Какие режимы используют выбранный цвет / скорость (для затемнения строк в интерфейсе)
static bool ledModeUsesColor(uint8_t m) { return m == LM_SOLID || m == LM_BREATHE || m == LM_STROBE || m == LM_HEART || m == LM_SOS; }

// ---------------------------------------------------------------- настройки
static void ledSave() {
  EEPROM.write(EE_LED_MODE, ledMode);
  EEPROM.write(EE_LED_COLOR, ledColorIdx);
  EEPROM.write(EE_LED_BRI, ledBri);
  EEPROM.write(EE_LED_SPD, ledSpd);
  EEPROM.write(EE_LED_SIG, 0xC7);
  EEPROM.commit();
  ledDirty = false;
}
static void ledTouch() { ledDirty = true; ledDirtyAt = millis(); }

// Допустимый пин для светодиода: не занят кнопками/дисплеем/звуком, не flash/PSRAM/USB/UART/strapping.
static bool ledPinAllowed(int p) {
  if (p < 1 || p > 48) return false;
  if ((p >= 26 && p <= 37) || p == 19 || p == 20 || p == 0 || p == 43 || p == 44 || p == 45 || p == 46) return false;
  if (p == PIN_RGB_LED) return true;
  for (int i = 0; i < SNL_PIN_COUNT; i++) if (SNL_PINS[i] == p) return false;
  return true;
}

// Вызывается один раз при старте, после EEPROM.begin().
void ledInit() {
  uint8_t sp = EEPROM.read(EE_LED_PIN);
  if (sp != 0xFF && sp != 0 && ledPinAllowed(sp)) ledPin = sp;
  if (EEPROM.read(EE_LED_SIG) == 0xC7) {
    uint8_t m = EEPROM.read(EE_LED_MODE), c = EEPROM.read(EE_LED_COLOR);
    uint8_t b = EEPROM.read(EE_LED_BRI),  s = EEPROM.read(EE_LED_SPD);
    ledColorIdx = c <= LED_WHITE_IDX ? c : 24;
    ledBri = (b >= 1 && b <= 10) ? b : 6;
    ledSpd = (s >= 1 && s <= 10) ? s : 5;
    ledMode = LM_OFF;                                      // при включении светодиод тёмный
    if (m > LM_OFF && m < LM_COUNT) ledLastOn = m;
  }
  ledHwWrite(0, 0, 0);                                     // WS2812 после включения может светиться случайным цветом
  Serial.printf("[LED] WS2812 on GPIO%d\n", (int)ledPin);
}

static void ledSetMode(uint8_t m) {
  if (m >= LM_COUNT) return;
  ledMode = m;
  if (m != LM_OFF) ledLastOn = m;
  ledTouch();
}

// ---------------------------------------------------------------- эффекты
// По режиму и времени возвращает цвет эффекта (r,g,b — полная шкала) и уровень lv 0..255.
static void ledEffect(uint32_t t, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& lv) {
  const int sp = ledSpd;
  ledPickedColor(r, g, b);
  lv = 255;
  switch (ledMode) {
    case LM_OFF: lv = 0; break;
    case LM_SOLID: break;

    case LM_BREATHE: {
      uint32_t period = 6500 - (uint32_t)(sp - 1) * 600;
      float ph = (float)(t % period) / (float)period;
      float v = 0.5f - 0.5f * cosf(ph * 6.2831853f);
      lv = (uint8_t)(v * v * 255.0f);                                  // квадрат — «дыхание» выглядит ровнее
    } break;

    case LM_RAINBOW: {
      float h = fmodf((float)t * 0.012f * sp, 360.0f);
      ledHsv((uint16_t)h, r, g, b);
    } break;

    case LM_STROBE: {
      uint32_t period = 600 - (uint32_t)(sp - 1) * 55;
      lv = (t % period) < 40 ? 255 : 0;
    } break;

    case LM_POLICE: {
      uint32_t u = 90 - sp * 6;                                        // 84..30 мс на шаг
      uint32_t step = (t / u) % 14;                                    // 3 красных, 3 синих вспышки, пауза
      lv = (step < 12 && (step % 2) == 0) ? 255 : 0;
      if (step < 6) { r = 255; g = 0; b = 0; } else { r = 0; g = 0; b = 255; }
    } break;

    case LM_CANDLE: {
      static float cl = 200, target = 200;
      static uint32_t nextAt = 0;
      if (t >= nextAt) {
        target = (float)random(110, 256);
        nextAt = t + (uint32_t)random(30, 110) * (11 - sp) / 5 + 15;
      }
      cl += (target - cl) * 0.25f;
      r = 255; g = 85; b = 8;
      lv = (uint8_t)cl;
    } break;

    case LM_HEART: {
      uint32_t cycle = 2400 - sp * 180;                                // 2220..600 мс
      float ph = (float)(t % cycle) / (float)cycle;
      float v = fmaxf(ledBump(ph, 0.08f, 0.08f), 0.75f * ledBump(ph, 0.30f, 0.08f));
      lv = (uint8_t)(v * v * 255.0f);
    } break;

    case LM_SOS: {
      static const uint8_t seq[18] = {1,1,1,1,1,3, 3,1,3,1,3,3, 1,1,1,1,1,7};   // чередуются «горит / пауза» в единицах u
      uint32_t u = 260 - sp * 20;                                      // 240..60 мс
      uint32_t pos = t % (34 * u), acc = 0;
      lv = 0;
      for (int i = 0; i < 18; i++) {
        acc += (uint32_t)seq[i] * u;
        if (pos < acc) { lv = (i % 2 == 0) ? 255 : 0; break; }
      }
    } break;

    case LM_DISCO: {
      static uint32_t lastBeat = 0xFFFFFFFF;
      static uint16_t hue = 0;
      uint32_t beatMs = 700 - sp * 55;                                 // 645..150 мс
      uint32_t beat = t / beatMs;
      if (beat != lastBeat) { lastBeat = beat; hue = (uint16_t)random(360); }
      float f = (float)(t % beatMs) / (float)beatMs;
      float v = (1.0f - f) * (1.0f - f);
      ledHsv(hue, r, g, b);
      lv = (uint8_t)(v * 255.0f);
    } break;

    case LM_WIFI: {
      wifi_mode_t wm = WiFi.getMode();
      uint32_t p;
      lv = 0;
      if (WiFi.status() == WL_CONNECTED) {                             // зелёная вспышка раз в 3 с
        r = 0; g = 255; b = 0;
        p = t % 3000; lv = p < 120 ? 255 : 0;
      } else if (wm & WIFI_AP) {                                       // точка доступа: синие двойные вспышки
        r = 0; g = 60; b = 255;
        p = t % 1600; lv = (p < 90 || (p >= 220 && p < 310)) ? 255 : 0;
      } else if (wm & WIFI_STA) {                                      // ищет сеть: жёлтое мигание
        r = 255; g = 150; b = 0;
        p = t % 1000; lv = p < 300 ? 255 : 0;
      } else {                                                         // Wi-Fi выключен: тусклая красная точка
        r = 255; g = 0; b = 0;
        p = t % 5000; lv = p < 80 ? 70 : 0;
      }
    } break;

    default: lv = 0; break;
  }
}

// Фоновая служба: вызывать из loop() каждый проход. Пишет в светодиод ~60 раз/с и только при изменении.
void ledService() {
  uint32_t now = millis();
  if (now - ledLastTick < 15) return;
  ledLastTick = now;

  if (ledDirty && now - ledDirtyAt > 2500) ledSave();                  // не мучаем flash на каждый щелчок

  uint8_t r, g, b, lv;
  ledEffect(now, r, g, b, lv);
  ledPrev[0] = (uint8_t)((uint16_t)r * lv / 255);
  ledPrev[1] = (uint8_t)((uint16_t)g * lv / 255);
  ledPrev[2] = (uint8_t)((uint16_t)b * lv / 255);

  const uint16_t scale = (uint16_t)ledBri * ledBri * 255 / 100;        // 1..10 -> 2..255, квадратично
  uint8_t R = (uint8_t)((uint32_t)ledPrev[0] * scale / 255);
  uint8_t G = (uint8_t)((uint32_t)ledPrev[1] * scale / 255);
  uint8_t B = (uint8_t)((uint32_t)ledPrev[2] * scale / 255);

  bool changed = (R != ledHw[0] || G != ledHw[1] || B != ledHw[2]);
  bool lit = (R | G | B) != 0;
  if (changed || (lit && now - ledHwRefresh > 2000)) ledHwWrite(R, G, B);
}

// ---------------------------------------------------------------- команда консоли: snldo led ...
static String ledStatusText() {
  String s = "LED pin " + String((int)ledPin) + ": ";
  s += LED_MODE_NAMES[ledMode];
  s += " bri " + String(ledBri) + " spd " + String(ledSpd);
  return s;
}
String ledCmd(String a) {                       // a — аргументы в нижнем регистре
  a.trim();
  if (a == "" || a == "status") return ledStatusText();
  if (a == "list") {
    String s = "Modes:";
    for (int i = 0; i < LM_COUNT; i++) { s += (i % 4 == 0) ? "\n" : " "; s += LED_MODE_NAMES[i]; }
    s += "\nColors: red orange yellow\n green cyan blue purple\n pink white | hue 0-359";
    return s;
  }
  if (a == "on")  { ledSetMode(ledLastOn); return ledStatusText(); }
  if (a == "test") {                                                   // R, G, B, белый на полной яркости — проверка пина
    static const uint8_t T[4][3] = {{255,0,0},{0,255,0},{0,0,255},{255,255,255}};
    for (int i = 0; i < 4; i++) { ledHwWrite(T[i][0], T[i][1], T[i][2]); delay(600); feedLoopWDT(); }
    ledHwWrite(0, 0, 0); ledHw[0] = ledHw[1] = ledHw[2] = 0;
    return "Test: R G B W on GPIO" + String((int)ledPin) + ".\nNo light? snldo led pin 38";
  }
  for (int i = 0; i < LM_COUNT; i++) {
    String n = LED_MODE_NAMES[i]; n.toLowerCase();
    if (a == n) { ledSetMode(i); return ledStatusText(); }
  }
  if (a == "heartbeat") { ledSetMode(LM_HEART); return ledStatusText(); }
  int sp = a.indexOf(' ');
  if (a.startsWith("pin")) {                                           // snldo led pin 38 | pin 48
    int p = sp > 0 ? a.substring(sp + 1).toInt() : 0;
    if (!ledPinAllowed(p)) return "Usage: led pin 38|48 (free GPIO)";
    ledHwWrite(0, 0, 0);                                               // старый пин гасим
    ledPin = p;
    EEPROM.write(EE_LED_PIN, ledPin); EEPROM.commit();
    ledHwWrite(0, 0, 0);
    return "LED pin " + String(p) + " saved. Try: led test";
  }
  String key = sp > 0 ? a.substring(0, sp) : a, val = sp > 0 ? a.substring(sp + 1) : "";
  val.trim();
  if (key == "bri" || key == "bright" || key == "speed" || key == "spd") {
    int v = val.toInt();
    if (v < 1 || v > 10) return "Usage: led " + key + " 1-10";
    if (key[0] == 'b') ledBri = v; else ledSpd = v;
    ledTouch();
    return ledStatusText();
  }
  struct NC { const char* n; int idx; };
  static const NC names[] = {{"red", 0}, {"orange", 6}, {"yellow", 12}, {"lime", 18}, {"green", 24}, {"cyan", 36},
                             {"blue", 48}, {"purple", 55}, {"pink", 64}, {"white", LED_WHITE_IDX}};
  int idx = -1;
  if (key == "hue") {
    if (val.length() == 0) return "Usage: led hue 0-359";
    int h = val.toInt();
    if (h < 0 || h > 359) return "Usage: led hue 0-359";
    idx = ((h + 2) / 5) % 72;
  } else {
    for (auto& c : names) if (a == c.n) idx = c.idx;
  }
  if (idx < 0) return "led: unknown. Try: led list";
  ledColorIdx = idx;
  if (!ledModeUsesColor(ledMode)) ledMode = LM_SOLID;
  ledLastOn = ledMode;
  ledTouch();
  return ledStatusText();
}

// ---------------------------------------------------------------- экран приложения
static int   ledRow = 0;
static UiKey lkL, lkR, lkU, lkD, lkO, lkB;

void initLedApp() {
  ledRow = 0;
  uiKeyInit(lkL, PIN_BTN_LEFT); uiKeyInit(lkR, PIN_BTN_RIGHT); uiKeyInit(lkU, PIN_BTN_UP);
  uiKeyInit(lkD, PIN_BTN_DOWN); uiKeyInit(lkO, PIN_BTN_OK);    uiKeyInit(lkB, PIN_BTN_BACK);
}

#define LED_RX   124            // правая колонка: левый край
#define LED_RW   (UI_W - LED_RX - 8)
#define LED_VX   (LED_RX + 64)   // начало значения
#define LED_VW   (LED_RW - 64 - 22)
#define LED_RH   24
static void ledDrawRowBase(int y, bool sel, const char* label, bool dim) {
  if (sel) {
    display.fillRoundRect(LED_RX, y, LED_RW, LED_RH - 3, 5, uiP.panelHi);
    display.fillRect(LED_RX, y + 3, 3, LED_RH - 9, uiP.accent);
  }
  uiText(LED_RX + 10, y + 7, label, dim ? uiP.line : (sel ? uiP.fg : uiP.dim));
}
static void ledDrawArrows(int y) {
  display.fillTriangle(LED_VX - 6, y + 10, LED_VX - 1, y + 5, LED_VX - 1, y + 15, uiP.accent);                       // ◄
  display.fillTriangle(LED_RX + LED_RW - 5, y + 10, LED_RX + LED_RW - 10, y + 5, LED_RX + LED_RW - 10, y + 15, uiP.accent);  // ►
  display.fillTriangle(LED_RX + LED_RW - 5, y + 10, LED_RX + LED_RW - 10, y + 5, LED_RX + LED_RW - 10, y + 15, uiP.accent);
}

// Погасить экран; светодиод продолжает работать, любая кнопка включает экран обратно (см. cmdScreenOff в loop()).
static void ledScreenOff() {
  if (ledDirty) ledSave();
  // Сначала дождаться отпускания кнопок: иначе нажатие, которым выбрали «SCREEN», сразу же включит экран обратно.
  const uint8_t pins[6] = {PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_OK, PIN_BTN_BACK};
  uint32_t t0 = millis();
  while (millis() - t0 < 1500) {
    bool any = false;
    for (int i = 0; i < 6; i++) if (digitalRead(pins[i]) == LOW) any = true;
    if (!any) break;
    delay(10);
  }
  delay(120);                                                          // антидребезг после отпускания
  display.setPanelPower(false);
  cmdScreenOff = true;
}

void runLedApp() {
  uint8_t eL = uiKey(lkL, PIN_BTN_LEFT, true, 350, 70);
  uint8_t eR = uiKey(lkR, PIN_BTN_RIGHT, true, 350, 70);
  uint8_t eU = uiKey(lkU, PIN_BTN_UP, true, 380, 140);
  uint8_t eD = uiKey(lkD, PIN_BTN_DOWN, true, 380, 140);
  uint8_t eO = uiKey(lkO, PIN_BTN_OK, false);
  uint8_t eB = uiKey(lkB, PIN_BTN_BACK, false);

  if (eB == UI_KEY_PRESS) {
    if (ledDirty) ledSave();
    changeState(APPS_MENU);                                            // remapMenuTarget вернёт в «Утилиты»
    lastButtonPress = millis();
    return;
  }
  if (eU) ledRow = (ledRow + LED_ROWS - 1) % LED_ROWS;
  if (eD) ledRow = (ledRow + 1) % LED_ROWS;

  if (eO == UI_KEY_PRESS && ledRow == 4) {                             // строка SCREEN: OK гасит экран
    ledScreenOff();
    return;
  }
  if (eO == UI_KEY_PRESS) {                                            // быстрое вкл/выкл
    if (ledMode == LM_OFF) ledSetMode(ledLastOn); else ledSetMode(LM_OFF);
  }

  int d = (eR ? 1 : 0) - (eL ? 1 : 0);
  if (d) {
    switch (ledRow) {
      case 0: {                                                        // режим: только по нажатию, без автоповтора
        int dm = (eR == UI_KEY_PRESS ? 1 : 0) - (eL == UI_KEY_PRESS ? 1 : 0);
        if (dm) ledSetMode((ledMode + LM_COUNT + dm) % LM_COUNT);
      } break;
      case 1:
        ledColorIdx = (ledColorIdx + (LED_WHITE_IDX + 1) + d) % (LED_WHITE_IDX + 1);
        if (ledMode == LM_OFF) ledMode = ledLastOn;                    // меняешь цвет — значит хочешь видеть
        ledTouch();
        break;
      case 2: ledBri = constrain((int)ledBri + d, 1, 10); ledTouch(); break;
      case 3: ledSpd = constrain((int)ledSpd + d, 1, 10); ledTouch(); break;
      case 4: if (eL == UI_KEY_PRESS || eR == UI_KEY_PRESS) ledScreenOff(); break;
    }
  }

  ledService();                                                        // свежий кадр эффекта для превью (идемпотентно)

  uiRefreshPalette();
  uiClear();
  uiHeader("LED", uiP.accent2);

  // ---- превью слева: «светодиод» с ореолом ----
  const int cx = 62, cy = UI_BODY_Y + 58, rad = 34;
  uint16_t glowBase = uiP.bg;
  bool on = (ledMode != LM_OFF);
  uint8_t pr = ledPrev[0], pg = ledPrev[1], pb = ledPrev[2];
  uint8_t pm = max(pr, max(pg, pb));
  uint16_t col = uiP.panelHi;
  if (pm > 0) {                                                        // растягиваем, чтобы слабый цвет был виден на экране
    float k = (40.0f + 215.0f * pm / 255.0f) / pm;
    col = uiSafe(uiRGB((uint8_t)min(255.0f, pr * k), (uint8_t)min(255.0f, pg * k), (uint8_t)min(255.0f, pb * k)));
  }
  if (pm > 30) {
    display.fillCircle(cx, cy, rad + 12, uiMix(glowBase, col, 0.14f));
    display.fillCircle(cx, cy, rad + 6, uiMix(glowBase, col, 0.28f));
    display.fillCircle(cx, cy, rad + 2, uiMix(glowBase, col, 0.45f));
  }
  display.fillCircle(cx, cy, rad, col);
  display.drawCircle(cx, cy, rad, on ? uiP.fg : uiP.line);
  display.drawCircle(cx, cy, rad - 1, on ? uiP.fg : uiP.line);
  if (pm > 60) display.fillCircle(cx - 12, cy - 12, 7, uiMix(col, uiSafe(0xFFFF), 0.55f));   // блик
  uiTextC(cx, cy + rad + 14, on ? LED_MODE_NAMES[ledMode] : "OFF", on ? uiP.ok : uiP.dim);

  // ---- строки справа ----
  const int y0 = UI_BODY_Y + 2, dy = LED_RH + 2;
  const int vcx = LED_VX + LED_VW / 2;
  // MODE
  ledDrawRowBase(y0, ledRow == 0, "MODE", false);
  uiTextC(vcx, y0 + 7, LED_MODE_NAMES[ledMode], ledRow == 0 ? uiP.fg : uiP.dim);
  if (ledRow == 0) ledDrawArrows(y0);
  // COLOR
  int y = y0 + dy;
  ledDrawRowBase(y, ledRow == 1, "COLOR", false);
  for (int px = 0; px < LED_VW - 14; px++) display.drawFastVLine(LED_VX + px, y + 6, 8, uiHSV(px * 360.0f / (LED_VW - 14), 1.0f, 1.0f));
  display.fillRect(LED_VX + LED_VW - 12, y + 6, 12, 8, uiSafe(0xFFFF));
  if (ledColorIdx < LED_WHITE_IDX) display.drawRect(LED_VX + (int)ledColorIdx * (LED_VW - 15) / 71 - 1, y + 3, 3, 14, uiP.fg);
  else display.drawRect(LED_VX + LED_VW - 14, y + 4, 16, 12, uiP.fg);
  if (ledRow == 1) ledDrawArrows(y);
  // BRIGHT
  y += dy;
  char nb[8];
  ledDrawRowBase(y, ledRow == 2, "BRIGHT", false);
  uiBar(LED_VX, y + 6, LED_VW - 24, 8, ledBri / 10.0f, ledRow == 2 ? uiP.accent : uiP.dim, uiP.panelHi);
  snprintf(nb, sizeof(nb), "%d", ledBri); uiTextR(LED_VX + LED_VW, y + 7, nb, ledRow == 2 ? uiP.fg : uiP.dim);
  if (ledRow == 2) ledDrawArrows(y);
  // SPEED
  y += dy;
  ledDrawRowBase(y, ledRow == 3, "RATE", false);
  uiBar(LED_VX, y + 6, LED_VW - 24, 8, ledSpd / 10.0f, ledRow == 3 ? uiP.accent : uiP.dim, uiP.panelHi);
  snprintf(nb, sizeof(nb), "%d", ledSpd); uiTextR(LED_VX + LED_VW, y + 7, nb, ledRow == 3 ? uiP.fg : uiP.dim);
  if (ledRow == 3) ledDrawArrows(y);
  // SCREEN
  y += dy;
  ledDrawRowBase(y, ledRow == 4, "SCREEN", false);
  uiTextC(vcx, y + 7, "OFF", ledRow == 4 ? uiP.fg : uiP.dim);
  if (ledRow == 4) ledDrawArrows(y);

  uiFooter("UP/DN:ROW <>:SET OK:ON/OFF");
  display.display();
}

#endif
