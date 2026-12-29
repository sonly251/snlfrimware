#pragma once
// ============================================================================
//  tanks.h — танковый бой 320x170 (мир в пикселях панели: блоки 16x16, танки вдвое крупнее прежних): корпус и башня раздельно, инерция, броня по сторонам,
//  рикошеты, разрушаемые укрытия, 5 волн.
//  ←/→ поворот корпуса, ↑/↓ газ/задний ход, OK коротко — выстрел,
//  OK удерживать — прицеливание (←/→ башня, ↓ башня по центру), отпустить — выстрел.
// ============================================================================
#define TK_Y0     GAME_TOP
#define TK_B      16         // размер блока карты, px
#define TK_COLS   20
#define TK_ROWS    9
#define TK_R     7.2f      // радиус столкновений: проходит в щель шириной в 1 блок
#define TK_LOAD  0.8f      // перезарядка игрока, сек
#define TK_MAXE    4
#define TK_SHELLS 10
#define TK_FX     48

struct TkTank  { float x, y, a, ta, v, reload, track, think, dodge; int hp, type; bool alive, wreck; };
struct TkShell { float x, y, vx, vy; int dmg; bool mine, on, bounced; };
struct TkFx    { float x, y, vx, vy, life; uint16_t col; };

static TkTank  tkP, tkE[TK_MAXE];
static TkShell tkS[TK_SHELLS];
static TkFx    tkF[TK_FX];
static uint8_t tkMap[TK_ROWS][TK_COLS];          // 0 пусто, 1 кирпич целый, 2 кирпич битый, 3 бетон
static uint16_t* tkBg = nullptr;                 // земля со следами и воронками
static int   tkWave, tkCount;
static float tkBanner, tkHold, tkMsgT, tkCrateX, tkCrateY, tkTread, tkEnd;
static bool  tkOkWas, tkCrate;
static const char* tkMsg = "";
static uint32_t tkLast;

//                                   лёгкий средний тяжёлый
static const int   TK_HP[3]     = {  40,   70,  120 };
static const int   TK_DMG[3]    = {  14,   20,   30 };
static const float TK_SPD[3]    = { 48,   34,   22 };
static const float TK_TURRET[3] = { 2.2f, 1.6f, 1.0f };
static const float TK_RELOAD[3] = { 2.2f, 2.8f, 3.6f };

static const char* const TK_MAPS[3][TK_ROWS] = {
 {"....................","....B.......B.......","....B....SS.B.......","....................",
  "..........BB........","....B....SS....B....","....B..........B....","....................","...................."},
 {"....................",".....SS......BB.....","....................","...B....B..S........",
  "...B....B..S....B...","....................",".....BB......SS.....","....................","...................."},
 {"....................","....BBB....BBB......","....................",".......SS..SS.......",
  "....................","....B....BB....B....","....B..........B....","....................","...................."},
};

static float tkWrap(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
static float tkTurn(float a, float to, float step) { float d = tkWrap(to - a); return fabsf(d) <= step ? to : a + (d > 0 ? step : -step); }
static int tkCell(float x, float y) {
  int c = (int)x / TK_B, r = ((int)y - TK_Y0) / TK_B;
  if (x < 0 || y < TK_Y0 || c >= TK_COLS || r >= TK_ROWS) return 0;
  return tkMap[r][c];
}

static void tkSpawnFx(float x, float y, int n, uint16_t col, float spd) {
  for (int i = 0; i < TK_FX && n > 0; i++) if (tkF[i].life <= 0) {
    float a = random(0, 628) / 100.0f, s = spd * random(30, 100) / 100.0f;
    tkF[i] = { x, y, cosf(a) * s, sinf(a) * s, random(25, 70) / 100.0f, col };
    n--;
  }
}

static void tkStamp(float x, float y, uint16_t col) {      // след на земле (остаётся)
  int ix = (int)x, iy = (int)y;
  if (tkBg && ix >= 0 && ix < SCREEN_WIDTH && iy >= TK_Y0 && iy < SCREEN_HEIGHT) tkBg[iy * SCREEN_WIDTH + ix] = (uint16_t)((col << 8) | (col >> 8));
}

static void tkBuildGround() {
  if (!tkBg) tkBg = (uint16_t*)heap_caps_malloc(SCREEN_WIDTH * SCREEN_HEIGHT * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!tkBg) tkBg = (uint16_t*)malloc(SCREEN_WIDTH * SCREEN_HEIGHT * 2);
  if (!tkBg) return;
  for (int y = TK_Y0; y < SCREEN_HEIGHT; y++) for (int x = 0; x < SCREEN_WIDTH; x++) {
    int n = random(0, 100);
    int k = (int)(sinf(x * 0.045f) * 6 + cosf(y * 0.085f + x * 0.015f) * 7);     // пятна травы и грунта
    uint16_t c = (k > 4) ? C565(108 + n % 14, 88 + n % 12, 54) : C565(70 + n % 12, 92 + k + n % 16, 44);
    if (n > 97) c = C565(150, 140, 100);
    tkStamp(x, y, c);
  }
}

static bool tkBlocked(float x, float y, const TkTank* self) {
  if (x < TK_R || x > SCREEN_WIDTH - TK_R || y < TK_Y0 + TK_R || y > SCREEN_HEIGHT - TK_R) return true;
  for (int r = 0; r < TK_ROWS; r++) for (int c = 0; c < TK_COLS; c++) {
    if (!tkMap[r][c]) continue;
    float dx = x - fmaxf(c * TK_B, fminf(x, c * TK_B + TK_B)), dy = y - fmaxf(TK_Y0 + r * TK_B, fminf(y, TK_Y0 + r * TK_B + TK_B));
    if (dx * dx + dy * dy < TK_R * TK_R) return true;
  }
  for (int i = -1; i < tkCount; i++) {
    const TkTank* o = i < 0 ? &tkP : &tkE[i];
    if (o == self || (!o->alive && !o->wreck)) continue;
    float ox = o->x - x, oy = o->y - y, nx = o->x - self->x, ny = o->y - self->y;
    if (ox * ox + oy * oy < 256 && ox * ox + oy * oy < nx * nx + ny * ny) return true;   // разъехаться всегда можно
  }
  return false;
}

static bool tkDrive(TkTank& t, float want, float dt) {      // инерция и столкновения
  if (t.track > 0) want *= 0.3f;
  float acc = 90 * dt;
  t.v += fmaxf(-acc, fminf(acc, want - t.v));
  if (fabsf(t.v) < 0.6f) return true;
  static const float OFF[7] = { 0, 0.45f, -0.45f, 0.9f, -0.9f, 1.35f, -1.35f };
  bool moved = false;
  for (int i = 0; i < 7 && !moved; i++) {                     // прямо, а если мешает угол — в обход него
    float k = t.v * dt * cosf(OFF[i]);
    float nx = t.x + cosf(t.a + OFF[i]) * k, ny = t.y + sinf(t.a + OFF[i]) * k;
    if (!tkBlocked(nx, ny, &t)) { t.x = nx; t.y = ny; moved = true; }
  }
  if (!moved) {                                               // скольжение вдоль стены
    float nx = t.x + cosf(t.a) * t.v * dt, ny = t.y + sinf(t.a) * t.v * dt;
    if (fabsf(nx - t.x) > 0.1f && !tkBlocked(nx, t.y, &t)) { t.x = nx; moved = true; }
    else if (fabsf(ny - t.y) > 0.1f && !tkBlocked(t.x, ny, &t)) { t.y = ny; moved = true; }
  }
  if (!moved) { t.v = 0; return false; }
  for (int s = -1; s <= 1; s += 2)
    for (int w = 0; w < 2; w++)
      tkStamp(t.x - cosf(t.a) * 10 - sinf(t.a) * 6 * s + w, t.y - sinf(t.a) * 10 + cosf(t.a) * 6 * s, C565(62, 58, 36));
  return true;
}

static void tkFire(TkTank& t, bool mine) {
  if (t.reload > 0) return;
  for (int i = 0; i < TK_SHELLS; i++) if (!tkS[i].on) {
    float c = cosf(t.ta), s = sinf(t.ta);
    tkS[i] = { t.x + c * 14, t.y + s * 14, c * 210, s * 210, mine ? 35 : TK_DMG[t.type], mine, true, false };
    t.reload = mine ? TK_LOAD : TK_RELOAD[t.type];
    t.v -= 10 * cosf(t.ta - t.a);                             // отдача
    tkSpawnFx(t.x + c * 18, t.y + s * 18, 8, C565(255, 210, 80), 44);
    gsPlay(mine ? 0 : 1, GS_SHOT);
    return;
  }
}

static void tkSay(const char* m) { tkMsg = m; tkMsgT = 0.9f; }

static void tkHit(TkTank& t, TkShell& s, bool player) {
  float sp = sqrtf(s.vx * s.vx + s.vy * s.vy);
  float d = (s.vx * cosf(t.a) + s.vy * sinf(t.a)) / sp;       // -1 в лоб, 0 в борт, +1 в корму
  if (d < -0.45f && d > -0.82f && !s.bounced) {               // лоб под углом — рикошет
    float nx = cosf(t.a), ny = sinf(t.a), k = 2 * (s.vx * nx + s.vy * ny);
    s.vx -= k * nx; s.vy -= k * ny; s.x += s.vx * 0.06f; s.y += s.vy * 0.06f; s.bounced = true;
    tkSay("BOUNCE"); gsPlay(2, GS_PING); return;
  }
  float mul = d > 0.6f ? 1.8f : (d < -0.6f ? (t.type == 2 ? 0.45f : 0.7f) : 1.0f);
  t.hp -= (int)(s.dmg * mul);
  s.on = false;
  if (d > 0.6f) tkSay("REAR HIT");
  else if (fabsf(d) < 0.45f && random(0, 100) < 35) { t.track = 3; tkSay("TRACK OFF"); }
  tkSpawnFx(s.x, s.y, 12, C565(255, 170, 50), 70);
  gsPlay(2, GS_HIT);
  if (t.hp > 0) return;
  t.alive = false; t.wreck = true;
  tkSpawnFx(t.x, t.y, 40, C565(255, 120, 30), 90);
  for (int i = 0; i < 160; i++) tkStamp(t.x + random(-14, 15), t.y + random(-12, 13), C565(34, 30, 24));
  gsPlay(2, GS_BOOM);
  if (player) { tkEnd = 1.4f; return; }
  tankScore += 1 + t.type * (t.type == 2 ? 2 : 1);
  if (!tkCrate && random(0, 100) < 40) { tkCrate = true; tkCrateX = t.x; tkCrateY = t.y; }
}

static void tkStartWave() {
  static const int8_t W[5][TK_MAXE] = {{0,0,-1,-1},{0,1,0,-1},{1,1,0,-1},{1,0,1,0},{2,1,0,0}};
  for (int r = 0; r < TK_ROWS; r++) for (int c = 0; c < TK_COLS; c++) {
    char m = TK_MAPS[(tkWave - 1) % 3][r][c];
    tkMap[r][c] = m == 'B' ? 1 : (m == 'S' ? 3 : 0);
  }
  tkBuildGround();
  tkP.x = 24; tkP.y = TK_Y0 + TK_ROWS * TK_B / 2; tkP.a = tkP.ta = 0; tkP.v = tkP.reload = tkP.track = 0; tkP.wreck = false;
  tkCount = 0;
  for (int i = 0; i < TK_MAXE; i++) {
    int ty = W[tkWave - 1][i];
    if (ty < 0) break;
    tkE[tkCount++] = { (float)(SCREEN_WIDTH - 24), (float)(TK_Y0 + 24 + i * 36), PI, PI, 0, 1.5f + i * 0.4f, 0, 0, 0, TK_HP[ty], ty, true, false };
  }
  for (int i = 0; i < TK_SHELLS; i++) tkS[i].on = false;
  for (int i = 0; i < TK_FX; i++) tkF[i].life = 0;
  tkCrate = false; tkBanner = 2.2f; tkHold = 0; tkMsgT = 0;
}

void initTanks() {
  tankScore = 0; tankGameActive = true;
  tkP.hp = 100; tkP.alive = true; tkP.type = 1;
  tkWave = 1; tkEnd = 0; tkOkWas = false;
  tkStartWave();
  tkLast = millis();
}

static bool tkSees(float x0, float y0, float x1, float y1) {
  float dx = x1 - x0, dy = y1 - y0;
  int n = (int)(sqrtf(dx * dx + dy * dy) / 5) + 1;
  for (int i = 1; i < n; i++) if (tkCell(x0 + dx * i / n, y0 + dy * i / n)) return false;
  return true;
}

static void tkEnemy(TkTank& e, float dt) {
  float dx = tkP.x - e.x, dy = tkP.y - e.y, dist = sqrtf(dx * dx + dy * dy), to = atan2f(dy, dx);
  bool see = tkSees(e.x, e.y, tkP.x, tkP.y);
  float lead = see ? atan2f(dy + sinf(tkP.a) * tkP.v * dist / 210, dx + cosf(tkP.a) * tkP.v * dist / 210) : e.a;
  e.ta = tkTurn(e.ta, lead, TK_TURRET[e.type] * dt);
  e.dodge -= dt;
  float want = TK_SPD[e.type], head = to;
  if (see && dist < 150) {                                     // держит дистанцию и подставляет лоб под углом
    head = to + (e.type ? 0.6f : 1.3f);
    if (dist < 60) { head = to; want = -want; }
    else if (e.type == 2) want *= 0.4f;
  }
  if (e.dodge > 0) head = e.think;                            // объезд препятствия
  e.a = tkTurn(e.a, head, 1.8f * dt);
  if (!tkDrive(e, want, dt) && e.dodge <= 0) { e.dodge = 0.9f; e.think = e.a + (random(0, 2) ? 1.7f : -1.7f); }
  if (see && dist < 240 && fabsf(tkWrap(lead - e.ta)) < 0.12f) tkFire(e, false);
  else if (!see && tkCell(e.x + cosf(e.ta) * 24, e.y + sinf(e.ta) * 24) == 1 && random(0, 100) < 2) tkFire(e, false);
}

static void tkUpdate(float dt) {
  bool ok = digitalRead(PIN_BTN_OK) == LOW, l = digitalRead(PIN_BTN_LEFT) == LOW, r = digitalRead(PIN_BTN_RIGHT) == LOW;
  bool u = digitalRead(PIN_BTN_UP) == LOW, d = digitalRead(PIN_BTN_DOWN) == LOW;
  if (!tkP.alive) ok = l = r = u = d = false;
  float turn = (float)(r - l);
  tkHold = ok ? tkHold + dt : tkHold;
  if (ok && tkHold > 0.22f) {                                 // прицеливание: стоим, крутим башню
    tkP.ta += turn * 1.5f * dt;
    if (d) tkP.ta = tkTurn(tkP.ta, tkP.a, 3 * dt);
    tkDrive(tkP, 0, dt);
  } else {
    float da = turn * (tkP.track > 0 ? 0.8f : 2.4f) * dt;
    tkP.a = tkWrap(tkP.a + da); tkP.ta += da;
    tkDrive(tkP, u ? 52 : (d ? -30 : 0), dt);
  }
  if (!ok && tkOkWas) { tkFire(tkP, true); tkHold = 0; }
  tkOkWas = ok;
  tkTread += tkP.v * dt;

  int left = 0;
  for (int i = 0; i < tkCount; i++) {
    tkE[i].reload -= dt; tkE[i].track -= dt;
    if (tkE[i].alive) { left++; tkEnemy(tkE[i], dt); }
    else if (random(0, 100) < 8) tkSpawnFx(tkE[i].x, tkE[i].y, 1, C565(80, 78, 74), 16);   // дым от остова
  }
  tkP.reload -= dt; tkP.track -= dt;

  for (int i = 0; i < TK_SHELLS; i++) {
    TkShell& s = tkS[i];
    for (int step = 0; step < 3 && s.on; step++) {            // мелкие шаги, чтобы не проскочить цель
      float px = s.x;
      s.x += s.vx * dt / 3; s.y += s.vy * dt / 3;
      if (s.x < 0 || s.x > SCREEN_WIDTH - 1 || s.y < TK_Y0 || s.y > SCREEN_HEIGHT - 1) { s.on = false; break; }
      int m = tkCell(s.x, s.y);
      if (m) {
        if (m == 3 && !s.bounced) {                           // один отскок от бетона
          if ((int)px / TK_B != (int)s.x / TK_B) s.vx = -s.vx; else s.vy = -s.vy;
          s.bounced = true; s.x += s.vx * dt / 3; s.y += s.vy * dt / 3; gsPlay(2, GS_PING);
        } else {
          if (m < 3) { uint8_t& cell = tkMap[((int)s.y - TK_Y0) / TK_B][(int)s.x / TK_B]; cell = cell == 1 ? 2 : 0; }
          tkSpawnFx(s.x, s.y, 10, C565(190, 110, 70), 50); s.on = false;
        }
        continue;
      }
      for (int k = -1; k < tkCount && s.on; k++) {
        TkTank& t = k < 0 ? tkP : tkE[k];
        if (!t.alive && !t.wreck) continue;
        if (k < 0 && s.mine && !s.bounced) continue;
        if ((t.x - s.x) * (t.x - s.x) + (t.y - s.y) * (t.y - s.y) > 104) continue;
        if (t.wreck) s.on = false; else tkHit(t, s, k < 0);
      }
    }
  }
  if (tkCrate && fabsf(tkCrateX - tkP.x) < 14 && fabsf(tkCrateY - tkP.y) < 14) {
    tkCrate = false; tkP.hp = (tkP.hp > 70) ? 100 : tkP.hp + 30; tkP.track = 0; tkSay("REPAIR"); sfxTone(1100, 80);
  }
  if (!left && tkEnd <= 0 && tkP.alive) tkEnd = 1.4f;
}

static void tkQuad(float x, float y, float a, float f0, float f1, float s0, float s1, uint16_t col) {
  float c = cosf(a), s = sinf(a);
  int px[4], py[4];
  const float f[4] = {f0, f1, f1, f0}, w[4] = {s0, s0, s1, s1};
  for (int i = 0; i < 4; i++) { px[i] = lroundf(x + f[i] * c - w[i] * s); py[i] = lroundf(y + f[i] * s + w[i] * c); }
  display.fillTriangle(px[0], py[0], px[1], py[1], px[2], py[2], col);
  display.fillTriangle(px[0], py[0], px[2], py[2], px[3], py[3], col);
}

static void tkDrawTank(const TkTank& t, uint16_t body, uint16_t top, float sz) {
  const uint16_t tread = C565(36, 34, 30);
  tkQuad(t.x + 3, t.y + 3, t.a, -5 * sz, 5 * sz, -4 * sz, 4 * sz, C565(36, 42, 24));          // тень
  tkQuad(t.x, t.y, t.a, -6 * sz, 5.5f * sz, -4.5f * sz, -2 * sz, tread);
  tkQuad(t.x, t.y, t.a, -6 * sz, 5.5f * sz, 2 * sz, 4.5f * sz, tread);
  tkQuad(t.x, t.y, t.a, -5 * sz, 4 * sz, -2.5f * sz, 2.5f * sz, body);
  tkQuad(t.x, t.y, t.a, 3 * sz, 5 * sz, -2 * sz, 2 * sz, top);                                // лобовой лист
  float ta = t.wreck ? t.ta + 0.7f : t.ta, c = cosf(ta), s = sinf(ta);
  for (int d = -1; d <= 1; d++)                                                               // ствол толщиной 3 px
    display.drawLine(t.x + (d ? -s * d : 0), t.y + (d ? c * d : 0), t.x + c * 8 * sz + (d ? -s * d : 0), t.y + s * 8 * sz + (d ? c * d : 0), tread);
  display.fillCircle(lroundf(t.x), lroundf(t.y), (int)(3 * sz), top);
  display.fillCircle(lroundf(t.x - c * sz), lroundf(t.y - s * sz), (int)sz, body);            // люк
}

static void tkDraw() {
  uiRefreshPalette();
  if (tkBg) memcpy(display.getBuffer(), tkBg, SCREEN_WIDTH * SCREEN_HEIGHT * 2);
  else display.fillRect(0, TK_Y0, SCREEN_WIDTH, SCREEN_HEIGHT - TK_Y0, C565(72, 94, 44));

  for (int r = 0; r < TK_ROWS; r++) for (int c = 0; c < TK_COLS; c++) {
    int m = tkMap[r][c], x = c * TK_B, y = TK_Y0 + r * TK_B;
    if (!m) continue;
    if (m == 3) {                                             // бетон
      display.fillRect(x, y, TK_B, TK_B, C565(132, 134, 128));
      display.drawFastHLine(x, y, TK_B, C565(188, 190, 180)); display.drawFastVLine(x, y, TK_B, C565(168, 170, 160));
      display.drawFastHLine(x, y + TK_B - 1, TK_B, C565(70, 72, 68)); display.drawFastVLine(x + TK_B - 1, y, TK_B, C565(86, 88, 84));
      display.fillRect(x + 3, y + 3, 2, 2, C565(80, 82, 78)); display.fillRect(x + TK_B - 5, y + TK_B - 5, 2, 2, C565(80, 82, 78));
    } else {                                                  // кирпич
      display.fillRect(x, y, TK_B, TK_B, C565(160, 76, 48));
      for (int k = 4; k < TK_B; k += 4) display.drawFastHLine(x, y + k, TK_B, C565(186, 160, 130));
      for (int row = 0; row < 4; row++) {
        int off = (row & 1) ? 4 : 0;
        for (int vx = off + 4; vx < TK_B; vx += 8) display.drawFastVLine(x + vx, y + row * 4, 4, C565(186, 160, 130));
      }
      if (m == 2) { display.fillRect(x + 8, y, 8, 6, C565(60, 44, 30)); display.drawLine(x, y + 15, x + 12, y + 3, C565(50, 30, 20)); display.drawLine(x, y + 14, x + 11, y + 3, C565(50, 30, 20)); }
    }
  }
  if (tkCrate) {
    display.fillRect(tkCrateX - 7, tkCrateY - 7, 15, 15, C565(220, 220, 200));
    display.drawRect(tkCrateX - 7, tkCrateY - 7, 15, 15, C565(150, 150, 130));
    display.fillRect(tkCrateX - 5, tkCrateY - 1, 11, 3, C565(200, 30, 30)); display.fillRect(tkCrateX - 1, tkCrateY - 5, 3, 11, C565(200, 30, 30));
  }
  for (int i = 0; i < tkCount; i++) {
    const TkTank& e = tkE[i];
    uint16_t body = e.wreck ? C565(48, 42, 36) : (e.type == 0 ? C565(176, 156, 100) : (e.type == 1 ? C565(138, 132, 128) : C565(104, 100, 110)));
    uint16_t top  = e.wreck ? C565(70, 60, 48) : (e.type == 0 ? C565(212, 192, 136) : (e.type == 1 ? C565(178, 172, 164) : C565(150, 144, 158)));
    tkDrawTank(e, body, top, e.type == 2 ? 2.4f : 2.0f);
    if (e.alive) display.fillRect(e.x - 10, e.y - 17, e.hp * 20 / TK_HP[e.type] + 1, 3, C565(230, 60, 50));
  }
  tkDrawTank(tkP, tkP.alive ? C565(72, 112, 52) : C565(48, 42, 36), tkP.alive ? C565(128, 168, 80) : C565(70, 60, 48), 2.0f);

  if (tkOkWas && tkHold > 0.22f)                              // линия прицела до первого препятствия
    for (int k = 24; k < 260; k += 8) {
      float x = tkP.x + cosf(tkP.ta) * k, y = tkP.y + sinf(tkP.ta) * k;
      if (x < 0 || x > SCREEN_WIDTH - 1 || y < TK_Y0 || y > SCREEN_HEIGHT - 1 || tkCell(x, y)) break;
      display.fillRect(x, y, 2, 2, C565(255, 240, 120));
    }
  for (int i = 0; i < TK_SHELLS; i++) if (tkS[i].on) {
    display.drawLine(tkS[i].x, tkS[i].y, tkS[i].x - tkS[i].vx * 0.035f, tkS[i].y - tkS[i].vy * 0.035f, C565(255, 160, 40));
    display.fillRect(tkS[i].x - 1, tkS[i].y - 1, 4, 4, C565(255, 250, 190));
  }
  for (int i = 0; i < TK_FX; i++) if (tkF[i].life > 0 && tkF[i].y >= TK_Y0)
    display.fillRect(tkF[i].x, tkF[i].y, tkF[i].life > 0.35f ? 3 : 2, tkF[i].life > 0.35f ? 3 : 2, tkF[i].col);

  display.fillRect(0, 0, UI_W, TK_Y0 - 2, uiT.panel);
  display.drawFastHLine(0, TK_Y0 - 2, UI_W, uiT.accent);
  char b[32];
  snprintf(b, sizeof(b), "%d  W%d/5", tankScore, tkWave);
  uiText(UI_PAD, 4, b, uiT.fg);
  uiText(130, 4, "HP", uiT.accent2);
  uiBar(148, 4, 80, 8, fmaxf(0, tkP.hp / 100.0f), tkP.hp > 35 ? uiT.accent : uiP.bad, uiT.panelHi);
  float load = 1 - fmaxf(0, tkP.reload) / TK_LOAD;
  uiText(240, 4, load >= 1 ? "RDY" : "...", load >= 1 ? uiT.accent : uiT.accent2);
  uiBar(266, 4, 46, 8, load, C565(255, 190, 60), uiT.panelHi);

  if (tkMsgT > 0) uiTextC(UI_W / 2, TK_Y0 + 4, tkMsg, C565(255, 245, 160));
  if (tkBanner > 0) {
    uiCard(60, 40, 200, 90, true, uiP.warn);
    snprintf(b, sizeof(b), trs("WAVE %d/5"), tkWave);
    uiText2C(UI_W / 2, 52, b, uiP.warn);
    uiTextC(UI_W / 2, 84, "OK: FIRE", uiP.fg);
    uiTextC(UI_W / 2, 100, "HOLD OK: AIM", uiP.fg);
  }
  display.display();
}

void runTanks() {
  if (gamePaused) { drawPauseScreen(); tkLast = millis(); return; }
  if (!tankGameActive) return;
  uint32_t now = millis();
  float dt = fminf(0.05f, (now - tkLast) / 1000.0f);
  tkLast = now;

  if (tkBanner > 0) {
    tkBanner -= dt;
    tkOkWas = false; tkHold = 0;
  } else {
    tkUpdate(dt);
    if (tkP.alive) gsEngine(true, fabsf(tkP.v) / 55.0f, 0);
    tkMsgT -= dt;
    for (int i = 0; i < TK_FX; i++) if (tkF[i].life > 0) { tkF[i].life -= dt; tkF[i].x += tkF[i].vx * dt; tkF[i].y += tkF[i].vy * dt; }
    if (tkEnd > 0) {
      tkEnd -= dt;
      if (tkEnd <= 0) {
        if (!tkP.alive || tkWave >= 5) {
          if (tkP.alive) tankScore += tkP.hp / 10;            // бонус за уцелевшую броню
          gameOver("TANKS", tankScore, EE_TANKS, highTanks);
          return;
        }
        tkWave++;
        tkP.hp = (tkP.hp > 75) ? 100 : tkP.hp + 25;
        tkStartWave();
      }
    }
  }
  tkDraw();
}
