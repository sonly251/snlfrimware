#ifndef _platformer_game_h
#define _platformer_game_h

// ============================================================================
//  APPLE DASH — лесной платформер (экран 320x170, тайлы и спрайты 16x16, без растяжения) (внутреннее имя в прошивке осталось SHOOTER,
//  чтобы не трогать меню, рекорды, паузу и веб-пульт).
//
//  Герой — красное яблочко. Лес, ящики, лестницы, монеты, враги-морковки, грибы и летучие мыши.
//  Уровни собираются генератором: каждый следующий длиннее и злее. Лес меняется: день → закат → ночь.
//  Каждый 3-й уровень — БОСС (королевская морковь): пока он жив, флажок не работает.
//
//  Управление:  ВЛЕВО / ВПРАВО — ход,   ВВЕРХ (или OK) — прыжок (держите — выше),
//               ВНИЗ — бросить семечко (если не у лестницы; семечки лежат на уровне и выдаются по 3),
//               у лестницы ВВЕРХ / ВНИЗ — лезть (на лестнице: ВЛЕВО/ВПРАВО или OK — спрыгнуть),
//               НАЗАД — пауза (её обрабатывает главный цикл: BACK = пауза, OK = продолжить, BACK ещё раз = выход).
//  Враги:       прыгни сверху — враг побеждён, цепочка прыжков без приземления = КОМБО (+2, +4, +6...),
//               коснулся сбоку — минус клетка здоровья (всего 4). Здоровье кончилось или яма — минус жизнь.
//  Предметы:    монета +1 (каждые 15 — лишняя жизнь), сердце +1 здоровье, семечки +3, звезда — 8 секунд
//               неуязвимости (враги гибнут от касания, шипы не страшны), пружина — высокий прыжок (прыгай на неё).
//  Очки:        монета +1, враг +2 (с комбо больше), босс +25, уровень +10 и бонус за скорость.
// ============================================================================

void gameOver(String game, int score, int eeAddr, int &highScore);
void drawPauseScreen();

#define PF_H          10        // высота карты в тайлах (10 * 8 = 80 px, весь экран)
#define PF_MAXW       192       // максимум колонок
#define PF_MAXE       16
#define PF_MAXP       48
#define PF_MAXS       4
#define PF_MAXT       5
#define PF_MAXLIVES   9
#define PF_HPMAX      4
#define PF_MAXSEEDS   9

#define PF_RUN        52.0f     // скорость бега, px/с
#define PF_GRAV       480.0f
#define PF_JUMP       -160.0f   // высота прыжка ~26 px: берёт 3 тайла, 4 тайла — только по лестнице
#define PF_SPRING     -255.0f   // пружина: ~8 тайлов
#define PF_MAXFALL    200.0f

struct PfE { float x, y, vx, vy, t, ox; uint8_t type; bool on; };       // type 0 = морковка, 1 = гриб-прыгун, 2 = летучая мышь
struct PfP { float x, y, vx, vy, life; uint16_t col; bool on; };
struct PfS { float x, y, vx, vy; bool on; };                             // брошенное семечко
struct PfT { float x, y, t; char s[8]; uint16_t col; bool on; };         // всплывающий текст «+4»
struct PfTheme { uint16_t sky1, sky2, farT, farHi, nearT, nearHi, can, canHi, gDark, gBase, gHi, dDark, dBase, dHi, gr1, gr2; };

static char  pfMap[PF_H][PF_MAXW];
static int   pfW = 90;
static PfE   pfE[PF_MAXE];
static PfP   pfP[PF_MAXP];
static PfS   pfS[PF_MAXS];
static PfT   pfT[PF_MAXT];
static PfTheme pfTh;
static uint8_t pfThIdx;
static float pfX, pfY, pfVX, pfVY, pfCam, pfInvul, pfShake, pfBanner, pfCoyote, pfJumpBuf, pfCpT, pfCpX, pfCpY, pfTime, pfClearT, pfMsgT, pfAnim;
static float pfStar, pfThrowCd, pfLvT;
static bool  pfGround, pfLadder, pfFace = true, pfL, pfR, pfU, pfD, pfOK, pfOkPrev, pfUPrev, pfDPrev, pfThrowReq, pfSpringing;
static int   pfHp, pfLives, pfCoins, pfLevel, pfSeeds, pfCombo;
static const char* pfMsg = "";
static char  pfMsgBuf[28];
static uint32_t pfLast;
// босс
static bool  pfBoss, pfBSeen;
static float pfBX, pfBY, pfBVX, pfBVY, pfBGY, pfBInv, pfBT;
static int   pfBHp, pfBHpMax;

// ---------------------------------------------------------------- карта ----------------------------------------------
static inline char pfTile(int tx, int ty) {
  if (tx < 0 || tx >= pfW) return '#';                 // края мира — стены
  if (ty < 0 || ty >= PF_H) return '.';                // сверху и снизу пусто (снизу — пропасть)
  return pfMap[ty][tx];
}
static inline bool pfSolid(int tx, int ty) { char c = pfTile(tx, ty); return c == '#' || c == 'B'; }

// коробка столкновений тела: 6 px по X (смещение 1) и 8 px по Y
static bool pfBoxHit(float x, float y) {
  int x0 = (int)floorf((x + 1.0f) / 8), x1 = (int)floorf((x + 6.99f) / 8);
  int y0 = (int)floorf(y / 8),          y1 = (int)floorf((y + 7.99f) / 8);
  for (int ty = y0; ty <= y1; ty++) for (int tx = x0; tx <= x1; tx++) if (pfSolid(tx, ty)) return true;
  return false;
}

// Двигает тело с учётом тайлов. Возврат: 1 — упёрлось по X, 2 — приземлилось, 4 — ударилось головой.
static int pfMove(float &x, float &y, float &vx, float &vy, float dt) {
  int f = 0;
  float nx = x + vx * dt;
  if (pfBoxHit(nx, y)) {
    if (vx > 0) nx = floorf((nx + 6.99f) / 8) * 8 - 7.0f;
    else        nx = floorf((nx + 1.0f) / 8) * 8 + 7.0f;
    vx = 0; f |= 1;
  }
  float ny = y + vy * dt;
  if (pfBoxHit(nx, ny)) {
    if (vy > 0) { ny = floorf((ny + 7.99f) / 8) * 8 - 8.0f; f |= 2; }
    else        { ny = floorf(ny / 8) * 8 + 8.0f;           f |= 4; }
    vy = 0;
  }
  x = nx; y = ny;
  return f;
}

static void pfPart(float x, float y, int n, uint16_t col, float spd) {
  for (int k = 0; k < n; k++) for (int i = 0; i < PF_MAXP; i++) if (!pfP[i].on) {
    float a = random(0, 628) / 100.0f, s = spd * (0.4f + random(0, 100) / 100.0f);
    pfP[i].x = x; pfP[i].y = y; pfP[i].vx = cosf(a) * s; pfP[i].vy = sinf(a) * s - 10.0f;
    pfP[i].life = 0.25f + random(0, 30) / 100.0f; pfP[i].col = col; pfP[i].on = true;
    break;
  }
}

static void pfFloat(float x, float y, const char* s, uint16_t col) {
  for (int i = 0; i < PF_MAXT; i++) if (!pfT[i].on) {
    pfT[i].x = x; pfT[i].y = y; pfT[i].t = 0.9f; pfT[i].col = col; pfT[i].on = true;
    strncpy(pfT[i].s, s, sizeof(pfT[i].s) - 1); pfT[i].s[sizeof(pfT[i].s) - 1] = 0;
    return;
  }
}

static void pfSay(const char* m, float t) { pfMsg = m; pfMsgT = t; }

// ---------------------------------------------------------------- темы леса (день / закат / ночь) --------------------
static void pfThemeSet(int lvl) {
  pfThIdx = (uint8_t)((lvl - 1) % 3);
  PfTheme t;
  if (pfThIdx == 0) {            // день
    t = { C565(150, 214, 206), C565(186, 232, 214), C565(126, 184, 182), C565(146, 202, 196), C565(96, 118, 124), C565(70, 90, 100),
          C565(44, 116, 90), C565(86, 170, 100), C565(34, 92, 96), C565(52, 128, 120), C565(74, 156, 134),
          C565(26, 64, 84), C565(38, 90, 112), C565(50, 108, 132), C565(120, 210, 80), C565(70, 160, 70) };
  } else if (pfThIdx == 1) {     // закат
    t = { C565(255, 150, 104), C565(255, 206, 146), C565(214, 124, 120), C565(236, 150, 128), C565(124, 70, 104), C565(92, 48, 84),
          C565(120, 62, 84), C565(210, 112, 78), C565(84, 48, 70), C565(134, 80, 92), C565(176, 108, 100),
          C565(62, 36, 58), C565(102, 60, 78), C565(134, 82, 92), C565(236, 176, 64), C565(190, 124, 56) };
  } else {                       // ночь
    t = { C565(12, 14, 42), C565(30, 36, 78), C565(30, 40, 88), C565(44, 58, 112), C565(20, 26, 62), C565(12, 16, 42),
          C565(14, 40, 54), C565(30, 82, 84), C565(14, 34, 58), C565(26, 60, 90), C565(40, 88, 114),
          C565(10, 24, 42), C565(18, 44, 68), C565(26, 60, 88), C565(70, 180, 140), C565(40, 124, 104) };
  }
  pfTh = t;
}

// ---------------------------------------------------------------- генератор уровня ------------------------------------
static void pfFillCol(int x, int t) { if (x < 0 || x >= pfW) return; for (int y = t; y < PF_H; y++) pfMap[y][x] = '#'; }
static void pfPut(int x, int y, char c) { if (x >= 0 && x < pfW && y >= 0 && y < PF_H && pfMap[y][x] == '.') pfMap[y][x] = c; }

static void pfSpawn(int tx, int ty, uint8_t type) {
  for (int i = 0; i < PF_MAXE; i++) if (!pfE[i].on) {
    pfE[i].x = tx * 8.0f; pfE[i].y = ty * 8.0f; pfE[i].ox = tx * 8.0f;
    pfE[i].vx = (random(2) ? 1 : -1) * (type == 0 ? 14.0f : (type == 1 ? 9.0f : 16.0f));
    pfE[i].vy = (type == 2) ? ty * 8.0f : 0;           // у мыши vy хранит базовую высоту полёта
    pfE[i].t = random(0, 100) / 100.0f; pfE[i].type = type; pfE[i].on = true;
    return;
  }
}

// пружина с дугой монет (иногда со звездой) над ней
static void pfSpringSpot(int x0, int L, int top) {
  int cx = x0 + 3 + random(L - 6);
  for (int y = 0; y <= top - 1; y++) for (int dx = -1; dx <= 1; dx++) {
    char c = pfTile(cx + dx, y);
    if (c == 'B' || c == '#' || c == 'H') return;      // над пружиной должно быть свободно
  }
  if (pfMap[top - 1][cx] != '.') return;
  pfMap[top - 1][cx] = 'S';
  int r1 = top - 6; if (r1 < 0) r1 = 0;
  pfPut(cx - 1, r1, 'c'); pfPut(cx + 1, r1, 'c');
  if (random(100) < 35) pfPut(cx, r1, 'T'); else pfPut(cx, r1, 'c');
  pfPut(cx - 2, r1 + 1, 'c'); pfPut(cx + 2, r1 + 1, 'c');
}

static void pfSpikes(int x0, int L, int top) {
  int wd = (pfLevel >= 3 && random(100) < 40) ? 2 : 1;
  int sx = x0 + 2 + random(L - 4 - wd + 1);
  for (int i = 0; i < wd; i++) if (pfTile(sx + i, top - 1) != '.') return;
  for (int i = 0; i < wd; i++) pfMap[top - 1][sx + i] = '^';
  for (int i = 0; i < wd; i++) pfPut(sx + i, top - 3, 'c');
}

static void pfGen() {
  pfThemeSet(pfLevel);
  bool bossLv = (pfLevel % 3 == 0);
  int endM = bossLv ? 22 : 14;                         // перед финишем — ровная арена (для босса длиннее)
  pfW = 84 + pfLevel * 10; if (pfW > PF_MAXW) pfW = PF_MAXW;
  for (int y = 0; y < PF_H; y++) for (int x = 0; x < PF_MAXW; x++) pfMap[y][x] = '.';
  for (int i = 0; i < PF_MAXE; i++) pfE[i].on = false;
  for (int i = 0; i < PF_MAXP; i++) pfP[i].on = false;
  for (int i = 0; i < PF_MAXS; i++) pfS[i].on = false;
  for (int i = 0; i < PF_MAXT; i++) pfT[i].on = false;
  pfBoss = false; pfLvT = 0;

  int top = 7, x = 0;                                  // top — строка верхнего тайла земли
  for (; x < 8; x++) pfFillCol(x, top);                // безопасный старт
  int enemyChance = 35 + pfLevel * 7; if (enemyChance > 75) enemyChance = 75;
  int mushChance  = 20 + pfLevel * 8; if (mushChance > 65) mushChance = 65;
  int spikeChance = pfLevel >= 2 ? 12 + pfLevel * 5 : 0; if (spikeChance > 45) spikeChance = 45;
  int batChance   = pfLevel >= 2 ? 10 + pfLevel * 4 : 0; if (batChance > 40) batChance = 40;

  while (x < pfW - endM) {
    int L = 6 + random(7);                             // длина ровного куска: 6..12
    if (x + L > pfW - endM) L = pfW - endM - x;
    if (L < 4) break;
    int x0 = x;
    for (int i = 0; i < L; i++) pfFillCol(x0 + i, top);

    int deco = random(100);
    if (deco < 30) {                                   // ряд монет на земле
      int n = 3 + random(3);
      int cx = x0 + 1 + random(L - n);
      for (int i = 0; i < n; i++) pfPut(cx + i, top - 1, 'c');
    } else if (deco < 52 && L >= 7) {                  // низкая платформа: достаётся прыжком
      int len = 3 + random(2);
      int p0 = x0 + 1 + random(L - len - 1);
      for (int i = 0; i < len; i++) { pfPut(p0 + i, top - 3, 'B'); pfPut(p0 + i, top - 4, 'c'); }
    } else if (deco < 72 && L >= 10) {                 // высокая платформа с лестницей
      int len = 4 + random(2);
      bool left = random(2);
      int s0 = x0 + 1 + random(L - (len + 1) - 1);
      int lc = left ? s0 : s0 + len, p0 = left ? s0 + 1 : s0;
      for (int i = 0; i < len; i++) { pfPut(p0 + i, top - 4, 'B'); pfPut(p0 + i, top - 5, 'c'); }
      for (int y = top - 5; y <= top - 1; y++) pfMap[y][lc] = 'H';
      if (random(100) < 40) pfSpawn(p0 + len / 2, top - 5, random(100) < mushChance ? 1 : 0);
    } else if (deco < 88) {                            // ящики-препятствия
      int cx = x0 + 2 + random(L - 4);
      int h = 1 + random(2);
      for (int k = 1; k <= h; k++) pfMap[top - k][cx] = 'B';
      pfPut(cx, top - h - 2, 'c');
    }
    if (random(100) < 7) pfPut(x0 + 1 + random(L - 2), top - 3, 'h');      // сердечко

    if (L >= 9 && random(100) < 17) pfSpringSpot(x0, L, top);               // пружина с наградой
    if (spikeChance && L >= 8 && random(100) < spikeChance) pfSpikes(x0, L, top);   // шипы
    if (random(100) < 9) pfPut(x0 + 1 + random(L - 2), top - 1, '*');       // семечки
    if (random(100) < 3 + pfLevel / 2) pfPut(x0 + 1 + random(L - 2), top - 2, 'T');   // звезда
    if (batChance && L >= 7 && random(100) < batChance) pfSpawn(x0 + L / 2, top - 3, 2);   // летучая мышь

    if (L >= 6 && random(100) < enemyChance) {         // враг на земле
      int ex = x0 + 2 + random(L - 4);
      if (pfTile(ex, top - 1) == '.' && pfTile(ex, top - 2) == '.')
        pfSpawn(ex, top - 1, random(100) < mushChance ? 1 : 0);
    }

    x += L;
    int t = random(100);
    if (t < 45 && x < pfW - endM - 6) {                // яма 2..3 тайла
      int g = 2 + random(2);
      for (int i = 0; i < g; i++) pfPut(x + i, top - 3, 'c');
      x += g;
    } else if (t < 70) {                               // ступенька
      int nt;
      if (top <= 5 || top >= 7) nt = 6; else nt = random(2) ? 5 : 7;
      top = nt;
    }
  }
  for (; x < pfW; x++) pfFillCol(x, top);              // финишная прямая
  int fx = pfW - 5;
  pfMap[top - 1][fx] = 'F'; pfMap[top - 2][fx] = 'f';
  if (pfLevel == 1) { pfPut(pfW - endM + 2, top - 1, '*'); }

  if (bossLv) {                                        // арена босса
    pfBoss = true; pfBSeen = false;
    pfBHpMax = 3 + pfLevel / 6; if (pfBHpMax > 6) pfBHpMax = 6;
    pfBHp = pfBHpMax;
    pfBX = (pfW - 12) * 8.0f; pfBGY = top * 8.0f - 16.0f; pfBY = pfBGY;
    pfBVX = -(20.0f + pfLevel * 2.0f); pfBVY = 0; pfBInv = 0; pfBT = 0;
    pfPut(pfW - endM + 3, top - 1, '*'); pfPut(pfW - endM + 5, top - 1, 'h');   // припасы перед боем
  }
}

static void pfResetPlayer() {
  pfX = 16; pfY = 48; pfVX = pfVY = 0; pfCam = 0;
  pfCpX = pfX; pfCpY = pfY; pfCpT = 0;
  pfInvul = 0.8f; pfShake = 0; pfLadder = false; pfGround = false; pfCoyote = 0; pfJumpBuf = 0;
  pfClearT = 0; pfBanner = 1.8f; pfMsgT = 0; pfCombo = 0; pfSpringing = false; pfThrowReq = false;
}

void initShooterGame() {
  pfLives = 3; pfHp = PF_HPMAX; pfCoins = 0; pfLevel = 1; pfSeeds = 3; pfStar = 0; pfThrowCd = 0;
  sScore = 0; sKillCount = 0; sPlayerHealth = pfLives;
  pfTime = 0; pfAnim = 0; pfOkPrev = true; pfUPrev = true; pfDPrev = true;
  pfGen();
  pfResetPlayer();
  pfSay("DOWN: THROW SEED", 3.9f);                     // подсказка появляется после баннера уровня
  pfLast = millis();
  sGameActive = true;
}

// ---------------------------------------------------------------- логика --------------------------------------------
static void pfLoseLife() {
  pfLives--; sPlayerHealth = pfLives;
  pfShake = 0.3f; sfxTone(110, 160);
  pfPart(pfX + 4, pfY + 4, 14, C565(255, 90, 80), 70);
  pfStar = 0; pfCombo = 0;
  if (pfLives <= 0) return;
  pfX = pfCpX; pfY = pfCpY; pfVX = pfVY = 0;
  pfHp = PF_HPMAX; pfInvul = 2.5f; pfLadder = false; pfCpT = 0; pfSpringing = false;
}

static void pfHurt(float srcX) {
  if (pfInvul > 0 || pfStar > 0) return;
  pfHp--; pfInvul = 1.6f; pfShake = 0.2f; pfCombo = 0;
  pfVX = (pfX < srcX) ? -75.0f : 75.0f; pfVY = -95.0f; pfLadder = false; pfSpringing = false;
  pfPart(pfX + 4, pfY + 4, 6, C565(255, 90, 80), 45);
  sfxTone(150, 90);
  if (pfHp <= 0) pfLoseLife();
}

static void pfKill(PfE &e, int mult) {
  e.on = false; sKillCount++;
  int pts = 2 * mult; sScore += pts;
  uint16_t col = e.type == 0 ? C565(240, 140, 40) : (e.type == 1 ? C565(170, 90, 210) : C565(150, 70, 190));
  pfPart(e.x + 4, e.y + 5, 10, col, 55);
  pfPart(e.x + 4, e.y + 5, 3, C565(250, 250, 250), 40);
  char b[8]; snprintf(b, sizeof(b), "+%d", pts);
  pfFloat(e.x + 1, e.y - 3, b, C565(255, 244, 150));
  sfxTone(420 + mult * 60, 40);
}

static void pfBossDamage() {
  if (!pfBoss || pfBInv > 0) return;
  pfBHp--; pfBInv = 0.8f; pfShake = 0.25f;
  pfPart(pfBX + 8, pfBY + 8, 14, C565(240, 140, 40), 60);
  pfPart(pfBX + 8, pfBY + 8, 4, C565(255, 244, 150), 45);
  sfxTone(260, 80);
  if (pfBHp <= 0) {
    pfBoss = false; sScore += 25; sKillCount++;
    pfPart(pfBX + 8, pfBY + 8, 30, C565(255, 190, 60), 85);
    pfPart(pfBX + 8, pfBY + 8, 12, C565(255, 255, 255), 70);
    pfFloat(pfBX + 2, pfBY - 4, "+25", C565(255, 244, 150));
    pfSay("BOSS DOWN!", 1.8f); sfxTone(1300, 240); pfShake = 0.4f;
    int bx = (int)((pfBX + 8) / 8), by = (int)(pfBGY / 8) + 1;
    pfPut(bx, by, 'h'); pfPut(bx - 1, by, 'c'); pfPut(bx + 1, by, 'c'); pfPut(bx - 2, by, 'c'); pfPut(bx + 2, by, 'c');
  }
}

static void pfCollect() {
  int x0 = (int)floorf((pfX + 1) / 8), x1 = (int)floorf((pfX + 6.99f) / 8);
  int y0 = (int)floorf((pfY + 0.5f) / 8), y1 = (int)floorf((pfY + 7.5f) / 8);
  for (int ty = y0; ty <= y1; ty++) for (int tx = x0; tx <= x1; tx++) {
    char c = pfTile(tx, ty);
    if (c == 'c') {
      pfMap[ty][tx] = '.'; pfCoins++; sScore++;
      pfPart(tx * 8 + 4, ty * 8 + 4, 4, C565(255, 220, 70), 30);
      sfxTone(1500 + (pfCoins % 3) * 150, 25);
      if (pfCoins % 15 == 0 && pfLives < PF_MAXLIVES) { pfLives++; sPlayerHealth = pfLives; pfSay("+1 LIFE!", 1.4f); sfxTone(1900, 140); }
    } else if (c == 'h') {
      pfMap[ty][tx] = '.';
      if (pfHp < PF_HPMAX) pfHp++;
      pfPart(tx * 8 + 4, ty * 8 + 4, 6, C565(255, 90, 120), 35);
      sfxTone(1200, 80);
    } else if (c == '*') {
      pfMap[ty][tx] = '.';
      pfSeeds += 3; if (pfSeeds > PF_MAXSEEDS) pfSeeds = PF_MAXSEEDS;
      pfSay("SEEDS +3", 1.0f);
      pfPart(tx * 8 + 4, ty * 8 + 4, 5, C565(255, 214, 70), 30);
      sfxTone(1350, 60);
    } else if (c == 'T') {
      pfMap[ty][tx] = '.';
      pfStar = 8.0f; pfInvul = 0;
      pfSay("STAR POWER!", 1.5f);
      pfPart(tx * 8 + 4, ty * 8 + 4, 18, C565(255, 240, 120), 70);
      sfxTone(1700, 180);
    } else if ((c == 'F' || c == 'f') && pfClearT <= 0) {
      if (pfBoss) {
        if (pfMsgT <= 0) pfSay("KILL THE BOSS!", 1.2f);
      } else {
        int par = (int)(pfW * 0.42f), bonus = par - (int)pfLvT;
        if (bonus < 0) bonus = 0;
        pfClearT = 1.9f; sScore += 10 + bonus;
        if (bonus > 0) { snprintf(pfMsgBuf, sizeof(pfMsgBuf), trs("CLEAR! BONUS +%d"), bonus); pfMsg = pfMsgBuf; pfMsgT = 1.9f; }
        else pfSay("LEVEL CLEAR!", 1.9f);
        pfPart(tx * 8 + 4, ty * 8 + 4, 18, C565(255, 230, 100), 65);
        sfxTone(1000, 200);
      }
    }
  }
}

static void pfEnemyStep(float dt) {
  for (int i = 0; i < PF_MAXE; i++) {
    PfE &e = pfE[i];
    if (!e.on) continue;
    if (e.x < pfCam - 48 || e.x > pfCam + 160 + 48) continue;      // вне экрана враги «спят»
    e.t += dt;
    if (e.type == 2) {                                             // мышь: летает волной вокруг своей точки
      e.x += e.vx * dt;
      if (e.x > e.ox + 36) e.vx = -fabsf(e.vx);
      if (e.x < e.ox - 36) e.vx =  fabsf(e.vx);
      e.y = e.vy + sinf(e.t * 3.2f) * 7.0f;
      continue;
    }
    e.vy += PF_GRAV * dt; if (e.vy > PF_MAXFALL) e.vy = PF_MAXFALL;
    float vx = e.vx;
    int f = pfMove(e.x, e.y, vx, e.vy, dt);
    if (f & 1) e.vx = -e.vx;
    bool gr = (f & 2) != 0;
    if (gr) {
      float ax = e.vx > 0 ? e.x + 8.0f : e.x;                      // край обрыва — разворот
      if (!pfSolid((int)floorf(ax / 8), (int)floorf((e.y + 8.5f) / 8))) e.vx = -e.vx;
      if (e.type == 1 && e.t > 1.3f) { e.vy = -85.0f; e.t = random(0, 50) / 100.0f; }   // гриб подпрыгивает
    }
    if (e.y > PF_H * 8 + 16) e.on = false;
  }
}

static void pfHitEnemies() {
  for (int i = 0; i < PF_MAXE; i++) {
    PfE &e = pfE[i];
    if (!e.on) continue;
    if (!(pfX + 7 > e.x + 1 && pfX + 1 < e.x + 7 && pfY + 8 > e.y + 1 && pfY < e.y + 8)) continue;
    if (pfStar > 0) { pfKill(e, 1); continue; }                    // со звездой враги гибнут от касания
    if (pfVY > 10 && pfY + 8 < e.y + 6.5f && !pfLadder) {          // прыжок сверху
      pfCombo++;
      pfKill(e, pfCombo);
      pfVY = (pfOK || pfU) ? -150.0f : -105.0f; pfGround = false; pfSpringing = false;
      if (pfCombo >= 2) { snprintf(pfMsgBuf, sizeof(pfMsgBuf), trs("COMBO x%d"), pfCombo); pfMsg = pfMsgBuf; pfMsgT = 0.9f; }
    } else if (pfInvul <= 0) {
      pfHurt(e.x);
      if (pfHp <= 0) return;
    }
  }
}

static void pfBossContact() {
  if (!pfBoss) return;
  if (!(pfX + 7 > pfBX + 2 && pfX + 1 < pfBX + 14 && pfY + 8 > pfBY + 3 && pfY < pfBY + 16)) return;
  if (pfStar > 0) { pfBossDamage(); return; }
  if (pfVY > 10 && pfY + 8 < pfBY + 10 && !pfLadder) {             // прыжок на голову
    pfVY = -170.0f; pfGround = false; pfSpringing = false;
    pfBossDamage();
  } else {
    pfHurt(pfBX + 8);
  }
}

static void pfBossStep(float dt) {
  if (!pfBoss) return;
  if (fabsf(pfBX - pfX) > 150) return;                              // далеко — босс ждёт
  if (!pfBSeen) { pfBSeen = true; pfSay("BOSS!", 1.3f); sfxTone(180, 200); }
  if (pfBInv > 0) pfBInv -= dt;
  pfBT += dt;
  float sp = (pfBHp * 2 <= pfBHpMax) ? 1.5f : 1.0f;                 // разъярённый босс быстрее
  pfBX += pfBVX * sp * dt;
  float mn = (pfW - 20) * 8.0f, mx = (pfW - 7) * 8.0f - 16.0f;
  if (pfBX < mn) { pfBX = mn; pfBVX = fabsf(pfBVX); }
  if (pfBX > mx) { pfBX = mx; pfBVX = -fabsf(pfBVX); }
  pfBVY += PF_GRAV * dt; pfBY += pfBVY * dt;
  if (pfBY >= pfBGY) {
    pfBY = pfBGY;
    if (pfBVY > 100 && pfShake < 0.1f) pfShake = 0.1f;
    pfBVY = 0;
    if (pfBT > 1.7f / sp) {                                         // прыжок в сторону героя
      pfBVY = -150.0f; pfBT = 0;
      pfBVX = (pfX > pfBX ? 1.0f : -1.0f) * fabsf(pfBVX);
    }
  }
}

static void pfThrow() {
  if (pfSeeds <= 0 || pfThrowCd > 0) return;
  for (int i = 0; i < PF_MAXS; i++) if (!pfS[i].on) {
    pfS[i].x = pfX + (pfFace ? 6 : 0); pfS[i].y = pfY + 3;
    pfS[i].vx = (pfFace ? 1 : -1) * 120.0f + pfVX * 0.3f; pfS[i].vy = -40.0f; pfS[i].on = true;
    pfSeeds--; pfThrowCd = 0.22f; sfxTone(1100, 18);
    return;
  }
}

static void pfSeedStep(float dt) {
  for (int i = 0; i < PF_MAXS; i++) {
    PfS &s = pfS[i];
    if (!s.on) continue;
    s.vy += 260.0f * dt; s.x += s.vx * dt; s.y += s.vy * dt;
    if (pfSolid((int)floorf(s.x / 8), (int)floorf(s.y / 8))) { s.on = false; pfPart(s.x, s.y, 3, C565(255, 214, 70), 25); continue; }
    if (s.x < pfCam - 16 || s.x > pfCam + 176 || s.y > 88) { s.on = false; continue; }
    for (int k = 0; k < PF_MAXE && s.on; k++) {
      PfE &e = pfE[k];
      if (e.on && s.x > e.x && s.x < e.x + 8 && s.y > e.y && s.y < e.y + 8) { pfKill(e, 1); s.on = false; }
    }
    if (s.on && pfBoss && s.x > pfBX + 1 && s.x < pfBX + 15 && s.y > pfBY + 1 && s.y < pfBY + 16) { pfBossDamage(); s.on = false; }
  }
}

static bool pfOnSpring() {
  return pfTile((int)floorf((pfX + 4) / 8), (int)floorf((pfY + 5) / 8)) == 'S';
}
static void pfSpringBounce() {
  pfVY = PF_SPRING; pfGround = false; pfSpringing = true; pfCoyote = 0;
  pfPart(pfX + 4, pfY + 8, 6, C565(255, 120, 150), 40);
  sfxTone(700, 40); sfxTone(1200, 70);
}

static void pfCheckSpikes() {
  if (pfStar > 0) return;
  int x0 = (int)floorf((pfX + 1.5f) / 8), x1 = (int)floorf((pfX + 6.5f) / 8);
  int y0 = (int)floorf((pfY + 4) / 8),    y1 = (int)floorf((pfY + 7.9f) / 8);
  for (int ty = y0; ty <= y1; ty++) for (int tx = x0; tx <= x1; tx++)
    if (pfTile(tx, ty) == '^' && pfY + 8 > ty * 8 + 3.5f) { pfHurt(tx * 8 + 4); return; }
}

static void pfStep(float dt) {
  if (pfInvul > 0) pfInvul -= dt;
  if (pfStar > 0) pfStar -= dt;
  if (pfThrowCd > 0) pfThrowCd -= dt;
  pfAnim += dt;

  // --- лестница ---
  int tx = (int)floorf((pfX + 4) / 8), ty = (int)floorf((pfY + 4) / 8);
  bool ladHere = pfTile(tx, ty) == 'H';
  if (pfThrowReq) { pfThrowReq = false; if (!pfLadder && !ladHere) pfThrow(); }
  if (!pfLadder && ladHere && (pfU || (pfD && !pfGround))) { pfLadder = true; pfX = tx * 8.0f; pfVX = pfVY = 0; pfJumpBuf = 0; }

  if (pfLadder) {
    pfVX = 0; pfVY = 0;
    float cy = pfU ? -42.0f : (pfD ? 42.0f : 0.0f);
    if (cy < 0 && pfTile(tx, (int)floorf((pfY + 4 + cy * dt) / 8)) != 'H') cy = 0;   // выше верхней ступеньки не лезем
    float nvx = 0;
    int f = pfMove(pfX, pfY, nvx, cy, dt);
    pfGround = (f & 2) != 0;
    if (!ladHere) pfLadder = false;
    if (pfOK && pfJumpBuf > 0) { pfLadder = false; pfVY = PF_JUMP * 0.7f; pfVX = (pfR ? 40.0f : (pfL ? -40.0f : 0.0f)); pfJumpBuf = 0; sfxTone(700, 25); }
    else if (pfL || pfR) pfLadder = false;
    if (pfLadder) { pfEnemyStep(dt); pfBossStep(dt); pfCollect(); pfHitEnemies(); pfBossContact(); return; }
  }

  // --- ход и прыжок ---
  float tgt = ((pfR ? 1 : 0) - (pfL ? 1 : 0)) * PF_RUN;
  float acc = (pfGround ? 560.0f : 320.0f) * dt;
  if (pfVX < tgt) { pfVX += acc; if (pfVX > tgt) pfVX = tgt; }
  else if (pfVX > tgt) { pfVX -= acc; if (pfVX < tgt) pfVX = tgt; }
  if (tgt != 0) pfFace = tgt > 0;

  if (pfGround) pfCoyote = 0.09f; else pfCoyote -= dt;
  if (pfJumpBuf > 0) pfJumpBuf -= dt;
  if (pfJumpBuf > 0 && pfCoyote > 0) {
    if (pfGround && pfOnSpring()) pfSpringBounce();                // прыжок с пружины — высокий
    else {
      pfVY = PF_JUMP; pfGround = false;
      sfxTone(760, 25);
      pfPart(pfX + 4, pfY + 8, 3, C565(235, 245, 235), 22);
    }
    pfCoyote = 0; pfJumpBuf = 0;
  }
  if (pfVY >= 0) pfSpringing = false;
  if (!(pfOK || pfU) && pfVY < -55.0f && !pfSpringing) pfVY = -55.0f;      // отпустили OK — прыжок ниже

  pfVY += PF_GRAV * dt; if (pfVY > PF_MAXFALL) pfVY = PF_MAXFALL;
  bool wasAir = !pfGround;
  float prevVY = pfVY;
  int f = pfMove(pfX, pfY, pfVX, pfVY, dt);
  pfGround = (f & 2) != 0;
  if (pfGround) pfCombo = 0;
  if (pfGround && wasAir && prevVY > 120.0f) pfPart(pfX + 4, pfY + 8, 3, C565(235, 245, 235), 20);
  if (pfGround && wasAir && prevVY > 40.0f && pfOnSpring()) pfSpringBounce();      // приземлился на пружину

  if (pfY > PF_H * 8 + 6) { pfLoseLife(); return; }               // упал в яму

  // --- контрольная точка: последняя надёжная земля без врагов и шипов рядом ---
  if (pfGround) {
    pfCpT += dt;
    if (pfCpT > 0.5f) {
      pfCpT = 0;
      int cx = (int)floorf((pfX + 4) / 8), cy = (int)floorf((pfY + 8.5f) / 8);
      bool ok = pfSolid(cx - 1, cy) && pfSolid(cx, cy) && pfSolid(cx + 1, cy);
      for (int d = -1; d <= 1 && ok; d++) if (pfTile(cx + d, cy - 1) == '^') ok = false;
      for (int i = 0; i < PF_MAXE && ok; i++) if (pfE[i].on && fabsf(pfE[i].x - pfX) < 36 && fabsf(pfE[i].y - pfY) < 24) ok = false;
      if (pfBoss && fabsf(pfBX - pfX) < 56) ok = false;
      if (ok) { pfCpX = pfX; pfCpY = pfY; }
    }
  } else pfCpT = 0;

  pfEnemyStep(dt);
  pfBossStep(dt);
  pfCheckSpikes();
  if (pfHp > 0) pfHitEnemies();
  if (pfHp > 0) pfBossContact();
  if (pfHp > 0) pfCollect();
}

static void pfUpdate(float dt) {
  pfTime += dt;
  pfL = digitalRead(PIN_BTN_LEFT) == LOW;  pfR = digitalRead(PIN_BTN_RIGHT) == LOW;
  pfU = digitalRead(PIN_BTN_UP) == LOW;    pfD = digitalRead(PIN_BTN_DOWN) == LOW;
  pfOK = digitalRead(PIN_BTN_OK) == LOW;
  if ((pfOK && !pfOkPrev) || (pfU && !pfUPrev)) pfJumpBuf = 0.12f;
  if (pfD && !pfDPrev) pfThrowReq = true;
  pfOkPrev = pfOK; pfUPrev = pfU; pfDPrev = pfD;

  if (pfShake > 0) pfShake -= dt;
  if (pfBanner > 0) pfBanner -= dt;
  if (pfMsgT > 0) pfMsgT -= dt;

  if (pfClearT > 0) {                                            // пауза после финиша, затем следующий уровень
    pfClearT -= dt;
    if (pfClearT <= 0) { pfLevel++; pfGen(); pfResetPlayer(); if (pfHp < PF_HPMAX) pfHp++; }
  } else {
    pfLvT += dt;
    int n = (int)(dt / 0.0167f) + 1;
    float h = dt / n;
    for (int i = 0; i < n && pfLives > 0 && pfClearT <= 0; i++) pfStep(h);
    pfSeedStep(dt);
  }

  for (int i = 0; i < PF_MAXP; i++) {                            // частицы
    if (!pfP[i].on) continue;
    pfP[i].x += pfP[i].vx * dt; pfP[i].y += pfP[i].vy * dt;
    pfP[i].vx *= 0.94f; pfP[i].vy = pfP[i].vy * 0.94f + 60.0f * dt;
    pfP[i].life -= dt;
    if (pfP[i].life <= 0) pfP[i].on = false;
  }
  for (int i = 0; i < PF_MAXT; i++) if (pfT[i].on) {            // всплывающие цифры
    pfT[i].y -= 14.0f * dt; pfT[i].t -= dt;
    if (pfT[i].t <= 0) pfT[i].on = false;
  }

  float target = pfX + 4 - 62 + (pfFace ? 10 : -10);             // камера: чуть впереди героя
  pfCam += (target - pfCam) * min(1.0f, 7.0f * dt);
  if (pfCam < 0) pfCam = 0;
  if (pfCam > pfW * 8 - 160) pfCam = pfW * 8 - 160;
}

// ---------------------------------------------------------------- рисование -----------------------------------------
static uint16_t pfRainbow() {
  switch ((millis() / 60) & 3) {
    case 0:  return C565(255, 230, 80);
    case 1:  return C565(255, 120, 200);
    case 2:  return C565(120, 230, 255);
    default: return C565(255, 255, 255);
  }
}

static uint16_t pfCol(char c) {
  switch (c) {
    case 'r': return pfStar > 0 ? pfRainbow() : C565(224, 56, 66);
    case 'R': return pfStar > 0 ? C565(255, 255, 255) : C565(255, 116, 104);
    case 'd': return pfStar > 0 ? pfRainbow() : C565(164, 30, 58);
    case 'k': return C565(38, 22, 58);
    case 'w': return C565(255, 250, 236);
    case 'P': return C565(205, 140, 235);
    case 'u': return C565(255, 158, 178);
    case 'y': return C565(255, 214, 60);
    case 'g': return C565(110, 205, 80);
    case 'G': return C565(176, 236, 110);
    case 'b': return C565(70, 100, 210);
    case 'o': return C565(240, 140, 40);
    case 'h': return C565(255, 188, 88);
    case 'O': return C565(190, 90, 30);
    case 'p': return C565(150, 70, 190);
    case 'c': return C565(250, 230, 200);
    case 'C': return C565(210, 176, 150);
    default:  return 0;
  }
}

// ---- экран: физика и карта считаются в «игровых» единицах (тайл = 8), рисуется всё сразу в пикселях панели 320x170:
// единица = 2 px по обеим осям (тайл 16x16), 10 строк карты занимают y = 10..169, выше — крона и плашки.
#define PF_PX          2
#define PF_TS          (8 * PF_PX)
#define PF_OY          (SCREEN_HEIGHT - PF_H * PF_TS)
static inline int pfPxl(float v) { return (int)floorf(v * PF_PX); }
static inline int pfSY(float wy)  { return pfPxl(wy) + PF_OY; }

// спрайт w x h, 1:1, '.' — прозрачно
static void pfBlit(int x, int y, const char* const* rows, int w, int h, bool flip) {
  if (x >= SCREEN_WIDTH || x + w <= 0 || y >= SCREEN_HEIGHT || y + h <= 0) return;
  for (int j = 0; j < h; j++) {
    const char* r = rows[j];
    int i = 0;
    while (i < w) {
      char c = r[flip ? w - 1 - i : i];
      if (c == '.') { i++; continue; }
      int i0 = i;
      while (i < w && r[flip ? w - 1 - i : i] == c) i++;
      display.drawFastHLine(x + i0, y + j, i - i0, pfCol(c));
    }
  }
}

// герой 16x16: 13 строк тела + 3 строки ног.  0 стоит, 1/2 бег, 3 прыжок, 4/5 лестница
static void pfDrawHero(int x, int y, bool flip, int frame) {
  static const char* const body[13] = { "........GG......", ".......gg.......", "......kg........", "...kkkkkkkkkk...", "..kRRRRrrrrrrk..", ".kRRwRrrrrrrrrk.", ".kRRrrrrrrrrrdk.", ".krrwkrrrrwkrdk.", ".krrkkrrrrkkrdk.", ".krrkkrrrrkkrdk.", ".kuurrkrrkrruuk.", "..krrrrkkrrrdk..", "...kddddddddk..." };
  static const char* const back[13] = { "........GG......", ".......gg.......", "......kg........", "...kkkkkkkkkk...", "..kRRRRrrrrrrk..", ".kRRwRrrrrrrrrk.", ".kRRrrrrrrrrrdk.", ".krrrrrrrrrrrdk.", ".krrrrrrrrrrrdk.", ".krrrrrrrrrrddk.", ".krrrrrrrrrrddk.", "..krrrrrrrrrdk..", "...kddddddddk..." };      // на лестнице — спиной
  static const char* const feet[6][3] = { { "....kk....kk....", "...kbbk..kbbk...", "..kbbbk..kbbbk.." }, { "..kk.....kk.....", ".kbbk...kbbk....", "kbbbk...kbbbk..." }, { ".....kk.....kk..", "....kbbk...kbbk.", "...kbbbk...kbbbk" }, { "....kk....kk....", "....kbbkkbbk....", ".....kbbbbk....." }, { ".kbbk.....kk....", ".kbbk....kbbk...", ".........kbbk..." }, { "....kk.....kbbk.", "...kbbk....kbbk.", "...kbbk........." } };
  pfBlit(x, y, frame >= 4 ? back : body, 16, 13, flip);
  pfBlit(x, y + 13, feet[frame], 16, 3, flip);
}

static void pfDrawEnemy(int x, int y, uint8_t type, bool flip, bool alt) {
  static const char* const carA[16] = { "..gg...gg.gg....", "...gg..gggg.....", "....GGgggGG.....", "..kkkkkkkkkkkk..", ".khhhoooooooook.", ".khooooooooooOk.", ".kokkoooookkoOk.", ".koowkooookwooO.", ".koookooookoooO.", "..kooooooooooOk.", "..koookkkkoooOk.", "...kooooooooOk..", "....koooooOOk...", ".....koooOOk....", ".....kkOOkk.....", "....kk....kk...." };
  static const char* const carB[16] = { "..gg...gg.gg....", "...gg..gggg.....", "....GGgggGG.....", "..kkkkkkkkkkkk..", ".khhhoooooooook.", ".khooooooooooOk.", ".kokkoooookkoOk.", ".koowkooookwooO.", ".koookooookoooO.", "..kooooooooooOk.", "..koookkkkoooOk.", "...kooooooooOk..", "....koooooOOk...", ".....koooOOk....", "......kOOk......", ".....kk..kk....." };
  static const char* const mushA[16] = { "....kkkkkkkk....", "..kkppppppppkk..", ".kpPPppppppPPpk.", ".kPPPPppppPPPPk.", "kpPPPPppppPPPPpk", "kppPPppppppPPppk", "kppppppPPppppppk", "kkkkkkkkkkkkkkkk", "..kcccccccccck..", "..kcckkcckkcck..", "..kccwkcckwcck..", "..kcccccccccck..", "..kCCccccccCCk..", "...kCCCCCCCCk...", "..kkk......kkk..", ".kkkk......kkkk." };
  static const char* const mushB[16] = { "....kkkkkkkk....", "..kkppppppppkk..", ".kpPPppppppPPpk.", ".kPPPPppppPPPPk.", "kpPPPPppppPPPPpk", "kppPPppppppPPppk", "kppppppPPppppppk", "kkkkkkkkkkkkkkkk", "..kcccccccccck..", "..kcckkcckkcck..", "..kccwkcckwcck..", "..kcccccccccck..", "..kCCccccccCCk..", "...kCCCCCCCCk...", "....kkk..kkk....", "...kkkk..kkkk..." };
  static const char* const batA[16] = { "p..............p", "pp............pp", "ppp..........ppp", "pPpp.p....p.ppPp", "pPPppppppppppPPp", "pPPPppppppppPPPp", "ppPPpwwppwwpPPpp", "p.pPpwkppkwpPp.p", "...pppppppppp...", "....pppppppp....", ".....pwwwwp.....", ".....pppppp.....", "......pppp......", "................", "................", "................" };
  static const char* const batB[16] = { "................", "................", "................", ".....p....p.....", "....pppppppp....", "....pppppppp....", "...ppwwppwwpp...", "..pPpwkppkwpPp..", ".pPPppppppppPPp.", "pPPPppppppppPPPp", "pPPppPwwwwPppPPp", "pPpp.pppppp.ppPp", "ppp...pppp...ppp", "pp............pp", "p..............p", "................" };
  const char* const* s = type == 0 ? (alt ? carA : carB) : (type == 1 ? (alt ? mushA : mushB) : (alt ? batA : batB));
  pfBlit(x, y, s, 16, 16, flip);
}

static void pfDrawBoss(int sx, int sy) {
  static const char* const rows[32] = { "................................", ".....ww..................ww.....", ".....wyw.....ww..ww.....wyw.....", ".....wyyw...wyw..wyw...wyyw.....", ".....wyyywwwyyw..wyywwwyyyw.....", ".....wyyyyyyyyyyyyyyyyyyyyw.....", ".....kkkkkkkkkkkkkkkkkkkkkk.....", ".....kooooooooooooooooooook.....", "...kkkkkkkkkkkkkkkkkkkkkkkkkk...", "..khhhhhoooooooooooooooohhhhhk..", ".khhhoooooooooooooooooooooohhhk.", ".khookkkooooooooooooooookkkoohk.", ".khooookkkkooooooooookkkkoooohk.", ".khoowwwwwkkooooooookkwwwwwoohk.", ".koooowwrrwoooooooooowrrwwooook.", ".koooowwrrwoooooooooowrrwwooook.", ".kooooowwwoooooooooooowwwoooook.", ".kooooooooooooooooooooooooooook.", ".koooookkkkkkkkkkkkkkkkkkoooook.", "..kooookwwkwwkkkkkkwwkwwkooook..", "..kooookkkkkkkkkkkkkkkkkkooook..", "..koooookkkwwkwwwwkwwkkkoooook..", "...kooooooooooooooooooooooook...", "...kOoooooOOOOOOOOOOOOoooooOk...", "....kOooooooooooooooooooooOk....", ".....kOooooooooooooooooooOk.....", "......kOOooooooooooooooOOk......", ".......kkOOooooooooooOOkk.......", ".........kOOOooooooOOOk.........", "..........kkOOOooOOOkk..........", "............kkOOOOkk............", "..............kkkk.............." };
  pfBlit(sx, sy, rows, 32, 32, pfBVX < 0);
}

static void pfDrawBlock(int sx, int sy, int tx, bool grass, bool deep) {
  uint16_t dark = deep ? pfTh.dDark : pfTh.gDark;
  uint16_t base = deep ? pfTh.dBase : pfTh.gBase;
  uint16_t hi   = deep ? pfTh.dHi   : pfTh.gHi;
  display.fillRect(sx, sy, 16, 16, dark);
  display.fillRoundRect(sx + 1, sy + 1, 14, 14, 4, base);
  display.fillRoundRect(sx + 3, sy + 3, 9, 7, 3, hi);
  display.fillRect(sx + 9, sy + 11, 3, 2, dark);
  display.fillRect(sx + 3, sy + 12, 2, 2, hi);
  if (grass) {
    uint16_t g1 = pfTh.gr1, g2 = pfTh.gr2;
    display.fillRect(sx, sy, 16, 4, g1);
    display.fillRect(sx, sy + 4, 16, 2, g2);
    for (int i = 0; i < 16; i += 4) display.fillRect(sx + i + ((tx + i / 4) & 1), sy + 6, 2, 1 + ((tx * 3 + i / 4) % 3), g2);   // свисающие пряди
    int a = (tx * 7) % 12 + 1, b = (tx * 11 + 5) % 12 + 1;
    display.drawLine(sx + a, sy - 1, sx + a - 1, sy - 4, g1); display.drawLine(sx + a + 1, sy - 1, sx + a + 2, sy - 3, g1);
    display.drawLine(sx + b, sy - 1, sx + b + 1, sy - 3, g2);
  }
}

static void pfDrawCrate(int sx, int sy) {
  uint16_t dk = C565(110, 48, 34), wood = C565(228, 146, 54), mid = C565(176, 94, 40), hi = C565(255, 200, 100);
  display.fillRect(sx, sy, 16, 16, dk);
  display.fillRect(sx + 1, sy + 1, 14, 14, wood);
  display.drawFastHLine(sx + 1, sy + 1, 14, hi); display.drawFastVLine(sx + 1, sy + 1, 14, hi);
  display.drawRect(sx + 3, sy + 3, 10, 10, mid);
  display.drawLine(sx + 3, sy + 3, sx + 12, sy + 12, mid); display.drawLine(sx + 4, sy + 3, sx + 12, sy + 11, mid);
  for (int i = 0; i < 4; i++) display.drawPixel(sx + ((i & 1) ? 13 : 2), sy + ((i & 2) ? 13 : 2), dk);
}

static void pfDrawLadder(int sx, int sy) {
  uint16_t rail = C565(205, 120, 48), rung = C565(250, 190, 90), dk = C565(110, 58, 34);
  for (int y = 2; y < 16; y += 6) { display.fillRect(sx + 4, sy + y, 8, 2, rung); display.drawFastHLine(sx + 4, sy + y + 2, 8, dk); }
  for (int x = 2; x <= 11; x += 9) { display.fillRect(sx + x, sy, 3, 16, rail); display.drawFastVLine(sx + x, sy, 16, rung); display.drawFastVLine(sx + x + 2, sy, 16, dk); }
}

static void pfDrawCoin(int sx, int sy, int tx) {
  static const uint8_t wv[4] = { 10, 6, 2, 6 };
  int w = wv[((int)(pfTime * 8) + tx) & 3];
  int x = sx + 8 - w / 2;
  display.fillRoundRect(x, sy + 2, w, 12, w > 4 ? 4 : 1, C565(196, 130, 20));
  if (w > 2) display.fillRoundRect(x + 1, sy + 3, w - 2, 10, w > 6 ? 3 : 1, C565(255, 206, 48));
  if (w > 4) display.fillRect(sx + 7, sy + 5, 2, 6, C565(255, 244, 150));
}

static void pfDrawSpikes(int sx, int sy) {
  uint16_t lt = C565(214, 220, 236), md = C565(150, 158, 186), base = C565(110, 116, 140);
  for (int k = 0; k < 3; k++) {
    int x = sx + k * 5 + (k ? 1 : 0), top = sy + (k == 1 ? 4 : 6);
    display.fillTriangle(x, sy + 13, x + 2, top, x + 4, sy + 13, md);
    display.drawLine(x, sy + 13, x + 2, top, lt);
    display.drawPixel(x + 2, top, C565(255, 255, 255));
  }
  display.fillRect(sx, sy + 13, 16, 3, base);
  display.drawFastHLine(sx, sy + 13, 16, md);
}

static void pfDrawSpring(int sx, int sy) {
  uint16_t dk = C565(110, 116, 140), lt = C565(196, 204, 222);
  display.fillRect(sx + 2, sy + 13, 12, 3, dk);
  for (int y = 6; y <= 10; y += 4) { display.drawLine(sx + 4, sy + y, sx + 11, sy + y + 2, lt); display.drawLine(sx + 11, sy + y + 2, sx + 4, sy + y + 4, dk); }
  display.fillRoundRect(sx, sy + 2, 16, 5, 2, C565(236, 66, 96));
  display.drawFastHLine(sx + 2, sy + 3, 9, C565(255, 170, 180));
}

static void pfDrawSeedPack(int sx, int sy) {
  int y = sy + (int)(sinf(pfTime * 4.0f + sx / PF_PX) * 2.4f);
  display.fillRect(sx + 5, y + 1, 6, 3, C565(196, 140, 40));
  display.fillRoundRect(sx + 3, y + 3, 10, 12, 3, C565(255, 214, 70));
  display.drawFastVLine(sx + 4, y + 5, 7, C565(255, 250, 190));
  display.fillCircle(sx + 8, y + 9, 2, C565(160, 110, 30));
  display.drawLine(sx + 8, y + 8, sx + 10, y + 5, C565(90, 170, 60));
}

static void pfDrawStar(int sx, int sy) {
  static const char* const st[16] = { ".......kk.......", "......kyyk......", "......kyyk......", ".....kywwyk.....", "kkkkkkywwykkkkkk", "kyyyyyyyyyyyyyyk", ".kyyyyyyyyyyyyk.", "..kyyykyykyyyk..", "...kyykyykyyk...", "...kyyyyyyyyk...", "..kyyyyyyyyyyk..", "..kyyyykkyyyyk..", ".kyyykk..kkyyyk.", ".kykk......kkyk.", ".kk..........kk.", "................" };
  int bob = (int)(sinf(pfTime * 5.0f) * 2.6f);
  pfBlit(sx, sy + bob, st, 16, 16, false);
  if ((millis() / 120) & 1) display.fillRect(sx + 6, sy + 7 + bob, 3, 3, C565(255, 255, 220));
}

static void pfDrawHeart(int sx, int sy) {
  static const char* const hr[16] = { "................", "..kkkk....kkkk..", ".krrrrk..krrrrk.", "krwwrrrkkrrrrrrk", "krwrrrrrrrrrrrdk", "krrrrrrrrrrrrrdk", "krrrrrrrrrrrrrdk", ".krrrrrrrrrrrdk.", "..krrrrrrrrrdk..", "...krrrrrrrdk...", "....krrrrrdk....", ".....krrrdk.....", "......krdk......", ".......kk.......", "................", "................" };
  for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) {      // свои цвета: не мигает вместе с героем под звездой
    char c = hr[j][i];
    if (c == '.') continue;
    uint16_t col = c == 'k' ? C565(38, 22, 58) : (c == 'w' ? C565(255, 200, 210) : (c == 'd' ? C565(170, 30, 70) : C565(236, 60, 96)));
    display.drawPixel(sx + i, sy + j, col);
  }
}

static void pfDrawBg(int cx) {                                   // cx — камера в пикселях экрана
  display.fillRect(0, 0, SCREEN_WIDTH, 90, pfTh.sky1);
  display.fillRect(0, 90, SCREEN_WIDTH, SCREEN_HEIGHT - 90, pfTh.sky2);
  if (pfThIdx == 0) {                                             // дневные облака
    for (int k = 0; k < 3; k++) {
      int x = (((k * 140 - (int)(cx * 0.08f)) % 420) + 420) % 420 - 60;
      int y = 28 + k * 16;
      display.fillRoundRect(x, y, 48, 12, 6, C565(236, 250, 244));
      display.fillRoundRect(x + 10, y - 6, 24, 14, 7, C565(236, 250, 244));
    }
  } else if (pfThIdx == 1) {                                      // закатное солнце
    display.fillCircle(232, 102, 24, C565(255, 196, 120));
    display.fillCircle(232, 102, 17, C565(255, 238, 180));
  } else {                                                        // звёзды и месяц
    for (int i = 0; i < 36; i++) {
      int sx = (i * 37 + i * i * 11) % 320, sy = (i * 23) % 82;
      uint16_t col = ((millis() / 350) + i) % 6 ? C565(210, 220, 255) : C565(90, 100, 150);
      if (i % 9 == 0) display.fillRect(sx, sy, 2, 2, col); else display.drawPixel(sx, sy, col);
    }
    display.fillCircle(264, 38, 14, C565(240, 238, 200));
    display.fillCircle(270, 34, 12, pfTh.sky1);
  }
  int o = (int)(cx * 0.2f);
  for (int k = -1; k < 5; k++) {                                  // далёкие стволы
    int x = k * 96 - (o % 96) + 16;
    display.fillRect(x, 0, 18, SCREEN_HEIGHT, pfTh.farT); display.fillRect(x, 0, 4, SCREEN_HEIGHT, pfTh.farHi);
    display.drawFastVLine(x + 11, 30 + (k & 1) * 24, 40, pfTh.farHi);
  }
  int o2 = (int)(cx * 0.5f);
  for (int k = -1; k < 4; k++) {                                  // ближние стволы
    int x = k * 128 - (o2 % 128) + 60;
    display.fillRect(x, 0, 24, SCREEN_HEIGHT, pfTh.nearT); display.fillRect(x + 18, 0, 6, SCREEN_HEIGHT, pfTh.nearHi);
    display.fillRect(x + 5, 40, 2, 28, pfTh.nearHi); display.fillRect(x + 11, 90, 2, 34, pfTh.nearHi);
  }
  int o3 = (int)(cx * 0.7f);
  for (int i = -1; i < 22; i++) {                                 // крона сверху
    int x = i * 16 - (o3 % 16);
    int h = 8 + ((i + o3 / 16 + 1) * 7) % 5 * 2;
    display.fillRect(x, 0, 16, h, pfTh.can);
    display.fillCircle(x + 8, h, 7, pfTh.can);
    display.drawFastHLine(x + 5, h + 7, 7, pfTh.canHi);
  }
}

static void pfDrawWorld(int cx, int ox, int oy) {                // cx — камера в пикселях экрана
  int c0 = cx / PF_TS, c1 = (cx + SCREEN_WIDTH - 1) / PF_TS;
  for (int ty = 0; ty < PF_H; ty++) for (int tx = c0 - 1; tx <= c1 + 1; tx++) {
    if (tx < 0 || tx >= pfW) continue;
    char c = pfTile(tx, ty);
    if (c == '.') continue;
    int sx = tx * PF_TS - cx + ox, sy = PF_OY + ty * PF_TS + oy;
    switch (c) {
      case '#': { bool up = pfSolid(tx, ty - 1); pfDrawBlock(sx, sy, tx, !up, up && pfTile(tx, ty - 1) == '#' && pfTile(tx, ty - 2) == '#'); break; }
      case 'B': pfDrawCrate(sx, sy); break;
      case 'H': pfDrawLadder(sx, sy); break;
      case 'c': pfDrawCoin(sx, sy, tx); break;
      case '^': pfDrawSpikes(sx, sy); break;
      case 'S': pfDrawSpring(sx, sy); break;
      case '*': pfDrawSeedPack(sx, sy); break;
      case 'T': pfDrawStar(sx, sy); break;
      case 'h': pfDrawHeart(sx, sy); break;
      case 'f': display.fillRect(sx + 6, sy, 3, 16, C565(235, 235, 235)); display.fillTriangle(sx + 9, sy + 1, sx + 23, sy + 7, sx + 9, sy + 13, pfBoss ? C565(120, 120, 130) : C565(224, 56, 66)); break;
      case 'F': display.fillRect(sx + 6, sy, 3, 13, C565(235, 235, 235)); display.fillRoundRect(sx + 2, sy + 12, 11, 4, 1, C565(120, 120, 130)); break;
    }
  }
}

static void pfDrawPlate(int x, int y, int w) {
  display.fillRect(x, y, w, 20, C565(58, 30, 74));
  display.drawRect(x, y, w, 20, C565(160, 84, 124));
}
// ширины нижних плашек (монеты слева, семечки справа)
static int pfPlateW(int n) { char b[8]; snprintf(b, sizeof(b), "x%d", n); return 22 + (int)strlen(b) * 12 + 4; }

static void pfDrawHud() {
  uint16_t bg = C565(58, 30, 74), ln = C565(160, 84, 124), fg = C565(255, 244, 220);
  char b[32];
  pfDrawPlate(0, 0, 112);                                                       // жизни + здоровье
  pfDrawHero(3, 2, false, 0);
  snprintf(b, sizeof(b), "x%d", pfLives);
  uiText2(22, 3, b, fg);
  for (int i = 0; i < PF_HPMAX; i++) display.fillRect(52 + i * 14, 5, 11, 10, i < pfHp ? C565(255, 208, 60) : C565(100, 56, 92));

  snprintf(b, sizeof(b), trs("LV%d %d"), pfLevel, sScore);                      // уровень + счёт
  int w = (int)trLen(b) * 12 + 8;
  pfDrawPlate(SCREEN_WIDTH - w, 0, w);
  uiText2(SCREEN_WIDTH - w + 5, 3, b, fg);

  const int by = SCREEN_HEIGHT - 20;
  snprintf(b, sizeof(b), "x%d", pfCoins);                                       // монеты: плашка растёт вместе с числом
  pfDrawPlate(0, by, pfPlateW(pfCoins));
  display.fillCircle(11, by + 10, 6, C565(196, 130, 20));
  display.fillCircle(11, by + 10, 5, C565(255, 206, 48));
  display.fillRect(10, by + 7, 2, 7, C565(255, 244, 150));
  uiText2(22, by + 3, b, fg);

  snprintf(b, sizeof(b), "x%d", pfSeeds);                                       // семечки
  int sw = pfPlateW(pfSeeds);
  pfDrawPlate(SCREEN_WIDTH - sw, by, sw);
  display.fillRoundRect(SCREEN_WIDTH - sw + 7, by + 4, 8, 12, 3, C565(255, 214, 70));
  display.fillCircle(SCREEN_WIDTH - sw + 11, by + 10, 2, C565(160, 110, 30));
  uiText2(SCREEN_WIDTH - sw + 22, by + 3, b, fg);

  if (pfStar > 0) {                                                             // таймер звезды
    int sl = (int)(112.0f * pfStar / 8.0f);
    display.fillRect(0, 22, 112, 5, bg);
    display.fillRect(0, 22, sl, 5, pfRainbow());
  }
  if (pfBoss && fabsf(pfBX - pfX) < 150) {                                      // здоровье босса
    int bw = 112;
    display.fillRect(104, 24, bw + 4, 12, bg); display.drawRect(104, 24, bw + 4, 12, ln);
    int seg = bw / pfBHpMax;
    for (int i = 0; i < pfBHpMax; i++) display.fillRect(106 + i * seg, 26, seg - 2, 8, i < pfBHp ? C565(240, 90, 60) : C565(100, 56, 92));
  }
}

static void pfDraw() {
  int ox = 0, oy = 0;
  if (pfShake > 0) { ox = random(-1, 2) * PF_PX; oy = random(-1, 2) * PF_PX; }
  int cx = pfPxl(pfCam);                                                         // камера в пикселях экрана
  pfDrawBg(cx);
  pfDrawWorld(cx, ox, oy);

  for (int i = 0; i < PF_MAXE; i++) if (pfE[i].on) {                             // враги
    int sx = pfPxl(pfE[i].x) - cx + ox;
    if (sx < -16 || sx > SCREEN_WIDTH) continue;
    pfDrawEnemy(sx, pfSY(pfE[i].y) + oy, pfE[i].type, pfE[i].vx < 0, ((int)(pfAnim * (pfE[i].type == 2 ? 10 : 6)) & 1) != 0);
  }

  if (pfBoss && !(pfBInv > 0 && ((millis() / 70) & 1))) {                        // босс (мигает после удара)
    int sx = pfPxl(pfBX) - cx + ox;
    if (sx > -32 && sx < SCREEN_WIDTH) pfDrawBoss(sx, pfSY(pfBY) + oy);
  }

  for (int i = 0; i < PF_MAXS; i++) if (pfS[i].on) {                             // семечки
    int x = pfPxl(pfS[i].x) - cx + ox, y = pfSY(pfS[i].y) + oy;
    display.fillRoundRect(x, y, 5, 4, 1, C565(255, 214, 70));
    display.drawPixel(x + 1, y + 1, C565(255, 250, 190));
  }

  if (!(pfInvul > 0 && pfStar <= 0 && ((millis() / 70) & 1))) {                  // герой (мигает после удара)
    int frame = 0;
    if (pfLadder) frame = ((int)(pfY / 4) & 1) ? 4 : 5;
    else if (!pfGround) frame = 3;
    else if (fabsf(pfVX) > 8) frame = 1 + ((int)(pfAnim * 10) & 1);
    pfDrawHero(pfPxl(pfX) - cx + ox, pfSY(pfY) + oy, !pfFace, frame);
  }

  for (int i = 0; i < PF_MAXP; i++) if (pfP[i].on)
    display.fillRect(pfPxl(pfP[i].x) - cx + ox, pfSY(pfP[i].y) + oy, 2, 2, pfP[i].col);

  for (int i = 0; i < PF_MAXT; i++) if (pfT[i].on) {
    int x = pfPxl(pfT[i].x) - cx + ox, y = pfSY(pfT[i].y) + oy;
    uiText(x + 1, y + 1, pfT[i].s, C565(40, 20, 50));
    uiText(x, y, pfT[i].s, pfT[i].col);
  }

  pfDrawHud();

  char b[32];
  if (pfBanner > 0) {
    snprintf(b, sizeof(b), trs((pfLevel % 3 == 0) ? "LEVEL %d: BOSS" : "LEVEL %d"), pfLevel);
    display.fillRect(0, 56, SCREEN_WIDTH, 26, C565(58, 30, 74));
    uiText2C(SCREEN_WIDTH / 2, 61, b, (pfLevel % 3 == 0) ? C565(255, 120, 90) : C565(255, 220, 90));
  } else if (pfMsgT > 0) {                                                      // подсказка — внизу между плашками монет и семечек
    int gapL = pfPlateW(pfCoins) + 4, gapR = SCREEN_WIDTH - pfPlateW(pfSeeds) - 4;
    int tw = uiTextW2(pfMsg);
    int cxm = (gapL + gapR) / 2, ty = SCREEN_HEIGHT - 17;
    if (tw > gapR - gapL) { cxm = SCREEN_WIDTH / 2; ty = SCREEN_HEIGHT - 40; }   // длинная фраза — строкой выше плашек
    uiText2C(cxm + 2, ty + 2, pfMsg, C565(40, 20, 50));
    uiText2C(cxm, ty, pfMsg, C565(130, 240, 255));
  }
}

void runShooter() {
  if (gamePaused) {
    drawPauseScreen();
    pfLast = millis();
    pfOkPrev = true; pfUPrev = true; pfDPrev = true;
    return;
  }
  if (!sGameActive) {
    initShooterGame();
    return;
  }
  display.setWorldScale(1);                          // рисуем прямо в пикселях панели 320x170
  uint32_t now = millis();
  float dt = (now - pfLast) / 1000.0f;
  pfLast = now;
  if (dt > 0.05f) dt = 0.05f;
  if (dt <= 0) dt = 0.001f;

  pfUpdate(dt);
  if (pfLives <= 0) {
    sPlayerHealth = 0;
    sGameActive = false;
    gameOver("APPLE DASH", sScore, EE_SHOOTER, highShooter);
    return;
  }
  pfDraw();
  display.display();
}

#endif
