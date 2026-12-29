// ========== DINO GAME ==========
// Физика по времени (плавно на любом FPS), высота прыжка зависит от удержания UP,
// DOWN в воздухе — быстрое падение, несколько препятствий, смена дня и ночи.
#include "game_art.h"

#define DINO_GROUND (UI_H - 24)
#define DINO_X      22
#define DINO_OBS    3

struct DinoObs { float x; uint8_t type; uint8_t lift; bool on, passed; };   // 0 малый, 1 большой, 2 пара кактусов, 3 летун
static DinoObs dinoObs[DINO_OBS];
static float dinoH, dinoVY, dinoRun, dinoSpd, dinoGap;
static bool  dinoUpPrev;
static float dinoNight, dinoJumpBuf;   // буфер прыжка: нажатие чуть раньше приземления не теряется
static uint32_t dinoLastMs;

static int dinoObsW(int t) { return t == 0 ? 16 : (t == 1 ? 24 : (t == 2 ? 34 : 32)); }
static int dinoObsH(int t) { return t == 1 ? 40 : (t == 3 ? 18 : 32); }

void initDinoGame() {
  for (auto &o : dinoObs) o.on = false;
  dinoH = 0; dinoVY = 0; dinoRun = 0; dinoSpd = 170; dinoGap = 60;
  dinoScore = 0; dinoCrouch = false; isJumping = false; dinoUpPrev = true; dinoJumpBuf = 0; dinoNight = 0;
  gameActive = true; dinoLastMs = millis();
}

static void dinoSpawn() {
  for (auto &o : dinoObs) {
    if (o.on) continue;
    o.on = true; o.passed = false; o.x = SCREEN_WIDTH;
    o.type = (dinoScore >= 5 && random(0, 100) < 28) ? 3 : random(0, 3);
    o.lift = (o.type == 3) ? (random(0, 2) ? 26 : 4) : 0;   // 26 — пригнуться, 4 — перепрыгнуть
    return;
  }
}

static inline bool dinoHit(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) {
  return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

void runDinoGame() {
  if (gamePaused) { drawPauseScreen(); return; }
  if (!gameActive) return;

  const uint32_t now = millis();
  float dt = (now - dinoLastMs) / 1000.0f;
  dinoLastMs = now;
  if (dt > 0.05f) dt = 0.05f;           // после паузы мир не «прыгает»

  if (now - lastButtonPress > DEBOUNCE_DELAY && digitalRead(PIN_BTN_OK) == LOW) {
    gamePaused = true; btnConsumeHeld(); lastButtonPress = now; return;
  }
  const bool up = digitalRead(PIN_BTN_UP) == LOW, down = digitalRead(PIN_BTN_DOWN) == LOW;
  dinoJumpBuf = (up && !dinoUpPrev) ? 0.12f : max(0.0f, dinoJumpBuf - dt);
  if (dinoJumpBuf > 0 && !isJumping) { isJumping = true; dinoVY = 430; dinoJumpBuf = 0; }
  dinoUpPrev = up;
  if (isJumping) {
    float g = 1400;
    if (!up && dinoVY > 120) g = 3200;  // отпустил — короткий прыжок
    if (down) g = 4200;                 // быстрое падение
    dinoH += dinoVY * dt - g * dt * dt * 0.5f;
    dinoVY -= g * dt;
    if (dinoH <= 0) { dinoH = 0; dinoVY = 0; isJumping = false; }
  }
  dinoCrouch = down && !isJumping;

  dinoRun += dinoSpd * dt;
  dinoGap -= dinoSpd * dt;
  if (dinoGap <= 0) { dinoSpawn(); dinoGap = dinoSpd * 0.75f + 40 + random(0, 130); }

  for (auto &o : dinoObs) {
    if (!o.on) continue;
    o.x -= dinoSpd * dt;
    const int w = dinoObsW(o.type), h = dinoObsH(o.type);
    if (!o.passed && o.x + w < DINO_X) {
      o.passed = true; dinoScore++;
      dinoSpd = min(360.0f, dinoSpd + 4.0f);
      if (dinoScore % 10 == 0) sfxTone(1400, 60);
    }
    if (o.x < -w) { o.on = false; continue; }
    const float bx = o.x + 4, bw = w - 8, by = DINO_GROUND - o.lift - h + 4, bh = h - 6;
    bool hit;
    if (dinoCrouch) hit = dinoHit(DINO_X + 4, DINO_GROUND - 18, 38, 18, bx, by, bw, bh);
    else {
      const float top = DINO_GROUND - 44 - dinoH;
      hit = dinoHit(DINO_X + 20, top + 2, 16, 12, bx, by, bw, bh) ||   // голова
            dinoHit(DINO_X + 8, top + 20, 20, 22, bx, by, bw, bh);     // туловище
    }
    if (hit) { sfxTone(180, 150); gameOver("DINO", dinoScore, EE_DINO, highDino); return; }
  }

  uiRefreshPalette();
  uiClear();
  // день/ночь меняются каждые 20 очков, переход плавный
  const float target = (dinoScore / 20) % 2 ? 1.0f : 0.0f;
  if (dinoScore == 0) dinoNight = 0;
  dinoNight += constrain(target - dinoNight, -dt, dt);
  const uint16_t paper = uiMix(C565(246, 246, 242), C565(26, 28, 34), dinoNight);
  const uint16_t ink   = uiMix(C565(72, 74, 78), C565(214, 216, 220), dinoNight);
  const uint16_t soft  = uiMix(ink, paper, 0.55f);
  artMono = true; artInk = ink; artPaper = paper; artSoft = soft;
  display.fillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, paper);
  for (int i = 0; i < 3; i++) {                       // облака контуром
    const int cx = SCREEN_WIDTH - ((int)(dinoRun * 0.12f) + i * 130) % (SCREEN_WIDTH + 70);
    const int cy = 36 + (i * 17) % 34;
    display.drawRoundRect(cx, cy, 40, 10, 5, soft);
  }
  if (dinoNight > 0.5f) {
    display.fillCircle(262, 46, 11, ink);
    display.fillCircle(268, 42, 10, paper);
    for (int i = 0; i < 14; i++) display.drawPixel((i * 73 + 11) % SCREEN_WIDTH, 24 + (i * 37) % 62, ink);
  }
  display.drawFastHLine(0, DINO_GROUND - 2, SCREEN_WIDTH, ink);
  const int sc = (int)dinoRun % 64;
  for (int x = -sc; x < SCREEN_WIDTH; x += 64) {       // камешки едут вместе с землёй
    display.fillRect(x + 6, DINO_GROUND + 4, 6, 1, ink);
    display.fillRect(x + 30, DINO_GROUND + 11, 3, 1, soft);
    display.fillRect(x + 48, DINO_GROUND + 7, 2, 1, ink);
  }

  for (auto &o : dinoObs) {
    if (!o.on) continue;
    const int x = (int)lroundf(o.x);
    if (o.type == 0) artBlit(x, DINO_GROUND - 32, ART_CACT_S, 16, 2);
    else if (o.type == 1) artBlit(x, DINO_GROUND - 40, ART_CACT_B, 20, 2);
    else if (o.type == 2) { artBlit(x, DINO_GROUND - 32, ART_CACT_S, 16, 2); artBlit(x + 18, DINO_GROUND - 32, ART_CACT_S, 16, 2); }
    else artBlit(x, DINO_GROUND - o.lift - 18, ART_FLY[(now / 160) % 2], 10, 2);
  }

  const int leg = (int)(dinoRun / 22) % 2;
  if (dinoCrouch) {
    artBlit(DINO_X, DINO_GROUND - 22, ART_DUCK, 9, 2);
    artBlit(DINO_X, DINO_GROUND - 4, ART_DUCK_LEGS[leg], 2, 2);
  } else {
    const int top = DINO_GROUND - 44 - (int)lroundf(dinoH);
    artBlit(DINO_X, top, ART_DINO, 18, 2);
    artBlit(DINO_X, top + 36, ART_DINO_LEGS[isJumping ? 0 : 1 + leg], 4, 2);
  }
  artMono = false;
  gameHud("DINO", dinoScore, highDino);
  display.display();
}

