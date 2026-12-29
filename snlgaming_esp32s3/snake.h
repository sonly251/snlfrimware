#pragma once
// ============================================================================
//  SNAKE: поле 40x19 клеток по 8 px под верхней панелью (gameHud).
//  Стрелки - поворот (запоминаются 2 нажатия), OK (держать) - ускорение.
//  Жёлтое яблоко появляется после каждых 5 красных, даёт +3 и исчезает через 7 с.
// ============================================================================
#define SN_C     8
#define SN_W     (SCREEN_WIDTH / SN_C)
#define SN_H     ((SCREEN_HEIGHT - GAME_TOP) / SN_C)
#define SN_CELLS (SN_W * SN_H)

static uint16_t snBody[SN_CELLS];          // кольцо номеров клеток
static bool     snUsed[SN_CELLS];
static int      snHead, snLen, snGrow, snDir, snQueue[2], snQueued, snFood, snBonus, snEaten, snScore;
static uint32_t snStepAt, snSeenAt, snBonusUntil;
static uint8_t  snPrevKeys;
static int      snTailFrom;                // откуда уезжает хвост (для плавности)

static bool     snRock[SN_CELLS];          // камни уровней
static int      snLevel, snCombo;
static uint32_t snAteAt;

static const int8_t SN_DX[4] = {0, 1, 0, -1}, SN_DY[4] = {-1, 0, 1, 0};   // вверх, вправо, вниз, влево

static int snAt(int i) { return snBody[(snHead - i + SN_CELLS) % SN_CELLS]; }   // 0 = голова

static int snFreeCell() {
  int freeN = 0;
  for (int i = 0; i < SN_CELLS; i++) if (!snUsed[i] && i != snFood && i != snBonus) freeN++;
  if (!freeN) return -1;
  int k = random(freeN);
  for (int i = 0; i < SN_CELLS; i++) if (!snUsed[i] && i != snFood && i != snBonus && !k--) return i;
  return -1;
}

void initSnake() {
  memset(snUsed, 0, sizeof(snUsed)); memset(snRock, 0, sizeof(snRock));
  snLevel = 1; snCombo = 0; snAteAt = 0;
  snLen = 4; snHead = snLen - 1; snGrow = 0; snDir = 1; snQueued = 0; snEaten = 0; snScore = 0;
  for (int i = 0; i < snLen; i++) {
    snBody[i] = (SN_H / 2) * SN_W + SN_W / 2 - snLen + 1 + i;
    snUsed[snBody[i]] = true;
  }
  snTailFrom = snAt(snLen - 1);
  snFood = snBonus = -1;
  snFood = snFreeCell();
  snPrevKeys = 0x0F;                       // уже зажатые кнопки не считаются нажатием
  snStepAt = snSeenAt = millis();
  gameActive = true;
}

static void snTurns() {
  const uint8_t pins[4] = {PIN_BTN_UP, PIN_BTN_RIGHT, PIN_BTN_DOWN, PIN_BTN_LEFT};
  uint8_t keys = 0;
  for (int d = 0; d < 4; d++) if (digitalRead(pins[d]) == LOW) keys |= 1 << d;
  for (int d = 0; d < 4; d++) {
    if (!(keys & ~snPrevKeys & (1 << d)) || snQueued >= 2) continue;
    const int last = snQueued ? snQueue[snQueued - 1] : snDir;
    if ((d & 1) != (last & 1)) snQueue[snQueued++] = d;       // только поворот на 90 градусов
  }
  snPrevKeys = keys;
}

// новый уровень: ещё 6 камней, не рядом с головой
static void snAddRocks() {
  for (int n = 0, tries = 0; n < 6 && tries < 200; tries++) {
    const int c = snFreeCell(), h = snAt(0);
    if (c < 0) return;
    if (abs(c % SN_W - h % SN_W) + abs(c / SN_W - h / SN_W) < 9) continue;
    snRock[c] = snUsed[c] = true; n++;
  }
}

// false - врезались
static bool snStep() {
  if (snQueued) { snDir = snQueue[0]; snQueue[0] = snQueue[1]; snQueued--; }
  const int head = snAt(0), x = head % SN_W + SN_DX[snDir], y = head / SN_W + SN_DY[snDir];
  if (x < 0 || x >= SN_W || y < 0 || y >= SN_H) return false;
  const int to = y * SN_W + x;
  snTailFrom = snAt(snLen - 1);
  if (snGrow > 0 && snLen < SN_CELLS) { snGrow--; snLen++; }
  else snUsed[snTailFrom] = false;          // хвост освобождает клетку до проверки столкновения
  if (snUsed[to]) return false;
  snHead = (snHead + 1) % SN_CELLS;
  snBody[snHead] = to;
  snUsed[to] = true;
  if (to == snFood || to == snBonus) {
    const bool gold = to == snBonus;
    const uint32_t now = millis();
    snCombo = (snAteAt && now - snAteAt < 4000) ? min(snCombo + 1, 4) : 0;    // быстро ешь - больше очков
    snAteAt = now;
    snScore = min(snScore + (gold ? 3 : 1) + snCombo, 255);                  // рекорд хранится в 1 байте
    snGrow += gold ? 2 : 1;
    gsPlay(1, gold || (snEaten & 1) ? GS_BITE2 : GS_BITE1);        // хруст яблока
    if (gold) snBonus = -1;
    else {
      snEaten++; snFood = -1;
      if (snEaten % 10 == 0 && snLevel < 8) { snLevel++; snAddRocks(); sfxTone(1760, 90); }
      snFood = snFreeCell();
      if (snEaten % 5 == 0 && snBonus < 0) { snBonus = snFreeCell(); snBonusUntil = now + 7000; }
    }
  }
  return true;
}

static inline int snPx(int cell) { return (cell % SN_W) * SN_C; }
static inline int snPy(int cell) { return GAME_TOP + (cell / SN_W) * SN_C; }

static void snDraw(float t) {
  uiRefreshPalette();
  uiClear();
  for (int y = 0; y < SN_H; y++)                                   // шахматное поле
    for (int x = 0; x < SN_W; x++)
      display.fillRect(x * SN_C, GAME_TOP + y * SN_C, SN_C, SN_C, ((x + y) & 1) ? C565(14, 34, 12) : C565(18, 42, 14));
  for (int i = 0; i < SN_CELLS; i++) {
    const int x = snPx(i), y = snPy(i);
    if (snRock[i]) {                                               // камень
      display.fillRoundRect(x, y, 8, 8, 2, C565(105, 112, 118));
      display.drawFastHLine(x + 2, y + 1, 4, C565(180, 188, 192));
      display.drawFastHLine(x + 1, y + 6, 6, C565(55, 60, 66));
    } else if ((i * 37) % 29 == 0) {                               // травинки
      display.drawPixel(x + 2, y + 5, C565(50, 100, 30)); display.drawPixel(x + 3, y + 4, C565(50, 100, 30));
    }
  }
  gameHud("SNAKE", snScore, highSnake);

  if (snFood >= 0) {                                               // яблоко
    const int x = snPx(snFood) + 4, y = snPy(snFood) + 4;
    display.drawCircle(x, y, 4 + ((millis() / 250) & 1), C565(120, 50, 30));   // пульс
    display.fillCircle(x, y, 3, C565(255, 60, 40));
    display.fillRect(x + 1, y - 5, 2, 2, C565(80, 200, 40));
    display.drawPixel(x - 1, y - 1, C565(255, 210, 190));
    display.drawFastVLine(x, y - 5, 2, C565(150, 255, 40));
  }
  if (snBonus >= 0 && (snBonusUntil - millis() > 2000 || ((millis() / 120) & 1))) {
    const int x = snPx(snBonus) + 4, y = snPy(snBonus) + 4;
    display.fillCircle(x, y, 4, C565(255, 220, 0));
    display.drawPixel(x - 1, y - 2, C565(255, 250, 200));
  }

  // тело: одна ровная трубка одинаковой толщины; сначала вся обводка, потом вся заливка
  int hx = snPx(snAt(0)), hy = snPy(snAt(0));
  hx = snPx(snAt(1)) + (int)((hx - snPx(snAt(1))) * t);
  hy = snPy(snAt(1)) + (int)((hy - snPy(snAt(1))) * t);
  const int last = snAt(snLen - 1);
  const int tx = snPx(snTailFrom) + (int)((snPx(last) - snPx(snTailFrom)) * t);
  const int ty = snPy(snTailFrom) + (int)((snPy(last) - snPy(snTailFrom)) * t);
  for (int pass = 0; pass < 2; pass++) {
    const uint16_t col = pass ? C565(120, 225, 50) : C565(30, 105, 25);
    int ax = hx, ay = hy;
    for (int i = 1; i <= snLen; i++) {
      const int bx = i < snLen ? snPx(snAt(i)) : tx, by = i < snLen ? snPy(snAt(i)) : ty;
      display.fillRoundRect(min(ax, bx) + pass, min(ay, by) + pass, abs(ax - bx) + 8 - 2 * pass, abs(ay - by) + 8 - 2 * pass, 3, col);
      ax = bx; ay = by;
    }
  }
  if ((millis() / 180) % 6 == 0)                                    // язычок
    display.drawLine(hx + 4 + SN_DX[snDir] * 4, hy + 4 + SN_DY[snDir] * 4, hx + 4 + SN_DX[snDir] * 7, hy + 4 + SN_DY[snDir] * 7, C565(255, 70, 110));
  const int ex = hx + 4 + SN_DX[snDir], ey = hy + 4 + SN_DY[snDir];   // глаза
  const int sx = SN_DY[snDir] ? 2 : 0, sy = SN_DX[snDir] ? 2 : 0;
  display.fillRect(ex - sx - 1, ey - sy - 1, 2, 2, C565(10, 25, 0));
  display.fillRect(ex + sx - 1, ey + sy - 1, 2, 2, C565(10, 25, 0));
  display.display();
}

void runSnake() {
  if (gamePaused) { drawPauseScreen(); return; }
  if (!gameActive) return;
  const uint32_t now = millis();
  if (now - snSeenAt > 300) snStepAt = now;          // вернулись из паузы - без рывка
  snSeenAt = now;
  snTurns();
  uint32_t period = 130 - min(snScore * 2, 65);
  if (digitalRead(PIN_BTN_OK) == LOW) period /= 2;
  if (now - snStepAt >= period) {
    snStepAt = now;
    if (!snStep()) { gameOver("SNAKE", snScore, EE_SNAKE, highSnake); return; }
  }
  if (snBonus >= 0 && (int32_t)(now - snBonusUntil) >= 0) snBonus = -1;
  snDraw(min(1.0f, (float)(millis() - snStepAt) / period));
}
