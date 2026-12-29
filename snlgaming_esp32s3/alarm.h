#pragma once
// ============================================================================
//  alarm.h — будильник с глубоким сном.
//
//  Поставили 7:00 -> «Будильник на 7:00» и сколько осталось -> deep sleep -> около 6:50 тихое пробуждение
//  (экран и звук выключены, только Wi-Fi + NTP) -> снова сон -> в 7:00 экран и мелодия / mp3.
//
//  Своя мелодия: .mp3 в папку /music на SD (нет такой папки — в любом месте карты), затем строка «Мелодия» -> OK.
//  Во время звонка: OK — выключить, любая другая кнопка — отложить на 5 минут.
//  Во сне: OK или BOOT будят приставку, будильник остаётся включённым.
//  Подключать ПОСЛЕ mp3_player.h и netapps.h.
// ============================================================================
#include <Preferences.h>
#include <esp_sntp.h>
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_sleep.h"
#include "alarm_plan.h"

#define ALARM_SNOOZE_SEC   (5 * 60)
#define ALARM_RING_MS      (5UL * 60UL * 1000UL)   // звеним не дольше, потом откладываем
#define ALARM_AUTO_SNOOZES 3                       // столько раз сами; потом выключаемся
#define ALARM_LATE_SEC     3600                    // опоздали сильнее — будильник пропущен
#define ALARM_VOL_MIN      12                      // если в прошивке звук выключен (0), звеним с этой (из 50)

enum AlarmView : uint8_t { AV_EDIT, AV_ARMED, AV_GOSLEEP, AV_RING, AV_SOUNDS };

static bool      alarmLoaded = false, alarmOn = false, alarmBootRing = false, alarmBootShow = false;
static int       alarmH = 7, alarmM = 0;
static time_t    alarmAt = 0;                      // когда звонить (UTC)
static int       alarmAuto = 0;                    // сколько раз отложился сам
static char      alarmSnd[MP3_PATH_LEN] = "";      // "" — встроенная мелодия
static AlarmView alarmView = AV_EDIT;
static int       alarmField = 0, alarmEditH = 7, alarmEditM = 0;
static uint32_t  alarmViewAt = 0, alarmInputAt = 0, alarmFrameAt = 0;
static UiKey     alarmKey[7];
static const uint8_t ALARM_PINS[7] = {PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_OK, PIN_BTN_BACK, PIN_BTN_BOOT};

static bool     alarmMusicOn = false;
static int      alarmSel = 0, alarmTop = 0, alarmPlaying = -1;   // список мелодий: курсор, прокрутка, что слушаем
static int      alarmOldVol = -1, alarmNote = -1;
static uint32_t alarmNoteAt = 0, alarmFileAt = 0;

static volatile bool alarmNtpOk = false;
static void alarmNtpCb(struct timeval*) { alarmNtpOk = true; }

static bool alarmTimeValid() { return time(nullptr) > 1600000000L; }
// Во время звонка и отсчёта перед сном экран будильника доступен и при заблокированном паролем устройстве.
static bool alarmBypassLock() { return alarmView == AV_RING || alarmView == AV_GOSLEEP; }
static bool alarmDue() { return alarmOn && alarmTimeValid() && time(nullptr) >= alarmAt; }

// ---------------------------------------------------------------- память
static void alarmLoad() {
  if (alarmLoaded) return;
  alarmLoaded = true;
  Preferences p;
  if (!p.begin("alarm", false)) return;
  alarmOn   = p.getBool("on", false);
  alarmH    = constrain(p.getInt("h", 7), 0, 23);
  alarmM    = constrain(p.getInt("m", 0), 0, 59);
  alarmAt   = (time_t)p.getULong64("at", 0);
  alarmAuto = p.getInt("auto", 0);
  p.getString("snd", alarmSnd, sizeof(alarmSnd));
  p.end();
}
static void alarmSave() {
  Preferences p;
  if (!p.begin("alarm", false)) return;
  p.putBool("on", alarmOn);
  p.putInt("h", alarmH); p.putInt("m", alarmM);
  p.putULong64("at", (uint64_t)alarmAt);
  p.putInt("auto", alarmAuto);
  p.putString("snd", alarmSnd);
  p.end();
}

// ---------------------------------------------------------------- сон
static void alarmReleaseHold() {
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis((gpio_num_t)PIN_TFT_BLK);
  gpio_hold_dis((gpio_num_t)PIN_AMP_SD);
}

// Не возвращается: после пробуждения прошивка стартует с setup().
static void alarmDeepSleep(uint32_t sec) {
  if (WiFi.getMode() != WIFI_OFF) { WiFi.disconnect(true, false); WiFi.mode(WIFI_OFF); }
  // подсветка и усилитель должны остаться выключенными и во сне
  pinMode(PIN_TFT_BLK, OUTPUT); digitalWrite(PIN_TFT_BLK, LOW); gpio_hold_en((gpio_num_t)PIN_TFT_BLK);
  pinMode(PIN_AMP_SD, OUTPUT);  digitalWrite(PIN_AMP_SD, LOW);  gpio_hold_en((gpio_num_t)PIN_AMP_SD);
  gpio_deep_sleep_hold_en();

  const gpio_num_t wake[2] = {(gpio_num_t)PIN_BTN_BOOT, (gpio_num_t)PIN_WAKE};
  pinMode(PIN_BTN_BOOT, INPUT_PULLUP); pinMode(PIN_WAKE, INPUT_PULLUP);
  while (digitalRead(PIN_BTN_BOOT) == LOW || digitalRead(PIN_WAKE) == LOW) delay(10);   // иначе сразу проснёмся
  delay(50);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);                      // чтобы работала подтяжка
  for (gpio_num_t g : wake) { rtc_gpio_pullup_en(g); rtc_gpio_pulldown_dis(g); }
  esp_sleep_enable_ext1_wakeup((1ULL << PIN_BTN_BOOT) | (1ULL << PIN_WAKE), ESP_EXT1_WAKEUP_ANY_LOW);
  esp_sleep_enable_timer_wakeup((uint64_t)sec * 1000000ULL);
  Serial.printf("[ALARM] sleep %lu s\n", (unsigned long)sec);
  Serial.flush();
  esp_deep_sleep_start();
}

// Тихая сверка времени: сохранённые сети -> NTP. Не вышло — идём по внутренним часам.
static void alarmSyncTime() {
  const int count = getSavedWifiCount();
  if (isWifiDisabledByUser() || count <= 0) return;
  const uint32_t t0 = millis();
  for (int i = 0; i < count && millis() - t0 < 30000; i++) {
    startSavedWifiIndex(i);
    const uint32_t s = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - s < 10000) delay(100);
    if (WiFi.status() == WL_CONNECTED) break;
    WiFi.disconnect(false, false);
    delay(100);
  }
  if (WiFi.status() == WL_CONNECTED) {
    alarmNtpOk = false;
    sntp_set_time_sync_notification_cb(alarmNtpCb);
    configTzTime(CLOCK_TIMEZONES[clockCityIndex], "pool.ntp.org", "time.google.com", "time.cloudflare.com");
    const uint32_t s = millis();
    while (!alarmNtpOk && millis() - s < 10000) delay(100);
  }
  Serial.printf("[ALARM] ntp %s\n", alarmNtpOk ? "ok" : "failed");
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
}

// Самое начало setup(). Тихие пробуждения здесь же и заканчиваются сном — экран не инициализируется.
void alarmBootCheck() {
  const bool fromSleep = esp_reset_reason() == ESP_RST_DEEPSLEEP;
  alarmLoad();
  if (!fromSleep || !alarmOn) { alarmReleaseHold(); return; }
  rtc_gpio_deinit((gpio_num_t)PIN_BTN_BOOT);
  rtc_gpio_deinit((gpio_num_t)PIN_WAKE);
  pinMode(PIN_BTN_BOOT, INPUT_PULLUP);
  pinMode(PIN_WAKE, INPUT_PULLUP);

  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER) {       // разбудили кнопкой
    alarmReleaseHold();
    alarmBootShow = true;
    return;
  }
  const uint32_t mhz = getCpuFrequencyMhz();
  setCpuFrequencyMhz(80);
  initClock();                                    // часовой пояс и сохранённые сети
  long rem = (long)(alarmAt - time(nullptr));
  if (rem > 120) { alarmSyncTime(); rem = (long)(alarmAt - time(nullptr)); }
  const uint32_t s = alarmSleepSeconds(rem);
  if (s) alarmDeepSleep(s);

  while (time(nullptr) < alarmAt - 2) {           // последние секунды ждём с тёмным экраном
    if (digitalRead(PIN_BTN_BOOT) == LOW || digitalRead(PIN_WAKE) == LOW) { alarmBootShow = true; break; }
    delay(50);
  }
  if (!alarmBootShow) {
    if (time(nullptr) - alarmAt > ALARM_LATE_SEC) { alarmOn = false; alarmSave(); }
    else alarmBootRing = true;
  }
  setCpuFrequencyMhz(mhz);
  alarmReleaseHold();
}

// ---------------------------------------------------------------- экран
static void alarmSetView(AlarmView v) {
  alarmView = v;
  alarmViewAt = alarmInputAt = alarmFrameAt = millis();
  for (int i = 0; i < 7; i++) uiKeyInit(alarmKey[i], ALARM_PINS[i]);   // уже нажатые кнопки не считаются
}

// Гасим экран и ждём отпускания OK, иначе это же нажатие сразу включит его обратно.
// Любая кнопка потом включает экран (как после snldo screen off).
static void alarmScreenOff() {
  display.setPanelPower(false);
  cmdScreenOff = true;
  const uint32_t t0 = millis();
  while (digitalRead(PIN_BTN_OK) == LOW && millis() - t0 < 3000) delay(10);
  delay(50);                                       // дребезг контактов
}

static void alarmSleepNow();

static void alarmStartEdit() {
  alarmEditH = alarmH; alarmEditM = alarmM; alarmField = 0;
  alarmSetView(AV_EDIT);
}

void initAlarm() {
  alarmLoad();
  if (alarmOn) alarmSetView(AV_ARMED); else alarmStartEdit();
}

static void alarmCancel() { alarmOn = false; alarmAuto = 0; alarmSave(); }

static void alarmArm() {
  alarmH = alarmEditH; alarmM = alarmEditM;
  alarmAt = alarmNextTime(time(nullptr), alarmH, alarmM);
  alarmOn = true; alarmAuto = 0;
  alarmSave();
  alarmSleepNow();
}

static void alarmSleepNow() {
  const uint32_t s = alarmSleepSeconds((long)(alarmAt - time(nullptr)));
  if (!s) { alarmSetView(AV_ARMED); alarmScreenOff(); return; }   // до звонка меньше минуты — не спим, только гасим экран
  mp3Stop();
  sfxNoTone();
  ledForceOff();
  display.setPanelPower(false);
  ledcDetach(PIN_TFT_BLK);
  snlSdUnmount(true);
  alarmDeepSleep(s);
}

// ---------------------------------------------------------------- звонок
static bool alarmStartFile() {
  if (!alarmSnd[0]) return false;
  if (alarmFileAt && millis() - alarmFileAt < 1500) return false;   // файл сразу кончился — битый, берём мелодию
  alarmFileAt = millis();
  return mp3PlayOnce(alarmSnd);
}

static void alarmStopSound() {
  mp3Stop();
  sfxNoTone();
  alarmMusicOn = false;
  alarmPlaying = -1;
  if (alarmOldVol >= 0) { audioSetMusicVolume(alarmOldVol); alarmOldVol = -1; }
}

// Встроенная мелодия «Утро»: играет по кругу, пока alarmNote >= 0.
static void alarmTuneService() {
  if (alarmNote < 0 || (int32_t)(millis() - alarmNoteAt) < 0) return;
  static const uint16_t tune[][2] = {              // частота, длительность в мс
    {784,180},{659,180},{587,180},{523,180},{587,180},{659,180},{784,180},{659,180},{587,180},{523,180},{587,180},{659,180},
    {587,180},{659,180},{784,300},{659,120},{784,180},{880,300},{659,180},{880,180},{784,360},{659,360},{587,360},{523,540},{0,700}};
  const int n = sizeof(tune) / sizeof(tune[0]);
  const uint16_t f = tune[alarmNote % n][0], d = tune[alarmNote % n][1];
  if (f) sfxTone(f, d - 25); else sfxNoTone();
  alarmNote++;
  alarmNoteAt = millis() + d;
}

static void alarmRing() {
  alarmStopSound();                                // если как раз слушали мелодию
  display.setPanelPower(true);
  cmdScreenOff = false;
  if (audioGetMusicVolume() == 0) {                // громкость как в прошивке; при нуле будильник не должен молчать
    alarmOldVol = 0;
    audioSetMusicVolume(ALARM_VOL_MIN);
  }
  alarmNote = -1; alarmNoteAt = 0; alarmFileAt = 0;
  alarmSetView(AV_RING);
}

static void alarmSoundService() {
  if (!alarmMusicOn || (alarmSnd[0] && alarmNote < 0 && audioMState == AM_STOPPED)) {
    alarmMusicOn = true;
    if (alarmStartFile()) return;                  // файл играет по кругу
    alarmNote = 0; alarmNoteAt = millis();         // нет файла / карты — встроенная мелодия
  }
  alarmTuneService();
}

// ---------------------------------------------------------------- выбор мелодии
// Строка 0 — встроенная мелодия, дальше треки с карты (тот же список, что в MP3-плеере).
static const char* alarmFileName(const char* path) {
  const char* p = strrchr(path, '/');
  return p ? p + 1 : path;
}

static void alarmOpenSounds() {
  // перечитываем карту, чтобы только что скопированный файл появился (играющую музыку не трогаем)
  if (!mp3Scanned || mp3Count == 0 || audioMState == AM_STOPPED) mp3Scan();
  alarmSel = 0;
  for (int i = 0; i < mp3Count; i++) if (!strcmp(MP3_PATH(i), alarmSnd)) { alarmSel = i + 1; break; }
  alarmTop = 0;
  alarmSetView(AV_SOUNDS);
}

static void alarmPreview(int row) {
  const bool same = alarmPlaying == row;
  alarmStopSound();
  if (same) return;                                // повторное нажатие — стоп
  alarmOldVol = audioGetMusicVolume();
  if (alarmOldVol == 0) audioSetMusicVolume(ALARM_VOL_MIN);
  alarmNote = -1;
  if (row == 0) { alarmNote = 0; alarmNoteAt = millis(); }
  else if (!mp3PlayOnce(MP3_PATH(row - 1))) { alarmStopSound(); return; }
  alarmPlaying = row;
}

// Уход из будильника любым путём не должен оставлять прослушивание включённым.
static void alarmExit() { if (alarmPlaying >= 0) alarmStopSound(); }

static void alarmDrawSounds(uint32_t now) {
  const int rows = 6, count = mp3Count + 1;
  if (alarmSel < alarmTop) alarmTop = alarmSel;
  if (alarmSel >= alarmTop + rows) alarmTop = alarmSel - rows + 1;
  uiClear();
  char b[40];
  snprintf(b, sizeof(b), "%s %d/%d", trL("Мелодия", "Sound"), alarmSel + 1, count);
  uiHeader(b, uiP.accent);
  for (int r = 0; r < rows && alarmTop + r < count; r++) {
    const int i = alarmTop + r, y = UI_BODY_Y + 2 + r * UI_ROW_H;
    const bool chosen = i == 0 ? !alarmSnd[0] : !strcmp(MP3_PATH(i - 1), alarmSnd);
    uiRow(y, i == alarmSel, "", nullptr, 0);
    const char* name = i == 0 ? trL("Встроенная мелодия", "Built-in melody") : alarmFileName(MP3_PATH(i - 1));
    const uint16_t ink = i == alarmSel ? uiP.fg : uiP.dim;
    uiMarquee(UI_PAD + 6, y + 4, 240, name, ink, i == alarmSel ? now : 0);   // длинное имя прокручивается
    if (i == alarmPlaying) uiGlyphPlay(UI_W - 48, y + 3, 9, uiP.accent);
    if (chosen) uiTextR(UI_W - 14, y + 4, "OK", uiP.ok);
  }
  uiScrollbar(UI_W - 6, UI_BODY_Y + 2, rows * UI_ROW_H, count, alarmSel, uiP.accent, uiP.panelHi);
  if (mp3Count == 0) uiTextC(UI_W / 2, 66, snlSdMounted ? trL("На карте нет .mp3", "No .mp3 on the card")
                                                        : trL("Нет SD-карты", "No SD card"), uiP.warn);
  uiTextC(UI_W / 2, 132, trL("Свои .mp3 - в папку /music на карте", "Put your .mp3 into /music on the card"), uiP.dim);
  uiFooter(trL("ВПРАВО: слушать  OK: выбрать  BACK", "RIGHT: play  OK: select  BACK"));
}

// «через 7 ч 25 мин» (минуты округляются вверх)
static void alarmLeftText(time_t at, char* out, size_t n) {
  const long sec = (long)(at - time(nullptr));
  const long m = (sec + 59) / 60;
  if (sec < 60)      snprintf(out, n, "%s", trL("Зазвонит меньше чем через минуту", "Rings in under a minute"));
  else if (m < 60)   snprintf(out, n, "%s %ld %s", trL("Зазвонит через", "Rings in"), m, trL("мин", "min"));
  else               snprintf(out, n, "%s %ld %s %ld %s", trL("Зазвонит через", "Rings in"), m / 60, trL("ч", "h"), m % 60, trL("мин", "min"));
}

static void alarmLeave() {
  alarmView = AV_ARMED;
  changeState(MAIN_MENU);
}

static void alarmSnooze() {
  alarmStopSound();
  alarmAt = time(nullptr) + ALARM_SNOOZE_SEC;
  alarmSave();
  alarmSetView(AV_GOSLEEP);
}

// Вызывается из loop(): звонок, пока приставка не спит.
static void alarmService() {
  if (currentState == STARTUP) {
    if (!alarmBootRing && !alarmBootShow) return;
    startSavedWifi();                              // обычную заставку пропускаем
    freeBootLogoColor();
    if (alarmBootRing) { alarmRing(); changeState(ALARM_APP); }
    else {
      initAlarm();
      if (pwIsLocked()) alarmSetView(AV_GOSLEEP);    // без пароля только показать время и уснуть обратно
      changeState(ALARM_APP);
    }
    alarmBootRing = alarmBootShow = false;
    return;
  }
  if (!alarmDue() || (currentState == ALARM_APP && alarmView == AV_RING)) return;
  if (currentState == FW_UPDATE || currentState == BIOS_SETUP || currentState == USB_DISK) return;
  if (time(nullptr) - alarmAt > ALARM_LATE_SEC) { alarmCancel(); return; }
  saveRecordOnExit();
  gamePaused = false;
  alarmRing();
  changeState(ALARM_APP);
}

// Колокольчик на экране звонка; swing — раскачивание в пикселях.
static void alarmDrawBell(int cx, int y, int swing) {
  const uint16_t c = uiRGB(255, 200, 60);
  display.fillCircle(cx, y + 6, 5, c);
  display.fillCircle(cx + swing / 3, y + 26, 20, c);
  display.fillRect(cx - 20 + swing / 2, y + 26, 41, 20, c);
  display.fillRoundRect(cx - 28 + swing / 2, y + 44, 57, 8, 4, c);
  display.fillCircle(cx - swing, y + 57, 6, c);
}

// Крупное время и «через сколько» — экраны «засыпаю» и «будильник включён».
static void alarmDrawStatus() {
  struct tm t;
  localtime_r(&alarmAt, &t);                       // после «отложить» здесь новое время
  char b[72];
  uiClear();
  uiHeader(trL("Будильник", "Alarm"), uiP.accent);
  snprintf(b, sizeof(b), "%s %d:%02d", trL("Будильник на", "Alarm at"), t.tm_hour, t.tm_min);
  uiText2C(UI_W / 2, 34, b, uiP.fg);
  snprintf(b, sizeof(b), "%02d:%02d", t.tm_hour, t.tm_min);
  uiTextBigC(UI_W / 2, 62, b, uiP.accent, 6);
  alarmLeftText(alarmAt, b, sizeof(b));
  uiTextC(UI_W / 2, 122, b, uiP.fg);
  snprintf(b, sizeof(b), "%s: %s", trL("Мелодия", "Sound"), alarmSnd[0] ? alarmFileName(alarmSnd) : trL("встроенная", "built-in"));
  uiMarquee(20, 138, UI_W - 40, b, uiP.dim, millis());
}

void runAlarm() {
  const uint32_t now = millis();
  uint8_t ev[7];
  bool any = false;
  for (int i = 0; i < 7; i++) {
    ev[i] = uiKey(alarmKey[i], ALARM_PINS[i], i < 2);
    if (ev[i] != UI_KEY_NONE) any = true;
  }
  if (any) { alarmInputAt = now; lastButtonPress = now; }
  const bool up = ev[0], down = ev[1], left = ev[2], right = ev[3], ok = ev[4], back = ev[5];

  uiRefreshPalette();

  if (alarmView == AV_RING) {
    const uint32_t t = now - alarmViewAt;
    if (ok) {                                       // встали
      alarmStopSound(); alarmCancel(); alarmLeave();
      return;
    }
    if (any) { alarmAuto = 0; alarmSnooze(); return; }
    if (t > ALARM_RING_MS) {                        // никто не отозвался
      if (alarmAuto < ALARM_AUTO_SNOOZES) { alarmAuto++; alarmSnooze(); return; }
      alarmStopSound(); alarmCancel(); alarmLeave();
      alarmScreenOff();                                    // бережём батарею
      return;
    }
    alarmSoundService();
    uiClear();
    char clk[8] = "";
    struct tm ti;
    if (getLocalTime(&ti, 0)) strftime(clk, sizeof(clk), "%H:%M", &ti);
    uiTextBigC(UI_W / 2, 8, clk, uiP.fg, 6);
    alarmDrawBell(UI_W / 2, 62, (int)(sinf(now / 70.0f) * 6));
    uiText2C(UI_W / 2, 132, trL("Подъём!", "Wake up!"), (now / 400) % 2 ? uiP.accent : uiP.fg);
    uiFooter(trL("OK: встаю   другая кнопка: +5 мин", "OK: stop   other button: +5 min"));
  } else if (alarmView == AV_GOSLEEP) {
    if (back) {
      if (pwIsLocked()) changeState(MAIN_MENU);    // на экран пароля; будильник остаётся включён
      else alarmSetView(AV_ARMED);
      return;
    }
    const uint32_t t = now - alarmViewAt;
    if (t > 5000 || ok) { alarmSleepNow(); return; }
    alarmDrawStatus();
    uiFooter(trL("OK: спать сейчас   BACK: не спать", "OK: sleep now   BACK: stay awake"));
  } else if (alarmView == AV_ARMED) {
    if (back) { changeState(UTILS_MENU); return; }
    if (ok) { alarmSleepNow(); return; }
    if (up) { alarmStartEdit(); return; }
    if (down) { alarmCancel(); alarmStartEdit(); return; }
    if (now - alarmInputAt > 30000) { alarmSetView(AV_GOSLEEP); return; }   // случайно разбудили ночью
    alarmDrawStatus();
    uiFooter(trL("OK: спать  ВВЕРХ: изм.  ВНИЗ: отмена", "OK: sleep  UP: edit  DOWN: cancel"));
  } else if (alarmView == AV_SOUNDS) {
    const int count = mp3Count + 1;
    if (back) { alarmStopSound(); alarmSetView(AV_EDIT); return; }
    if (up)   alarmSel = (alarmSel + count - 1) % count;
    if (down) alarmSel = (alarmSel + 1) % count;
    if (right) alarmPreview(alarmSel);
    if (ok) {
      alarmStopSound();
      if (alarmSel == 0) alarmSnd[0] = 0;
      else { strncpy(alarmSnd, MP3_PATH(alarmSel - 1), sizeof(alarmSnd) - 1); alarmSnd[sizeof(alarmSnd) - 1] = 0; }
      alarmSave();
      alarmSetView(AV_EDIT);
      return;
    }
    if (alarmPlaying == 0) alarmTuneService();
    else if (alarmPlaying > 0 && audioMState == AM_STOPPED) alarmStopSound();   // доиграл
    alarmDrawSounds(now);
  } else {                                          // AV_EDIT
    if (back) { changeState(UTILS_MENU); return; }
    if (left)  alarmField = (alarmField + 2) % 3;
    if (right) alarmField = (alarmField + 1) % 3;
    const int d = up ? 1 : (down ? -1 : 0);
    if (d && alarmField == 0) alarmEditH = (alarmEditH + d + 24) % 24;
    if (d && alarmField == 1) alarmEditM = (alarmEditM + d + 60) % 60;
    if (ok) {
      if (alarmField == 2) { alarmOpenSounds(); return; }
      if (alarmTimeValid()) { alarmArm(); return; }
      initWifiSetup(); changeState(WIFI_SETUP);
      return;
    }
    uiClear();
    uiHeader(trL("Будильник", "Alarm"), uiP.accent);
    char b[72];
    for (int i = 0; i < 2; i++) {
      const int x = 70 + i * 100;
      uiCard(x, 28, 80, 52, alarmField == i, uiP.accent);
      snprintf(b, sizeof(b), "%02d", i ? alarmEditM : alarmEditH);
      uiTextBigC(x + 40, 38, b, uiP.fg, 4);
    }
    uiTextBigC(UI_W / 2, 38, ":", uiP.fg, 4);
    if (alarmTimeValid()) {                          // пересчитывается, пока крутите часы и минуты
      alarmLeftText(alarmNextTime(time(nullptr), alarmEditH, alarmEditM), b, sizeof(b));
      uiTextC(UI_W / 2, 89, b, uiP.accent);
    } else uiTextC(UI_W / 2, 89, trL("Нет времени: OK - подключить Wi-Fi", "No time: OK to connect Wi-Fi"), uiP.bad);
    uiCard(12, 102, UI_W - 24, 30, alarmField == 2, uiP.accent);
    uiText(20, 113, trL("Мелодия:", "Sound:"), uiP.dim);
    uiMarquee(80, 113, UI_W - 112, alarmSnd[0] ? alarmFileName(alarmSnd) : trL("встроенная", "built-in"), uiP.fg, now);
    uiText(UI_W - 26, 113, ">", uiP.accent);
    uiTextC(UI_W / 2, 140, CLOCK_CITY_NAMES[clockCityIndex < 0 ? 0 : clockCityIndex], uiP.dim);
    uiFooter(alarmField == 2 ? trL("OK: выбрать мелодию   <> поле", "OK: choose sound   <> field")
                             : trL("<> поле  ^v значение  OK: поставить", "<> field  ^v value  OK: set"));
  }
  display.display();
}
