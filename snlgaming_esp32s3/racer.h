#pragma once
// ============================================================================
//  racer.h — RACING (ГОНКИ): гонки с видом сверху, 3 заезда по 3 круга, 3 соперника.
//  Каждый заезд — НОВАЯ случайная трасса (генерируется при каждом входе в игру), оформление меняется: земля/асфальт/снег.
//  ←/→ руль, ↑ газ, ↓ тормоз/назад, OK нитро.
// ============================================================================
// Мир трассы в пикселях панели: 800x544, окно камеры 320x170; все размеры (дорога, машины, скорости) заданы в этих пикселях.
#define RC_W     800
#define RC_H     544
#define RC_HW     34       // полуширина дороги
#define RC_MAXN  800
#define RC_LAPS    3
#define RC_FX     40

struct RcCar { float x, y, a, v, vx, vy, lane, vmax; int idx, prog, rank; uint16_t col; };
struct RcFx  { float x, y, life; uint16_t col; };

static uint16_t* rcWorld = nullptr;            // вся трасса, нарисованная заранее (PSRAM)
static float  rcX[RC_MAXN], rcY[RC_MAXN];      // осевая линия
static int    rcN, rcTrack, rcDoneN, rcMap;
static int    rcRound = 0;                    // номер заезда 0..2 (сложность соперников растёт)
static int    rcTheme0 = 0;                   // оформление первого заезда (случайное при входе в игру)
#define RC_NP 14                              // опорных точек случайной трассы
static int16_t rcPts[RC_NP][2];               // опорные точки текущей трассы
static int    rcNP = RC_NP;
static RcCar  rcC[4];
static RcFx   rcF[RC_FX];
static float  rcCount, rcTime, rcNitro, rcCardT;
static bool   rcBuild = true;
static uint32_t rcLast;
static float  rcForm[4], rcFormT[4];          // настроение соперника: темп и сколько ещё его держать

struct RcPal { uint16_t soil, soil2, grass, grass2, road, road2, line; };
static const RcPal RC_PAL[3] = {
  { C565(104,62,14), C565(88,50,8),  C565(34,90,28),  C565(50,116,34), C565(170,110,60), C565(150,94,50), C565(232,184,124) },
  { C565(206,164,92),C565(190,146,76),C565(120,130,40),C565(146,154,56),C565(78,78,86),   C565(68,68,76),  C565(196,196,190) },
  { C565(214,226,236),C565(194,208,224),C565(150,176,196),C565(174,198,214),C565(112,120,134),C565(98,106,120),C565(220,230,240) },
};
static const int16_t RC_PTS[3][12][2] = {
  {{120,120},{400,90},{680,120},{710,280},{660,450},{460,440},{400,300},{280,300},{220,450},{100,410},{90,260},{90,180}},
  {{100,100},{300,90},{380,220},{500,220},{580,90},{710,110},{710,430},{520,450},{400,370},{280,444},{100,430},{90,260}},
  {{100,80},{680,80},{720,200},{580,250},{320,200},{220,280},{340,330},{680,330},{710,450},{400,464},{110,450},{80,260}},
};

static inline void rcPx(int x, int y, uint16_t c) {
  if (x >= 0 && y >= 0 && x < RC_W && y < RC_H) rcWorld[y * RC_W + x] = (uint16_t)((c << 8) | (c >> 8));
}
static void rcRect(int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) rcPx(x + i, y + j, c); }
static void rcDisc(int x, int y, int r, uint16_t c) {
  for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r + r / 2) rcPx(x + i, y + j, c);
}
static float rcDist2(float x, float y) {
  float best = 1e9f;
  for (int i = 0; i < rcN; i++) { float d = (rcX[i] - x) * (rcX[i] - x) + (rcY[i] - y) * (rcY[i] - y); if (d < best) best = d; }
  return best;
}
static void rcNormal(int i, float& nx, float& ny) {
  float dx = rcX[(i + 2) % rcN] - rcX[(i + rcN - 2) % rcN], dy = rcY[(i + 2) % rcN] - rcY[(i + rcN - 2) % rcN];
  float l = sqrtf(dx * dx + dy * dy) + 0.001f;
  nx = -dy / l; ny = dx / l;
}

static void rcSpline() {
  const int np = rcNP;
  rcN = 0;
  for (int s = 0; s < np; s++) {
    const int16_t *a = rcPts[(s + np - 1) % np], *b = rcPts[s], *c = rcPts[(s + 1) % np], *d = rcPts[(s + 2) % np];
    int n = (int)(sqrtf((float)((c[0] - b[0]) * (c[0] - b[0]) + (c[1] - b[1]) * (c[1] - b[1]))) / 4) + 1;   // точка каждые ~4 px
    for (int i = 0; i < n && rcN < RC_MAXN; i++) {
      float t = (float)i / n, q[2];
      for (int k = 0; k < 2; k++)
        q[k] = 0.5f * (2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * t * t + (3 * b[k] - a[k] - 3 * c[k] + d[k]) * t * t * t);
      rcX[rcN] = q[0]; rcY[rcN] = q[1]; rcN++;
    }
  }
}

// Годна ли получившаяся трасса: не выходит за мир, нет самопересечений/слишком близких участков, нет слишком резких поворотов.
static bool rcTrackOk() {
  if (rcN < 380 || rcN >= RC_MAXN - 4) return false;   // не слишком короткий круг
  const float m = RC_HW + 16;
  for (int i = 0; i < rcN; i++)
    if (rcX[i] < m || rcX[i] > RC_W - m || rcY[i] < m || rcY[i] > RC_H - m) return false;
  const int step = 3, gap = rcN / 7;
  for (int i = 0; i < rcN; i += step)
    for (int j = i + step; j < rcN; j += step) {
      int di = j - i; if (di > rcN - di) di = rcN - di;
      if (di < gap) continue;                                        // соседние участки одной дуги не сравниваем
      float dx = rcX[i] - rcX[j], dy = rcY[i] - rcY[j];
      if (dx * dx + dy * dy < 92.0f * 92.0f) return false;           // дороги слишком близко (или пересекаются)
    }
  for (int i = 0; i < rcN; i += 2) {                                 // слишком крутой изгиб (меньше ~15 px радиус)
    int i1 = (i + 4) % rcN, i2 = (i + 8) % rcN;
    float ax = rcX[i1] - rcX[i], ay = rcY[i1] - rcY[i], bx = rcX[i2] - rcX[i1], by = rcY[i2] - rcY[i1];
    float la = sqrtf(ax * ax + ay * ay), lb = sqrtf(bx * bx + by * by);
    if (la < 0.01f || lb < 0.01f) return false;
    if ((ax * bx + ay * by) / (la * lb) < 0.5f) return false;       // поворот больше 60° на 8 точках
  }
  return true;
}

// Случайные опорные точки: «неровный круг» вокруг центра мира, обход по или против часовой стрелки.
static void rcGenPoints() {
  const float cx = RC_W / 2.0f, cy = RC_H / 2.0f;
  const float off = random(0, 628) / 100.0f;
  const float dir = random(2) ? 1.0f : -1.0f;
  rcNP = RC_NP;
  for (int i = 0; i < RC_NP; i++) {
    float t = off + dir * 6.2832f * i / RC_NP + (random(-100, 101) / 100.0f) * 0.10f;
    float k = 0.55f + random(0, 46) / 100.0f;                        // 0.55 … 1.00 — разные «лопасти» => повороты разной крутизны
    float x = cx + cosf(t) * 344.0f * k, y = cy + sinf(t) * 200.0f * k;
    rcPts[i][0] = (int16_t)constrain((int)x, 96, RC_W - 96);
    rcPts[i][1] = (int16_t)constrain((int)y, 92, RC_H - 92);
  }
}

// Старт-финиш ставим на самый прямой участок: за ним должна поместиться стартовая решётка.
static void rcRotateStart() {
  int best = 0; float bestScore = 1e9f;
  for (int i = 0; i < rcN; i++) {
    float score = 0;
    for (int j = -36; j <= 12; j += 6) {
      int a = (i + j + rcN) % rcN, b = (i + j + 6 + rcN) % rcN, c = (i + j + 12 + rcN) % rcN;
      float ax = rcX[b] - rcX[a], ay = rcY[b] - rcY[a], bx = rcX[c] - rcX[b], by = rcY[c] - rcY[b];
      score += fabsf(ax * by - ay * bx);                             // |векторное произведение| ~ кривизна
    }
    if (score < bestScore) { bestScore = score; best = i; }
  }
  if (!best) return;
  static float tx[RC_MAXN], ty[RC_MAXN];
  for (int i = 0; i < rcN; i++) { tx[i] = rcX[(i + best) % rcN]; ty[i] = rcY[(i + best) % rcN]; }
  for (int i = 0; i < rcN; i++) { rcX[i] = tx[i]; rcY[i] = ty[i]; }
}

// Создаёт новую трассу. Если за 60 попыток годной не вышло — берём одну из трёх готовых.
static void rcMakeTrack() {
  for (int tries = 0; tries < 60; tries++) {
    rcGenPoints();
    rcSpline();
    if (rcTrackOk()) { rcRotateStart(); return; }
  }
  const int f = random(3);
  rcNP = 12;
  for (int i = 0; i < 12; i++) { rcPts[i][0] = RC_PTS[f][i][0]; rcPts[i][1] = RC_PTS[f][i][1]; }
  rcSpline();
}

static void rcTree(int x, int y) {
  if (rcTrack == 2) {                                              // ель в снегу
    for (int j = 0; j < 32; j++) rcRect(x - j / 2, y - 16 + j, j / 2 * 2 + 1, 1, (j % 5 == 4) ? C565(235,242,248) : C565(24,82,62));
    rcRect(x - 2, y + 16, 5, 5, C565(90,60,30));
    return;
  }
  for (int l = 0; l < 7; l++) {                                    // пальма: 7 листьев
    float a = l * 0.9f + x * 0.1f, c = cosf(a), s = sinf(a);
    for (int t = 2; t < 30; t++) {
      int px = x + c * t, py = y + s * t, w = (t < 22) ? 4 : 2;
      uint16_t col = (l & 1) ? C565(62,150,38) : C565(92,176,46);
      if (t & 1) for (int k = -w; k <= w; k++) rcRect(px - s * k - c * abs(k), py + c * k - s * abs(k), 2, 2, col);
      rcRect(px, py, 2, 2, C565(40,96,30));
    }
  }
  rcDisc(x, y, 5, C565(120,84,30));
}

static void rcSign(int x, int y, const char* name, uint16_t col) {  // щит рисуем экраном и копируем в мир
  display.fillRect(0, 0, 68, 24, C565(20,16,12));
  display.fillRect(2, 2, 64, 20, col);
  uiText2(10, 4, name, C565(250,250,240));
  const uint16_t* fb = (const uint16_t*)display.getBuffer();
  for (int j = 0; j < 24; j++) for (int i = 0; i < 68; i++)
    if (x + i < RC_W && y + j < RC_H) rcWorld[(y + j) * RC_W + x + i] = fb[j * SCREEN_WIDTH + i];
}

static void rcPaint() {
  const RcPal& P = RC_PAL[rcTrack];
  rcMakeTrack();
  randomSeed(esp_random());
  for (int y = 0; y < RC_H; y++) for (int x = 0; x < RC_W; x++)
    rcPx(x, y, (((x / 48 + y / 48) & 1) || random(0, 30) == 0) ? P.soil2 : P.soil);
  for (int i = 0; i < rcN; i += 3) rcDisc(rcX[i], rcY[i], RC_HW + 28, P.grass);
  for (int i = 0; i < 5200; i++) {                                  // пучки травы
    int x = random(0, RC_W), y = random(0, RC_H);
    if (rcDist2(x, y) < (RC_HW + 26) * (RC_HW + 26)) rcRect(x, y, 3, 3, P.grass2);
  }
  for (int i = 0; i < rcN; i++)                                     // бордюры
    rcDisc(rcX[i], rcY[i], RC_HW + 6, ((i / 5) & 1) ? C565(245,240,232) : C565(222,36,36));
  for (int i = 0; i < rcN; i++) rcDisc(rcX[i], rcY[i], RC_HW,     P.road);
  for (int i = 0; i < rcN; i++) rcDisc(rcX[i], rcY[i], RC_HW - 6, P.line);
  for (int i = 0; i < rcN; i++) rcDisc(rcX[i], rcY[i], RC_HW - 8, P.road);
  for (int i = 0; i < 1000; i++) {                                  // неровности покрытия
    int k = random(0, rcN), x = rcX[k] + random(-22, 23), y = rcY[k] + random(-22, 23);
    rcRect(x, y, 4, 2, P.road2);
  }
  for (int i = 0; i < rcN; i++) if ((i % 10) < 5) rcRect(rcX[i] - 1, rcY[i] - 1, 3, 3, P.line);
  float nx, ny;
  for (int i = 0; i < rcN; i += 6) {                                // деревянный забор
    rcNormal(i, nx, ny);
    for (int s = -1; s <= 1; s += 2) {
      int x = rcX[i] + nx * s * (RC_HW + 20), y = rcY[i] + ny * s * (RC_HW + 20);
      if (rcDist2(x, y) < (RC_HW + 16) * (RC_HW + 16)) continue;
      rcRect(x, y + 2, 6, 6, C565(50,30,8)); rcRect(x - 2, y - 2, 6, 6, C565(196,150,84));
    }
  }
  rcNormal(0, nx, ny);                                              // клетчатый старт/финиш
  for (int k = -RC_HW; k < RC_HW; k++) for (int j = 0; j < 12; j++)
    for (int e = 0; e < 2; e++)
      rcPx(rcX[0] + nx * k + ny * (j - 6) + e, rcY[0] + ny * k - nx * (j - 6), (((k + 80) / 6 + j / 6) & 1) ? C565(20,20,20) : C565(250,250,240));

  static const char* const NM[4] = {"SNL", "VOLT", "KITE", "ZOOM"};
  const uint16_t SC[4] = { C565(30,70,170), C565(200,30,30), C565(20,130,60), C565(200,150,0) };
  int signs = 0, trees = 0, piles = 0, sx[8], sy[8];
  for (int t = 0; t < 900 && (signs < 8 || trees < 22 || piles < 18); t++) {
    int x = random(24, RC_W - 72), y = random(24, RC_H - 36);
    bool busy = false;                                               // не ставить поверх щитов
    for (int k = 0; k < signs; k++) if (abs(x - sx[k]) < 76 && abs(y - sy[k]) < 36) busy = true;
    if (busy) continue;
    if (signs < 8) {
      if (rcDist2(x + 34, y + 12) > 80 * 80 && rcDist2(x, y) > 56 * 56 && rcDist2(x + 68, y + 24) > 56 * 56) { rcSign(x, y, NM[signs & 3], SC[signs & 3]); sx[signs] = x; sy[signs] = y; signs++; }
    } else if (rcDist2(x, y) > 68 * 68) {
      if (trees < 22) { rcTree(x, y); trees++; }
      else if (piles < 18) {                                        // шины и цветы
        for (int k = 0; k < 3; k++) { rcDisc(x + (k == 2 ? 6 : k * 12), y + (k == 2 ? 10 : 0), 6, C565(22,22,24)); rcDisc(x + (k == 2 ? 6 : k * 12), y + (k == 2 ? 10 : 0), 2, C565(120,120,120)); }
        rcRect(x + 20, y + 14, 3, 3, C565(255,255,210)); rcRect(x + 24, y + 18, 3, 3, C565(255,255,210)); rcRect(x + 16, y + 20, 3, 3, C565(255,220,60));
        piles++;
      }
    }
  }
  randomSeed(micros());
  memset(display.getBuffer(), 0, SCREEN_WIDTH * SCREEN_HEIGHT * 2);
}

static void rcStartRace() {
  rcPaint();
  const uint16_t col[4] = { C565(250,196,20), C565(214,34,34), C565(40,70,220), C565(236,238,244) };
  float nx, ny;
  int slot[3] = { 0, 1, 2 };                                       // места соперников на старте - случайные
  for (int i = 2; i > 0; i--) { int j = random(i + 1), t = slot[i]; slot[i] = slot[j]; slot[j] = t; }
  for (int i = 0; i < 4; i++) {
    int back = i ? 6 + slot[i - 1] * 7 : 27, k = rcN - back;       // игрок стартует последним
    rcForm[i] = 1; rcFormT[i] = random(10, 30) / 10.0f;
    rcNormal(k, nx, ny);
    float lane = (i & 1) ? 12 : -12;
    float a = atan2f(rcY[(k + 3) % rcN] - rcY[k], rcX[(k + 3) % rcN] - rcX[k]);
    rcC[i] = { rcX[k] + nx * lane, rcY[k] + ny * lane, a, 0, 0, 0, lane, (i ? 136.0f + rcRound * 8 + random(0, 19) : 132.0f + rcRound * 8), k, -back, 0, col[i] };
  }
  for (int i = 0; i < RC_FX; i++) rcF[i].life = 0;
  rcCount = 3.4f; rcTime = 0; rcNitro = 1; rcDoneN = 0; rcCardT = 0; rcBuild = false;
}

void initCarGame() {
  carScore = 0; carGameActive = true;
  randomSeed(esp_random());
  rcRound = 0; rcTheme0 = random(3); rcTrack = rcTheme0; rcBuild = true;   // новая трасса и случайное оформление при каждом входе
}

static void rcPuff(float x, float y, uint16_t col) {
  for (int i = 0; i < RC_FX; i++) if (rcF[i].life <= 0) { rcF[i] = { x + random(-4, 5), y + random(-4, 5), 0.35f, col }; return; }
}

static void rcCarStep(int n, float dt) {
  RcCar& c = rcC[n];
  bool off = false;
  float want, turn = 0, rate = 80;
  if (n == 0 && !c.rank) {
    turn = (digitalRead(PIN_BTN_RIGHT) == LOW) - (digitalRead(PIN_BTN_LEFT) == LOW);
    bool up = digitalRead(PIN_BTN_UP) == LOW, dn = digitalRead(PIN_BTN_DOWN) == LOW;
    bool boost = digitalRead(PIN_BTN_OK) == LOW && rcNitro > 0.02f;
    want = dn ? -50 : (up ? 160 : 0);
    if (boost) { want = 236; rate = 220; rcNitro -= dt * 0.45f; rcPuff(c.x - cosf(c.a) * 14, c.y - sinf(c.a) * 14, C565(255,150,30)); }
    else rcNitro = fminf(1, rcNitro + dt * 0.07f);
    if (dn && c.v > 0) rate = 180;
    c.a += turn * 3.0f * dt * fminf(1, fabsf(c.v) / 50) * (c.v < 0 ? -1 : 1);
  } else {                                                          // соперник: целится в точку впереди
    if (n && (rcFormT[n] -= dt) <= 0) {          // меняет темп и полосу: то рывок, то ошибка
      const int r = random(100);
      rcForm[n] = r < 15 ? 1.18f : (r < 30 ? 0.85f : random(95, 107) / 100.0f);
      rcFormT[n] = random(15, 45) / 10.0f;
      c.lane = random(-16, 17);
    }
    int k = (c.idx + 14) % rcN;
    float nx, ny; rcNormal(k, nx, ny);
    float to = atan2f(rcY[k] + ny * c.lane - c.y, rcX[k] + nx * c.lane - c.x), d = to - c.a;
    while (d > PI) d -= 2 * PI; while (d < -PI) d += 2 * PI;
    c.a += fmaxf(-3.6f * dt, fminf(3.6f * dt, d));
    want = c.vmax * (1 - fminf(0.4f, fabsf(d) * 0.6f));
    int gap = c.prog - rcC[0].prog;
    if (gap > 60) want *= 0.9f; else if (gap < -60) want *= 1.1f;    // борьба до финиша
    if (n) want *= rcForm[n];
    if (n == 0) want *= 0.6f;                                       // после финиша игрок катится сам
  }
  float dx = c.x - rcX[c.idx], dy = c.y - rcY[c.idx];
  if (dx * dx + dy * dy > RC_HW * RC_HW) { off = true; want *= 0.5f; rate = 180; }
  c.v += fmaxf(-rate * dt, fminf(rate * dt, want - c.v));
  float grip = fminf(1, (off ? 4.0f : 6.5f) * dt);                  // занос: скорость догоняет нос машины
  c.vx += (cosf(c.a) * c.v - c.vx) * grip; c.vy += (sinf(c.a) * c.v - c.vy) * grip;
  c.x += c.vx * dt; c.y += c.vy * dt;
  if ((off && fabsf(c.v) > 30) || (turn && c.v > 120)) rcPuff(c.x - cosf(c.a) * 10, c.y - sinf(c.a) * 10, RC_PAL[rcTrack].line);

  int best = c.idx; float bd = 1e9f;
  for (int j = -12; j <= 20; j++) {
    int k = (c.idx + j + rcN) % rcN;
    float d = (rcX[k] - c.x) * (rcX[k] - c.x) + (rcY[k] - c.y) * (rcY[k] - c.y);
    if (d < bd) { bd = d; best = k; }
  }
  int step = best - c.idx;
  if (step > rcN / 2) step -= rcN; if (step < -rcN / 2) step += rcN;
  c.prog += step; c.idx = best;
  const float lim = RC_HW + 18;
  if (bd > lim * lim) {                                             // забор не пускает дальше
    float k = lim / sqrtf(bd);
    c.x = rcX[best] + (c.x - rcX[best]) * k; c.y = rcY[best] + (c.y - rcY[best]) * k;
    c.v *= 1 - fminf(1, 2 * dt); c.vx *= 0.9f; c.vy *= 0.9f;
  }
  if (!c.rank && c.prog >= RC_LAPS * rcN) c.rank = ++rcDoneN;
}

static void rcQuad(float x, float y, float a, float f0, float f1, float w, uint16_t col) {
  float c = cosf(a), s = sinf(a);
  int ax = lroundf(x + f0 * c + w * s), ay = lroundf(y + f0 * s - w * c), bx = lroundf(x + f1 * c + w * s), by = lroundf(y + f1 * s - w * c);
  int cx = lroundf(x + f1 * c - w * s), cy = lroundf(y + f1 * s + w * c), dx = lroundf(x + f0 * c - w * s), dy = lroundf(y + f0 * s + w * c);
  display.fillTriangle(ax, ay, bx, by, cx, cy, col);
  display.fillTriangle(ax, ay, cx, cy, dx, dy, col);
}

static void rcShadowText(int x, int y, const char* s) {
  uiText2(x + 1, y + 1, s, C565(16,10,4));
  uiText2(x, y, s, C565(250,250,240));
}

static void rcDraw() {
  const RcCar& me = rcC[0];
  int camX = constrain((int)(me.x + me.vx * 0.3f) - SCREEN_WIDTH / 2, 0, RC_W - SCREEN_WIDTH);
  int camY = constrain((int)(me.y + me.vy * 0.2f) - SCREEN_HEIGHT / 2, 0, RC_H - SCREEN_HEIGHT);
  uint16_t* fb = (uint16_t*)display.getBuffer();
  for (int y = 0; y < SCREEN_HEIGHT; y++) memcpy(fb + y * SCREEN_WIDTH, rcWorld + (camY + y) * RC_W + camX, SCREEN_WIDTH * 2);

  for (int i = 0; i < RC_FX; i++) if (rcF[i].life > 0) display.fillRect(rcF[i].x - camX, rcF[i].y - camY, 4, 4, rcF[i].col);
  for (int n = 3; n >= 0; n--) {
    const RcCar& c = rcC[n];
    float x = c.x - camX, y = c.y - camY;
    if (x < -16 || x > SCREEN_WIDTH + 16 || y < -16 || y > SCREEN_HEIGHT + 16) continue;
    rcQuad(x + 3, y + 4, c.a, -10, 10, 6, C565(40,24,10));                        // тень
    for (int s = -6; s <= 6; s += 12) {                                           // колёса
      rcQuad(x - sinf(c.a) * s, y + cosf(c.a) * s, c.a, -10, -4, 2, C565(12,12,14));
      rcQuad(x - sinf(c.a) * s, y + cosf(c.a) * s, c.a, 4, 10, 2, C565(12,12,14));
    }
    rcQuad(x, y, c.a, -10, 10, 5.2f, c.col);
    rcQuad(x, y, c.a, -4, 4, 3.6f, C565(24,34,56));                               // кабина
    rcQuad(x, y, c.a, -4, 0, 2.4f, c.col);
    display.fillRect(lroundf(x + cosf(c.a) * 8) - 1, lroundf(y + sinf(c.a) * 8) - 1, 3, 3, C565(250,250,240));   // фара
  }

  int pos = 1;
  for (int i = 1; i < 4; i++) if (me.rank ? (rcC[i].rank && rcC[i].rank < me.rank) : (rcC[i].rank || rcC[i].prog > me.prog)) pos++;
  static const char* const ORD[4] = {"1st", "2nd", "3rd", "4th"};
  char b[32];
  rcShadowText(6, 2, ORD[pos - 1]);
  snprintf(b, sizeof(b), "%d:%02d.%d", (int)rcTime / 60, (int)rcTime % 60, (int)(rcTime * 10) % 10);
  rcShadowText(110, 2, b);
  int lap = me.prog < 0 ? 1 : me.prog / rcN + 1;
  snprintf(b, sizeof(b), trs("LAP %d/%d"), lap > RC_LAPS ? RC_LAPS : lap, RC_LAPS);
  {                                                        // «КРУГ 1/3» шире, чем «LAP 1/3»: прижимаем к правому краю, чтобы не уезжало за экран
    int lw = uiTextW2(b);
    int lx = SCREEN_WIDTH - 6 - lw;
    if (lx < 110 + 7 * 12 + 4) lx = 110 + 7 * 12 + 4;     // не заезжаем на таймер
    rcShadowText(lx, 2, b);
  }
  const int mmx = 6, mmy = 24;                              // мини-карта: 800x544 -> 80x54 (делим на 10)
  display.fillRect(mmx - 2, mmy - 2, 84, 58, C565(16,10,4));
  for (int i = 0; i < rcN; i += 3) display.drawPixel(mmx + rcX[i] / 10, mmy + rcY[i] / 10, C565(250,250,240));
  for (int i = 3; i >= 0; i--) display.fillRect(mmx + rcC[i].x / 10 - 1, mmy + rcC[i].y / 10 - 1, 3, 3, i ? rcC[i].col : C565(255,230,0));
  rcShadowText(6, SCREEN_HEIGHT - 20, "NITRO");
  display.fillRect(80, SCREEN_HEIGHT - 18, 76, 10, C565(16,10,4));
  display.fillRect(82, SCREEN_HEIGHT - 16, rcNitro > 0 ? (int)(72 * rcNitro) : 0, 6, C565(230,30,30));

  if (rcCount > 0.4f) { snprintf(b, sizeof(b), "%d", (int)(rcCount - 0.4f) + 1); uiTextBigC(SCREEN_WIDTH / 2, 56, b, C565(255,230,60), 6); }
  else if (rcCount > -0.6f) uiTextBigC(SCREEN_WIDTH / 2, 56, "GO!", C565(90,255,90), 6);
  if (me.rank) {
    uiCard(80, 44, 160, 76, true, uiP.warn);
    snprintf(b, sizeof(b), trs("%s PLACE"), trs(ORD[me.rank - 1]));
    uiText2C(SCREEN_WIDTH / 2, 58, b, uiP.warn);
    snprintf(b, sizeof(b), trs("SCORE %d"), carScore);
    uiText2C(SCREEN_WIDTH / 2, 88, b, uiP.fg);
  }
  display.display();
}

void runCarGame() {
  if (gamePaused) { rcLast = millis(); drawPauseScreen(); return; }
  if (!carGameActive) { initCarGame(); return; }
  uiRefreshPalette();
  if (rcBuild) {
    if (!rcWorld) rcWorld = (uint16_t*)heap_caps_malloc((size_t)RC_W * RC_H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!rcWorld) { carGameActive = false; gameOver("RACING", carScore, EE_CAR, highCar); return; }   // нет PSRAM
    rcStartRace();
    rcLast = millis();
  }
  uint32_t now = millis();
  float dt = fminf(0.05f, (now - rcLast) / 1000.0f);
  rcLast = now;

  if (rcCount > 0) {
    int before = (int)(rcCount + 0.6f);
    rcCount -= dt;
    if ((int)(rcCount + 0.6f) != before) sfxTone(rcCount < 0.4f ? 1200 : 600, 90);
  } else rcCount = fmaxf(-1, rcCount - dt);

  if (rcCount <= 0.4f) {
    if (!rcC[0].rank) rcTime += dt;
    for (int i = 0; i < 4; i++) rcCarStep(i, dt);
    for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++) {     // толчки машин
      float dx = rcC[j].x - rcC[i].x, dy = rcC[j].y - rcC[i].y, d = sqrtf(dx * dx + dy * dy);
      if (d >= 14 || d < 0.01f) continue;
      float p = (14 - d) / 2 / d;
      rcC[i].x -= dx * p; rcC[i].y -= dy * p; rcC[j].x += dx * p; rcC[j].y += dy * p;
      rcC[i].v *= 0.97f; rcC[j].v *= 0.97f;
      static uint32_t bumpAt = 0;
      if (i == 0 && millis() - bumpAt > 300) { bumpAt = millis(); gsPlay(2, GS_BUMP); }
    }
  }
  for (int i = 0; i < RC_FX; i++) if (rcF[i].life > 0) rcF[i].life -= dt;
  {                                            // мотор и визг в повороте
    const float rv = fabsf(rcC[0].v) / fmaxf(1.0f, rcC[0].vmax);
    const RcCar& me = rcC[0];                  // визг только при настоящем заносе
    const float sp = sqrtf(me.vx * me.vx + me.vy * me.vy);
    const float slip = sp > 100 ? fabsf(me.vx * sinf(me.a) - me.vy * cosf(me.a)) / sp : 0;
    gsEngine(false, rv, (slip - 0.22f) * 4.0f);
  }

  if (rcC[0].rank) {
    static const int PTS[4] = { 40, 25, 15, 5 };
    if (rcCardT == 0) { carScore += PTS[rcC[0].rank - 1]; sfxTone(rcC[0].rank == 1 ? 1500 : 500, 250); }
    rcCardT += dt;
    if (rcCardT > 3) {
      if (rcC[0].rank <= 3 && rcRound < 2) { rcRound++; rcTrack = (rcTheme0 + rcRound) % 3; rcBuild = true; return; }   // дальше — только из тройки
      carGameActive = false;
      gameOver("RACING", carScore, EE_CAR, highCar);
      return;
    }
  }
  rcDraw();
}
