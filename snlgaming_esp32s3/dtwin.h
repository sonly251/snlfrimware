#pragma once
// Окна Win95 с «экраном» 160x80 (раскладка старой прошивки). Открытие: BACK на пункте «Пуска».
// Только стиль desktop. Крестовина и OK управляют программой, BACK закрывает окно.
void initTetris(); void rotateTetrisShape(); void lockTetrisShape(); void loadTetrisHighScore();
bool tetrisCollision(int shape[4][4], int posX, int posY);

void saveRandomRange(); extern int highTower;
void storeRecord(int lo, int score, int &highScore);
enum { WA_NONE, WA_PONG, WA_TETRIS, WA_WATCH, WA_TOWER, WA_RANDOM, WA_ABOUT, WA_FLAPPY, WA_RECORDS, WA_SOUND, WA_CODE, WA_ARK, WA_DINO, WA_LIGHT, WA_CLOCK };
static int waIdx = 0, waSelState = 0, waSelIdx = 0;
static bool waPaused = false;
// Dino: физика старой прошивки (обычный прыжок, тик 50 мс, земля y=68)
static int waDY, waDV, waDX, waDType, waDOY, waDScore, waDSpeed;
static bool waDJump, waDDuck;
static uint32_t waDTick;
static void waDObs() {
  waDX = 160;
  if (waDScore >= 3 && random(0, 100) < 35) { waDType = 2; waDOY = 48; }
  else { waDType = random(0, 2); waDOY = waDType == 0 ? 56 : 52; }
}
// Arkanoid: классический уровень в раскладке старой прошивки
static uint8_t waAB[5][12];
static int waAPad, waAX, waAY, waADX, waADY, waALives, waAScore, waALeft;
static uint32_t waATick, waAPadAt;
static void waABall() { waAPad = 70; waAX = 80; waAY = 62; waADX = 1; waADY = -1; waATick = millis() + 500; }
static bool waABrick(int bx, int by) {
  for (int i = 0; i < 5; i++)
    for (int j = 0; j < 12; j++) {
      const int x = j * 12 + 8, y = i * 6 + 15;
      if (waAB[i][j] && bx + 3 >= x && bx - 3 <= x + 10 && by + 3 >= y && by - 3 <= y + 4) {
        waAB[i][j] = 0; waAScore++; waALeft--; sfxTone(900 - i * 80, 12); return true;
      }
    }
  return false;
}
static void waAFill() { memset(waAB, 1, sizeof(waAB)); waALeft = 60; waABall(); }
void playSound(int sound);
static int  waCodeLine;
static bool waCodeRun;
static uint32_t waCodeAt;
// Flappy: физика старой прошивки
static int waFY, waFV, waFX, waFTop, waFScore, waFSpeed, waPage;
static bool waFPass;
static uint32_t waFTick;
// Башня: раскладка и скорости старой прошивки (поле 160x80)
static int16_t waBX[12], waBW[12];
static int   waTN, waTScore, waTW, waTDir, waTDead;
static float waTX, waTTop;
static uint32_t waTTick;
static void waTSpawn() { waTDir = -waTDir; waTX = waTDir > 0 ? 0 : 160 - waTW; }
#define WA_X 77
#define WA_Y 24
#define WA_CX (WA_X + 3)     // левый верхний угол «экрана» 160x80
#define WA_CY (WA_Y + 16)
static int  waApp = WA_NONE, waHover = WA_NONE;   // открытое окно / программа под стрелкой в «Пуске»
static bool waOver = false;
static uint8_t  waPrev = 0;
static uint32_t waRepeat = 0;

bool dtwinWantsBack() { return menuStyle == MENU_DESKTOP && (waApp || waHover || dtCtx); }

static int waItem(int state, int i) {
  if (state == GAMES_MENU) return i == 1 ? WA_PONG : i == 8 ? WA_TETRIS : i == 4 ? WA_TOWER : i == 2 ? WA_FLAPPY : i == 5 ? WA_ARK : i == 3 ? WA_DINO : WA_NONE;
  if (state == UTILS_MENU) return i == 5 ? WA_WATCH : i == 10 ? WA_CODE : i == 6 ? WA_LIGHT : i == 3 ? WA_CLOCK : WA_NONE;
  if (state == FUN_MENU) return i == 2 ? WA_RANDOM : i == 3 ? WA_SOUND : WA_NONE;
  if (state == SETTINGS_MENU) return i == 2 ? WA_ABOUT : i == 3 ? WA_RECORDS : WA_NONE;
  return WA_NONE;
}
static uint8_t waKeys() {
  return (digitalRead(PIN_BTN_UP) == LOW) | (digitalRead(PIN_BTN_DOWN) == LOW) << 1 |
         (digitalRead(PIN_BTN_LEFT) == LOW) << 2 | (digitalRead(PIN_BTN_RIGHT) == LOW) << 3 |
         (digitalRead(PIN_BTN_OK) == LOW) << 4;
}
static void waNew() {
  waOver = false;
  if (waApp == WA_PONG) { paddleY = 32; ballX = 80; ballY = 44; ballDX = 2; ballDY = 2; pongScore = 0; ballSpeed = 30; pongLastUpdate = millis(); }
  if (waApp == WA_TETRIS) { loadTetrisHighScore(); initTetris(); }
  if (waApp == WA_FLAPPY) { waFY = 40; waFV = 0; waFX = 160; waFTop = random(16, 31); waFScore = 0; waFSpeed = 60; waFPass = false; waFTick = millis(); }
  if (waApp == WA_ARK) { waALives = 3; waAScore = 0; waAFill(); }
  if (waApp == WA_DINO) { waDY = 52; waDV = 0; waDScore = 0; waDSpeed = 50; waDJump = waDDuck = false; waDTick = millis(); waDObs(); }
  waPage = 0; waCodeLine = 0; waCodeRun = false;
  if (waApp == WA_TOWER) { waTScore = 0; waTDead = 0; waTN = 1; waTW = 44; waBW[0] = 44; waBX[0] = 58; waTTop = 71; waTDir = 1; waTSpawn(); waTTick = millis(); }
}
static void waOpen(int app) { waPaused = false; waApp = app; waPrev = waKeys(); waNew(); }
static void waClose() { if (waApp == WA_TETRIS) tetrisActive = false; if (waApp == WA_RANDOM) saveRandomRange(); waApp = WA_NONE; waPaused = false; }

static void waPongEnd() {
  waOver = true;
  storeRecord(EE_PONG, pongScore, highPong);
}
static void waStep() {
  const uint32_t now = millis();
  const uint8_t k = waKeys();
  uint8_t hit = k & ~waPrev;                       // новые нажатия
  if (hit) waRepeat = now + 200;
  else if (k && now >= waRepeat) { hit = k & (waApp == WA_TETRIS ? 0x0E : waApp == WA_SOUND ? 0x03 : waApp == WA_RANDOM ? 0x03 : 0); waRepeat = now + 90; }   // автоповтор: вниз/влево/вправо
  waPrev = k;
  if (waOver) { if (hit & 16) waNew(); return; }

  if (waApp == WA_PONG) {
    static uint32_t padAt = 0;
    if (now - padAt >= 16) {                       // одна скорость ракетки при любом FPS
      padAt = now;
      paddleY = constrain(paddleY + (((k >> 1) & 1) - (k & 1)) * 2, 12, 80 - 16);
    }
    if (now - pongLastUpdate > (uint32_t)ballSpeed) {
      pongLastUpdate = now;
      ballX += ballDX; ballY += ballDY;
      if (ballY <= 15 || ballY >= 77) { ballDY = -ballDY; sfxTone(300, 12); }
      if (ballX <= 10 && ballX >= 6 && ballY >= paddleY && ballY <= paddleY + 16) { ballDX = abs(ballDX); pongScore++; if (ballSpeed > 15) ballSpeed--; sfxTone(700, 20); }
      if (ballX >= 156) { ballDX = -abs(ballDX); sfxTone(500, 12); }
      if (ballX <= 0) waPongEnd();
    }
  } else if (waApp == WA_TETRIS) {
    if ((hit & 4) && !tetrisCollision(currentShape, currentX - 1, currentY)) currentX--;
    if ((hit & 8) && !tetrisCollision(currentShape, currentX + 1, currentY)) currentX++;
    if (hit & 1) rotateTetrisShape();
    if ((hit & 2) && !tetrisCollision(currentShape, currentX, currentY + 1)) { currentY++; tetrisLastDrop = now; }
    if (hit & 16) { while (!tetrisCollision(currentShape, currentX, currentY + 1)) currentY++; lockTetrisShape(); tetrisLastDrop = now; }
    else if (now - tetrisLastDrop > (uint32_t)tetrisSpeed) {
      tetrisLastDrop = now;
      if (!tetrisCollision(currentShape, currentX, currentY + 1)) currentY++; else lockTetrisShape();
    }
    if (!tetrisActive) waOver = true;
  } else if (waApp == WA_FLAPPY) {
    if (hit & 17) waFV = -4;                       // OK / вверх — взмах
    if (now - waFTick > (uint32_t)waFSpeed) {
      waFTick = now;
      waFY += ++waFV;
      waFX -= 3;
      if (waFX < -16) { waFX = 160; waFTop = random(16, 31); waFPass = false; }
      if (!waFPass && waFX + 16 < 14) { waFPass = true; waFScore++; if (waFSpeed > 35) waFSpeed--; }
      if (waFY - 6 < 11 || waFY + 6 > 71 || (waFX < 24 && waFX + 16 > 15 && (waFY - 3 < waFTop || waFY + 3 >= waFTop + 34))) {
        waOver = true;
        storeRecord(EE_FLAPPY, waFScore, highFlappy);
      }
    }
  } else if (waApp == WA_DINO) {
    if ((hit & 1) && !waDJump && !waDDuck) { waDJump = true; waDV = -7; }
    waDDuck = (k & 2) && !waDJump;
    if (now - waDTick > (uint32_t)waDSpeed) {
      waDTick = now;
      if (waDJump) { waDY += waDV++; if (waDY >= 52) { waDY = 52; waDV = 0; waDJump = false; } }
      waDX -= waDType == 2 ? 7 : 5;
      const int ow = waDType == 0 ? 8 : waDType == 1 ? 10 : 16, oh = waDType == 0 ? 12 : waDType == 1 ? 16 : 10;
      if (waDX < -ow) { waDScore++; if (waDSpeed > 25) waDSpeed--; waDObs(); }
      const int hx = waDDuck ? 10 : 14, hy = waDDuck ? 59 : waDY + 1, hw = waDDuck ? 18 : 11, hh = waDDuck ? 9 : 14;
      const int bx = waDX + (waDType == 2 ? 2 : 1), by = waDOY + (waDType == 2 ? 2 : 1);
      const int bw = ow - (waDType == 2 ? 4 : 2), bh = oh - (waDType == 2 ? 5 : 2);
      if (hx < bx + bw && hx + hw > bx && hy < by + bh && hy + hh > by) {
        waOver = true; sfxTone(180, 150);
        storeRecord(EE_DINO, waDScore, highDino);
      }
    }
  } else if (waApp == WA_CLOCK) {
    if (WiFi.status() == WL_CONNECTED && !clockNtpSynced && now - clockNtpTryAt > 500) {
      configTzTime(CLOCK_TIMEZONES[max(clockCityIndex, 0)], "pool.ntp.org", "time.nist.gov", "time.google.com");
      clockNtpTryAt = now; clockNtpSynced = true;
    }
  } else if (waApp == WA_ARK) {
    if (now - waAPadAt >= 16) {
      waAPadAt = now;
      waAPad = constrain(waAPad + (((k >> 3) & 1) - ((k >> 2) & 1)) * 3, 0, 140);
    }
    if ((int32_t)(now - waATick) >= 30) {
      waATick = now;
      const int ox = waAX, oy = waAY;
      waAX += waADX;
      if (waAX <= 2) { waAX = 2; waADX = 1; }
      if (waAX >= 157) { waAX = 157; waADX = -1; }
      if (waABrick(waAX, waAY)) { waAX = ox; waADX = -waADX; }
      waAY += waADY;
      if (waAY <= 15) { waAY = 15; waADY = 1; }
      if (waAY >= 69 && waAY <= 73 && waADY > 0 && waAX >= waAPad - 2 && waAX <= waAPad + 22) {
        waADY = -1; waAY = 68;
        if (waAX - waAPad < 7) waADX = -1; else if (waAX - waAPad > 13) waADX = 1;
        sfxTone(600, 15);
      } else if (waABrick(waAX, waAY)) { waAY = oy; waADY = -waADY; }
      if (!waALeft) waAFill();
      if (waAY > 80) {
        if (--waALives > 0) waABall();
        else {
          waOver = true;
          storeRecord(EE_ARKANOID, waAScore, highArkanoid);
        }
      }
    }
  } else if (waApp == WA_SOUND) {
    if (hit & 1) soundSelection = (soundSelection + 7) % 8;
    if (hit & 2) soundSelection = (soundSelection + 1) % 8;
    if (hit & 16) playSound(soundSelection);
  } else if (waApp == WA_CODE) {
    if (hit & 16) waCodeRun = !waCodeRun;
    if (waCodeRun && now - waCodeAt > 250) { waCodeAt = now; waCodeLine++; }
  } else if (waApp == WA_RECORDS) {
    if (hit & 3) waPage ^= 1;
  } else if (waApp == WA_TOWER) {
    if ((hit & 19) && !waTDead) {                  // OK / вверх / вниз — бросок
      const int mx = (int)roundf(waTX), tx = waBX[0], tw = waBW[0];
      int l = max(mx, tx), ov = min(mx + waTW, tx + tw) - l;
      if (ov < 2) { waTDead = 36; sfxTone(160, 140); }
      else {
        if (abs(mx - tx) <= 1 && waTW == tw) { l = tx; ov = tw; sfxTone(1100, 45); } else sfxTone(420, 35);
        for (int i = 11; i > 0; i--) { waBX[i] = waBX[i - 1]; waBW[i] = waBW[i - 1]; }
        waBX[0] = l; waBW[0] = waTW = ov; if (waTN < 12) waTN++;
        waTScore++; waTTop -= 7; waTSpawn();
      }
    }
    if (now - waTTick >= 25) {
      waTTick = now;
      if (!waTDead) {
        const float v = 1.1f + waTScore * 0.07f;
        waTX += waTDir * (v > 3.4f ? 3.4f : v);
        if (waTX < 0) { waTX = 0; waTDir = 1; }
        if (waTX > 160 - waTW) { waTX = 160 - waTW; waTDir = -1; }
      } else if (--waTDead == 0) {
        waOver = true;
        storeRecord(EE_TOWER, waTScore, highTower);
      }
      float t = 71 - 7.0f * waTScore; if (t < 44) t = 44;
      waTTop += (t - waTTop) * 0.25f;
    }
  } else if (waApp == WA_RANDOM) {
    int &val = randomEditMode ? randomMax : randomMin;
    if ((hit & 1) && val < 999) val++;
    if ((hit & 2) && val > 1) val--;
    if (randomMin > randomMax) { if (randomEditMode) randomMax = randomMin; else randomMin = randomMax; }
    if (hit & 4) randomEditMode = !randomEditMode;
    if (hit & 16) {
      const uint32_t range = randomMax - randomMin + 1;
      int v = randomMin + esp_random() % range;
      if (range > 1 && v == randomResult) v = v == randomMax ? randomMin : v + 1;   // всегда новое число
      randomResult = v;
    }
  } else if (waApp == WA_WATCH) {
    if (hit & 16) {
      if (stopwatchRunning) stopwatchElapsed = now - stopwatchStartTime;
      else stopwatchStartTime = now - stopwatchElapsed;
      stopwatchRunning = !stopwatchRunning;
    }
    if ((hit & 1) && !stopwatchRunning) stopwatchElapsed = 0;
    if (stopwatchRunning) stopwatchElapsed = now - stopwatchStartTime;
  }
}

static void waCell(int x, int y, uint16_t c) {
  display.fillRect(x, y, 4, 4, c); display.drawPixel(x, y, W_WHITE);
}
static void waDraw() {
  const int x = WA_CX, y = WA_CY;
  char s[32];
  dtBevel(WA_X, WA_Y, 166, 99);
  display.fillRect(WA_X + 3, WA_Y + 3, 160, 12, W_NAVY);
  dtRaw(WA_X + 6, WA_Y + 5, waApp == WA_PONG ? "Pong" : waApp == WA_TETRIS ? "Tetris" : waApp == WA_WATCH ? dtT("Секундомер", "Stopwatch") :
        waApp == WA_TOWER ? "Tower" : waApp == WA_RANDOM ? dtT("Генератор", "Random") :
        waApp == WA_FLAPPY ? "Flappy Bird" : waApp == WA_SOUND ? "Soundpad" : waApp == WA_ARK ? "Arkanoid" : waApp == WA_DINO ? "Dino" : waApp == WA_CLOCK ? dtT("Часы", "Clock") : waApp == WA_LIGHT ? dtT("Фонарик", "Flashlight") : waApp == WA_CODE ? dtT("Код", "Code") : waApp == WA_RECORDS ? dtT("Рекорды", "Records") : dtT("О системе", "About"), W_WHITE);
  dtBevel(WA_X + 150, WA_Y + 4, 12, 10);
  display.drawLine(WA_X + 153, WA_Y + 6, WA_X + 158, WA_Y + 11, W_BLACK);
  display.drawLine(WA_X + 158, WA_Y + 6, WA_X + 153, WA_Y + 11, W_BLACK);
  display.fillRect(x, y, 160, 80, W_BLACK);
  display.setClipRect(x, y, 160, 80);

  if (waApp == WA_PONG) {
    snprintf(s, sizeof(s), "PONG %d  HI %d", pongScore, highPong);
    dtRaw(x + 3, y + 2, s, W_WHITE);
    display.drawFastHLine(x, y + 11, 160, W_SHAD);
    for (int i = 13; i < 80; i += 6) display.drawFastVLine(x + 80, y + i, 3, W_SHAD);
    display.fillRoundRect(x + 4, y + paddleY, 4, 16, 2, W_YEL);
    display.fillCircle(x + ballX, y + ballY, 3, W_WHITE);
  } else if (waApp == WA_TETRIS) {
    const int fx = x + 8, fy = y + 13;
    snprintf(s, sizeof(s), "TETRIS %d  HI %d", tetrisScore, tetrisHighScore);
    dtRaw(x + 3, y + 2, s, W_WHITE);
    display.drawRect(fx - 2, fy - 2, 54, 69, W_SHAD);
    for (int r = 0; r < TETRIS_HEIGHT; r++)
      for (int c = 0; c < TETRIS_WIDTH; c++)
        if (tetrisField[r][c]) waCell(fx + c * 5, fy + r * 5, uiTileColor(tetrisField[r][c] - 1));
    for (int r = 0; r < 4; r++)
      for (int c = 0; c < 4; c++) {
        if (currentShape[r][c]) waCell(fx + (currentX + c) * 5, fy + (currentY + r) * 5, uiTileColor(currentShapeType));
        if (nextShape[r][c]) waCell(x + 77 + c * 5, y + 26 + r * 5, uiTileColor(nextShapeType));
      }
    dtRaw(x + 72, y + 14, "NEXT:", W_SHAD);
    snprintf(s, sizeof(s), "Lv: %d", tetrisLevel); dtRaw(x + 72, y + 58, s, W_WHITE);
    snprintf(s, sizeof(s), "LN: %d", tetrisLines); dtRaw(x + 72, y + 68, s, W_WHITE);
    dtRaw(x + 115, y + 14, "UP:ROT", W_SHAD);
    dtRaw(x + 115, y + 24, "DN:SOFT", W_SHAD);
    dtRaw(x + 115, y + 34, "OK:DROP", W_SHAD);
  } else if (waApp == WA_FLAPPY) {
    display.fillRect(x, y, 160, 72, uiRGB(56, 140, 220));
    display.fillRect(x, y + 72, 160, 8, uiRGB(0, 128, 0));
    display.fillRect(x + waFX, y + 11, 16, waFTop - 11, uiRGB(80, 200, 60));
    display.fillRect(x + waFX, y + waFTop + 34, 16, 72 - waFTop - 34, uiRGB(80, 200, 60));
    display.fillRoundRect(x + 14, y + waFY - 6, 14, 12, 5, W_YEL);
    display.fillRect(x + 22, y + waFY - 3, 2, 2, W_BLACK);
    display.fillRect(x + 25, y + waFY, 5, 3, uiRGB(255, 100, 0));
    snprintf(s, sizeof(s), "FLAPPY %d  HI %d", waFScore, highFlappy);
    dtRaw(x + 3, y + 2, s, W_WHITE);
  } else if (waApp == WA_CLOCK) {
    struct tm t;
    dtRaw(x + 6, y + 4, CLOCK_CITY_NAMES[max(clockCityIndex, 0)], W_SHAD);
    if (getLocalTime(&t, 0)) {
      strftime(s, sizeof(s), "%H:%M:%S", &t);
      display.setTextSize(3); display.setTextColor(W_YEL);
      display.setCursor(x + 8, y + 26); display.printRaw(s);
      strftime(s, sizeof(s), "%d.%m.%Y", &t); dtRaw(x + 50, y + 62, s, W_WHITE);
    } else dtRaw(x + 38, y + 36, "WiFi: OFFLINE", W_WHITE);
  } else if (waApp == WA_LIGHT) {
    display.fillRect(x, y, 160, 80, W_WHITE);
  } else if (waApp == WA_DINO) {
    snprintf(s, sizeof(s), "DINO %d  HI %d", waDScore, highDino);
    dtRaw(x + 3, y + 2, s, W_WHITE);
    display.drawFastHLine(x, y + 68, 160, W_SHAD);
    const uint16_t g = uiRGB(80, 200, 60);
    if (waDDuck) { display.fillRect(x + 10, y + 59, 18, 9, W_WHITE); display.fillRect(x + 25, y + 61, 2, 2, W_BLACK); }
    else {
      display.fillRect(x + 14, y + waDY + 6, 9, 7, W_WHITE);      // туловище
      display.fillRect(x + 18, y + waDY, 9, 7, W_WHITE);          // голова
      display.fillRect(x + 23, y + waDY + 2, 2, 2, W_BLACK);
      display.fillRect(x + 15, y + waDY + 13, 2, 3, W_WHITE);
      display.fillRect(x + 20, y + waDY + 13, 2, 3, W_WHITE);
    }
    if (waDType == 2) { display.fillRect(x + waDX, y + waDOY + 4, 16, 3, W_YEL); display.fillTriangle(x + waDX + 5, y + waDOY + 4, x + waDX + 9, y + waDOY, x + waDX + 11, y + waDOY + 4, W_YEL); }
    else display.fillRect(x + waDX, y + waDOY, waDType == 0 ? 8 : 10, waDType == 0 ? 12 : 16, g);
  } else if (waApp == WA_ARK) {
    snprintf(s, sizeof(s), "ARKANOID %d  HI %d", waAScore, highArkanoid);
    dtRaw(x + 3, y + 2, s, W_WHITE);
    for (int i = 0; i < 5; i++)
      for (int j = 0; j < 12; j++)
        if (waAB[i][j]) display.fillRect(x + j * 12 + 8, y + i * 6 + 15, 10, 4, uiTileColor(i));
    for (int l = 0; l < waALives; l++) display.fillCircle(x + 6 + l * 8, y + 76, 2, uiRGB(255, 60, 60));
    display.fillRoundRect(x + waAPad, y + 72, 20, 4, 2, W_YEL);
    display.fillCircle(x + waAX, y + waAY, 3, W_WHITE);
  } else if (waApp == WA_SOUND) {
    for (int i = 0; i < 8; i++) {
      if (i == soundSelection) display.fillRect(x + 2, y + i * 10, 156, 10, W_NAVY);
      snprintf(s, sizeof(s), "%d. %s", i + 1, soundNames[i]);
      dtRaw(x + 8, y + 1 + i * 10, s, W_WHITE);
    }
  } else if (waApp == WA_CODE) {
    static const char* const code[] = { "#include \"hardware_config.h\"", "#include <Adafruit_GFX.h>", "#include \"st7735_display.h\"",
      "#include \"audio_engine.h\"", "#include <EEPROM.h>", "", "#define SCREEN_WIDTH 160", "#define SCREEN_HEIGHT 80", "",
      "#define PIN_BTN_UP 17", "#define PIN_BTN_DOWN 18", "#define PIN_BTN_OK 21", "#define PIN_BTN_BACK 47", "",
      "// SNL GAMING " SNL_FW_VERSION, "// With Virtual Pet!" };
    const int n = sizeof(code) / sizeof(code[0]);
    for (int i = 0; i < 8; i++) {
      const char* t = code[(waCodeLine + i) % n];
      dtRaw(x + 2, y + 1 + i * 10, t, t[0] == '/' ? W_SHAD : t[0] == '#' ? W_YEL : W_WHITE);
    }
  } else if (waApp == WA_RECORDS) {
    static const char* const nm[13] = {"SNAKE", "PONG", "RACING", "DINO", "APPLE DASH", "FLAPPY", "ARKANOID", "TANKS", "TETRIS", "FREERIDE", "PACMAN", "TOWER", "MARIO"};
    const int v[13] = {highSnake, highPong, highCar, highDino, highShooter, highFlappy, highArkanoid, highTanks, tetrisHighScore, highFreeride, highPacman, highTower, highMario};
    for (int r = 0; r < 7; r++) {
      const int i = waPage * 7 + r;
      dtRaw(x + 8, y + 2 + r * 10, nm[i], W_WHITE);
      snprintf(s, sizeof(s), "%d", v[i]); dtRaw(x + 110, y + 2 + r * 10, s, W_YEL);
    }
    snprintf(s, sizeof(s), "%d/2", waPage + 1); dtRaw(x + 138, y + 70, s, W_SHAD);
  } else if (waApp == WA_TOWER) {
    const int ty = (int)roundf(waTTop);
    for (int i = 0; i < waTN; i++)
      display.fillRect(x + waBX[i], y + ty + i * 7, waBW[i], 6, uiTileColor((waTScore - i + 7) % 7));
    if (!waTDead) display.fillRect(x + (int)roundf(waTX), y + ty - 7, waTW, 6, uiTileColor((waTScore + 1) % 7));
    else display.fillRect(x + (int)roundf(waTX), y + ty - 7 + (36 - waTDead) * 2, waTW, 6, W_SHAD);
    snprintf(s, sizeof(s), "TOWER %d  HI %d", waTScore, highTower);
    dtRaw(x + 3, y + 2, s, W_WHITE);
  } else if (waApp == WA_RANDOM) {
    for (int i = 0; i < 2; i++) {
      const int bx = x + 6 + i * 78;
      display.drawRect(bx, y + 6, 70, 25, i == randomEditMode ? W_YEL : W_SHAD);
      dtRaw(bx + 6, y + 10, i ? "MAX" : "MIN", W_SHAD);
      snprintf(s, sizeof(s), "%d", i ? randomMax : randomMin); dtRaw(bx + 40, y + 18, s, W_WHITE);
    }
    snprintf(s, sizeof(s), "%d", randomResult);
    display.setTextSize(3); display.setTextColor(W_YEL);
    display.setCursor(x + 80 - strlen(s) * 9, y + 40); display.printRaw(s);
    dtRaw(x + 8, y + 70, "UP/DN  LEFT:MIN/MAX  OK", W_SHAD);
  } else if (waApp == WA_ABOUT) {
    display.setTextSize(2); display.setTextColor(W_YEL);
    display.setCursor(x + 26, y + 8); display.printRaw("SNLGAMING");
    dtRaw(x + 8, y + 34, "Created: 13.04.26", W_WHITE);
    dtRaw(x + 8, y + 48, "snl firmware " SNL_FW_VERSION, W_WHITE);
    dtRaw(x + 8, y + 62, "by Sonly251", W_SHAD);
  } else {
    const unsigned long t = stopwatchElapsed;
    snprintf(s, sizeof(s), "%02lu:%02lu.%03lu", t / 60000, t / 1000 % 60, t % 1000);
    display.setTextSize(2); display.setTextColor(stopwatchRunning ? W_YEL : W_WHITE);
    display.setCursor(x + 26, y + 18); display.printRaw(s);
    display.fillRect(x + 10, y + 42, (t % 1000) * 140 / 1000, 5, stopwatchRunning ? W_YEL : W_SHAD);
    dtRaw(x + 8, y + 66, "OK:START/STOP  UP:RESET", W_SHAD);
  }
  if (waOver) {
    display.fillRect(x + 30, y + 28, 100, 26, W_NAVY);
    dtRaw(x + 53, y + 32, "GAME OVER", W_WHITE);
    dtRaw(x + 50, y + 43, "OK: AGAIN", W_WHITE);
  }
  display.clearClipRect();
}

static void waRun(bool win) {                        // пункт меню «Открыть» / «Открыть в окне»
  if (win) { waOpen(waItem(waSelState, waSelIdx)); changeState(MAIN_MENU); }
  else {
    const int n = waSelIdx;
    if (waSelState == GAMES_MENU) { gamesIndex = n; gamesOpen(n); }
    else if (waSelState == UTILS_MENU) utilsOpen(n);
    else if (waSelState == FUN_MENU) funOpen(n);
    else settingsOpen(n);
  }
  lastButtonPress = millis();
}
