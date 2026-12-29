// ============================================================================
//  rubik.h — кубик Рубика 3x3 с анимацией. Крутятся все 9 слоёв и весь кубик.
//  Режимы (короткое ОК): СЛОИ   — стрелки: курсор, ОК+стрелки: ряд/столбец
//                        ПЕРЕД  — <>: передняя, ^v: задняя, ОК+<>: средний слой
//                        ОБЗОР  — стрелки: весь кубик, ОК+<>: наклон
//  ОК+НАЗАД — отмена хода. Держать ОК — меню. НАЗАД — выход.
// ============================================================================
#pragma once

struct RbSt { int8_t p[3], n[3], c; };          // позиция, нормаль, цвет наклейки
static RbSt rb[54];
// грани: 0 F, 1 R, 2 U, 3 L, 4 D, 5 B — нормаль, «вправо», «вверх»
static const int8_t RB_N[6][3] = {{0,0,1},{1,0,0},{0,1,0},{-1,0,0},{0,-1,0},{0,0,-1}};
static const int8_t RB_R[6][3] = {{1,0,0},{0,0,-1},{1,0,0},{0,0,1},{1,0,0},{-1,0,0}};
static const int8_t RB_U[6][3] = {{0,1,0},{0,1,0},{0,0,-1},{0,1,0},{0,0,1},{0,1,0}};

static bool     rbLoaded = false;
static int      rbMode = 0, rbCx = 0, rbCy = 0, rbMoves = 0, rbScr = 0, rbMenu = -1;
static bool     rbRun = false;
static uint32_t rbStart = 0, rbTime = 0;

static int rbDot(const int8_t* a, const int8_t* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void rbReset() {
  int k = 0;
  for (int f = 0; f < 6; f++)
    for (int y = -1; y <= 1; y++)
      for (int x = -1; x <= 1; x++, k++) {
        for (int a = 0; a < 3; a++) { rb[k].n[a] = RB_N[f][a]; rb[k].p[a] = RB_N[f][a] + x * RB_R[f][a] + y * RB_U[f][a]; }
        rb[k].c = f;
      }
}

// ---------- ход: ось 0=X 1=Y 2=Z, слой -1/0/1 или весь кубик ----------
const int8_t RB_WHOLE = 2;
struct RbMv { int8_t axis, layer, dir; };     // dir=+1 по часовой, если смотреть с + конца оси
static void rbRot(int8_t* v, int axis, int dir) {   // поворот на 90°
  const int i = (axis + 1) % 3, j = (axis + 2) % 3;
  const int8_t a = v[i], b = v[j];
  v[i] = dir * b; v[j] = -dir * a;
}
static void rbApply(const RbMv& m) {
  for (auto& s : rb)
    if (m.layer == RB_WHOLE || s.p[m.axis] == m.layer) { rbRot(s.p, m.axis, m.dir); rbRot(s.n, m.axis, m.dir); }
}
static bool rbSolved() {
  for (auto& a : rb)
    for (auto& b : rb)
      if (a.c != b.c && rbDot(a.n, b.n) == 1) return false;
  return true;
}

static void rbSave() {
  Preferences pr;
  if (!pr.begin("rubik", false)) return;
  pr.putBytes("cube", rb, sizeof(rb));
  pr.end();
}
static void rbLoad() {
  rbReset();
  Preferences pr;
  if (pr.begin("rubik", true)) {
    if (pr.getBytesLength("cube") == sizeof(rb)) pr.getBytes("cube", rb, sizeof(rb));
    pr.end();
  }
  rbLoaded = true;
}

static uint16_t rbColor(int c) {
  switch (c) {
    case 0: return uiRGB(0, 170, 80);    case 1: return uiRGB(220, 30, 40);
    case 2: return uiRGB(245, 245, 245); case 3: return uiRGB(255, 130, 0);
    case 4: return uiRGB(255, 215, 0);   default: return uiRGB(20, 90, 220);
  }
}

// ---------- очередь, анимация, отмена ----------
static RbMv     rbCur, rbNext, rbHist[200];
static bool     rbAnim = false, rbHasNext = false, rbNextUndo = false, rbCurUndo = false, rbCurScr = false;
static int      rbHistN = 0;
static uint32_t rbAnimAt = 0, rbAnimLen = 140;

static void rbStartAnim(const RbMv& m, bool undo, bool scr, uint32_t now) {
  rbCur = m; rbCurUndo = undo; rbCurScr = scr;
  rbAnim = true; rbAnimAt = now; rbAnimLen = scr ? 60 : 140;
}
static void rbPush(const RbMv& m, uint32_t now) {      // ход игрока
  if (!rbAnim) rbStartAnim(m, false, false, now);
  else { rbNext = m; rbNextUndo = false; rbHasNext = true; }
}
static void rbUndo(uint32_t now) {
  if (rbAnim || rbHistN == 0) return;
  RbMv m = rbHist[--rbHistN];
  m.dir = -m.dir;
  rbStartAnim(m, true, false, now);
}
static void rbFinish(uint32_t now) {
  const bool was = rbSolved();
  rbApply(rbCur);
  rbAnim = false;
  if (rbCurScr) return;
  const bool counts = rbCur.layer != RB_WHOLE;
  if (rbCurUndo) { if (counts && rbMoves > 0) rbMoves--; }
  else {
    if (rbHistN == 200) { memmove(rbHist, rbHist + 1, sizeof(RbMv) * 199); rbHistN--; }
    rbHist[rbHistN++] = rbCur;
    if (counts) {
      if (!rbRun && !was && rbMoves == 0) { rbRun = true; rbStart = now; }
      rbMoves++;
    }
  }
  if (rbRun && rbSolved()) { rbRun = false; rbTime = now - rbStart; rbSave(); }
}
static void rbClearGame() { rbMoves = 0; rbTime = 0; rbRun = false; rbHistN = 0; rbHasNext = false; }
// ---------- отрисовка ----------
static void rbView3(const float* v, float* o) {        // камера: спереди-сверху-справа
  const float x = v[0] * 0.866f - v[2] * 0.5f, z = v[0] * 0.5f + v[2] * 0.866f;
  o[0] = x;
  o[1] = v[1] * 0.883f - z * 0.469f;
  o[2] = v[1] * 0.469f + z * 0.883f;
}
static void rbSpin(float* v, int axis, float c, float s) {
  const int i = (axis + 1) % 3, j = (axis + 2) % 3;
  const float a = v[i], b = v[j];
  v[i] = a * c + s * b; v[j] = -s * a + b * c;
}
// прямоугольник на плоскости v[k]=pos, по двум другим осям [lo..hi]
static void rbQuad(int k, float pos, float lo1, float hi1, float lo2, float hi2,
                   uint16_t col, bool spin, float c, float s, bool outline = false) {
  const int i = (k + 1) % 3, j = (k + 2) % 3;
  int X[4], Y[4];
  for (int q = 0; q < 4; q++) {
    float v[3], o[3];
    v[k] = pos; v[i] = (q == 1 || q == 2) ? hi1 : lo1; v[j] = q >= 2 ? hi2 : lo2;
    if (spin) rbSpin(v, rbCur.axis, c, s);
    rbView3(v, o);
    X[q] = 85 + (int)lroundf(o[0] * 27);
    Y[q] = 86 - (int)lroundf(o[1] * 27);
  }
  if (outline) {
    for (int q = 0; q < 4; q++) display.drawLine(X[q], Y[q], X[(q + 1) % 4], Y[(q + 1) % 4], col);
  } else {
    display.fillTriangle(X[0], Y[0], X[1], Y[1], X[2], Y[2], col);
    display.fillTriangle(X[0], Y[0], X[2], Y[2], X[3], Y[3], col);
  }
}
static bool rbFacing(int k, int sign, bool spin, float c, float s) {
  float v[3] = {0, 0, 0}, o[3];
  v[k] = sign;
  if (spin) rbSpin(v, rbCur.axis, c, s);
  rbView3(v, o);
  return o[2] > 0.01f;
}
static void rbDrawCube(uint32_t now) {
  const int ax = rbAnim ? rbCur.axis : 1;
  float c = 1, s = 0;
  if (rbAnim) {
    float t = (float)(now - rbAnimAt) / rbAnimLen;
    if (t > 1) t = 1;
    const float ang = t * 1.5708f * rbCur.dir;
    c = cosf(ang); s = sinf(ang);
  }
  float e[3] = {0, 0, 0}, o[3];
  e[ax] = 1; rbView3(e, o);
  for (int n = 0; n < 3; n++) {                        // три слоя, от дальнего к ближнему
    const int l = o[2] > 0 ? n - 1 : 1 - n;
    const bool spin = rbAnim && (rbCur.layer == RB_WHOLE || rbCur.layer == l);
    for (int k = 0; k < 3; k++)                        // чёрное тело слоя
      for (int sg = -1; sg <= 1; sg += 2) {
        if (!rbFacing(k, sg, spin, c, s)) continue;
        float lo[3] = {-1.5f, -1.5f, -1.5f}, hi[3] = {1.5f, 1.5f, 1.5f};
        lo[ax] = l - 0.5f; hi[ax] = l + 0.5f;
        const int i = (k + 1) % 3, j = (k + 2) % 3;
        rbQuad(k, sg > 0 ? hi[k] : lo[k], lo[i], hi[i], lo[j], hi[j], 0x0000, spin, c, s);
      }
    for (auto& st : rb) {                              // наклейки слоя
      if (st.p[ax] != l) continue;
      const int k = st.n[0] ? 0 : st.n[1] ? 1 : 2;
      if (!rbFacing(k, st.n[k], spin, c, s)) continue;
      const int i = (k + 1) % 3, j = (k + 2) % 3;
      rbQuad(k, st.p[k] + 0.51f * st.n[k], st.p[i] - 0.43f, st.p[i] + 0.43f,
             st.p[j] - 0.43f, st.p[j] + 0.43f, rbColor(st.c), spin, c, s);
    }
  }
  if (rbMode == 0 && !rbAnim) {                        // курсор на передней грани
    const float x = rbCx, y = rbCy;
    rbQuad(2, 1.52f, x - 0.40f, x + 0.40f, y - 0.40f, y + 0.40f, 0x0000, false, 1, 0, true);
    rbQuad(2, 1.52f, x - 0.32f, x + 0.32f, y - 0.32f, y + 0.32f, 0xFFFF, false, 1, 0, true);
    rbQuad(2, 1.52f, x - 0.25f, x + 0.25f, y - 0.25f, y + 0.25f, 0x0000, false, 1, 0, true);
  }
}

static void rbDraw(uint32_t now) {
  uiClear();
  uiHeader(trL("КУБИК РУБИКА", "RUBIK'S CUBE"), uiP.accent);
  rbDrawCube(now);
  // развёртка
  static const int8_t col[6] = {1, 2, 1, 0, 1, 3}, row[6] = {1, 1, 0, 1, 2, 1};
  for (auto& s : rb) {
    int f = 0;
    while (rbDot(s.n, RB_N[f]) != 1) f++;
    display.fillRect(178 + col[f] * 33 + (rbDot(s.p, RB_R[f]) + 1) * 10,
                     28 + row[f] * 33 + (1 - rbDot(s.p, RB_U[f])) * 10, 9, 9, rbColor(s.c));
  }
  if (rbMode == 0) display.drawRect(210 + (rbCx + 1) * 10, 60 + (1 - rbCy) * 10, 11, 11, uiP.accent);

  char b[48];
  const uint32_t t = (rbRun ? now - rbStart : rbTime) / 1000;
  snprintf(b, sizeof(b), "%s %d  %u:%02u", trL("Ходы", "Moves"), rbMoves, (unsigned)(t / 60), (unsigned)(t % 60));
  uiText(176, 130, b, uiP.fg);
  if (rbSolved() && !rbAnim) uiText(176, 141, trL("СОБРАН!", "SOLVED!"), uiP.ok);
  else uiText(176, 141, rbMode == 0 ? trL("СЛОИ", "LAYERS") : rbMode == 1 ? trL("ПЕРЕД/ЗАД", "FRONT/BACK") : trL("ОБЗОР", "VIEW"), uiP.accent);

  if (rbMenu >= 0) {
    static const char* const ru[4] = {"Продолжить", "Отменить ход", "Перемешать", "Собрать заново"};
    static const char* const en[4] = {"Continue", "Undo move", "Scramble", "Reset cube"};
    display.fillRect(80, 40, 160, 82, uiP.panel);
    display.drawRect(80, 40, 160, 82, uiP.accent);
    for (int i = 0; i < 4; i++) uiText(92, 50 + i * 18, trL(ru[i], en[i]), i == rbMenu ? uiP.accent : uiP.fg);
    uiText(84, 50 + rbMenu * 18, ">", uiP.accent);
    uiFooter(trL("^v:ВЫБОР  ОК:ДА  НАЗАД:ЗАКРЫТЬ", "^v:SELECT  OK:YES  BACK:CLOSE"));
  } else if (rbMode == 0) uiFooter(trL("ОК+СТРЕЛКИ:КРУТИТЬ  ОК:РЕЖИМ  ДЕРЖАТЬ:МЕНЮ", "OK+ARROWS:TURN  OK:MODE  HOLD:MENU"));
  else if (rbMode == 1) uiFooter(trL("<>:ПЕРЕД ^v:ЗАД ОК+<>:СЕРЕДИНА ОК:РЕЖИМ", "<>:FRONT ^v:BACK OK+<>:MIDDLE OK:MODE"));
  else uiFooter(trL("СТРЕЛКИ:ВЕСЬ КУБ ОК+<>:НАКЛОН ОК:РЕЖИМ", "ARROWS:CUBE OK+<>:ROLL OK:MODE"));
  display.display();
}

// ---------- управление ----------
void runRubik() {
  static uint32_t last = 0, okAt = 0;
  static uint8_t prev = 0xFF;
  static bool okUsed = true;
  const uint32_t now = millis();
  if (now - last > 500) {                               // только что вошли
    prev = 0xFF; okUsed = true; rbMenu = -1;
    if (rbAnim) rbFinish(now);
  }
  last = now;
  if (!rbLoaded) rbLoad();
  const uint8_t held = petKeys(), hit = held & ~prev, rel = prev == 0xFF ? 0 : prev & ~held;
  prev = held;
  if (held) lastButtonPress = now;
  uiRefreshPalette();

  if (rbAnim && now - rbAnimAt >= rbAnimLen) {
    rbFinish(now);
    if (rbHasNext) { rbHasNext = false; rbStartAnim(rbNext, rbNextUndo, false, now); }
  }

  const bool ok = held & PB_OK;
  if (hit & PB_BK) {
    if (rbMenu >= 0) rbMenu = -1;
    else if (ok) { okUsed = true; if (rbScr == 0) rbUndo(now); }
    else {
      if (rbAnim) rbFinish(now);
      rbHasNext = false; rbScr = 0; rbSave(); changeState(FUN_MENU); lastButtonPress = now; return;
    }
  }

  if (rbMenu >= 0) {
    if (hit & PB_UP) rbMenu = (rbMenu + 3) % 4;
    if (hit & PB_DN) rbMenu = (rbMenu + 1) % 4;
    if (hit & PB_OK) {
      const int m = rbMenu;
      rbMenu = -1; okUsed = true;
      if (m == 1) rbUndo(now);
      if (m == 2) { rbClearGame(); rbScr = 25; }
      if (m == 3) { rbClearGame(); rbAnim = false; rbReset(); rbSave(); }
    }
  } else if (rbScr > 0) {                               // разборка с анимацией
    if (!rbAnim) {
      static int prevAx = -1;
      int a;
      do a = random(3); while (a == prevAx);
      prevAx = a;
      RbMv m = {(int8_t)a, (int8_t)(random(2) ? 1 : -1), (int8_t)(random(2) ? 1 : -1)};
      rbStartAnim(m, false, true, now);
      rbScr--;
    }
  } else {
    if (hit & PB_OK) { okAt = now; okUsed = false; }
    const bool lf = hit & PB_LF, rt = hit & PB_RT, up = hit & PB_UP, dn = hit & PB_DN;
    const bool arrow = lf || rt || up || dn;
    const int8_t h = rt ? -1 : 1, v = up ? 1 : -1;      // направление по горизонтали и вертикали
    if (ok && arrow) okUsed = true;
    if (arrow) {
      if (rbMode == 0) {
        if (!ok) {
          if (lf && rbCx > -1) rbCx--;
          if (rt && rbCx < 1) rbCx++;
          if (up && rbCy < 1) rbCy++;
          if (dn && rbCy > -1) rbCy--;
        } else if (lf || rt) rbPush({1, (int8_t)rbCy, h}, now);   // ряд
        else rbPush({0, (int8_t)rbCx, v}, now);                   // столбец
      } else if (rbMode == 1) {
        if (lf || rt) rbPush({2, (int8_t)(ok ? 0 : 1), (int8_t)-h}, now);
        else if (!ok) rbPush({2, -1, v}, now);
      } else {
        if (lf || rt) rbPush({(int8_t)(ok ? 2 : 1), RB_WHOLE, (int8_t)(ok ? -h : h)}, now);
        else rbPush({0, RB_WHOLE, v}, now);
      }
    }
    if (!okUsed && ok && now - okAt > 700) { okUsed = true; rbMenu = 0; }
    if (!okUsed && (rel & PB_OK)) { okUsed = true; rbMode = (rbMode + 1) % 3; }
  }
  rbDraw(now);
}
