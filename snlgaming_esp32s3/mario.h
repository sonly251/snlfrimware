#pragma once
// ============================================================================
//  MARIO: настоящий Super Mario Bros. ROM читается с SD: /mario/mario.nes
//  Влево/вправо - ход, вниз - присесть/в трубу, ВВЕРХ - прыжок, OK - бег и огонь.
//  BACK - пауза (OK - дальше, BACK - выход). BOOT - широкая / обычная картинка. Подключать после nes_emu.h.
// ============================================================================
#define MAR_ROM_PATH SNL_SYS_DIR "/mario/mario.nes"

static int marScore = 0;
static const char* marErr = "";
static bool marWide = true;                  // на весь экран

static bool marLoad() {
  nesUnload();
  nesMakePalette();
  if (!snlSdMount()) { marErr = "NO SD CARD"; return false; }
  File f = SD.open(MAR_ROM_PATH, FILE_READ);
  if (!f) { marErr = "NO " MAR_ROM_PATH; return false; }
  const size_t size = f.size();
  nesRom = (uint8_t*)ps_malloc(size);
  const bool ok = nesRom && f.read(nesRom, size) == (int)size;
  f.close();
  nesSys = (Nes*)heap_caps_malloc(sizeof(Nes), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!nesSys) nesSys = (Nes*)ps_malloc(sizeof(Nes));
  if (!ok || !nesSys || !nesSys->load(nesRom, size)) {
    free(nesRom); free(nesSys); nesRom = nullptr; nesSys = nullptr;
    marErr = "BAD ROM / NO MEMORY";
    return false;
  }
  return true;
}

// 0x0770: 0 - титульный экран, 1 - игра, 2 - замок пройден, 3 - game over
// 0x07DD..0x07E2: шесть цифр счёта, старшая первой
static int marReadScore() {
  int v = 0;
  for (int k = 0; k < 6; k++) v = v * 10 + nesSys->ram[0x07DD + k] % 10;
  return v;
}

// true - партия проиграна
static bool marLoop() {
  mp3Stop();
  radioStop();
  const uint32_t oldMhz = getCpuFrequencyMhz();
  setCpuFrequencyMhz(240);
  nesAudioOn();
  display.resetViewport();
  display.setWorldScale(1);
  display.setSpiHz(DOOM_TFT_SPI_HZ);
  display.setFrameCap(0);
  display.setDiff(false);
  display.fillScreen(0);
  wrLow = true;

  for (int i = 0; i < 40; i++) { feedLoopWDT(); nesSys->frame(nullptr); nesSys->apuLen = 0; }

  bool playing = false, lost = false, paused = false, resumeArmed = false;
  int overFrames = 0;
  uint32_t n = 0;
  bool bootWas = true;
  nesWide = marWide;
  for (;;) {
    feedLoopWDT();
    btnLatchService();
    if (digitalRead(PIN_BTN_BACK) == LOW) {
      btnConsumeHeld();
      if (paused || lost) {                   // выход, рекорд сохраняем
        if (playing) storeRecord(EE_MARIO_LO, marScore, highMario);
        break;
      }
      paused = true; resumeArmed = false;
      display.waitAsync();
      audioMusicPause(true);
      uiRefreshPalette();
      drawPauseScreen();
      display.display();
    }
    if (paused) {
      if (digitalRead(PIN_BTN_OK) == LOW) resumeArmed = true;
      else if (resumeArmed) { paused = false; display.fillScreen(0); audioMusicPause(false); }
      delay(10);
      continue;
    }

    const bool boot = wrRawRead(PIN_BTN_BOOT) == LOW;
    if (boot && !bootWas) { marWide = !marWide; nesWide = marWide; }
    bootWas = boot;

    uint8_t pad = 0;                          // A,B,SELECT,START,UP,DOWN,LEFT,RIGHT
    if (digitalRead(PIN_BTN_UP) == LOW)    pad |= 0x01;   // прыжок
    if (digitalRead(PIN_BTN_OK) == LOW)    pad |= 0x02;   // бег
    if (digitalRead(PIN_BTN_DOWN) == LOW)  pad |= 0x20;
    if (digitalRead(PIN_BTN_LEFT) == LOW)  pad |= 0x40;
    if (digitalRead(PIN_BTN_RIGHT) == LOW) pad |= 0x80;
    if (!playing) pad = (n % 60) < 6 ? 0x08 : 0;          // сами жмём START
    nesSys->pad = pad;

    n++;
    nesDraw = !display.asyncBusy() && (audioRingFill() >= NES_SAMPLE_RATE / 20 || (n & 1));
    nesSys->frame(nesDraw ? nesLine : nullptr);
    nesAudioPush();
    if (nesDraw) display.presentAsync();

    const uint8_t mode = nesSys->ram[0x0770];
    if (mode == 1 || mode == 2) { playing = true; marScore = marReadScore(); }
    else if (mode == 3 && playing) {
      lost = true;
      if (++overFrames > 150) break;          // даём увидеть GAME OVER из игры
    }

    const uint32_t t0 = millis();
    while (audioRingFill() > NES_AUDIO_TARGET && millis() - t0 < 40) { wrNesTick(); delay(1); }
    if (!(n & 15)) delay(1);
  }

  wrLow = false;
  nesWide = false;                            // в Dendy картинка как раньше
  nesUnload();
  setCpuFrequencyMhz(oldMhz);
  while (wrRawRead(PIN_BTN_BACK) == LOW) { feedLoopWDT(); delay(20); }
  btnConsumeHeld();
  return lost;
}

// каждый вход и «AGAIN» - новая партия
void initMario() { marErr = ""; marScore = 0; }

void runMario() {
  if (!marErr[0] && marLoad()) {
    const bool lost = marLoop();
    lastButtonPress = millis();
    idleLastAct = millis();
    if (lost) gameOver("MARIO", marScore, EE_MARIO_LO, highMario);
    else changeState(GAMES_MENU);
    return;
  }
  display.resetViewport();
  display.setWorldScale(1);
  themeOverlay(true);                         // цвета темы, чтобы ошибку было видно
  uiClear();
  uiTextC(UI_W / 2, 56, "MARIO", uiP.warn);
  uiTextC(UI_W / 2, 84, marErr, uiP.fg);
  uiTextC(UI_W / 2, 108, "OK / BACK", uiP.dim);
  display.display();
  themeOverlay(false);
  if (millis() - lastButtonPress > DEBOUNCE_DELAY &&
      (digitalRead(PIN_BTN_OK) == LOW || digitalRead(PIN_BTN_BACK) == LOW)) {
    lastButtonPress = millis();
    changeState(GAMES_MENU);
  }
}
