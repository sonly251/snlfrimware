#pragma once
// ============================================================================
//  DOOM: настоящий движок (doomgeneric, src/doom/) + ваш doom.wad с SD-карты.
//  Запуск прямо из меню, без перезагрузки и без экранов загрузки. Движок работает в своей задаче.
//  Выход (меню Quit Game или BOOT 2 секунды) ставит задачу на паузу; следующий запуск продолжает с того же места.
//
//  Кнопки:  крестовина - ходьба и поворот,  OK - огонь,  BACK - открыть дверь/нажать,
//           держать BACK - меню,  держать BACK и нажать OK - сменить оружие.
//           В меню: крестовина, OK - выбрать (и «да»), BACK - назад (и «нет»). Выход - пункт Quit Game.
//  Необязательное: BOOT+влево/вправо - стрейф, BOOT+вниз - карта, BOOT 2 с - выход.
// ============================================================================
#include "src/doom/snl_port.h"

enum { SNL_DOOM_RUN, SNL_DOOM_PAUSE, SNL_DOOM_FATAL };
static volatile int snlDoomState = SNL_DOOM_PAUSE;
static TaskHandle_t snlDoomTaskH = nullptr;
static char snlDoomFatalMsg[48];

extern "C" int  snl_wad_suspend(void);
extern "C" int  snl_wad_resume(void);
static void snlDoomNetOff();   // определены в .ino: крайний случай, когда не хватает ОЗУ
static void snlDoomNetOn();

// 26x26 иконка DOOM
const unsigned char iconDoom[] PROGMEM = {
  0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x00, 0x00,
  0x01, 0xff, 0xe0, 0x00, 0x03, 0xc0, 0xf0, 0x00,
  0x07, 0x22, 0x3c, 0x00, 0x0e, 0x3f, 0x2c, 0x00,
  0x1c, 0xff, 0xce, 0x00, 0x3c, 0xff, 0xcf, 0x00,
  0x34, 0xff, 0xcb, 0x00, 0x30, 0x9e, 0x43, 0x00,
  0x60, 0x9e, 0x41, 0x80, 0x60, 0x9e, 0x41, 0x80,
  0x60, 0xff, 0xc1, 0x80, 0x60, 0xff, 0xc1, 0x80,
  0x60, 0xff, 0xe1, 0x80, 0x63, 0xff, 0xf1, 0x80,
  0x33, 0xff, 0xfb, 0x00, 0x31, 0xff, 0xf3, 0x00,
  0x39, 0xff, 0xf7, 0x00, 0x1f, 0xff, 0xfe, 0x00,
  0x0c, 0xcc, 0xcc, 0x00, 0x0c, 0xcc, 0xcc, 0x00,
  0x0c, 0xcc, 0xcc, 0x00, 0x0f, 0xff, 0xfc, 0x00,
  0x00, 0x3f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

static const char* snlDoomWad = nullptr;     // путь внутри VFS ("/sd/...")
static const char* snlDoomErr = "";

static bool snlDoomFindWad() {
  snlDoomWad = nullptr;
  if (!snlSdMount()) { snlDoomErr = "NO SD CARD"; return false; }
  static const char* const names[] = { SNL_SYS_DIR "/doom/doom.wad", SNL_SYS_DIR "/doom/doom1.wad", SNL_SYS_DIR "/doom.wad" };
  static char path[64];
  for (const char* n : names) {
    if (!SD.exists(n)) continue;
    File f = SD.open(n, FILE_READ);
    char id[4] = {0};
    const bool ok = f && f.read((uint8_t*)id, 4) == 4 && !memcmp(id, "IWAD", 4);
    if (f) f.close();
    if (!ok) { snlDoomErr = "BAD DOOM.WAD"; return false; }
    snprintf(path, sizeof(path), "/sd%s", n);
    snlDoomWad = path;
    return true;
  }
  snlDoomErr = "NO system files/doom/doom.wad";
  return false;
}

static void snlDoomScreen(const char* a, const char* b) {
  display.resetViewport();
  display.setWorldScale(1);
  uiRefreshPalette();
  uiClear();
  uiTextC(UI_W / 2, 56, "DOOM", uiP.warn);
  uiTextC(UI_W / 2, 84, a, uiP.fg);
  uiTextC(UI_W / 2, 108, b, uiP.dim);
  display.display();
}

// пункт меню / snldo doom: сам запуск делает runDoom() из loop()
void initDoom() {
  snlDoomErr = "";
  snlDoomFindWad();                       // причину ошибки покажет runDoom()
}

// ---------------------------------------------------------------- звук: 8 каналов Doom
struct SnlCh { const uint8_t* d; uint32_t len, pos, frac, step; int l, r; };
static SnlCh snlCh[8];
static portMUX_TYPE snlChMux = portMUX_INITIALIZER_UNLOCKED;

static void snlDoomMix(int16_t* blk, uint32_t gain) {       // вызывается аудио-задачей
  portENTER_CRITICAL(&snlChMux);
  for (SnlCh& c : snlCh) {
    if (!c.d) continue;
    const int l = (int)((c.l * gain) >> 15), r = (int)((c.r * gain) >> 15);
    for (int i = 0; i < AUDIO_BLOCK_FRAMES; i++) {
      if (c.pos >= c.len) { c.d = nullptr; break; }
      const int s = (int)c.d[c.pos] - 128;
      const int a = blk[i * 2] + s * l, b = blk[i * 2 + 1] + s * r;
      blk[i * 2]     = (int16_t)constrain(a, -32768, 32767);
      blk[i * 2 + 1] = (int16_t)constrain(b, -32768, 32767);
      c.frac += c.step; c.pos += c.frac >> 16; c.frac &= 0xFFFF;
    }
  }
  portEXIT_CRITICAL(&snlChMux);
}

extern "C" void snl_snd_params(int ch, int vol, int sep) {
  if (ch < 0 || ch >= 8) return;
  vol = constrain(vol, 0, 127); sep = constrain(sep, 0, 254);
  portENTER_CRITICAL(&snlChMux);
  snlCh[ch].l = min(127, vol * (254 - sep) / 127);
  snlCh[ch].r = min(127, vol * sep / 127);
  portEXIT_CRITICAL(&snlChMux);
}
extern "C" void snl_snd_start(int ch, const uint8_t* pcm, uint32_t len, uint32_t rate, int vol, int sep) {
  if (ch < 0 || ch >= 8) return;
  snl_snd_params(ch, vol, sep);
  portENTER_CRITICAL(&snlChMux);
  SnlCh& c = snlCh[ch];
  c.len = len; c.pos = 0; c.frac = 0;
  c.step = (uint32_t)(((uint64_t)rate << 16) / AUDIO_SAMPLE_RATE);
  c.d = pcm;
  portEXIT_CRITICAL(&snlChMux);
}
extern "C" void snl_snd_stop(int ch) {
  if (ch < 0 || ch >= 8) return;
  portENTER_CRITICAL(&snlChMux); snlCh[ch].d = nullptr; portEXIT_CRITICAL(&snlChMux);
}
extern "C" int snl_snd_playing(int ch) { return ch >= 0 && ch < 8 && snlCh[ch].d != nullptr; }

// ---------------------------------------------------------------- память, время, экран
extern "C" void* snl_ps_alloc(size_t n) {
  void* p = heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) snl_fatal("Out of PSRAM");
  return p;
}
extern "C" uint32_t snl_ticks_ms(void) { return millis(); }
extern "C" void snl_sleep_ms(uint32_t ms) { delay(ms ? ms : 1); }

// кадр Doom 320x200 -> экран 320x170
extern "C" void snl_present(const uint8_t* scr, const uint16_t* pal) {
  static uint16_t row[320];
  for (int y = 0; y < 170; y++) {
    const uint8_t* s = scr + (y * 200 / 170) * 320;
    for (int x = 0; x < 320; x++) row[x] = pal[s[x]];
    display.blitRow(y, row);
  }
  display.display();
  delay(1);
}

// Обе функции вызываются из задачи Doom. Экраном и перезагрузкой занимается loop-задача.
extern "C" void snl_fatal(const char* msg) {
  Serial.printf("[DOOM] %s\n", msg);
  snprintf(snlDoomFatalMsg, sizeof(snlDoomFatalMsg), "%.46s", msg);
  snlDoomState = SNL_DOOM_FATAL;
  for (;;) vTaskSuspend(nullptr);
}
extern "C" void snl_exit(void) {           // возвращается при следующем запуске игры
  snlDoomState = SNL_DOOM_PAUSE;
  vTaskSuspend(nullptr);
}

// ---------------------------------------------------------------- кнопки
static uint8_t snlQ[32];                     // (действие << 1) | нажато
static uint8_t snlQh = 0, snlQt = 0;
static void snlPush(int action, bool down) {
  const uint8_t n = (snlQh + 1) & 31;
  if (n != snlQt) { snlQ[snlQh] = (uint8_t)((action << 1) | (down ? 1 : 0)); snlQh = n; }
}

static void snlScanButtons() {
  static const uint8_t pins[6] = { PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_OK, PIN_BTN_BACK };
  static int8_t sent[6] = { -1, -1, -1, -1, -1, -1 };   // какое действие «держит» кнопка
  static bool was[6] = { true, true, true, true, true, true };   // то, что зажато при старте, игнорируется
  static uint32_t changed[6], bootAt = 0;
  static bool bootWas = false, bootUsed = false;
  static uint32_t backAt = 0;                 // BACK зажат в игре: ждём, не пора ли открыть меню (0 = не ждём)
  const uint32_t now = millis();
  btnLatchService();                          // loop() сейчас стоит - снимаем «залипшие» нажатия сами

  const bool boot = digitalRead(PIN_BTN_BOOT) == LOW;
  if (boot && !bootWas) { bootAt = now; bootUsed = false; }
  const int ui = snl_ui_mode();
  if (!boot && bootWas && !bootUsed && now - bootAt > 20) { snlPush(SNL_A_MENU, true); snlPush(SNL_A_MENU, false); }
  if (boot && !bootUsed && now - bootAt > 2000) { snlPush(SNL_A_EXIT, true); bootUsed = true; }
  bootWas = boot;

  for (int i = 0; i < 6; i++) {
    const bool down = digitalRead(pins[i]) == LOW;
    if (down == was[i] || now - changed[i] < 15) continue;
    was[i] = down; changed[i] = now;
    if (!down) {
      if (sent[i] >= 0) snlPush(sent[i], false);
      sent[i] = -1;
      if (i == 5) backAt = 0;
      continue;
    }
    int a = -1;
    if (boot) {
      bootUsed = true;
      static const int8_t combo[6] = { SNL_A_WEAPON, SNL_A_MAP, SNL_A_STRAFE_L, SNL_A_STRAFE_R, SNL_A_FIRE, SNL_A_USE };
      a = combo[i];
    } else {
      static const int8_t base[4] = { SNL_A_UP, SNL_A_DOWN, SNL_A_LEFT, SNL_A_RIGHT };
      if (i < 4) a = base[i];
      else if (i == 4 && backAt && ui == SNL_UI_GAME) { a = SNL_A_WEAPON; backAt = 0; }
      else if (i == 4) a = ui == SNL_UI_GAME ? SNL_A_FIRE : ui == SNL_UI_QUESTION ? SNL_A_YES : SNL_A_ENTER;
      else             a = ui == SNL_UI_GAME ? SNL_A_USE  : ui == SNL_UI_QUESTION ? SNL_A_NO  : SNL_A_BACK;
    }
    if (i == 5 && a == SNL_A_USE) backAt = now ? now : 1;
    sent[i] = (int8_t)a;
    snlPush(a, true);
  }
  if (backAt && ui == SNL_UI_GAME && now - backAt > 600) {
    backAt = 0;
    snlPush(SNL_A_MENU, true); snlPush(SNL_A_MENU, false);
  }
}

extern "C" int snl_poll_action(int* pressed, int* action) {
  if (snlQh == snlQt) snlScanButtons();
  if (snlQh == snlQt) return 0;
  const uint8_t v = snlQ[snlQt]; snlQt = (snlQt + 1) & 31;
  *pressed = v & 1; *action = v >> 1;
  return 1;
}

// ---------------------------------------------------------------- запуск из прошивки, без перезагрузки
static void snlDoomTask(void*) {
  static char a0[] = "doom", a1[] = "-iwad";
  static char* argv[4];
  argv[0] = a0; argv[1] = a1; argv[2] = (char*)snlDoomWad; argv[3] = nullptr;
  snl_doom_main(3, argv);
  vTaskDelete(nullptr);
}

static StackType_t* snlDoomStack = nullptr;   // выделяется один раз и не освобождается
static uint32_t snlDoomStackSize = 0;
static StaticTask_t snlDoomTcb;

static bool snlDoomStackFrom(uint32_t caps) {
  static const uint32_t sizes[] = { 24 * 1024, 20 * 1024, 16 * 1024 };
  for (uint32_t n : sizes) {
    snlDoomStack = (StackType_t*)heap_caps_malloc(n, caps);
    if (snlDoomStack) { snlDoomStackSize = n; return true; }
  }
  return false;
}

static bool snlDoomAllocStack(bool* netOff) {
  if (snlDoomStack) return true;
  if (snlDoomStackFrom(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)) return true;
#if CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY
  if (snlDoomStackFrom(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)) return true;
#endif
  snlDoomNetOff(); *netOff = true;            // выключаем Wi-Fi ради памяти (после выхода вернётся)
  for (int i = 0; i < 10; i++) {
    delay(150); feedLoopWDT();
    if (snlDoomStackFrom(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)) return true;
  }
  return false;
}

static void snlDoomWaitRelease() {
  static const uint8_t pins[7] = { PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_OK, PIN_BTN_BACK, PIN_BTN_BOOT };
  for (;;) {
    bool any = false;
    for (uint8_t p : pins) if (wrRawRead(p) == LOW) any = true;
    if (!any) return;
    feedLoopWDT(); delay(20);
  }
}

// играет, пока из игры не выйдут; false - запустить не удалось (причина в snlDoomErr)
static bool snlDoomPlay() {
  bool netOff = false;
  if (snlDoomTaskH && !snlSdMount()) { snlDoomErr = "NO SD CARD"; return false; }
  mp3Stop();                                  // музыка и радио делят звук и SD с игрой
  radioStop();
  if (!snlDoomAllocStack(&netOff)) {
    snlDoomErr = "NOT ENOUGH RAM";
    if (netOff) snlDoomNetOn();
    return false;
  }

  const uint32_t oldMhz = getCpuFrequencyMhz();
  setCpuFrequencyMhz(240);
  audioBegin();
  audioSetRate(AUDIO_SAMPLE_RATE);
  mp3LoadSettings();                          // громкость эффектов
  display.resetViewport();
  display.setWorldScale(1);
  display.setFrameCap(0);
  display.setSpiHz(DOOM_TFT_SPI_HZ);
  display.setDiff(false);
  audioExtraMix = snlDoomMix;

  snlDoomState = SNL_DOOM_RUN;
  if (!snlDoomTaskH) {                        // первый запуск
    SD.mkdir(SNL_SYS_DIR "/doomsav");
    snlDoomTaskH = xTaskCreateStaticPinnedToCore(snlDoomTask, "doom", snlDoomStackSize, nullptr, 1, snlDoomStack, &snlDoomTcb, 1);
    if (!snlDoomTaskH) snlDoomState = SNL_DOOM_FATAL, snprintf(snlDoomFatalMsg, sizeof(snlDoomFatalMsg), "Doom task failed");
  } else {                                    // продолжаем с места выхода
    if (!snl_wad_resume()) {
      snlDoomState = SNL_DOOM_FATAL;
      snprintf(snlDoomFatalMsg, sizeof(snlDoomFatalMsg), "DOOM.WAD changed");
    } else vTaskResume(snlDoomTaskH);
  }

  while (snlDoomState == SNL_DOOM_RUN) { feedLoopWDT(); delay(20); }

  audioExtraMix = nullptr;
  for (int i = 0; i < 8; i++) snl_snd_stop(i);

  if (snlDoomState == SNL_DOOM_FATAL) {       // движок после ошибки не восстановить: тут без перезагрузки никак
    snlDoomScreen(snlDoomFatalMsg, "OK / BACK");
    snlDoomWaitRelease();
    while (wrRawRead(PIN_BTN_OK) != LOW && wrRawRead(PIN_BTN_BACK) != LOW) { feedLoopWDT(); delay(20); }
    ESP.restart();
  }

  while (eTaskGetState(snlDoomTaskH) != eSuspended) delay(1);
  snl_wad_suspend();                          // файл закрыт: другие приложения могут размонтировать карту
  snlSdUnmount();
  display.setDiff(true);
  setCpuFrequencyMhz(oldMhz);
  if (netOff) snlDoomNetOn();
  snlDoomWaitRelease();                       // чтобы кнопка выхода не сработала в меню
  return true;
}

void runDoom() {
  if (!snlDoomErr[0] && snlDoomPlay()) {
    lastButtonPress = millis();
    idleLastAct = millis();
    changeState(GAMES_MENU);
    return;
  }
  snlDoomScreen(snlDoomErr, "OK / BACK");     // только если запустить не получилось
  if (millis() - lastButtonPress > DEBOUNCE_DELAY &&
      (digitalRead(PIN_BTN_OK) == LOW || digitalRead(PIN_BTN_BACK) == LOW)) {
    lastButtonPress = millis();
    changeState(GAMES_MENU);
  }
}
