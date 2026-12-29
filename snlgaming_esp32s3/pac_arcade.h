#pragma once
// ============================================================================
//  PAC-MAN: эмуляция оригинального автомата. ROM читаются с SD из папки /pacman/.
//  Крестовина - движение, OK - монета и старт, BACK - пауза (OK - дальше, BACK - выход),
//  BOOT - повернуть картинку (вертикально / боком на весь экран).
// ============================================================================
#include "pac_machine.h"

void gameOver(String game, int score, int eeAddr, int &highScore);
void storeRecord(int lo, int score, int &highScore);

int highPacman = 0;
static int pacScore = 0;                     // счёт текущей партии из памяти автомата
static char pacErr[40] = "";
static bool pacSide = false;                 // плату держат боком

static void pacMix(int16_t* blk, uint32_t gain) { pacSound(blk, AUDIO_BLOCK_FRAMES, AUDIO_SAMPLE_RATE, gain); }

static bool pacLoad() {
  if (pacM) return true;                     // уже загружено: продолжаем игру
  if (!snlSdMount()) { strcpy(pacErr, "NO SD CARD"); return false; }
  PacMachine* m = (PacMachine*)heap_caps_calloc(1, sizeof(PacMachine), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!m) { strcpy(pacErr, "NOT ENOUGH RAM"); snlSdUnmount(); return false; }
  const struct { const char* name; uint8_t* to; size_t len; } files[] = {
    { "pacman.6e", m->rom, 4096 },          { "pacman.6f", m->rom + 0x1000, 4096 },
    { "pacman.6h", m->rom + 0x2000, 4096 }, { "pacman.6j", m->rom + 0x3000, 4096 },
    { "pacman.5e", m->gfxTile, 4096 },      { "pacman.5f", m->gfxSpr, 4096 },
    { "82s123.7f", m->promPal, 32 },        { "82s126.4a", m->promLut, 256 },
    { "82s126.1m", m->promWave, 256 },
  };
  for (const auto& r : files) {
    char path[64];
    snprintf(path, sizeof(path), SNL_SYS_DIR "/pacman/%s", r.name);
    File f = SD.open(path, FILE_READ);
    const bool ok = f && f.size() == r.len && f.read(r.to, r.len) == (int)r.len;
    if (f) f.close();
    if (!ok) { snprintf(pacErr, sizeof(pacErr), "BAD/NO %s", path); free(m); snlSdUnmount(); return false; }
  }
  snlSdUnmount();
  pacM = m;
  pacReset();
  return true;
}

// 224x288 -> экран. При уменьшении берём самый яркий пиксель, чтобы точки и стены не пропадали.
static void pacPresent() {
  static uint16_t pal[32], row[320];
  static uint8_t rank[32];
  for (int n = 0; n < 32; n++) {
    int r, g, b;
    pacColor(n, &r, &g, &b);
    const uint16_t c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
    pal[n] = (uint16_t)((c << 8) | (c >> 8));
    rank[n] = (r * 3 + g * 6 + b) / 10;
  }
  const int sw = pacSide ? 288 : 224, sh = pacSide ? 224 : 288;
  const int dh = 170, dw = sw * dh / sh, left = (320 - dw) / 2;
  for (int y = 0; y < dh; y++) {
    const int y0 = y * sh / dh, y1 = (y + 1) * sh / dh;
    memset(row, 0, sizeof(row));
    for (int x = 0; x < dw; x++) {
      const int x0 = x * sw / dw, x1 = (x + 1) * sw / dw;
      uint8_t best = 0;
      for (int v = y0; v < y1; v++)
        for (int u = x0; u < x1; u++) {
          const uint8_t c = pacSide ? pacM->screen[u * 224 + (223 - v)] : pacM->screen[v * 224 + u];
          if (rank[c] > rank[best]) best = c;
        }
      row[left + x] = pal[best];
    }
    display.blitRow(y, row);
  }
  display.display();
}

// 0x4E00: 1 - демо, 2 - есть монета, 3 - идёт игра; 0x4E80 - счёт; 0x4E88 - HIGH SCORE
static uint8_t pacMode() { return pacM->ram[0x0E00]; }
static int pacReadScore() {
  int v = 0;
  for (int i = 2; i >= 0; i--) { const uint8_t b = pacM->ram[0x0E80 + i]; v = v * 100 + (b >> 4) * 10 + (b & 15); }
  return v;
}
// самотест идёт с выключенными прерываниями: пока он не кончился, память не трогаем
static int pacHold = 0;                      // сколько кадров подряд режим не меняется
static uint8_t pacLastMode = 0xFF;
static void pacTrack() {
  const uint8_t m = pacM->irqOn ? pacMode() : 0xFF;
  if (m != pacLastMode) { pacLastMode = m; pacHold = 0; }
  else if (pacHold < 1000) pacHold++;
}
static bool pacReady() { return (pacLastMode == 1 || pacLastMode == 2) && pacHold >= 90; }
// настоящий счёт: цифры BCD и на конце всегда 0
static bool pacScoreValid() {
  for (int i = 0; i < 3; i++) { const uint8_t b = pacM->ram[0x0E80 + i]; if ((b >> 4) > 9 || (b & 15) > 9) return false; }
  return (pacM->ram[0x0E80] & 15) == 0;
}
static void pacWriteHigh(int v) {
  if (!pacReady()) return;
  for (int i = 0; i < 3; i++, v /= 100) pacM->ram[0x0E88 + i] = ((v % 100 / 10) << 4) | (v % 10);
}

// true - партия проиграна
static bool pacArcadeLoop() {
  mp3Stop();
  radioStop();
  const uint32_t oldMhz = getCpuFrequencyMhz();
  setCpuFrequencyMhz(240);
  audioBegin();
  audioSetRate(AUDIO_SAMPLE_RATE);
  mp3LoadSettings();                          // громкость эффектов
  display.resetViewport();
  display.setWorldScale(1);
  display.setFrameCap(0);
  display.setSpiHz(DOOM_TFT_SPI_HZ);
  display.fillScreen(0);
  audioExtraMix = pacMix;

  pacHold = 0; pacLastMode = 0xFF;
  uint32_t next = micros();
  int coin = 0, skipped = 0;                  // coin: кадры после монеты; 0 - старт сразу при входе
  bool okWas = true, bootWas = true, playing = false, lost = false;
  bool paused = false, resumeArmed = false;
  for (;;) {
    feedLoopWDT();
    btnLatchService();
    if (digitalRead(PIN_BTN_BACK) == LOW) {
      btnConsumeHeld();
      if (paused) {                           // второй BACK - выход, рекорд сохраняем
        if (playing) storeRecord(EE_PACMAN_LO, pacScore, highPacman);
        break;
      }
      paused = true; resumeArmed = false;
      audioExtraMix = nullptr;
      uiRefreshPalette();
      drawPauseScreen();
      display.display();
    }
    if (paused) {
      if (digitalRead(PIN_BTN_OK) == LOW) resumeArmed = true;
      else if (resumeArmed) {                 // продолжаем после отпускания OK
        paused = false; okWas = false;
        audioExtraMix = pacMix;
        display.fillScreen(0);
        next = micros();
      }
      delay(10);
      continue;
    }

    const bool boot = wrRawRead(PIN_BTN_BOOT) == LOW;
    if (boot && !bootWas) { pacSide = !pacSide; display.fillScreen(0); }
    bootWas = boot;

    const bool ok = digitalRead(PIN_BTN_OK) == LOW;
    if (ok && !okWas && coin < 0 && !playing) coin = 0;
    okWas = ok;

    const bool u = digitalRead(PIN_BTN_UP) == LOW,   d = digitalRead(PIN_BTN_DOWN) == LOW;
    const bool l = digitalRead(PIN_BTN_LEFT) == LOW, r = digitalRead(PIN_BTN_RIGHT) == LOW;
    uint8_t in0 = 0xFF, in1 = 0xFF;
    if (pacSide ? l : u) in0 &= ~0x01;        // вверх
    if (pacSide ? d : l) in0 &= ~0x02;        // влево
    if (pacSide ? u : r) in0 &= ~0x04;        // вправо
    if (pacSide ? r : d) in0 &= ~0x08;        // вниз
    if (coin >= 0 && (coin > 0 || pacReady())) {   // монету даём только после самотеста
      if (coin < 6) in0 &= ~0x20;                         // монета
      else if (coin >= 30 && coin < 36) in1 &= ~0x20;     // старт 1 игрока
      if (++coin >= 40) coin = -1;
    }
    pacM->in0 = in0; pacM->in1 = in1;
    pacRunFrame();

    pacTrack();
    if (pacLastMode == 3) {
      if (pacHold >= 30 && pacScoreValid()) { playing = true; pacScore = pacReadScore(); }
    } else if (playing) {
      if (pacReady()) { lost = true; break; }  // автомат вернулся в демо: партия окончена
    } else if (pacReady()) pacWriteHigh(highPacman);

    next += 16500;                            // 60.6 кадра в секунду, как у автомата
    int32_t wait = (int32_t)(next - micros());
    if (wait > 0 || ++skipped > 2) { pacRender(); pacPresent(); skipped = 0; }
    wait = (int32_t)(next - micros());
    if (wait > 0) { if (wait >= 2000) delay(wait / 1000 - 1); while ((int32_t)(next - micros()) > 0) {} }
    else if (wait < -100000) next = micros();
  }

  audioExtraMix = nullptr;
  setCpuFrequencyMhz(oldMhz);
  while (wrRawRead(PIN_BTN_BACK) == LOW) { feedLoopWDT(); delay(20); }
  btnConsumeHeld();
  return lost;
}

// каждый вход и «AGAIN» - новая партия
void initPacman() {
  pacErr[0] = 0;
  pacScore = 0;
  if (pacM) pacReset();
}

void runPacman() {
  if (!pacErr[0] && pacLoad()) {
    const bool lost = pacArcadeLoop();
    lastButtonPress = millis();
    idleLastAct = millis();
    if (lost) gameOver("PACMAN", pacScore, EE_PACMAN_LO, highPacman);
    else changeState(GAMES_MENU);
    return;
  }
  display.resetViewport();
  display.setWorldScale(1);
  themeOverlay(true);                         // цвета темы, чтобы ошибку было видно
  uiClear();
  uiTextC(UI_W / 2, 56, "PAC-MAN", uiP.warn);
  uiTextC(UI_W / 2, 84, pacErr, uiP.fg);
  uiTextC(UI_W / 2, 108, "OK / BACK", uiP.dim);
  display.display();
  themeOverlay(false);
  if (millis() - lastButtonPress > DEBOUNCE_DELAY &&
      (digitalRead(PIN_BTN_OK) == LOW || digitalRead(PIN_BTN_BACK) == LOW)) {
    lastButtonPress = millis();
    changeState(GAMES_MENU);
  }
}
