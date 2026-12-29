#ifndef _snl_iconvec_h
#define _snl_iconvec_h
// ============================================================================
//  iconvec.h — цветные иконки меню в стиле значков приложений телефона.
//  Каждая иконка — цветная скруглённая плитка с вертикальным градиентом, глянцевым бликом и белым «глифом» с мягкой тенью.
//  Рисуются векторно и со СГЛАЖИВАНИЕМ краёв (расстояния до фигур, а не ступеньки пикселей), прямо в нужном размере.
//  Готовая иконка кэшируется в PSRAM (id + размер), поэтому меню не тормозит.
//  Глифы описаны примитивами в условной сетке 48x48: iC (круг), iR (скруглённый прямоугольник), iQ (прямоугольник),
//  iT (треугольник), iL (линия-капсула), iO (кольцо), iA (дуга).
// ============================================================================
#define IV(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define IV_WHITE  IV(255, 255, 255)
#define IV_SOFT   IV(228, 234, 248)
#define IV_GRAY   IV(150, 158, 178)
#define IV_DARK   IV(30, 34, 52)
#define IV_RED    IV(240, 62, 62)
#define IV_ORANGE IV(255, 150, 40)
#define IV_YELLOW IV(255, 214, 64)
#define IV_GREEN  IV(70, 206, 104)
#define IV_LGREEN IV(170, 240, 130)
#define IV_TEAL   IV(40, 196, 190)
#define IV_CYAN   IV(90, 216, 255)
#define IV_BLUE   IV(72, 140, 255)
#define IV_PURPLE IV(168, 100, 240)
#define IV_PINK   IV(255, 120, 180)
#define IV_BROWN  IV(150, 98, 52)
#define IV_SKIN   IV(255, 214, 168)

enum IconVec { IV_NONE = -1, IV_GAMES, IV_SETTINGS, IV_PET, IV_UTILS, IV_ENT, IV_STOPWATCH, IV_FLASH, IV_LED, IV_CALC, IV_RANDOM, IV_CMD,
  IV_SOUNDPAD, IV_MP3, IV_SNAKE, IV_PONG, IV_RACER, IV_DINO, IV_APPLE, IV_FLAPPY, IV_ARKANOID, IV_TANKS, IV_RECORDS, IV_THEME, IV_CODE,
  IV_PASSWORD, IV_ABOUT, IV_MUSICON, IV_MUSICOFF, IV_BOOTSPEED, IV_OTHERS, IV_TETRIS, IV_PAINT, IV_BRIGHT, IV_PACMAN, IV_SAVER, IV_MENUSTYLE,
  IV_CUSTOM, IV_LANG, IV_FREERIDE, IV_JOY, IV_SDGAMES, IV_RADIO, IV_TOWER, IV_MARIO, IV_INTERFACE, IV_VOLUME, IV_WEATHER, IV_WEB, IV_FILES,
  IV_FIRMWARE, IV_CLOCK, IV_WIFI, IV_DOOM, IV_BOOTLOGO, IV_NES, IV_USBDISK, IV_NOTEPAD, IV_WALL, IV_ALARM, IV_RUBIK, IV_COUNT };

// ---------------------------------------------------------------- запись фигур
struct IvShape { uint8_t type; float a, b, c, d, e, f; uint16_t col; };
enum { IVS_CIRCLE, IVS_RRECT, IVS_TRI, IVS_CAPS, IVS_RING, IVS_ARC };
#define IV_MAXSHAPES 96
static IvShape ivSh[IV_MAXSHAPES]; static int ivN = 0;
static uint16_t ivT1 = 0, ivT2 = 0;                        // цвета плитки (верх / низ)
static inline void ivAdd(uint8_t t, float a, float b, float c, float d, float e, float f, uint16_t col) {
  if (ivN < IV_MAXSHAPES) ivSh[ivN++] = IvShape{t, a, b, c, d, e, f, col};
}
static void iC(float x, float y, float r, uint16_t c) { ivAdd(IVS_CIRCLE, x, y, r, 0, 0, 0, c); }
static void iR(float x, float y, float w, float h, float r, uint16_t c) { ivAdd(IVS_RRECT, x + w / 2, y + h / 2, w / 2, h / 2, r, 0, c); }
static void iQ(float x, float y, float w, float h, uint16_t c) { iR(x, y, w, h, 0, c); }
static void iT(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) { ivAdd(IVS_TRI, x0, y0, x1, y1, x2, y2, c); }
static void iL(float x0, float y0, float x1, float y1, float t, uint16_t c) { ivAdd(IVS_CAPS, x0, y0, x1, y1, t / 2, 0, c); }
static void iO(float x, float y, float r, float t, uint16_t c) { ivAdd(IVS_RING, x, y, r, t / 2, 0, 0, c); }
static void iA(float x, float y, float r, float t, int a0, int a1, uint16_t c) { ivAdd(IVS_ARC, x, y, r, t / 2, a0 * 0.017453f, a1 * 0.017453f, c); }
static void iP(float cx, float cy, float r0, float r1, float a, float t, uint16_t c) {
  iL(cx + cosf(a) * r0, cy + sinf(a) * r0, cx + cosf(a) * r1, cy + sinf(a) * r1, t, c);
}

// ---------------------------------------------------------------- расстояния до фигур (в пикселях), < 0 — внутри
static inline float ivClamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static float ivSegDist(float px, float py, float ax, float ay, float bx, float by) {
  float vx = bx - ax, vy = by - ay, wx = px - ax, wy = py - ay;
  float l2 = vx * vx + vy * vy;
  float t = l2 > 1e-6f ? ivClamp01((wx * vx + wy * vy) / l2) : 0;
  float dx = wx - vx * t, dy = wy - vy * t;
  return sqrtf(dx * dx + dy * dy);
}
static float ivDist(const IvShape& s, float px, float py, float k) {     // k — множитель сетки 48 -> пиксели
  switch (s.type) {
    case IVS_CIRCLE: { float dx = px - s.a, dy = py - s.b; return sqrtf(dx * dx + dy * dy) - s.c; }
    case IVS_RRECT: {
      float qx = fabsf(px - s.a) - (s.c - s.e), qy = fabsf(py - s.b) - (s.d - s.e);
      float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
      float inner = qx > qy ? qx : qy; if (inner > 0) inner = 0;
      return sqrtf(ox * ox + oy * oy) + inner - s.e;
    }
    case IVS_CAPS: return ivSegDist(px, py, s.a, s.b, s.c, s.d) - s.e;
    case IVS_RING: { float dx = px - s.a, dy = py - s.b; return fabsf(sqrtf(dx * dx + dy * dy) - s.c) - s.d; }
    case IVS_ARC: {
      float dx = px - s.a, dy = py - s.b, an = atan2f(dy, dx);
      float a0 = s.e, a1 = s.f;
      while (an < a0 - 3.14159f) an += 6.28318f;
      while (an > a0 + 3.14159f) an -= 6.28318f;
      if (an >= a0 && an <= a1) return fabsf(sqrtf(dx * dx + dy * dy) - s.c) - s.d;
      float ex0 = s.a + cosf(a0) * s.c, ey0 = s.b + sinf(a0) * s.c, ex1 = s.a + cosf(a1) * s.c, ey1 = s.b + sinf(a1) * s.c;
      float d0 = sqrtf((px - ex0) * (px - ex0) + (py - ey0) * (py - ey0)), d1 = sqrtf((px - ex1) * (px - ex1) + (py - ey1) * (py - ey1));
      return (d0 < d1 ? d0 : d1) - s.d;
    }
    case IVS_TRI: {
      float ax = s.a, ay = s.b, bx = s.c, by = s.d, cx = s.e, cy = s.f;
      float e0x = bx - ax, e0y = by - ay, e1x = cx - bx, e1y = cy - by, e2x = ax - cx, e2y = ay - cy;
      float v0x = px - ax, v0y = py - ay, v1x = px - bx, v1y = py - by, v2x = px - cx, v2y = py - cy;
      float t0 = ivClamp01((v0x * e0x + v0y * e0y) / (e0x * e0x + e0y * e0y + 1e-6f));
      float t1 = ivClamp01((v1x * e1x + v1y * e1y) / (e1x * e1x + e1y * e1y + 1e-6f));
      float t2 = ivClamp01((v2x * e2x + v2y * e2y) / (e2x * e2x + e2y * e2y + 1e-6f));
      float q0x = v0x - e0x * t0, q0y = v0y - e0y * t0, q1x = v1x - e1x * t1, q1y = v1y - e1y * t1, q2x = v2x - e2x * t2, q2y = v2y - e2y * t2;
      float sg = (e0x * e2y - e0y * e2x) < 0 ? -1.0f : 1.0f;
      float dA = q0x * q0x + q0y * q0y, dB = q1x * q1x + q1y * q1y, dC = q2x * q2x + q2y * q2y;
      float sA = sg * (v0x * e0y - v0y * e0x), sB = sg * (v1x * e1y - v1y * e1x), sC = sg * (v2x * e2y - v2y * e2x);
      float dm = dA < dB ? dA : dB; if (dC < dm) dm = dC;
      float sm = sA < sB ? sA : sB; if (sC < sm) sm = sC;
      return -sqrtf(dm) * (sm < 0 ? -1.0f : 1.0f);
    }
  }
  return 1e9f;
}

// ---------------------------------------------------------------- растеризация в буфер ARGB (прямое смешивание)
static inline void ivBlend(uint32_t* px, uint16_t col565, float alpha) {
  if (alpha <= 0.002f) return;
  uint32_t d = *px;
  float da = ((d >> 24) & 255) / 255.0f;
  float sr = ((col565 >> 11) & 31) * 255.0f / 31, sg = ((col565 >> 5) & 63) * 255.0f / 63, sb = (col565 & 31) * 255.0f / 31;
  float dr = (d >> 16) & 255, dg = (d >> 8) & 255, db = d & 255;
  float oa = alpha + da * (1 - alpha);
  float r = (sr * alpha + dr * da * (1 - alpha)) / oa, g = (sg * alpha + dg * da * (1 - alpha)) / oa, b = (sb * alpha + db * da * (1 - alpha)) / oa;
  *px = ((uint32_t)(oa * 255 + 0.5f) << 24) | ((uint32_t)(r + 0.5f) << 16) | ((uint32_t)(g + 0.5f) << 8) | (uint32_t)(b + 0.5f);
}
static inline uint16_t ivMix(uint16_t a, uint16_t b, float t) {
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31, br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  return (uint16_t)((((int)(ar + (br - ar) * t)) << 11) | (((int)(ag + (bg - ag) * t)) << 5) | (int)(ab + (bb - ab) * t));
}
static inline float ivCover(float d) { float a = 0.5f - d; return a < 0 ? 0 : (a > 1 ? 1 : a); }

static void ivRaster(uint32_t* buf, int S) {
  const float k = S / 48.0f;
  const float gs = 0.74f, goff = 24.0f * (1 - gs);                     // глиф занимает ~3/4 плитки, по центру
  for (int y = 0; y < S; y++) {
    for (int x = 0; x < S; x++) {
      const float px = x + 0.5f, py = y + 0.5f;
      uint32_t* o = &buf[y * S + x];
      // плитка: скруглённый квадрат (радиус 10.5 из 48), вертикальный градиент, блик сверху
      IvShape tile{IVS_RRECT, S / 2.0f, S / 2.0f, S / 2.0f, S / 2.0f, 10.5f * k, 0, 0};
      float a = ivCover(ivDist(tile, px, py, k));
      if (a > 0) {
        float t = y / (float)(S - 1);
        uint16_t c = ivMix(ivT1, ivT2, t);
        ivBlend(o, c, a);
        float g = (0.5f - t) * 0.55f;                                       // глянец: белая вуаль в верхней половине
        if (g > 0) ivBlend(o, IV_WHITE, g * a);
        float rim = ivCover(-ivDist(tile, px, py, k) - 1.0f);                 // светлая кромка по краю
        (void)rim;
      }
    }
  }
  // глиф без тени
  for (int pass = 1; pass < 2; pass++) {   // проход 0 (тень) отключён
    const float sh = pass == 0 ? 1.6f : 0.0f;
    for (int i = 0; i < ivN; i++) {
      IvShape s = ivSh[i];
      auto T = [&](float v, bool isY) { return (24.0f + (v - 24.0f) * gs) * k + (isY ? sh * k * 0.5f : 0); };
      auto Rr = [&](float v) { return v * gs * k; };
      IvShape p = s;
      switch (s.type) {
        case IVS_CIRCLE: p.a = T(s.a, false); p.b = T(s.b, true); p.c = Rr(s.c); break;
        case IVS_RRECT: p.a = T(s.a, false); p.b = T(s.b, true); p.c = Rr(s.c); p.d = Rr(s.d); p.e = Rr(s.e); break;
        case IVS_TRI: p.a = T(s.a, false); p.b = T(s.b, true); p.c = T(s.c, false); p.d = T(s.d, true); p.e = T(s.e, false); p.f = T(s.f, true); break;
        case IVS_CAPS: p.a = T(s.a, false); p.b = T(s.b, true); p.c = T(s.c, false); p.d = T(s.d, true); p.e = Rr(s.e); break;
        case IVS_RING: case IVS_ARC: p.a = T(s.a, false); p.b = T(s.b, true); p.c = Rr(s.c); p.d = Rr(s.d); break;
      }
      // границы фигуры (грубо) для ускорения
      float x0 = 0, y0 = 0, x1 = (float)S, y1 = (float)S;
      switch (p.type) {
        case IVS_CIRCLE: x0 = p.a - p.c - 2; x1 = p.a + p.c + 2; y0 = p.b - p.c - 2; y1 = p.b + p.c + 2; break;
        case IVS_RRECT: x0 = p.a - p.c - 2; x1 = p.a + p.c + 2; y0 = p.b - p.d - 2; y1 = p.b + p.d + 2; break;
        case IVS_RING: case IVS_ARC: x0 = p.a - p.c - p.d - 2; x1 = p.a + p.c + p.d + 2; y0 = p.b - p.c - p.d - 2; y1 = p.b + p.c + p.d + 2; break;
        case IVS_CAPS: x0 = (p.a < p.c ? p.a : p.c) - p.e - 2; x1 = (p.a > p.c ? p.a : p.c) + p.e + 2; y0 = (p.b < p.d ? p.b : p.d) - p.e - 2; y1 = (p.b > p.d ? p.b : p.d) + p.e + 2; break;
        case IVS_TRI: { float mnx = p.a, mxx = p.a, mny = p.b, mxy = p.b; if (p.c < mnx) mnx = p.c; if (p.e < mnx) mnx = p.e; if (p.c > mxx) mxx = p.c; if (p.e > mxx) mxx = p.e;
                        if (p.d < mny) mny = p.d; if (p.f < mny) mny = p.f; if (p.d > mxy) mxy = p.d; if (p.f > mxy) mxy = p.f; x0 = mnx - 2; x1 = mxx + 2; y0 = mny - 2; y1 = mxy + 2; break; }
      }
      int ix0 = x0 < 0 ? 0 : (int)x0, ix1 = x1 > S ? S : (int)x1 + 1, iy0 = y0 < 0 ? 0 : (int)y0, iy1 = y1 > S ? S : (int)y1 + 1;
      for (int y = iy0; y < iy1; y++)
        for (int x = ix0; x < ix1; x++) {
          float a = ivCover(ivDist(p, x + 0.5f, y + 0.5f, k));
          if (a <= 0) continue;
          uint32_t* o = &buf[y * S + x];
          if (((*o >> 24) & 255) == 0) continue;                           // тень/глиф только поверх плитки
          if (pass == 0) ivBlend(o, 0x0000, a * 0.30f);
          else ivBlend(o, s.col, a);
        }
    }
  }
}

// ---------------------------------------------------------------- глифы (сетка 48x48), цвета подобраны под плитку
#define IVT(a, b) do { ivT1 = (a); ivT2 = (b); } while (0)
static void iconVecBuild(int id) {
  ivN = 0;
  switch (id) {
    case IV_GAMES:  IVT(IV(176, 120, 250), IV(96, 64, 214));                       // геймпад
      iR(3, 14, 42, 24, 11, IV_WHITE); iR(1, 27, 14, 15, 6, IV_SOFT); iR(33, 27, 14, 15, 6, IV_SOFT); iR(3, 14, 42, 24, 11, IV_WHITE);
      iR(10, 23.5f, 11, 4, 1.5f, IV(96, 64, 214)); iR(13.5f, 20, 4, 11, 1.5f, IV(96, 64, 214));
      iC(35, 20.5f, 2.8f, IV_RED); iC(40, 25.5f, 2.8f, IV_GREEN); iC(30, 25.5f, 2.8f, IV_YELLOW); iC(35, 30.5f, 2.8f, IV_BLUE); break;
    case IV_SETTINGS: IVT(IV(150, 164, 190), IV(78, 90, 120));
      for (int i = 0; i < 8; i++) iP(24, 24, 11, 20, i * 0.7854f, 6.5f, IV_WHITE);
      iC(24, 24, 15, IV_WHITE); iC(24, 24, 7, IV(96, 108, 140)); iC(24, 24, 3.4f, IV_WHITE); break;
    case IV_PET: IVT(IV(255,196,110), IV(230,112,56));
      { const uint16_t F=IV(150,152,164), D=IV(96,98,112), M=IV(232,234,242), E=IV(150,214,70);
      iT(5,25,7,1,23,12,D); iT(43,25,41,1,25,12,D); iT(9,18,9.5f,7,18,13,IV_PINK); iT(39,18,38.5f,7,30,13,IV_PINK);
      iC(24,27,18,F); iT(6,28,1,39,15,39,F); iT(42,28,47,39,33,39,F);
      iL(24,10,24,17,2.4f,D); iL(18,11,19.5f,16,2,D); iL(30,11,28.5f,16,2,D); iL(7,27,12,28,1.8f,D); iL(41,27,36,28,1.8f,D);
      iC(16,25,5.6f,IV_DARK); iC(32,25,5.6f,IV_DARK); iC(16,25,4.6f,E); iC(32,25,4.6f,E);
      iL(16,22.2f,16,27.8f,2.4f,IV_DARK); iL(32,22.2f,32,27.8f,2.4f,IV_DARK); iC(14.3f,23,1.4f,IV_WHITE); iC(30.3f,23,1.4f,IV_WHITE);
      iC(20,36,5.6f,M); iC(28,36,5.6f,M); iC(24,41,4,M); iT(20.5f,31.5f,27.5f,31.5f,24,35.5f,IV_PINK);
      iL(24,35,24,38,1,D); iL(24,38,21,39.5f,1,D); iL(24,38,27,39.5f,1,D);
      iL(0,31,15,35,.9f,IV_WHITE); iL(0,38,15,37.5f,.9f,IV_WHITE); iL(48,31,33,35,.9f,IV_WHITE); iL(48,38,33,37.5f,.9f,IV_WHITE); } break;
    case IV_UTILS: IVT(IV(96,170,255), IV(40,90,210));
      { const uint16_t ST=IV(214,220,234), SD=IV(120,130,156), R=IV(226,56,52), RD=IV(166,30,36);
      iL(14,27,14,8,3.6f,SD); iL(14,8,34,8,3.6f,SD); iL(34,8,34,27,3.6f,SD);
      iL(9,27,9,13,3.4f,IV_BROWN); iR(3,5,13,8,2,ST);
      iL(23,27,23,17,2.4f,ST); iR(20,18,6,9,2,IV_YELLOW);
      iL(39,27,39,15,4.4f,ST); iC(39,11,6.5f,ST); iR(37,3,4,8.5f,0,IV(70,135,235));
      iR(2,24,44,21,4,R); iR(2,24,44,7,3,IV(250,92,80)); iQ(2,31,44,1.6f,RD); iR(19,28,10,8,2,IV_YELLOW); iR(22,30,4,3,1,RD);
      iR(8,35,6,6,1.5f,RD); iR(34,35,6,6,1.5f,RD); } break;
    case IV_ENT: IVT(IV(150,100,235), IV(84,40,160));
      { const uint16_t R=IV(232,50,60), P=IV(255,226,120), P2=IV(255,246,200);
      iC(12,19,6,P); iC(19,13,7,P2); iC(28,12,7,P); iC(36,18,6.5f,P2); iC(23,19,7,P); iC(31,20,6,P2); iC(17,20,5,P2);
      iT(8,21,40,21,35,46,IV_WHITE); iT(8,21,35,46,13,46,IV_WHITE);
      iT(12,21,18,21,19,46,R); iT(12,21,19,46,15.5f,46,R); iT(21.5f,21,26.5f,21,25.6f,46,R); iT(21.5f,21,25.6f,46,22.4f,46,R);
      iT(30,21,36,21,32.5f,46,R); iT(30,21,32.5f,46,29,46,R); iR(6,19,36,5,2.5f,IV_WHITE); } break;
    case IV_STOPWATCH: IVT(IV(80, 214, 200), IV(22, 140, 156));
      iR(20, 2.5f, 8, 5, 2, IV_WHITE); iL(36, 11, 40.5f, 6.5f, 4, IV_WHITE);
      iC(24, 28, 17.5f, IV_WHITE); iC(24, 28, 14, IV(22, 112, 134)); for (int i = 0; i < 12; i++) iP(24, 28, 11, 13, i * 0.5236f, 1.7f, IV_SOFT);
      iL(24, 28, 24, 18, 2.6f, IV_YELLOW); iL(24, 28, 31, 32, 2.2f, IV_WHITE); iC(24, 28, 2.4f, IV_RED); break;
    case IV_FLASH: IVT(IV(48,56,100), IV(14,16,38));
      { const uint16_t M=IV(120,128,148), ML=IV(186,192,210), K=IV(46,50,64);
      iT(27,21,30,0,48,18,IV(255,232,130)); iT(27,21,21,4,30,0,IV(150,136,90)); iT(27,21,48,18,44,27,IV(150,136,90));
      iL(7,41,21,27,11,M); iL(6,38,18,26,2,ML); iL(10,38,13,41,2,K); iL(8,36,13,41,.8f,K);
      iL(20,28,26,22,15,M); iL(20,22,31,33,3.4f,ML); iL(23,17,36,30,4,K); iL(25,18,35,28,2,IV(255,250,210));
      iL(15,31,18,28,4,IV_RED); } break;
    case IV_LED:    IVT(IV(255, 226, 96), IV(250, 140, 40));
      iC(24, 19, 13, IV_WHITE); iC(20, 15, 4, IV(255, 246, 200)); iR(17, 30, 14, 8, 2.5f, IV_SOFT); iR(19, 38, 10, 5, 2.5f, IV_WHITE);
      iL(18, 32, 30, 32, 1.5f, IV(240, 140, 40)); for (int i = 0; i < 5; i++) iP(24, 19, 17, 21.5f, -2.6f + i * 0.5f, 2.4f, IV_WHITE); break;
    case IV_ALARM: IVT(IV(245, 90, 135), IV(165, 28, 80));
      iL(15, 36, 11, 43, 3.5f, IV_WHITE); iL(33, 36, 37, 43, 3.5f, IV_WHITE);
      iC(13, 13, 7, IV_WHITE); iC(35, 13, 7, IV_WHITE);
      iC(24, 26, 16, IV_WHITE); iC(24, 26, 12.5f, IV(60, 50, 80));
      iL(24, 26, 24, 17, 2.6f, IV_YELLOW); iL(24, 26, 31, 29, 2.2f, IV_WHITE); iC(24, 26, 2.2f, IV_RED); break;
    case IV_NOTEPAD: IVT(IV(70, 90, 120), IV(30, 40, 60));
      iR(9, 8, 30, 36, 3, IV(120, 200, 245)); iR(12, 13, 24, 28, 1.5f, IV_WHITE);
      for (int i = 0; i < 4; i++) iR(15, 18 + i * 6, 18, 2.2f, 1, IV(70, 150, 210));
      for (int i = 0; i < 5; i++) iR(12 + i * 5.5f, 4, 2.6f, 9, 1.3f, IV(60, 70, 90));
      break;
    case IV_RUBIK:  IVT(IV(60, 64, 80), IV(24, 26, 36));
      { const uint16_t c[9] = { IV(220,30,40), IV(245,245,245), IV(0,170,80), IV(255,215,0), IV(20,90,220), IV(255,130,0), IV(245,245,245), IV(0,170,80), IV(220,30,40) };
      for (int i = 0; i < 9; i++) iR(8 + (i % 3) * 11, 8 + (i / 3) * 11, 10, 10, 2, c[i]); } break;
    case IV_WALL:   IVT(IV(90, 170, 240), IV(40, 90, 180));
      iR(5, 8, 38, 32, 4, IV_WHITE); iR(8, 11, 32, 26, 2, IV(110, 190, 245)); iC(32, 18, 4, IV_YELLOW);
      iT(8, 37, 20, 20, 32, 37, IV_GREEN); iT(22, 37, 32, 26, 40, 37, IV_LGREEN); break;
    case IV_CALC:   IVT(IV(255, 176, 60), IV(232, 110, 30));        // плюс, минус, умножить, равно
      iR(9, 13, 13, 3.6f, 1.6f, IV_WHITE); iR(13.7f, 8.3f, 3.6f, 13, 1.6f, IV_WHITE);
      iR(27, 13, 13, 3.6f, 1.6f, IV_WHITE);
      iL(11, 29, 20, 38, 3.6f, IV_WHITE); iL(20, 29, 11, 38, 3.6f, IV_WHITE);
      iR(27, 28.5f, 13, 3.6f, 1.6f, IV_WHITE); iR(27, 35.5f, 13, 3.6f, 1.6f, IV_WHITE); break;
    case IV_RANDOM: IVT(IV(255, 112, 98), IV(196, 40, 60));
      iR(5, 5, 38, 38, 9, IV_WHITE); iC(15, 15, 3.6f, IV(196, 40, 60)); iC(33, 15, 3.6f, IV(196, 40, 60)); iC(24, 24, 3.6f, IV(196, 40, 60)); iC(15, 33, 3.6f, IV(196, 40, 60)); iC(33, 33, 3.6f, IV(196, 40, 60)); break;
    case IV_CMD:    IVT(IV(66, 76, 100), IV(22, 26, 40));
      iR(3, 8, 42, 32, 5.5f, IV(14, 18, 28)); iR(3, 8, 42, 8, 5, IV(70, 80, 104)); iC(8, 12, 1.6f, IV_RED); iC(13, 12, 1.6f, IV_YELLOW); iC(18, 12, 1.6f, IV_GREEN);
      iL(9, 22, 16, 27, 2.8f, IV_LGREEN); iL(16, 27, 9, 32, 2.8f, IV_LGREEN); iL(20, 34, 32, 34, 2.8f, IV_LGREEN); break;
    case IV_SOUNDPAD: IVT(IV(150, 110, 250), IV(80, 52, 200)); {
      static const uint16_t pc[9] = {IV_RED, IV_ORANGE, IV_YELLOW, IV_GREEN, IV_CYAN, IV_BLUE, IV_PINK, IV_WHITE, IV_LGREEN};
      for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) iR(5 + c * 13.5f, 5 + r * 13.5f, 11.5f, 11.5f, 3.2f, pc[r * 3 + c]); } break;
    case IV_MP3:    IVT(IV(132, 92, 240), IV(52, 28, 130));
      iA(24, 25, 17, 4.5f, 180, 360, IV_WHITE);                                     // дуга наушников
      iR(3, 23, 10, 18, 4.5f, IV_CYAN); iR(35, 23, 10, 18, 4.5f, IV_CYAN);
      iC(24, 30, 9.5f, IV_WHITE); iT(21, 25, 21, 35, 30, 30, IV(132, 92, 240));    // кнопка «играть»
      break;
    case IV_SNAKE:  IVT(IV(110, 220, 120), IV(28, 148, 84));
      iL(9, 39, 9, 27, 7.5f, IV_WHITE); iL(9, 27, 24, 27, 7.5f, IV_WHITE); iL(24, 27, 24, 15, 7.5f, IV_WHITE); iL(24, 15, 36, 15, 7.5f, IV_WHITE);
      iC(40, 15, 6.5f, IV_WHITE); iC(41, 12.5f, 1.7f, IV_DARK); iC(41, 17.5f, 1.7f, IV_DARK); iL(44, 15, 47, 15, 1.4f, IV_RED); iC(38, 39, 4.5f, IV_RED); iL(38, 35, 40, 32.5f, 1.6f, IV_YELLOW); break;
    case IV_PONG:   IVT(IV(84, 106, 190), IV(34, 44, 112));
      iR(5, 10, 6, 26, 3, IV_CYAN); iR(37, 14, 6, 26, 3, IV_PINK); iC(25, 23, 4.8f, IV_WHITE);
      for (int i = 0; i < 5; i++) iR(23, 4 + i * 9, 2, 5, 1, IV(150, 168, 230)); break;
    case IV_RACER: IVT(IV(88,104,150), IV(30,36,66));
      { const uint16_t R=IV(232,40,48), RD=IV(150,18,30), W=IV(150,214,255), K=IV(18,18,24), A=IV(200,206,218);
      iQ(0,37,48,11,IV(52,54,66)); for(int i=0;i<3;i++) iR(3+i*17,43,9,2,1,IV_YELLOW);
      iL(1,11,11,11,1.6f,IV_SOFT); iL(3,16,9,16,1.4f,IV_SOFT);
      iT(12,23,21,13,21,23,R); iR(20,13,11,10,2,R); iT(30,13,40,23,30,23,R);
      iT(15.5f,22,21.5f,15.5f,23,22,W); iR(21,15.5f,2,6.5f,0,W); iR(25,15.5f,6,6.5f,.5f,W); iT(30,15.5f,37,22,30,22,W);
      iR(1,22,46,12,5,R); iR(3,30,43,4,2,RD); iL(2,23,4,18,2.4f,RD); iL(0,18,9,18,3,R);
      iR(42,24,5,3.5f,1.5f,IV_YELLOW); iR(1,24,3.5f,4,1,IV_ORANGE); iL(24,25,28,25,1.4f,A); iL(8,26,40,26,.8f,IV(255,130,130));
      iC(12,34,8,K); iC(36,34,8,K); iC(12,34,4.6f,A); iC(36,34,4.6f,A);
      for(int i=0;i<5;i++){ iP(12,34,0,4.2f,i*1.2566f,1.1f,K); iP(36,34,0,4.2f,i*1.2566f,1.1f,K);} iC(12,34,1.5f,A); iC(36,34,1.5f,A); } break;
    case IV_DINO: IVT(IV(255,216,150), IV(238,150,100));
      { const uint16_t G=IV(70,160,88), D=IV(40,112,62), B=IV(190,226,140);
      iC(8,9,4.5f,IV(255,244,190)); iQ(0,42,48,6,IV(150,100,60));
      iT(17,24,0,38,17,36,G); iL(17,32,15,43,5,D); iL(31,32,32,43,5,D);
      iC(19,30,9,G); iC(28,30,9,G); iR(19,21,9,18,0,G); iL(30,27,37,11,7.5f,G); iC(39,10,5.5f,G); iL(39,11,44,12,6,G);
      iL(22,33,21,43,5.4f,G); iL(35,33,37,43,5.4f,G); iL(20,36,29,36,4,B);
      iC(40,8.5f,1.8f,IV_WHITE); iC(40.5f,8.5f,1,IV_DARK); iL(42,14,46,13.5f,.9f,D);
      iC(19,26,2.4f,D); iC(26,24,2,D); iC(29,29,1.6f,D); } break;
    case IV_APPLE: IVT(IV(150,224,255), IV(84,170,232));
      { const uint16_t R=IV(232,48,56), K=IV(90,40,34);
      iQ(0,42,48,6,IV(90,190,80));
      iL(1,17,10,17,2,IV_WHITE); iL(0,24,8,24,2,IV_WHITE); iL(2,31,10,31,2,IV_WHITE);
      iL(23,33,15,38,3.2f,K); iL(15,38,9,34,3.2f,K); iL(31,33,36,40,3.2f,K); iL(36,40,42,40,3.2f,K); iC(8,33,2.8f,IV_WHITE); iC(43,40,2.8f,IV_WHITE);
      iL(17,23,11,27,2.6f,K); iL(39,22,45,17,2.6f,K);
      iC(22,23,12,R); iC(34,22,12,R); iC(28,26,12,R); iC(18,19,3,IV(255,140,130));
      iL(28,13,29,4,2.6f,IV_BROWN); iC(34,6,3.4f,IV(70,180,70)); iT(29,8,34,2.8f,39,5,IV(70,180,70));
      iC(27,21,4.8f,IV_WHITE); iC(37,21,4.8f,IV_WHITE); iC(28.6f,21.5f,2.4f,IV_DARK); iC(38.6f,21.5f,2.4f,IV_DARK);
      iA(32,26,6,2,30,150,IV_DARK); } break;
    case IV_FLAPPY: IVT(IV(130,214,255), IV(70,150,230));
      { const uint16_t B=IV(140,90,230), B2=IV(100,56,190);
      iC(7,40,5,IV_WHITE); iC(13,38,7,IV_WHITE); iC(20,41,4.5f,IV_WHITE); iC(36,8,4,IV_WHITE); iC(41,9,5,IV_WHITE);
      iT(13,26,1,18,3,32,B2); iL(23,14,20,4,3.4f,B2); iL(27,13,29,5,3.4f,B2);
      iC(25,26,15,B); iC(27,33,8,IV(226,206,255)); iC(31,21,6.5f,IV_WHITE); iC(33,21,3.2f,IV_DARK); iC(34,19.6f,1.1f,IV_WHITE);
      iT(37,25,47,29,36,33,IV_ORANGE); iT(9,22,23,28,8,36,IV(196,166,255)); iL(1,11,9,11,1.6f,IV_WHITE); } break;
    case IV_ARKANOID: IVT(IV(100, 90, 190), IV(46, 36, 112)); {
      static const uint16_t bc[4] = {IV_RED, IV_ORANGE, IV_YELLOW, IV_LGREEN};
      for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) iR(3 + c * 11, 3 + r * 7, 10, 6, 1.8f, bc[r]); }
      iC(26, 30, 3.6f, IV_WHITE); iR(12, 40, 24, 5.5f, 2.7f, IV_CYAN); break;
    case IV_TANKS:  IVT(IV(150, 190, 100), IV(70, 112, 52));
      iR(4, 24, 40, 18, 4.5f, IV(64, 84, 48)); for (int i = 0; i < 6; i++) iC(9 + i * 6, 38, 3.2f, IV(36, 48, 30)); iR(4, 24, 40, 5, 3, IV(180, 214, 140));
      iR(12, 14, 24, 14, 5.5f, IV_WHITE); iR(32, 18, 15, 5.5f, 2.5f, IV_WHITE); iC(24, 20.5f, 4.2f, IV(120, 160, 90)); break;
    case IV_RECORDS: IVT(IV(64,80,170), IV(24,28,84));
      { const uint16_t A=IV(255,200,40), L=IV(255,234,130), S=IV(206,140,16);
      iA(12,13,7,3,80,280,A); iA(36,13,7,3,-100,100,A);
      iC(24,17,12,A); iR(12,4,24,15,0,A); iR(10,2,28,5,2.5f,L); iL(16,9,17,19,3,L);
      iT(20,27,28,27,26,34,S); iT(20,27,26,34,22,34,S); iR(21,28,6,9,1,A); iR(15,35,18,4,2,L);
      iR(12,38,24,9,2,IV(128,74,40)); iR(18,40.5f,12,4,1,L);
      iT(24,9,21,19,28.5f,13,IV_WHITE); iT(24,9,27,19,19.5f,13,IV_WHITE); iC(5,32,1.5f,L); iC(43,30,1.8f,L); iC(41,39,1,L); } break;
    case IV_THEME: IVT(IV(150,110,235), IV(80,56,170));
      { const uint16_t N=IV(30,36,76);
      iR(5,5,38,38,9,IV_WHITE); iR(8,8,32,32,6,N); iT(8,8,37,8,8,37,IV(132,206,255)); iQ(8,14,3,20,IV(132,206,255));
      iC(17,17,5,IV_YELLOW); for(int i=0;i<8;i++) iP(17,17,6.5f,8.5f,i*0.7854f,1.6f,IV_YELLOW);
      iC(31,31,6.5f,IV_SOFT); iC(34,28,5.6f,N); iC(34,15,1.1f,IV_WHITE); iC(21,35,1.1f,IV_WHITE); } break;
    case IV_CODE:   IVT(IV(58, 58, 62), IV(14, 14, 16));            // чёрно-белый
      iL(16, 12, 5, 24, 4.6f, IV_WHITE); iL(5, 24, 16, 36, 4.6f, IV_WHITE); iL(32, 12, 43, 24, 4.6f, IV_WHITE); iL(43, 24, 32, 36, 4.6f, IV_WHITE); iL(28, 8, 20, 40, 3.6f, IV(150, 150, 154)); break;
    case IV_PASSWORD: IVT(IV(130, 144, 176), IV(66, 76, 108));
      iO(24, 18, 10, 5.2f, IV_WHITE); iR(8, 20, 32, 24, 6.5f, IV_YELLOW); iR(8, 20, 32, 8, 5.5f, IV(255, 232, 140)); iC(24, 31.5f, 4.2f, IV(112, 84, 20)); iR(22.4f, 32, 3.2f, 7, 1, IV(112, 84, 20)); break;
    case IV_ABOUT:  IVT(IV(100, 170, 255), IV(40, 96, 224));
      iC(24, 24, 20, IV_WHITE); iC(24, 13, 3.6f, IV(48, 108, 224)); iR(20.2f, 20, 7.6f, 18, 2.4f, IV(48, 108, 224)); break;
    case IV_MUSICON: case IV_MUSICOFF:
      if (id == IV_MUSICON) IVT(IV(100, 220, 130), IV(30, 150, 96)); else IVT(IV(176, 182, 198), IV(88, 94, 116));
      iR(5, 18, 8, 12, 2, IV_WHITE); iT(12, 18, 25, 7, 25, 41, IV_WHITE); iT(12, 30, 25, 41, 12, 18, IV_WHITE);
      if (id == IV_MUSICON) { iA(24, 24, 9.5f, 3.6f, -52, 52, IV_WHITE); iA(24, 24, 17, 3.6f, -52, 52, IV_WHITE); }
      else { iL(31, 15, 44, 33, 4.2f, IV_RED); iL(44, 15, 31, 33, 4.2f, IV_RED); } break;
    case IV_BOOTSPEED: IVT(IV(255, 140, 80), IV(220, 50, 56));
      iT(29, 2, 10, 26, 23, 26, IV_YELLOW); iT(23, 22, 19, 46, 39, 20, IV_YELLOW); iT(23, 22, 39, 20, 29, 22, IV_YELLOW); break;
    case IV_OTHERS: IVT(IV(150, 160, 186), IV(76, 86, 112));
      iR(3, 12, 42, 24, 12, IV_WHITE); iC(13, 24, 4.2f, IV_CYAN); iC(24, 24, 4.2f, IV_PINK); iC(35, 24, 4.2f, IV_ORANGE); break;
    case IV_TETRIS: IVT(IV(80, 100, 190), IV(30, 38, 110));
      iR(4, 4, 12, 12, 2.5f, IV_CYAN); iR(16, 4, 12, 12, 2.5f, IV_CYAN); iR(28, 4, 12, 12, 2.5f, IV_CYAN); iR(16, 16, 12, 12, 2.5f, IV_PURPLE);
      iR(4, 28, 12, 12, 2.5f, IV_ORANGE); iR(16, 28, 12, 12, 2.5f, IV_LGREEN); iR(28, 28, 12, 12, 2.5f, IV_RED); iR(28, 16, 12, 12, 2.5f, IV_YELLOW); break;
    case IV_PAINT:  IVT(IV(255, 200, 100), IV(238, 108, 56));
      iC(22, 25, 19, IV_WHITE); iC(13, 20, 4.2f, IV_RED); iC(21, 12, 4.2f, IV_YELLOW); iC(31, 14, 4.2f, IV_BLUE); iC(14, 32, 4.2f, IV_GREEN); iC(26, 36, 5.5f, IV(238, 108, 56));
      iL(44, 5, 30, 26, 4.4f, IV(96, 70, 52)); iT(28, 22, 34, 29, 25, 33, IV(238, 108, 56)); break;
    case IV_BRIGHT: IVT(IV(120, 196, 255), IV(60, 116, 232));
      for (int i = 0; i < 8; i++) iP(24, 24, 15.5f, 22, i * 0.7854f, 3.4f, IV_YELLOW); iC(24, 24, 11.5f, IV_YELLOW); iC(20.5f, 20.5f, 4, IV(255, 246, 190)); break;
    case IV_PACMAN: IVT(IV(28,34,82), IV(10,12,40));
      { const uint16_t W=IV(60,120,255);
      iL(3,4,45,4,3,W); iL(3,44,45,44,3,W); iL(3,4,3,18,3,W); iL(45,4,45,18,3,W); iL(3,30,3,44,3,W); iL(45,30,45,44,3,W);
      iL(13,14,22,14,3,W); iL(31,14,35,14,3,W); iL(35,14,35,21,3,W); iL(13,34,13,28,3,W); iL(22,34,35,34,3,W);
      for(int i=0;i<4;i++) iC(10+i*9.3f,39.5f,1.6f,IV_SOFT); for(int i=0;i<3;i++) iC(40,11+i*9,1.6f,IV_SOFT);
      iC(9,20,3.6f,IV_PINK); iC(17,20,3.6f,IV_PINK); iL(10,26,3,30,1.4f,IV_PINK);
      iC(18,25,8,IV(186,190,204)); iT(20,18,33,27,20,32,IV(186,190,204)); iC(13,18.5f,4.5f,IV(186,190,204)); iC(13,18.5f,2.4f,IV_PINK);
      iC(23,22,1.7f,IV_DARK); iC(32.5f,27,1.8f,IV_PINK); iC(38,27,2.8f,IV_YELLOW); } break;
    case IV_SAVER:  IVT(IV(110, 90, 210), IV(40, 30, 112));
      iR(3, 6, 42, 28, 4.5f, IV_WHITE); iR(6, 9, 36, 22, 2.5f, IV(26, 30, 84)); iC(30, 18, 6.2f, IV_YELLOW); iC(33, 16, 5.2f, IV(26, 30, 84)); iC(14, 14, 1.2f, IV_WHITE); iC(18, 25, 1.2f, IV_WHITE); iC(25, 12, 1.2f, IV_WHITE);
      iQ(21, 34, 6, 5, IV_SOFT); iR(14, 39, 20, 4.5f, 2, IV_WHITE); break;
    case IV_MENUSTYLE: IVT(IV(150, 160, 186), IV(76, 86, 112));
      iR(4, 4, 18, 18, 5.5f, IV_RED); iR(26, 4, 18, 18, 5.5f, IV_CYAN); iR(4, 26, 18, 18, 5.5f, IV_LGREEN); iR(26, 26, 18, 18, 5.5f, IV_YELLOW); break;
    case IV_CUSTOM: IVT(IV(64, 70, 104), IV(24, 26, 46));
      for (int r = 0; r < 3; r++) {                       // три ползунка цвета: R, G, B
        const uint16_t col = r == 0 ? IV_RED : (r == 1 ? IV_GREEN : IV_BLUE);
        const float y = 10 + r * 14, kx = r == 0 ? 33 : (r == 1 ? 15 : 26);
        iL(6, y, 42, y, 5, IV(90, 96, 130)); iL(6, y, kx, y, 5, col);
        iC(kx, y, 6, IV_WHITE); iC(kx, y, 3, col);
      }
      break;
    case IV_LANG: IVT(IV(34,44,96), IV(8,10,34));
      { const uint16_t O=IV(40,126,232), L=IV(76,186,88), S=IV(214,180,110);
      iC(24,24,21.5f,IV(120,200,255)); iC(24,24,20,O);
      iC(13,14,5,L); iC(18,11,4,L); iT(8,17,21,14,14,25,L); iC(16,23,2.5f,L); iT(16,26,23,29,17,40,L); iC(19,30,3.6f,L);
      iC(29,12,3.4f,L); iC(35,13,4.6f,L); iC(39,18,3.5f,L); iT(27,20,36,21,31,34,L); iC(30,22,4,S); iT(36,16,42,24,35,23,L); iC(37,33,3.4f,L);
      iR(17,5,11,3,1.5f,IV_WHITE); iL(23,35,31,37,1.8f,IV_WHITE); iL(8,28,12,31,1.8f,IV_WHITE);
      iC(3,6,1,IV_WHITE); iC(45,42,1,IV_WHITE); iC(44,5,1.3f,IV_WHITE); } break;
    case IV_FREERIDE: IVT(IV(255,184,110), IV(224,96,90));
      { const uint16_t B=IV(40,110,240), K=IV(30,30,42), Y=IV(255,220,50);
      iC(9,9,5,IV(255,240,170)); iT(0,48,18,18,38,48,IV(120,80,120)); iT(18,48,36,14,52,48,IV(92,60,104)); iT(36,14,31,23.5f,41.5f,23,IV_WHITE);
      iT(0,48,48,36,48,48,IV(120,78,48));
      iO(10,34,7.5f,3,K); iO(37,30,7.5f,3,K); iC(10,34,1.6f,IV_SOFT); iC(37,30,1.6f,IV_SOFT);
      iL(10,34,23,33,2.8f,B); iL(10,34,18,25,2.8f,B); iL(18,25,23,33,2.8f,B); iL(18,25,31,22,2.8f,B); iL(23,33,31,22,2.8f,B); iL(31,22,37,30,2.8f,B); iL(31,22,30,18,2.4f,K);
      iL(17,22,23,29,3.6f,K); iL(23,29,23,33,3.2f,K); iL(17,22,25,13,6.5f,Y); iL(25,14,31,19,3,Y); iC(30,9,5,IV_WHITE); iL(30,9,34,10,2.6f,K); } break;
    case IV_JOY:    IVT(IV(240, 100, 90), IV(170, 36, 56));
      iR(4, 31, 40, 13, 5, IV_WHITE); iL(24, 31, 24, 15, 4.4f, IV_SOFT); iC(24, 12, 8.5f, IV(40, 44, 70)); iC(21, 9, 3, IV(120, 130, 170)); iC(12, 37.5f, 2.6f, IV_GREEN); iC(36, 37.5f, 2.6f, IV_YELLOW); break;
    case IV_USBDISK: IVT(IV(80, 200, 160), IV(24, 120, 112));   // флешка
      iR(16, 4, 16, 15, 2, IV_SOFT); iQ(19, 8, 3.5f, 5, IV(60, 70, 90)); iQ(25.5f, 8, 3.5f, 5, IV(60, 70, 90));
      iR(11, 17, 26, 28, 6, IV_WHITE); iR(21, 24, 6, 14, 3, IV(24, 120, 112)); break;
    case IV_NES:    IVT(IV(226, 224, 222), IV(184, 182, 180));   // лицевая сторона геймпада в серебристой рамке
      { const uint16_t K=IV(31,30,30), G=IV(122,123,124), W=IV(236,235,233), R=IV(196,42,18), B=IV(6,6,6);
      iR(1.7f, 1.8f, 44.6f, 38.3f, 6.3f, K);
      iR(13.8f, 2.0f, 20.2f, 2.8f, 1.0f, G);
      iR(13.8f, 6.8f, 20.2f, 6.2f, 1.0f, G);
      iR(13.8f, 37.4f, 20.2f, 2.7f, 0.8f, G);
      iR(8.3f, 13.8f, 6.1f, 15.7f, 1.5f, W);
      iR(3.3f, 18.5f, 15.7f, 6.2f, 1.5f, W);
      iR(9.2f, 14.8f, 4.2f, 13.7f, 0.7f, K);
      iR(4.3f, 19.5f, 13.7f, 4.2f, 0.7f, K);
      iR(10.1f, 20.4f, 2.5f, 2.5f, 1.2f, B);
      iR(22.6f, 16.6f, 10.1f, 10.2f, 1.2f, W);
      iR(34.5f, 16.6f, 10.1f, 10.2f, 1.2f, W);
      iR(23.4f, 17.5f, 8.4f, 8.4f, 4.2f, R);
      iR(35.2f, 17.5f, 8.4f, 8.4f, 4.2f, R);
      iR(13.8f, 30.3f, 20.2f, 5.4f, 1.1f, W);
      iR(15.9f, 32.3f, 7.3f, 1.3f, 0.7f, B);
      iR(24.8f, 32.3f, 7.3f, 1.3f, 0.7f, B); } break;
    case IV_SDGAMES: IVT(IV(232,66,62), IV(140,22,38));
      { const uint16_t B=IV(34,36,50), R=IV(214,40,52), BODY=IV(238,232,218);
      iL(24,15,24,8,2.4f,B); iL(24,8,35,4,2.4f,B);
      iR(3,14,42,26,7,BODY); iR(6,18,36,18,3,B);
      iR(12,20.5f,4.6f,13,1,BODY); iR(7.8f,24.7f,13,4.6f,1,BODY);
      iC(31,30,3.6f,R); iC(38,26,3.6f,R);
      iR(21.5f,31,3,2,1,BODY); iR(25.5f,31,3,2,1,BODY); } break;
    case IV_RADIO:  IVT(IV(255, 168, 80), IV(228, 92, 48));
      iL(14, 13, 36, 3, 2.2f, IV_WHITE); iR(4, 14, 40, 28, 6.5f, IV_WHITE); iC(15, 30, 8.5f, IV(228, 92, 48)); iC(15, 30, 5, IV_WHITE); iC(15, 30, 1.8f, IV_RED);
      for (int i = 0; i < 4; i++) iR(28, 25.5f + i * 4.2f, 11, 2.2f, 1, IV(228, 92, 48)); iR(25, 18, 14, 3, 1.4f, IV(240, 166, 70)); break;
    case IV_TOWER:  IVT(IV(110, 150, 250), IV(44, 74, 200));
      iR(7, 36, 34, 8, 2.5f, IV_RED); iR(10, 28, 28, 8, 2.5f, IV_ORANGE); iR(13, 20, 22, 8, 2.5f, IV_YELLOW); iR(16, 12, 16, 8, 2.5f, IV_LGREEN); iR(19, 4, 10, 8, 2.5f, IV_CYAN); break;
    case IV_MARIO: IVT(IV(130,206,255), IV(76,146,232));
      { const uint16_t H=IV(40,170,120), HD=IV(20,110,82), GR=IV(80,196,80), E=IV(148,96,56);
      iR(1,38,27,10,2,E); iR(1,36,27,5,2.5f,GR); iR(31,27,17,8,2,E); iR(31,25,17,5,2.5f,GR);
      iC(38,13,6,IV_YELLOW); iR(36.8f,9.5f,2.4f,7,1.2f,IV(214,150,20));
      iL(13,27,8,33,3.6f,HD); iL(19,27,25,31,3.6f,HD); iL(14,22,7,19,3,H); iL(19,21,27,17,3,H);
      iR(10,17,13,12,5,H); iC(17,11,8,H); iT(10,8,3,3,16,4,HD); iR(14,8,10,7,3.5f,IV_SKIN); iC(20.5f,11,1.4f,IV_DARK);
      iC(3,28,1.4f,IV_WHITE); iC(7,26,1,IV_WHITE); } break;
    case IV_INTERFACE: IVT(IV(130, 130, 250), IV(66, 62, 200));
      for (int i = 0; i < 3; i++) { float y = 10 + i * 14; iR(4, y - 1.6f, 40, 3.2f, 1.6f, IV(190, 196, 250)); iC(10 + i * 14, y, 5.4f, i == 0 ? IV_YELLOW : (i == 1 ? IV_CYAN : IV_PINK)); } break;
    case IV_VOLUME: IVT(IV(255, 170, 60), IV(226, 72, 60));
      iR(5, 17, 10, 14, 2.5f, IV_WHITE); iT(12, 18, 24, 6, 24, 42, IV_WHITE); iT(12, 18, 24, 42, 12, 30, IV_WHITE); iT(11, 18, 24, 24, 11, 30, IV_WHITE);
      for (int b = 0; b < 3; b++) iR(29 + b * 6.5f, 19 - b * 6, 4.5f, 10 + b * 12, 2.2f, IV_WHITE);
      break;
    case IV_WEATHER: IVT(IV(110, 196, 255), IV(50, 120, 232));
      iC(32, 14, 8.5f, IV_YELLOW); for (int i = 0; i < 8; i++) iP(32, 14, 11.5f, 15.5f, i * 0.7854f, 2.4f, IV_YELLOW);
      iC(16, 32, 8.5f, IV_WHITE); iC(26, 28, 11.5f, IV_WHITE); iC(36, 33, 7.5f, IV_WHITE); iR(13, 32, 28, 10, 5, IV_WHITE); break;
    case IV_WEB:    IVT(IV(80, 206, 220), IV(30, 120, 190));
      iR(3, 6, 42, 30, 4.5f, IV_WHITE); iR(6, 14, 36, 19, 2.5f, IV(34, 100, 170)); iC(10, 10, 1.5f, IV_RED); iC(15, 10, 1.5f, IV_YELLOW); iC(20, 10, 1.5f, IV_GREEN);
      iC(24, 24, 8, IV_CYAN); iO(24, 24, 8, 1.3f, IV_WHITE); iL(16.5f, 24, 31.5f, 24, 1.1f, IV_WHITE); iL(24, 16.5f, 24, 31.5f, 1.1f, IV_WHITE); iR(18, 39, 12, 3.2f, 1.6f, IV_WHITE); iQ(22, 36, 4, 3.5f, IV_SOFT); break;
    case IV_FILES:  IVT(IV(96, 176, 255), IV(40, 92, 214));
      iR(4, 7, 19, 10, 3.5f, IV(226, 150, 30)); iR(4, 12, 40, 30, 4.5f, IV(226, 150, 30));
      iR(10, 6, 24, 26, 2.5f, IV_SOFT); iR(17, 10, 24, 24, 2.5f, IV_WHITE);
      for (int i = 0; i < 3; i++) iR(21, 14 + i * 4.5f, 16, 2, 1, IV(130, 150, 200));
      iR(3, 22, 42, 21, 4.5f, IV(255, 200, 60)); iR(3, 22, 42, 4, 2, IV(255, 226, 130));
      break;
    case IV_FIRMWARE: IVT(IV(34,150,96), IV(8,78,52));
      { const uint16_t T=IV(110,220,150), G=IV(240,200,80), GD=IV(170,130,40);
      iL(3,6,9,12,1.2f,T); iL(45,7,39,13,1.2f,T); iL(4,43,10,37,1.2f,T); iL(44,42,38,36,1.2f,T);
      iC(3,6,2,G); iC(45,7,2,G); iC(4,43,2,G); iC(44,42,2,G);
      for(int i=0;i<5;i++){ float p=12.5f+i*5.2f; iQ(p,2,2.6f,9,G); iQ(p,37,2.6f,9,G); iQ(2,p,9,2.6f,G); iQ(37,p,9,2.6f,G); }
      iR(9,9,30,30,3,IV(28,30,38)); iR(11,11,26,26,2,IV(48,52,64)); iC(15.5f,15.5f,2,IV(16,18,24));
      iL(17,22,31,22,2.2f,IV_SOFT); iL(19,27,29,27,1.6f,IV_GRAY); iL(16,32,23,32,1.4f,GD); iL(27,32,32,32,1.4f,GD); } break;
    case IV_CLOCK:  IVT(IV(100, 112, 196), IV(38, 46, 120));
      iC(24, 24, 20, IV_WHITE); iC(24, 24, 17, IV(44, 54, 130)); for (int i = 0; i < 12; i++) iP(24, 24, 14, 16.5f, i * 0.5236f, 1.7f, IV_SOFT);
      iL(24, 24, 24, 12, 2.8f, IV_WHITE); iL(24, 24, 33, 28, 2.8f, IV_YELLOW); iC(24, 24, 2.4f, IV_RED); break;
    case IV_WIFI:   IVT(IV(96, 184, 255), IV(40, 104, 232));
      iA(24, 40, 13, 4.6f, -135, -45, IV_WHITE); iA(24, 40, 23, 4.6f, -135, -45, IV_WHITE); iA(24, 40, 33, 4.6f, -135, -45, IV_WHITE); iC(24, 40, 4.4f, IV_WHITE); break;
    case IV_DOOM: IVT(IV(130,30,24), IV(30,6,10));
      { const uint16_t M=IV(150,156,170), MD=IV(70,74,90);
      iT(2,46,10,14,18,46,IV_RED); iT(30,46,39,12,46,46,IV_RED); iT(8,46,24,6,40,46,IV_ORANGE); iT(15,46,24,20,33,46,IV_YELLOW);
      iL(9,40,31,12,8,MD); iL(15,44,37,16,8,M); iC(31,12,2.4f,IV_DARK); iC(37,16,2.4f,IV_DARK); iL(9,40,4,45,9,IV_BROWN);
      iR(4,6,8,15,2,IV(220,50,44)); iR(4,17,8,5,1,IV_YELLOW); iR(14,3,8,15,2,IV(220,50,44)); iR(14,14,8,5,1,IV_YELLOW); } break;
    case IV_BOOTLOGO: IVT(IV(90, 200, 190), IV(36, 120, 150));
      iR(4, 7, 40, 34, 4.5f, IV_WHITE); iR(7.5f, 10.5f, 33, 27, 2.5f, IV(96, 170, 250)); iT(7.5f, 37.5f, 18, 20, 29, 37.5f, IV(60, 176, 100)); iT(22, 37.5f, 32, 24, 40.5f, 37.5f, IV(40, 150, 90)); iC(33, 17, 4.2f, IV_YELLOW); break;
    default: IVT(IV(150, 160, 186), IV(76, 86, 112)); break;
  }
}

#include "icon_bitmaps.h"

// ---------------------------------------------------------------- кэш готовых иконок (PSRAM) и вывод
#define IV_CACHE 32        // 14 игр в двух размерах помещаются без вытеснения (PSRAM)
struct IvSlot { int16_t id, size; uint32_t used; uint32_t* px; };
static IvSlot ivCache[IV_CACHE];
static uint32_t ivTick = 0;
static uint32_t* ivGet(int id, int size) {
  ivTick++;
  int fslot = -1, old = 0;
  for (int i = 0; i < IV_CACHE; i++) {
    if (ivCache[i].px && ivCache[i].id == id && ivCache[i].size == size) { ivCache[i].used = ivTick; return ivCache[i].px; }
    if (!ivCache[i].px && fslot < 0) fslot = i;
    if (ivCache[i].used < ivCache[old].used) old = i;
  }
  int s = fslot >= 0 ? fslot : old;
  if (!ivCache[s].px || ivCache[s].size != size) {
    if (ivCache[s].px) ::free(ivCache[s].px);
    ivCache[s].px = (uint32_t*)heap_caps_malloc((size_t)size * size * 4, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!ivCache[s].px) ivCache[s].px = (uint32_t*)malloc((size_t)size * size * 4);
    if (!ivCache[s].px) return nullptr;
  }
  memset(ivCache[s].px, 0, (size_t)size * size * 4);
  if (!ivBitmap(id, ivCache[s].px, size)) {          // картинка, иначе векторный глиф
    iconVecBuild(id);
    ivRaster(ivCache[s].px, size);
  }
  ivCache[s].id = id; ivCache[s].size = size; ivCache[s].used = ivTick;
  return ivCache[s].px;
}

// Тема перекрашивает чисто чёрный и чисто белый («карта монохрома»), а в картинках они настоящие:
// сдвигаем их на один оттенок, чтобы иконки не менялись вместе с темой.
static inline void ivPix(int x, int y, uint16_t c) {
  if (c == 0x0000) c = 0x0001; else if (c == 0xFFFF) c = 0xFFDF;
  display.drawPixel(x, y, c);
}

// Иконка-плитка size x size по центру (cx, cy): сглаженные края смешиваются с тем, что уже нарисовано на экране.
static void iconVecDraw(int id, int cx, int cy, int size) {
  if (size < 16) size = 16;
  size &= ~1;
  uint32_t* buf = ivGet(id, size);
  if (!buf) return;
  const int x0 = cx - size / 2, y0 = cy - size / 2;
  for (int y = 0; y < size; y++)
    for (int x = 0; x < size; x++) {
      uint32_t p = buf[y * size + x];
      uint32_t a = p >> 24;
      if (!a) continue;
      uint16_t c = (uint16_t)((((p >> 16) & 0xF8) << 8) | (((p >> 8) & 0xFC) << 3) | ((p & 0xFF) >> 3));
      if (a >= 250) { ivPix(x0 + x, y0 + y, c); continue; }
      uint16_t d = display.getPixel(x0 + x, y0 + y);
      float t = a / 255.0f;
      ivPix(x0 + x, y0 + y, ivMix(d, c, t));
    }
}
// Плитка меняющегося размера (анимация карусели): растрируется ОДИН раз в размере src, дальше только
// билинейно уменьшается в целых числах. Растеризация на каждый новый размер давала ~7 кадров/с.
static void iconVecDrawScaled(int id, int cx, int cy, int size, int src) {
  if (size >= src) { iconVecDraw(id, cx, cy, src); return; }
  if (size < 16) size = 16;
  uint32_t* buf = ivGet(id, src);
  if (!buf) return;
  const int x0 = cx - size / 2, y0 = cy - size / 2;
  const int32_t step = ((int32_t)src << 8) / size;                  // шаг по источнику, 8.8
  for (int y = 0; y < size; y++) {
    int32_t v = y * step + step / 2 - 128; if (v < 0) v = 0;
    const int v0 = v >> 8, v1 = v0 + 1 < src ? v0 + 1 : v0;
    const uint32_t fv = v & 255;
    for (int x = 0; x < size; x++) {
      int32_t u = x * step + step / 2 - 128; if (u < 0) u = 0;
      const int u0 = u >> 8, u1 = u0 + 1 < src ? u0 + 1 : u0;
      const uint32_t fu = u & 255;
      const uint32_t p[4] = { buf[v0 * src + u0], buf[v0 * src + u1], buf[v1 * src + u0], buf[v1 * src + u1] };
      const uint32_t w[4] = { (256 - fu) * (256 - fv), fu * (256 - fv), (256 - fu) * fv, fu * fv };
      uint32_t a = 0, r = 0, g = 0, b = 0;                          // цвет взвешен по альфе — без тёмной каймы
      for (int k = 0; k < 4; k++) {
        const uint32_t wa = (w[k] >> 8) * (p[k] >> 24);
        a += wa;
        r += wa * ((p[k] >> 16) & 255);
        g += wa * ((p[k] >> 8) & 255);
        b += wa * (p[k] & 255);
      }
      const uint32_t alpha = a >> 8;
      if (!alpha) continue;
      r /= a; g /= a; b /= a;
      if (r > 255) r = 255;
      if (g > 255) g = 255;
      if (b > 255) b = 255;
      const uint16_t c = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
      if (alpha >= 250) ivPix(x0 + x, y0 + y, c);
      else ivPix(x0 + x, y0 + y, ivMix(display.getPixel(x0 + x, y0 + y), c, alpha / 255.0f));
    }
  }
}
// Заранее растрировать иконку. true — пришлось считать (за кадр делаем не больше одной).
static bool iconVecWarm(int id, int size) {
  for (int i = 0; i < IV_CACHE; i++)
    if (ivCache[i].px && ivCache[i].id == id && ivCache[i].size == size) return false;
  ivGet(id, size);
  return true;
}

// сопоставление старых битмапов-иконок новым цветным (по указателю)
static int iconVecId(const unsigned char* p) {
  struct M { const unsigned char* ic; int id; };
  static const M tab[] = {
    {iconGames, IV_GAMES}, {iconSettings, IV_SETTINGS}, {iconPet, IV_PET}, {iconApps, IV_ENT}, {iconUtilities, IV_UTILS}, {iconEntertainment, IV_ENT},
    {iconStopwatch, IV_STOPWATCH}, {iconFlashlight, IV_FLASH}, {iconLed, IV_LED}, {iconCalculator, IV_CALC}, {iconRandom, IV_RANDOM}, {iconCmd, IV_CMD},
    {iconSoundPad, IV_SOUNDPAD}, {iconMp3, IV_MP3}, {iconSnake, IV_SNAKE}, {iconPong, IV_PONG}, {iconRacer, IV_RACER}, {iconDino, IV_DINO},
    {iconPlatformer, IV_APPLE}, {iconFlappy, IV_FLAPPY}, {iconArkanoid, IV_ARKANOID}, {iconTanks, IV_TANKS}, {iconRecords, IV_RECORDS}, {iconTheme, IV_THEME},
    {iconCode, IV_CODE}, {iconPassword, IV_PASSWORD}, {iconAbout, IV_ABOUT}, {iconBootMusicOn, IV_MUSICON}, {iconBootMusicOff, IV_MUSICOFF},
    {iconBootSpeed, IV_BOOTSPEED}, {iconOthers, IV_OTHERS}, {iconTetris, IV_TETRIS}, {iconPaint, IV_PAINT}, {iconBrightness, IV_BRIGHT}, {iconPacman, IV_PACMAN},
    {iconScreensaver, IV_SAVER}, {iconMenuStyle, IV_MENUSTYLE}, {iconCustomTheme, IV_CUSTOM}, {iconLanguage, IV_LANG}, {iconFreeride, IV_FREERIDE},
    {iconJoystick, IV_JOY}, {iconSdGames, IV_NES}, {iconUsbDisk, IV_USBDISK}, {iconNotepad, IV_NOTEPAD}, {iconAlarm, IV_ALARM}, {iconWallpaper, IV_WALL}, {iconRadio, IV_RADIO}, {iconRubik, IV_RUBIK}, {iconTower, IV_TOWER}, {iconMario, IV_MARIO}, {iconInterface, IV_INTERFACE},
    {iconVolume, IV_VOLUME}, {iconWeather, IV_WEATHER}, {iconWeb, IV_WEB}, {iconFiles, IV_FILES}, {iconFirmware, IV_FIRMWARE}, {iconClock, IV_CLOCK},
    {iconWifi, IV_WIFI}, {iconDoom, IV_DOOM}, {iconBootLogo, IV_BOOTLOGO},
  };
  for (unsigned i = 0; i < sizeof(tab) / sizeof(tab[0]); i++) if (tab[i].ic == p) return tab[i].id;
  return IV_NONE;
}
#endif
