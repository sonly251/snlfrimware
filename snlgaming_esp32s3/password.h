#ifndef _snl_password_h
#define _snl_password_h
// ============================================================================
//  SNL PASSWORD — защита устройства паролем
//
//  * Пароль: Настройки -> PASSWORD (включить / изменить / отключить). Весь ввод — экранная клавиатура 8x5.
//  * При включённой защите после загрузки показывается экран блокировки (состояние LOCK_SCREEN).
//    Любой переход в другой экран, пока устройство заблокировано, перехватывает pwGuard() в changeState().
//  * Индивидуальный номер (12 цифр) создаётся один раз при первом запуске из аппаратного ГСЧ + eFuse MAC и
//    хранится в NVS (namespace "snlsec", ключ "id"). Обновление прошивки (OTA, смена слота) NVS не трогает,
//    поэтому номер не меняется. Показ: About (двойное OK) и BIOS -> Main -> System Information -> Ind. No.
//  * Сброс забытого пароля: BIOS -> Advanced -> Password Recovery -> Recover Password (ввод номера).
//    BIOS открывается без пароля (3 x BACK при загрузке).
//  * В NVS лежит только соль и SHA-256 хеш (1000 раундов), сам пароль не хранится.
//    Счётчики неудачных попыток тоже в NVS: после 3 ошибок вводится пауза 5..60 с, перезагрузка её не обходит.
// ============================================================================
#include <Preferences.h>
#include <esp_system.h>
#include "mbedtls/sha256.h"

#define PW_NS       "snlsec"
#define PW_MIN      4
#define PW_MAX      16
#define PW_ID_MAX   1000000000000ULL      // 12 цифр
#define PW_ID_MIN   100000000000ULL       // без ведущего нуля

static bool     pwEnabled   = false;      // защита включена
static bool     pwUnlocked  = true;       // в этом сеансе пароль уже введён (или защиты нет)
static uint64_t pwDevId     = 0;          // индивидуальный номер
static uint8_t  pwSalt[16];
static uint8_t  pwHash[32];
static uint8_t  pwFails     = 0;          // подряд неверных паролей
static uint8_t  pwRecFails  = 0;          // подряд неверных номеров в Password Recovery
static unsigned long pwBlockUntil    = 0;
static unsigned long pwRecBlockUntil = 0;
static int      pwPending   = MAIN_MENU;  // куда идти после разблокировки

bool pwIsLocked() { return pwEnabled && !pwUnlocked; }

// ---------------------------------------------------------------- хеш пароля
static void pwHashCompute(const uint8_t* salt, const char* pw, uint8_t* out) {
  uint8_t in[16 + PW_MAX + 2];
  size_t n = strlen(pw);
  if (n > PW_MAX) n = PW_MAX;
  memcpy(in, salt, 16);
  memcpy(in + 16, pw, n);
  mbedtls_sha256(in, 16 + n, out, 0);
  uint8_t t[48];
  for (int i = 0; i < 1000; i++) {
    memcpy(t, out, 32);
    memcpy(t + 32, salt, 16);
    mbedtls_sha256(t, 48, out, 0);
  }
  memset(in, 0, sizeof(in));
  memset(t, 0, sizeof(t));
}

static bool pwVerify(const char* pw) {
  if (!pwEnabled) return true;
  uint8_t h[32];
  pwHashCompute(pwSalt, pw, h);
  uint8_t diff = 0;                                   // сравнение за постоянное время
  for (int i = 0; i < 32; i++) diff |= h[i] ^ pwHash[i];
  memset(h, 0, sizeof(h));
  return diff == 0;
}

// ---------------------------------------------------------------- NVS
static uint32_t pwPenaltyMs(uint8_t fails) {          // 0,0,0, 5, 10, 20, 40, 60, 60 ... секунд
  if (fails < 3) return 0;
  uint32_t sh = fails - 3; if (sh > 4) sh = 4;
  uint32_t s = 5u << sh; if (s > 60) s = 60;
  return s * 1000UL;
}

static void pwStoreCounter(const char* key, uint8_t v) {
  Preferences p;
  if (!p.begin(PW_NS, false)) return;
  p.putUChar(key, v);
  p.end();
}

static void pwStoreSecret() {
  Preferences p;
  if (!p.begin(PW_NS, false)) return;
  if (pwEnabled) {
    p.putBytes("salt", pwSalt, 16);
    p.putBytes("hash", pwHash, 32);
    p.putUChar("on", 1);                              // флаг — последним: недописанный пароль не включится
  } else {
    p.putUChar("on", 0);
    p.remove("salt");
    p.remove("hash");
  }
  p.putUChar("fails", 0);
  p.end();
}

static void pwGenerateId(Preferences& p) {
  uint64_t r = ((uint64_t)esp_random() << 32) | esp_random();
  r ^= ESP.getEfuseMac() * 0x9E3779B97F4A7C15ULL;
  r ^= (uint64_t)esp_random() * 0xBF58476D1CE4E5B9ULL;
  r ^= ((uint64_t)micros() << 17);
  uint64_t id = r % PW_ID_MAX;
  if (id < PW_ID_MIN) id += PW_ID_MIN;
  p.putULong64("id", id);
  pwDevId = id;
}

// Вызывается из setup(): читает (или один раз создаёт) номер, загружает защиту
static void pwBegin() {
  Preferences p;
  if (!p.begin(PW_NS, false)) { pwEnabled = false; pwUnlocked = true; pwDevId = 0; return; }
  uint64_t id = p.getULong64("id", 0);
  if (id < PW_ID_MIN || id >= PW_ID_MAX) pwGenerateId(p);   // только если номера ещё нет
  else pwDevId = id;

  bool on = p.getUChar("on", 0) == 1;
  if (on && p.getBytesLength("salt") == 16 && p.getBytesLength("hash") == 32) {
    p.getBytes("salt", pwSalt, 16);
    p.getBytes("hash", pwHash, 32);
    pwEnabled = true;
  } else {
    pwEnabled = false;
  }
  pwFails    = p.getUChar("fails", 0);
  pwRecFails = p.getUChar("rfails", 0);
  p.end();

  pwUnlocked      = !pwEnabled;
  pwBlockUntil    = millis() + pwPenaltyMs(pwFails);
  pwRecBlockUntil = millis() + pwPenaltyMs(pwRecFails);
}

static void pwSetPassword(const char* pw) {
  esp_fill_random(pwSalt, sizeof(pwSalt));
  pwHashCompute(pwSalt, pw, pwHash);
  pwEnabled = true;
  pwUnlocked = true;
  pwFails = 0;
  pwStoreSecret();
}

static void pwDisable() {
  pwEnabled = false;
  pwUnlocked = true;
  pwFails = 0;
  pwStoreSecret();
}

static void pwFailAdd() {
  if (pwFails < 250) pwFails++;
  pwStoreCounter("fails", pwFails);
  pwBlockUntil = millis() + pwPenaltyMs(pwFails);
}
static void pwFailClear() {
  if (pwFails) { pwFails = 0; pwStoreCounter("fails", 0); }
  pwBlockUntil = millis();
}
static int pwSecsLeft(unsigned long until) {
  long d = (long)(until - millis());
  return d > 0 ? (int)((d + 999) / 1000) : 0;
}

// ---------------------------------------------------------------- индивидуальный номер
static void pwIdText(char* o, size_t n) {             // "1234-5678-9012"
  unsigned a = (unsigned)((pwDevId / 100000000ULL) % 10000ULL);
  unsigned b = (unsigned)((pwDevId / 10000ULL) % 10000ULL);
  unsigned c = (unsigned)(pwDevId % 10000ULL);
  snprintf(o, n, "%04u-%04u-%04u", a, b, c);
}

static bool pwIdMatches(const char* typed) {          // дефисы и пробелы игнорируются
  uint64_t v = 0; int digits = 0;
  for (const char* s = typed; *s; s++) {
    if (*s >= '0' && *s <= '9') { v = v * 10 + (uint64_t)(*s - '0'); digits++; if (digits > 12) return false; }
    else if (*s == '-' || *s == ' ') continue;
    else return false;
  }
  return digits == 12 && pwDevId != 0 && v == pwDevId;
}

// 0 — номер верный, пароль сброшен; 1 — неверный номер; 2 — пауза после ошибок
static int pwRecoverTry(const char* typed) {
  if (pwSecsLeft(pwRecBlockUntil) > 0) return 2;
  if (pwIdMatches(typed)) {
    pwDisable();
    pwRecFails = 0;
    pwStoreCounter("rfails", 0);
    return 0;
  }
  if (pwRecFails < 250) pwRecFails++;
  pwStoreCounter("rfails", pwRecFails);
  pwRecBlockUntil = millis() + pwPenaltyMs(pwRecFails);
  return 1;
}

// ---------------------------------------------------------------- перехват переходов при блокировке
static bool alarmBypassLock();   // alarm.h
static int pwGuard(int state) {
  if (!pwIsLocked()) return state;
  if (state == LOCK_SCREEN || state == STARTUP || state == BIOS_SETUP) return state;
  if (state == ALARM_APP && alarmBypassLock()) return state;   // будильник звенит и на заблокированном
  switch (state) {                                    // после разблокировки — только в безопасное меню
    case MAIN_MENU: case GAMES_MENU: case SETTINGS_MENU: case UTILS_MENU: case FUN_MENU: case INTERFACE_MENU:
      pwPending = state; break;
    default: pwPending = MAIN_MENU; break;
  }
  return LOCK_SCREEN;
}

// ---------------------------------------------------------------- экранная клавиатура (раскладка как в CMD / Wi-Fi)
#define PWKB_NONE   0
#define PWKB_OK     1
#define PWKB_CANCEL 2

struct PwKb {
  char text[20];
  uint8_t len, layout;
  bool caps;
  int8_t cx, cy;
  float sx, sy;
  unsigned long lastMove, lastAnim;
  bool waitRelease;
};
static PwKb pwKb;

static void pwKeyAt(int y, int x, char out[3]) { sharedKbKey(pwKb.layout, pwKb.caps, y, x, out); }
static uint8_t pwKeyRole(int y, int x) { return sharedKbRole(y, x); }
static bool pwAnyBtn() {
  const uint8_t pins[6] = {PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_OK, PIN_BTN_BACK};
  for (int i = 0; i < 6; i++) if (digitalRead(pins[i]) == LOW) return true;
  return false;
}
static void pwKbOpen() {
  memset(&pwKb, 0, sizeof(pwKb));
  pwKb.layout = langRU ? 0 : 1; pwKb.caps = true;
  pwKb.waitRelease = true;            // кнопка, которой вошли сюда, не должна ничего «набрать»
  pwKb.lastMove = millis();
}
static void pwKbClearText() { pwKb.text[0] = 0; pwKb.len = 0; }

// backIsDel: BACK стирает символ (экран блокировки); иначе BACK = отмена.
static int pwKbStep(bool backIsDel, uint8_t maxLen) {
  unsigned long now = millis();
  if (pwKb.waitRelease) {
    if (pwAnyBtn()) return PWKB_NONE;
    pwKb.waitRelease = false;
    lastButtonPress = now;
  }
  if (now - pwKb.lastMove > 120) {
    bool moved = false;
    if (digitalRead(PIN_BTN_UP) == LOW    && pwKb.cy > 0) { pwKb.cy--; moved = true; }
    if (digitalRead(PIN_BTN_DOWN) == LOW  && pwKb.cy < 4) { pwKb.cy++; moved = true; }
    if (digitalRead(PIN_BTN_LEFT) == LOW  && sharedKbMove(pwKb.cy, pwKb.cx, -1) != pwKb.cx) { pwKb.cx = sharedKbMove(pwKb.cy, pwKb.cx, -1); moved = true; }
    if (digitalRead(PIN_BTN_RIGHT) == LOW && sharedKbMove(pwKb.cy, pwKb.cx, 1) != pwKb.cx) { pwKb.cx = sharedKbMove(pwKb.cy, pwKb.cx, 1); moved = true; }
    if (moved) { pwKb.lastMove = now; lastButtonPress = now; }
  }
  int ev = PWKB_NONE;
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_OK) == LOW) {
      lastButtonPress = now;
      uint8_t role = pwKeyRole(pwKb.cy, pwKb.cx);
      if (role == 3) ev = PWKB_OK;
      else if (role == 1) { sharedKbBackspace(pwKb.text); pwKb.len = strlen(pwKb.text); }
      else if (role == 2) pwKb.layout = (pwKb.layout + 1) % 3;
      else if (role == 4) pwKb.caps = !pwKb.caps;
      else {
        char c[3] = {0}; pwKeyAt(pwKb.cy, pwKb.cx, c);
        size_t n = strlen(c);
        if (pwKb.len + n <= maxLen && pwKb.len + n < sizeof(pwKb.text)) {
          memcpy(pwKb.text + pwKb.len, c, n); pwKb.len += n; pwKb.text[pwKb.len] = 0;
          if (pwKb.caps && pwKb.layout != 2) pwKb.caps = false;
        }
      }
    } else if (digitalRead(PIN_BTN_BACK) == LOW) {
      lastButtonPress = now;
      if (backIsDel) { sharedKbBackspace(pwKb.text); pwKb.len = strlen(pwKb.text); }
      else ev = PWKB_CANCEL;
    }
  }
  if (now - pwKb.lastAnim > 16) {
    pwKb.lastAnim = now;
    pwKb.sx += (pwKb.cx - pwKb.sx) * 0.30f;
    pwKb.sy += (pwKb.cy - pwKb.sy) * 0.30f;
  }
  return ev;
}

static void pwKbDrawUi(const char* title, bool mask) {
  uiRefreshPalette();
  uiKbDraw(title, "> ", pwKb.text, mask, pwKeyAt, pwKeyRole, pwKb.sx, pwKb.sy, pwKb.cx, pwKb.cy,
           pwKb.layout == 0 ? "РУ" : (pwKb.layout == 1 ? "EN" : "123"));
  display.display();
}

// ---------------------------------------------------------------- общие экраны
static void pwDrawMsg(const char* title, const char* l1, const char* l2, bool good) {
  uiRefreshPalette();
  uiClear();
  uiHeader(title, uiP.accent);
  const uint16_t col = good ? uiP.ok : uiP.bad;
  const int cy = UI_BODY_Y + 36;
  display.fillCircle(UI_W / 2, cy, 20, col);
  if (good) {                                          // галочка
    for (int d = 0; d < 4; d++) {
      display.drawLine(UI_W / 2 - 10, cy + d, UI_W / 2 - 3, cy + 7 + d, uiP.bg);
      display.drawLine(UI_W / 2 - 3, cy + 7 + d, UI_W / 2 + 10, cy - 7 + d, uiP.bg);
    }
  } else {                                             // «!»
    display.fillRect(UI_W / 2 - 2, cy - 11, 4, 14, uiP.bg);
    display.fillRect(UI_W / 2 - 2, cy + 6, 4, 4, uiP.bg);
  }
  uiText2C(UI_W / 2, UI_BODY_Y + 72, l1, uiP.fg);
  if (l2 && l2[0]) uiTextC(UI_W / 2, UI_BODY_Y + 98, l2, uiP.dim);
  display.display();
}

static void pwWaitText(char* o, size_t n, int secs) {
  snprintf(o, n, langRU ? "ЖДИТЕ %d С" : "WAIT %d S", secs);
}

// ============================================================================
//  ЭКРАН «PASSWORD» в Настройках
// ============================================================================
enum { PM_MENU, PM_KB, PM_MSG };
enum { PA_ENABLE, PA_CHANGE, PA_DISABLE };
static uint8_t  pmMode = PM_MENU, pmAct = PA_ENABLE, pmStep = 0, pmThen = PM_MENU;
static int      pmSel = 0;
static bool     pmWaitRel = true;
static char     pmNew[PW_MAX + 1] = "";
static char     pmL1[28] = "", pmL2[28] = "";
static bool     pmGood = true;
static unsigned long pmMsgUntil = 0;

static int pmItems() { return pwEnabled ? 2 : 1; }

void initPasswordMenu() {
  pmMode = PM_MENU; pmSel = 0; pmStep = 0; pmWaitRel = true;
  memset(pmNew, 0, sizeof(pmNew));
}

static void pmShow(const char* l1, const char* l2, bool good, uint8_t then) {
  snprintf(pmL1, sizeof(pmL1), "%s", l1);
  snprintf(pmL2, sizeof(pmL2), "%s", l2 ? l2 : "");
  pmGood = good; pmThen = then; pmMode = PM_MSG;
  pmMsgUntil = millis() + 1400;
}

static void pmBackToMenu() {
  pmMode = PM_MENU; pmStep = 0; pmWaitRel = true;
  memset(pmNew, 0, sizeof(pmNew));
  pwKbClearText();
  if (pmSel >= pmItems()) pmSel = pmItems() - 1;
}

static const char* pmTitle() {
  if (pmAct == PA_ENABLE) return pmStep == 0 ? "NEW PASSWORD" : "CONFIRM PASSWORD";
  if (pmAct == PA_CHANGE) return pmStep == 0 ? "CURRENT PASSWORD" : (pmStep == 1 ? "NEW PASSWORD" : "CONFIRM PASSWORD");
  return "CURRENT PASSWORD";
}

static void pmKbOk() {
  const char* in = pwKb.text;
  const bool askCurrent = (pmAct != PA_ENABLE && pmStep == 0);
  if (askCurrent) {
    int w = pwSecsLeft(pwBlockUntil);
    if (w > 0) { char b[28]; pwWaitText(b, sizeof(b), w); pmShow("TOO MANY TRIES", b, false, PM_MENU); return; }
    if (pwVerify(in)) {
      pwFailClear();
      if (pmAct == PA_DISABLE) { pwDisable(); pmShow("PASSWORD OFF", "", true, PM_MENU); }
      else { pmStep = 1; pwKbOpen(); }
    } else {
      pwFailAdd();
      pmShow("WRONG PASSWORD", "", false, PM_MENU);
    }
    return;
  }
  const bool isNew = (pmAct == PA_ENABLE && pmStep == 0) || (pmAct == PA_CHANGE && pmStep == 1);
  if (isNew) {
    if (pwKb.len < PW_MIN) { pmShow("MIN 4 CHARACTERS", "", false, PM_KB); return; }
    snprintf(pmNew, sizeof(pmNew), "%s", in);
    pmStep++;
    pwKbOpen();
  } else {                                             // повтор нового пароля
    if (strcmp(in, pmNew) == 0) {
      pwSetPassword(pmNew);
      pmShow(pmAct == PA_ENABLE ? "PASSWORD ON" : "PASSWORD CHANGED", "", true, PM_MENU);
    } else {
      pmStep--;                                        // вернуться к вводу нового
      pmShow("DO NOT MATCH", "", false, PM_KB);
    }
  }
}

void runPasswordMenu() {
  unsigned long now = millis();
  if (pmMode == PM_MSG) {
    pwDrawMsg("PASSWORD", pmL1, pmL2, pmGood);
    if (now >= pmMsgUntil) {
      if (pmThen == PM_KB) { pmMode = PM_KB; pwKbOpen(); }
      else pmBackToMenu();
    }
    return;
  }
  if (pmMode == PM_KB) {
    int ev = pwKbStep(false, PW_MAX);
    if (ev == PWKB_CANCEL) { pmBackToMenu(); return; }
    if (ev == PWKB_OK) { pmKbOk(); if (pmMode != PM_KB) return; }
    pwKbDrawUi(pmTitle(), true);
    return;
  }

  // --- меню ---
  if (pmWaitRel) { if (!pwAnyBtn()) { pmWaitRel = false; lastButtonPress = now; } }
  else if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_UP) == LOW   && pmSel > 0)              { pmSel--; lastButtonPress = now; }
    if (digitalRead(PIN_BTN_DOWN) == LOW && pmSel < pmItems() - 1)  { pmSel++; lastButtonPress = now; }
    if (digitalRead(PIN_BTN_BACK) == LOW) { lastButtonPress = now; changeState(SETTINGS_MENU); return; }
    if (digitalRead(PIN_BTN_OK) == LOW) {
      lastButtonPress = now;
      pmAct = pwEnabled ? (pmSel == 0 ? PA_CHANGE : PA_DISABLE) : PA_ENABLE;
      pmStep = 0;
      pmMode = PM_KB;
      pwKbOpen();
      return;
    }
  }

  uiRefreshPalette();
  uiClear();
  uiHeader("PASSWORD", uiP.accent);
  uiText(UI_PAD + 6, UI_BODY_Y + 8, "STATUS", uiP.dim);
  uiText2R(UI_W - UI_PAD - 6, UI_BODY_Y + 4, pwEnabled ? "ON" : "OFF", pwEnabled ? uiP.ok : uiP.warn);
  if (pwEnabled) {
    uiRow(UI_BODY_Y + 32, pmSel == 0, "CHANGE PASSWORD", nullptr, uiP.fg);
    uiRow(UI_BODY_Y + 52, pmSel == 1, "DISABLE PASSWORD", nullptr, uiP.fg);
  } else {
    uiRow(UI_BODY_Y + 32, true, "ENABLE PASSWORD", nullptr, uiP.fg);
  }
  uiFooter("OK: SELECT   BACK");
  display.display();
}

// ============================================================================
//  ЭКРАН БЛОКИРОВКИ
// ============================================================================
static unsigned long lkMsgUntil = 0;
static bool lkWasBlocked = false;

static void pwLockEnter() {
  pwKbOpen();
  lkMsgUntil = 0;
  lkWasBlocked = false;
}

void runLockScreen() {
  if (!pwIsLocked()) { changeState(pwPending); return; }
  unsigned long now = millis();
  int wait = pwSecsLeft(pwBlockUntil);
  if (wait > 0) {                                      // пауза после серии ошибок
    lkWasBlocked = true;
    static unsigned long lastDraw = 0;
    if (now - lastDraw > 200) {
      lastDraw = now;
      char b[28]; pwWaitText(b, sizeof(b), wait);
      uiRefreshPalette();
      uiClear();
      uiHeader("LOCKED", uiP.accent);
      uiText2C(UI_W / 2, UI_BODY_Y + 24, "TOO MANY TRIES", uiP.fg);
      uiTextBigC(UI_W / 2, UI_BODY_Y + 56, b, uiP.accent, 3);
      uiTextC(UI_W / 2, UI_BODY_Y + 100, "FORGOT? BIOS: 3x BACK", uiP.dim);
      display.display();
    }
    return;
  }
  if (lkWasBlocked) { lkWasBlocked = false; pwKbOpen(); }

  int ev = pwKbStep(true, PW_MAX);
  // Автовход: как только набранный текст совпал с паролем, OK нажимать не нужно.
  // Промежуточные проверки ошибками не считаются (ошибка засчитывается только по OK).
  static uint8_t lkCheckedLen = 0;
  if (pwKb.len < lkCheckedLen) lkCheckedLen = pwKb.len;
  if (pwKb.len >= PW_MIN && pwKb.len > lkCheckedLen) {
    lkCheckedLen = pwKb.len;
    if (pwVerify(pwKb.text)) {
      pwUnlocked = true;
      pwFailClear();
      pwKbClearText();
      lkCheckedLen = 0;
      lastButtonPress = millis();
      changeState(pwPending);
      return;
    }
  }
  if (ev == PWKB_OK && pwKb.len > 0) {
    lkCheckedLen = 0;
    if (pwVerify(pwKb.text)) {
      pwUnlocked = true;
      pwFailClear();
      pwKbClearText();
      lastButtonPress = millis();
      changeState(pwPending);
      return;
    }
    pwFailAdd();
    pwKbClearText();
    lkMsgUntil = now + 1500;
  }
  pwKbDrawUi(now < lkMsgUntil ? "WRONG PASSWORD" : "LOCKED", true);
}

// ============================================================================
//  ABOUT: двойное нажатие OK показывает индивидуальный номер
// ============================================================================
static bool pwAboutShow = false;
static bool pwAboutPrevOk = true;
static unsigned long pwAboutLastOk = 0, pwAboutHideAt = 0, pwAboutDrawAt = 0;

static void pwAboutEnter() {                           // из changeState(): OK, которым вошли, ещё нажат
  pwAboutShow = false; pwAboutPrevOk = true; pwAboutLastOk = 0;
}

// true — экран номера нарисован (обычный About рисовать не нужно)
static bool pwAboutService() {
  unsigned long now = millis();
  bool ok = (digitalRead(PIN_BTN_OK) == LOW);
  if (ok && !pwAboutPrevOk) {
    if (pwAboutLastOk && now - pwAboutLastOk >= 60 && now - pwAboutLastOk < 700) {
      pwAboutShow = !pwAboutShow;
      pwAboutHideAt = now + 20000UL;
      pwAboutLastOk = 0;
      pwAboutDrawAt = 0;
    } else if (!pwAboutLastOk || now - pwAboutLastOk >= 700) {
      pwAboutLastOk = now;                             // первое нажатие (дребезг < 60 мс игнорируется)
    }
  }
  pwAboutPrevOk = ok;
  if (pwAboutShow && now > pwAboutHideAt) pwAboutShow = false;
  if (!pwAboutShow) return false;

  if (now - pwAboutDrawAt > 100) {
    pwAboutDrawAt = now;
    char t[20]; pwIdText(t, sizeof(t));                // "1234-5678-9012"
    char g[3][5];
    for (int i = 0; i < 3; i++) { memcpy(g[i], t + i * 5, 4); g[i][4] = 0; }
    uiRefreshPalette();
    uiClear();
    uiHeader("INDIVIDUAL NO.", uiP.accent);
    for (int i = 0; i < 3; i++) uiTextBigC(UI_W / 2, UI_BODY_Y + 8 + i * 40, g[i], i == 1 ? uiP.accent2 : uiP.accent, 4);
    uiFooter("2x OK: HIDE");
    display.display();
  }
  return true;
}

#endif
