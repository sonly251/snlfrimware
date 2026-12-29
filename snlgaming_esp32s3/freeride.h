#pragma once
// ============================================================================
//  FREERIDE: псевдо-3D от первого лица. Рендер сразу в 320x170 (родное разрешение), руль — битмап 320x100 1:1. Здесь только «чистый» C++
//  (физика и отрисовка в буфер RGB565), кнопки и экран — в .ino.
// ============================================================================
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <pgmspace.h>
#include "freeride_bars.h"

#pragma GCC push_options
#pragma GCC optimize ("O3")
#define FR_W 320           // рендер сразу в родном разрешении панели 320x170
#define FR_H 170
#define FR_HOR 64          // горизонт
#define FR_F 160.0f        // фокусное расстояние (обзор 90° по ширине)
#define FR_BGW 512         // ширина панорамы неба/гор
#define FR_BGH 96          // её высота (выше и чуть ниже горизонта)
#define FR_SC (FR_HOR / 30.0f)   // масштаб высот гор/деревьев относительно прежней настройки
#define FR_CAM 1.7f        // высота глаз, м
#define FR_FAR 38          // дальность прорисовки, м
#define FR_PI2 6.2831853f
#define FR_CELL 56.0f      // длина участка, м
#define FR_START 14.0f     // где в участке начинается элемент
#define FR_SPIN_MAX 9.0f   // макс. скорость сальто, рад/с
#define FR_SPIN_ACC 30.0f  // разгон сальто, рад/с^2 (меньше = плавнее)
#define FR_SPIN_BRK 70.0f  // торможение вращения после отпускания кнопки
#define FR_LAND_TOL 0.95f  // допуск угла при приземлении, рад (~54°), иначе падение
#define FR_YAW_DELAY 0.28f // дольше держим в воздухе — 360, короче — просто подруливаем
#define FR_YAW_BACK 3.14f   // отпустил, не докрутив и половины оборота, — байк сам выровняется
#define FR_YAW_MAX 13.0f   // макс. скорость вращения 360, рад/с
#define FR_YAW_ACC 50.0f   // разгон 360, рад/с^2
#define FR_TURN 0.028f     // крутизна виража с контруклоном
#define FR_WALL 1.7f       // высота контруклона, м

struct FrInput { bool left, right, up, down, ok; };
struct FrGame {
  float z, x, vx, v, h, vy, pitch, spin, flipSum, t, crashT, shake;
  bool air, crashed, prevOk, lockUp, lockDown;
  int bonus, popupVal, popupN;
  float comp, pop, airT, popupT, fps;
  const char* popup;
  uint32_t seed;
  float yaw, yawSpin, yawSum, wallT;   // вращение 360 и время езды по контруклону
  bool lockL, lockR;
  float holdT;                         // сколько держим влево (<0) или вправо (>0) в этом прыжке
  char label[28];                      // название трюка для всплывающей надписи
};

static uint16_t* frBuf;    // кадр, в который сейчас рисуем

static inline float frClamp(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline uint32_t frHash(uint32_t a, uint32_t b) {
  uint32_t h = a * 374761393u + b * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}
static inline uint16_t frRGB(int r, int g, int b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
static uint8_t frHaze[3] = {176, 206, 226};
static inline uint16_t frFog(int r, int g, int b, float d) {     // дымка вдали
  float k = frClamp((d - 12) / (FR_FAR - 8), 0, 0.72f);
  return frRGB(r + (int)((frHaze[0] - r) * k), g + (int)((frHaze[1] - g) * k), b + (int)((frHaze[2] - b) * k));
}

// ---------- примитивы ----------
static inline void frPix(int x, int y, uint16_t c) { if (x >= 0 && x < FR_W && y >= 0 && y < FR_H) frBuf[y * FR_W + x] = c; }
static void frSpan(int x0, int x1, int y, uint16_t c) {
  if (y < 0 || y >= FR_H) return;
  if (x0 < 0) x0 = 0;
  if (x1 > FR_W) x1 = FR_W;
  for (int x = x0; x < x1; x++) frBuf[y * FR_W + x] = c;
}
static void frRect(int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; j++) frSpan(x, x + w, y + j, c); }
static void frDisc(float cx, float cy, float r, uint16_t c) {
  for (int y = (int)floorf(cy - r); y <= (int)ceilf(cy + r); y++) {
    float q = r * r - (y - cy) * (y - cy);
    if (q < 0) continue;
    float w = sqrtf(q);
    frSpan((int)lroundf(cx - w), (int)lroundf(cx + w) + 1, y, c);
  }
}
static void frLine(float x0, float y0, float x1, float y1, float r0, float r1, uint16_t c) {   // «толстая» линия
  float len = fmaxf(fabsf(x1 - x0), fabsf(y1 - y0));
  int n = (int)(len / fmaxf(1, fminf(r0, r1) * 0.35f)) + 1;
  if (n > 200) n = 200;
  for (int i = 0; i <= n; i++) {
    float k = (float)i / n, r = r0 + (r1 - r0) * k;
    if (r < 0.7f) frPix((int)lroundf(x0 + (x1 - x0) * k), (int)lroundf(y0 + (y1 - y0) * k), c);
    else frDisc(x0 + (x1 - x0) * k, y0 + (y1 - y0) * k, r, c);
  }
}

// ---------- биомы ----------
struct FrTheme { uint8_t top[3], hor[3], dirt[3], grass[3], leafD[3], leafL[3]; };
static const FrTheme FR_TH[4] = {
  {{52,108,186},{176,206,226},{142,102,66},{66,98,38},{20,48,32},{56,94,46}},     // лето
  {{88,128,184},{214,208,196},{124,88,60},{128,104,40},{132,62,22},{206,128,34}}, // осень
  {{54,62,124},{244,162,100},{150,96,62},{80,82,36},{22,36,32},{96,82,40}},       // закат
  {{30,92,180},{188,218,240},{136,122,106},{92,110,70},{24,56,52},{62,100,82}},   // горы
};
static const FrTheme* frTh = FR_TH;

// ---------- трасса: участки по 42 м, в каждом свой элемент ----------
enum { FE_NONE, FE_KICK, FE_DROP, FE_TABLE, FE_GAP, FE_ROLL, FE_BRIDGE, FE_DOUBLE, FE_BERM, FE_SBEND, FE_HILL, FE_STEPDOWN, FE_STEPUP };
struct FrFeat { int type; float h; int dir; };   // dir: +1 поворот вправо, -1 влево
static FrFeat frFeat(const FrGame& g, int c) {
  FrFeat f = { FE_NONE, 0, 1 };
  if (c < 1) return f;
  uint8_t bag[12] = {1,2,3,4,5,6,7,8,9,10,11,12};      // в каждой дюжине все элементы в случайном порядке
  int block = (c - 1) / 12;
  for (int i = 11; i > 0; i--) { int j = frHash(block * 16 + i, g.seed) % (i + 1); uint8_t t = bag[i]; bag[i] = bag[j]; bag[j] = t; }
  f.type = bag[(c - 1) % 12];
  f.dir = (frHash(c, g.seed ^ 0x77) & 1) ? 1 : -1;
  float r = (frHash(c, g.seed ^ 0x5A5A) % 100) / 100.0f;
  if (f.type == FE_DROP) f.h = 1.8f + r;
  else if (f.type == FE_DOUBLE) f.h = 1.3f + r * 0.4f;
  else if (f.type == FE_STEPDOWN) f.h = 2.2f + r * 0.8f;
  else if (f.type == FE_HILL) f.h = 3.6f;
  else f.h = 1.7f + r * 0.5f;                          // высота трамплина
  return f;
}
static inline int frCellOf(float z) { return (int)floorf(z / FR_CELL); }
static float frDepth(const FrFeat& f) {                // на сколько трасса после элемента ниже, чем до него
  switch (f.type) {
    case FE_DROP:     return f.h;
    case FE_DOUBLE:   return f.h * 2;
    case FE_STEPDOWN: return f.h;
    case FE_STEPUP:   return -1.2f;
    case FE_HILL:     return 5.0f;
  }
  return 0;
}
static float frRampS(const FrFeat& f, float s) {       // метры от начала трамплина, -1 если не на нём
  if (f.type == FE_KICK || f.type == FE_TABLE || f.type == FE_GAP || f.type == FE_STEPDOWN || f.type == FE_STEPUP)
    return s >= 0 && s < 6 ? s : -1;
  if (f.type == FE_HILL) return s >= 18 && s < 25 ? s - 18 : -1;
  return -1;
}
static float frRampLen(const FrFeat& f) { return f.type == FE_HILL ? 7.0f : 6.0f; }
static float frProfile(const FrFeat& f, float s) {     // s — метры от начала элемента
  if (s < 0) return 0;
  float ramp = s < 6 ? f.h * powf(s / 6, 1.6f) : 0;
  switch (f.type) {
    case FE_KICK:   return ramp;
    case FE_TABLE:  return s < 6 ? ramp : s < 12 ? f.h - 0.5f : s < 17 ? (f.h - 0.5f) * (17 - s) / 5 : 0;
    case FE_GAP:    return s < 6 ? ramp : s < 10 ? -2.5f : s < 15 ? 0.8f * (15 - s) / 5 : 0;
    case FE_ROLL:   return s < 15 ? 0.4f * (1 - cosf(s * FR_PI2 / 5)) : 0;
    case FE_DROP:   return -f.h;
    case FE_DOUBLE: return s < 9 ? -f.h : -2 * f.h;
    case FE_STEPDOWN: return s < 6 ? 1.1f * powf(s / 6, 1.6f) : -f.h;
    case FE_STEPUP:   return s < 6 ? 2.0f * powf(s / 6, 1.6f) : 1.2f;
    case FE_HILL: {                                    // длинный спуск, ровный участок и большой трамплин
      if (s < 16) { float k = s / 16; return -5.0f * k * k * (3 - 2 * k); }
      return s >= 18 && s < 25 ? -5.0f + f.h * powf((s - 18) / 7, 1.5f) : -5.0f;
    }
  }
  return 0;
}
// сила виража в точке z: знак = направление поворота, модуль 0..1
static float frTurn(const FrGame& g, float z) {
  int c = frCellOf(z);
  FrFeat f = frFeat(g, c);
  float s = z - c * FR_CELL - FR_START;
  if (f.type == FE_BERM && s > 0 && s < 30) return f.dir * sinf(s / 30 * 3.14159f);
  if (f.type == FE_SBEND && s > 0 && s < 36) return f.dir * sinf(s / 36 * FR_PI2);
  return 0;
}
static float frWallH(float k, float u) {               // высота контруклона в u метрах от середины наружу
  if (u <= 0.5f) return 0;
  float q = frClamp((u - 0.5f) / 2.3f, 0, 1);
  return FR_WALL * frClamp(fabsf(k) * 1.5f, 0, 1) * powf(q, 1.6f);
}
static float frGround(const FrGame& g, float z, int ref) {  // высота элементов относительно участка ref
  int c = frCellOf(z);
  float base = 0;
  for (int i = ref; i < c; i++) base -= frDepth(frFeat(g, i));
  return base + frProfile(frFeat(g, c), z - c * FR_CELL - FR_START);
}
static float frCurve(const FrGame& g, float z) {
  float p = (g.seed & 1023) * 0.0137f, q = (g.seed >> 10 & 1023) * 0.0171f;
  float ease = frClamp((z - 15) / 30, 0, 1);
  return ease * (0.011f * sinf(z * (0.031f + (g.seed >> 3 & 15) * .001f) + p) + 0.007f * sinf(z * 0.017f + q))
         + FR_TURN * frTurn(g, z);
}
static float frHeight(const FrGame& g, float z) {
  float p = (g.seed >> 7 & 255) * 0.05f;
  return 0.8f * sinf(z * 0.071f + p) + 0.3f * sinf(z * 0.19f + p * 3);
}

static void frReset(FrGame& g, uint32_t seed) {
  memset(&g, 0, sizeof(g));
  g.seed = seed; g.v = 8; g.popup = "";   // label обнулён memset'ом g.prevOk = true;
  frTh = &FR_TH[seed % 4];
  memcpy(frHaze, frTh->hor, 3);
}
static int frMeters(const FrGame& g) { return (int)g.z; }
static int frScoreOf(const FrGame& g) { return (int)g.z + g.bonus; }
static void frCrashNow(FrGame& g) { g.crashed = true; g.crashT = 0; g.popup = "CRASH!"; g.popupVal = 0; g.popupT = 2.0f; }

// dt в секундах
static void frStep(FrGame& g, const FrInput& in, float dt) {
  g.t += dt;
  if (g.popupT > 0) g.popupT -= dt;
  g.fps += (1.0f / dt - g.fps) * 0.1f;
  g.comp = fmaxf(0, g.comp - 3 * dt);
  g.pop = fmaxf(0, g.pop - dt);
  bool okEdge = in.ok && !g.prevOk;
  g.prevOk = in.ok;
  if (g.crashed) {
    g.crashT += dt;
    g.v *= 1 - 2.5f * dt;
    g.pitch -= 3.0f * dt * frClamp(1 - g.crashT, 0, 1);
    g.h = frClamp(g.h - 4 * dt, -0.9f, 9);
    g.shake = 4 * frClamp(1 - g.crashT, 0, 1);
    return;
  }
  g.shake = 0;
  float steer = (in.right ? 1.0f : 0) - (in.left ? 1.0f : 0);
  if (g.air && fabsf(g.holdT) >= FR_YAW_DELAY) steer = 0;   // это уже 360, а не руление
  g.vx += (steer * 4.2f - g.vx) * frClamp((g.air ? 7 : 8) * dt, 0, 1);
  g.x += g.vx * dt;
  float turn = frTurn(g, g.z + 1);
  float onWall = -g.x * (turn > 0 ? 1.0f : -1.0f);      // >0: мы на внешней стороне виража
  float push = frCurve(g, g.z + 3) * g.v * g.v * 0.9f;
  if (fabsf(turn) > 0.1f && onWall > 0) push *= 0.3f;   // контруклон держит
  if (!g.air) g.x -= push * dt;
  if (!g.air && fabsf(turn) > 0.3f && onWall > 0.7f) {
    g.wallT += dt;
    g.v = fminf(g.v + 2.5f * dt, 16.0f);                // вираж по стенке разгоняет
  }
  if (turn == 0 && g.wallT > 0) {
    if (g.wallT > 0.7f) {
      snprintf(g.label, sizeof(g.label), "BERM");
      g.popup = g.label; g.popupN = 1; g.popupVal = 15; g.popupT = 1.2f; g.bonus += 15;
    }
    g.wallT = 0;
  }
  if (fabsf(g.x) > 2.0f) {                              // край трассы только тормозит
    g.x = frClamp(g.x, -2.4f, 2.4f);
    if (!g.air && !(fabsf(turn) > 0.3f && onWall > 0)) { g.v -= 4 * dt; g.shake = 1.2f; }
  }

  int c = frCellOf(g.z);
  FrFeat f = frFeat(g, c);
  float s = g.z - c * FR_CELL - FR_START;
  bool onRamp = frRampS(f, s) >= 0;
  bool downhill = f.type == FE_HILL && s >= 0 && s < 18;   // плавный спуск: это не край, прыжка нет
  if (!g.air) {
    float acc = 0.6f;
    if (in.up) acc += 4.0f;
    if (in.down) acc -= 7.0f;
    acc -= (g.v - 8) * 0.25f;
    if (downhill && s < 16) acc += 9.8f * 5.0f * 6 * (s / 16) * (1 - s / 16) / 16;   // под горку быстрее
    float vmax = downhill || (f.type == FE_HILL && s < 25) ? 21.0f : fmaxf(13.0f, g.v - 3 * dt);
    g.v = frClamp(g.v + acc * dt, 6, vmax);
    if (okEdge) {
      if (onRamp) g.pop = 0.6f;                         // толчок на вылете: прыжок выше
      else { g.air = true; g.vy = 4.2f; }
    }
    g.shake += 0.25f;
  }

  float z0 = g.z, f0 = frGround(g, z0, c);
  g.z += g.v * dt;
  float df = frGround(g, g.z, c) - f0;
  bool wasAir = g.air && g.h > 0.0001f;

  if (!g.air && df < -0.3f && !downhill) {                           // край трамплина или дропа
    g.air = true; g.h = -df;
    g.vy = onRamp ? (f.type == FE_HILL ? 3.0f + g.v * 0.17f : 2.5f + g.v * 0.12f) + (g.pop > 0 ? 0.9f : 0) : 0.8f;
  } else if (g.air) g.h -= df;                          // в воздухе земля уходит из-под нас

  if (g.air) {
    if (!wasAir) {
      g.lockUp = in.up; g.lockDown = in.down; g.lockL = in.left; g.lockR = in.right;
      g.spin = g.flipSum = 0; g.yaw = g.yawSpin = g.yawSum = g.holdT = 0; g.airT = 0;
    }
    g.airT += dt;
    if (!in.up) g.lockUp = false;
    if (!in.down) g.lockDown = false;
    float want = 0;                                     // крутимся ТОЛЬКО пока кнопка зажата
    if (in.up && !g.lockUp) want = -1.0f;
    else if (in.down && !g.lockDown) want = 1.0f;
    float tgt = want * FR_SPIN_MAX;
    float lim = (want != 0 ? FR_SPIN_ACC : FR_SPIN_BRK) * dt;   // плавный разгон, быстрая остановка при отпускании
    g.spin += frClamp(tgt - g.spin, -lim, lim);
    g.pitch += g.spin * dt;
    g.flipSum += g.spin * dt;
    if (!in.left) g.lockL = false;
    if (!in.right) g.lockR = false;
    float wy = (in.right && !g.lockR ? 1.0f : 0) - (in.left && !g.lockL ? 1.0f : 0);   // 360: держим влево/вправо
    if (wy == 0) g.holdT = 0;
    else g.holdT = (g.holdT * wy > 0 ? g.holdT : 0) + wy * dt;
    if (fabsf(g.holdT) < FR_YAW_DELAY) wy = 0;          // короткое нажатие не крутит
    if (wy != 0 && g.yawSpin * wy < FR_YAW_MAX * 0.8f) g.yawSpin = wy * FR_YAW_MAX * 0.8f;   // стартуем сразу резко
    float ylim = (wy != 0 ? FR_YAW_ACC : FR_SPIN_BRK) * dt;
    g.yawSpin += frClamp(wy * FR_YAW_MAX - g.yawSpin, -ylim, ylim);
    g.yaw += g.yawSpin * dt;
    g.yawSum += g.yawSpin * dt;
    if (wy == 0 && fabsf(g.yawSum) < FR_YAW_BACK) {     // чуть повернул — плавно возвращаемся прямо
      float k = frClamp(10 * dt, 0, 1);
      g.yaw -= g.yaw * k; g.yawSum -= g.yawSum * k;
    }
    g.vy -= 12.0f * dt;
    g.h += g.vy * dt;
    if (g.h <= 0 && g.vy < 0) {
      int c2 = frCellOf(g.z);
      FrFeat f2 = frFeat(g, c2);
      float s2 = g.z - c2 * FR_CELL - FR_START;
      g.h = 0; g.air = false;
      if ((f2.type == FE_GAP && s2 >= 6 && s2 < 10) || fabsf(remainderf(g.pitch, FR_PI2)) > FR_LAND_TOL || fabsf(remainderf(g.yaw, FR_PI2)) > FR_LAND_TOL) { frCrashNow(g); return; }
      g.comp = frClamp(-g.vy / 9, 0, 1);
      g.shake = 3;
      int flips = (int)(fabsf(g.flipSum) / FR_PI2 + 0.5f);   // засчитываем только ровно докрученные
      int air = g.airT > 0.8f ? (int)(g.airT * 10) : 0;
      int spins = (int)(fabsf(g.yawSum) / FR_PI2 + 0.5f);
      if (flips > 0 || spins > 0) {
        const char* fl = g.flipSum > 0 ? "BACKFLIP" : "FRONTFLIP";
        if (flips > 0 && spins > 0) snprintf(g.label, sizeof(g.label), "%s %d", fl, spins * 360);
        else if (spins > 0) snprintf(g.label, sizeof(g.label), "%d", spins * 360);
        else snprintf(g.label, sizeof(g.label), "%s", fl);
        g.popup = g.label; g.popupN = flips > 0 ? flips : 1;
        g.popupVal = flips * 25 + spins * 30 + (flips > 0 && spins > 0 ? 20 : 0) + air; g.popupT = 1.5f;
        g.bonus += g.popupVal;
      } else if (air) { g.popup = "BIG AIR"; g.popupN = 1; g.popupVal = air; g.popupT = 1.3f; g.bonus += air; }
      g.pitch = g.spin = g.yaw = g.yawSpin = 0;
    }
  } else g.h = 0;
}

static inline int frB(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static inline uint16_t frCol(const uint8_t* c, int add, float d) { return frFog(frB(c[0] + add), frB(c[1] + add), frB(c[2] + add), d); }

static inline uint16_t frShade(const uint8_t* c, int add, float d) { return frCol(c, add, d); }
static void frPine(float sx, float base, float s, float d, uint32_t h) {
  float tall = (5.5f + (h % 45) * 0.1f) * s;
  int tw = (int)(0.17f * s), ty = (int)fmaxf(base - tall, 0);
  frRect((int)sx - tw, ty, tw + 1, (int)base - ty + 1, frFog(92, 62, 44, d));
  frRect((int)sx + 1, ty, tw, (int)base - ty + 1, frFog(56, 40, 30, d));
  uint16_t lit[4], dk[4];                               // цвета считаем один раз на дерево
  for (int i = 0; i < 4; i++) { lit[i] = frShade(frTh->leafL, i * 9 - 14, d); dk[i] = frShade(frTh->leafD, i * 9 - 14, d); }
  float top = base - tall * 1.1f, bot = base - tall * (0.2f + (h >> 6 & 3) * 0.09f);
  int y0 = (int)fmaxf(top, 0), y1 = (int)fminf(bot, FR_H - 1);
  float ik = 1.0f / (bot - top + 1);
  for (int y = y0; y <= y1; y++) {
    float k = (y - top) * ik, tier = k * 7 - (int)(k * 7);
    float half = 1.2f * s * k * (0.5f + 0.65f * tier) + 0.5f;
    uint32_t r = frHash(y, h);
    int a = (int)(sx - half) + (int)(r % 5) - 2, b = (int)(sx + half) + (int)(r >> 8 & 3) - 2, m = (int)(sx - half * 0.15f);
    if (a < 0) a = 0;
    if (b >= FR_W) b = FR_W - 1;
    uint16_t* p = frBuf + y * FR_W;
    for (int x = a; x <= b; x++) {
      uint32_t n = (x * 2654435761u) ^ r;
      p[x] = (x + (int)(n >> 29) - 3 < m ? lit : dk)[n >> 21 & 3];
    }
  }
}
static void frStone(float sx, float base, float s, float d) {
  frDisc(sx, base - 0.2f * s, 0.45f * s, frFog(86, 84, 82, d));
  frDisc(sx - 0.1f * s, base - 0.34f * s, 0.27f * s, frFog(138, 134, 126, d));
}

// ---------- фон: панорама 512x96 считается один раз за заезд ----------
static uint16_t* frBg;                 // задаётся снаружи (можно PSRAM)
static uint8_t frTex[64 * 64];         // таблица шума для земли
static uint32_t frBgSeed;
static float frWrapNoise(float x, float y, int per) {
  int ix = (int)floorf(x), iy = (int)floorf(y);
  float fx = x - ix, fy = y - iy;
  float a = frHash(ix % per, iy) & 255, b = frHash((ix + 1) % per, iy) & 255, c = frHash(ix % per, iy + 1) & 255, d = frHash((ix + 1) % per, iy + 1) & 255;
  float t = a + (b - a) * fx;
  return (t + (c + (d - c) * fx - t) * fy) / 255.0f;
}
static void frBuild(const FrGame& g) {
  frBgSeed = g.seed;
  for (int y = 0; y < 64; y++)
    for (int x = 0; x < 64; x++) frTex[y * 64 + x] = (uint8_t)(255 * frWrapNoise(x * 0.25f, y * 0.25f, 16));
  int ph = g.seed & 63;
  uint16_t* keep = frBuf;
  for (int u = 0; u < FR_BGW; u++) {
    const float uo = u * (256.0f / FR_BGW);                  // положение в «прежних» 256 колонках — форма гор та же, но детальнее
    const int u2 = (int)uo;
    int m = (int)((12 + 12 * frWrapNoise(uo / 32.0f, ph, 8) + 4 * frWrapNoise(uo / 8.0f, ph, 32)) * FR_SC);
    int snow = m + (int)((2 + (int)(frWrapNoise(uo / 4.0f, 3, 64) * 4)) * FR_SC);
    int m2 = (int)((21 + 9 * frWrapNoise(uo / 16.0f, ph + 40, 16)) * FR_SC);
    int tr = FR_HOR - (int)(((int)(frHash(u2 / 2, 7) % 7) - (u2 & 1)) * FR_SC);   // знаковое: без (int) при 0-1 получалось 4 млрд и полосы на небе
    for (int y = 0; y < FR_BGH; y++) {
      const float yo = y / FR_SC;                            // вертикаль в прежних единицах
      float k = frClamp((float)y / FR_HOR, 0, 1);
      float cl = frClamp((frWrapNoise(uo / 24.0f, yo * 0.13f, 11) * 0.7f + frWrapNoise(uo / 8.0f, yo * 0.3f, 32) * 0.3f - 0.52f) * 3, 0, 0.85f);
      int rgb[3];
      for (int i = 0; i < 3; i++) { float v = frTh->top[i] + (frTh->hor[i] - frTh->top[i]) * k; rgb[i] = (int)(v + (238 - v) * cl); }
      uint16_t c = frRGB(rgb[0], rgb[1], rgb[2]);
      if (y >= m) c = (y < snow && m < 19 * FR_SC) ? frRGB(226, 230, 240) : frRGB(100 + (int)yo, 122 + (int)yo, 156 + (int)yo / 2);
      if (y >= m2) c = frCol(frTh->leafD, 0, 30);
      if (y >= tr) c = frCol(frTh->leafD, -4, 22);
      frBg[y * FR_BGW + u] = c;
    }
  }
  frBuf = keep;
}

// выпуклый четырёхугольник (для стенки контруклона)
static void frQuad(const float* px, const float* py, uint16_t c) {
  float lo = py[0], hi = py[0];
  for (int i = 1; i < 4; i++) { lo = fminf(lo, py[i]); hi = fmaxf(hi, py[i]); }
  int y0 = (int)fmaxf(floorf(lo), 0), y1 = (int)fminf(ceilf(hi), FR_H - 1);
  for (int y = y0; y <= y1; y++) {
    float yc = frClamp(y + 0.5f, lo, hi), a = 1e9f, b = -1e9f;
    for (int i = 0; i < 4; i++) {
      int j = (i + 1) & 3;
      if ((yc - py[i]) * (yc - py[j]) > 0 || py[i] == py[j]) continue;
      float x = px[i] + (px[j] - px[i]) * (yc - py[i]) / (py[j] - py[i]);
      a = fminf(a, x); b = fmaxf(b, x);
    }
    if (b >= a) frSpan((int)frClamp(a, -1, FR_W), (int)frClamp(b, -1, FR_W) + 1, y, c);
  }
}

// ---------- мир ----------
static bool frLowRes = false;   // включается сам, когда кадров меньше 32 в секунду

static void frWorld(const FrGame& g) {
  if (frBgSeed != g.seed) frBuild(g);
  int pan = (int)(frCurve(g, g.z + 10) * 5000 + g.z * 0.04f) & (FR_BGW - 1);
  int first = FR_BGW - pan < FR_W ? FR_BGW - pan : FR_W;
  for (int y = 0; y < FR_BGH && y < FR_H; y++) {
    memcpy(frBuf + y * FR_W, frBg + y * FR_BGW + pan, first * 2);
    if (first < FR_W) memcpy(frBuf + y * FR_W + first, frBg + y * FR_BGW, (FR_W - first) * 2);
  }
  frDisc(196, 36, 9.0f, frRGB(255, 244, 214));
  frDisc(196, 36, 6.0f, 0xFFFF);

  static float cx[FR_FAR + 2], cy[FR_FAR + 2];
  int base = (int)floorf(g.z), ref = frCellOf(g.z);
  float frac = g.z - base, dx = 0, off = 0;
  float h0 = frHeight(g, g.z), slope = (frHeight(g, g.z + 4) - h0) / 4, f0 = frGround(g, g.z, ref);
  float here = frTurn(g, g.z + 1);
  float lift = g.air ? 0 : frWallH(here, -g.x * (here > 0 ? 1.0f : -1.0f));   // едем по стенке — глаза выше
  float camY = FR_CAM + g.h + lift - g.comp * 0.55f;
  cx[0] = 0; cy[0] = 0;
  for (int i = 1; i <= FR_FAR; i++) {
    off += dx; dx += frCurve(g, base + i);
    cx[i] = off;
    cy[i] = frHeight(g, base + i) - h0 - slope * (i - frac) + frGround(g, base + i, ref) - f0;
  }

  for (int i = FR_FAR - 1; i >= 0; i--) {
    float d0 = fmaxf(i - frac, 0.6f), d1 = i + 1 - frac;
    if (d1 <= 0.65f) continue;
    float s0 = FR_F / d0, s1 = FR_F / d1;
    float y0 = FR_HOR + (camY - cy[i]) * s0, y1 = FR_HOR + (camY - cy[i + 1]) * s1;
    float x0 = FR_W / 2 + (cx[i] - g.x) * s0, x1 = FR_W / 2 + (cx[i + 1] - g.x) * s1;
    int top = (int)floorf(y1), bot = (int)floorf(y0);
    if (i == 0) bot = FR_H;
    if (bot <= top) bot = top + 1;

    float zm = base + i + 0.5f;                        // что за элемент на этом метре
    int c = frCellOf(zm);
    FrFeat f = frFeat(g, c);
    float s = zm - c * FR_CELL - FR_START;
    float rs = frRampS(f, s);
    bool ramp = rs >= 0;
    bool gap = (f.type == FE_GAP && s >= 6 && s < 10) || (f.type == FE_STEPDOWN && s >= 6 && s < 9);
    bool face = f.type == FE_STEPUP && s >= 6 && s < 7;
    bool bridge = f.type == FE_BRIDGE && s >= 0 && s < 16;
    bool lip = face || (ramp && rs >= frRampLen(f) - 1) || (f.type == FE_DROP && s >= -1 && s < 0) || (f.type == FE_DOUBLE && ((s >= -1 && s < 0) || (s >= 8 && s < 9)));

    const uint8_t *dirt = frTh->dirt, *grass = frTh->grass;
    float inv = 1.0f / (y0 - y1 + 0.001f);
    for (int y = top < 0 ? 0 : top; y < bot && y < FR_H; y++) {
      float k = frClamp((y - y1) * inv, 0, 1);
      float d = d1 + (d0 - d1) * k, sc = FR_F / d, mid = x1 + (x0 - x1) * k;
      float wz = g.z + d, step = 1.0f / sc;
      int grain = d < 6 ? 256 : d > 22 ? 56 : 256 - (int)((d - 6) * 12);
      int zq = (int)(wz * 5);
      int fk = d < 12 ? 0 : (int)((d - 12) * 256 / (FR_FAR - 8));
      if (gap) fk += (int)(k * 100);
      if (fk > 184) fk = 184;
      int u = (int)(-mid * step * 4096), du = (int)(step * 4096);       // метры * 4096
      const uint8_t* big = frTex + ((int)(wz * 2.2f) & 63) * 64;        // пятна
      const uint8_t* shd = frTex + ((int)(wz * 1.1f + 23) & 63) * 64;   // тени крон
      bool seam = (zq % 3) == 0, edgeLine = lip && y <= top + 1;
      uint16_t* out = frBuf + y * FR_W;
      // экономный режим: каждая вторая строка земли копируется из предыдущей
      if (frLowRes && (y & 1) && y > top && y > 0) { memcpy(out, out - FR_W, FR_W * 2); continue; }
      for (int x = 0; x < FR_W; x += 2, u += du * 2) {   // земля через пиксель: вдвое меньше вычислений
        int au = u < 0 ? -u : u;
        uint32_t n = frHash(u >> 9, zq);
        int b = big[(u * 9 >> 13) & 63];
        int sh = (((int)(n & 39) - 20) * grain >> 8) + ((b - 128) >> 3) + (((x >> 1) + y) & 1) * 5;
        if (shd[(u * 7 >> 14) & 63] > 152) sh -= 26;
        int r, gg, bb;
        if (gap) { r = 70 + sh; gg = 54 + sh; bb = 46 + sh; }
        else if (ramp && au < 7800) {
          if (au > 7000) { r = 70; gg = 46; bb = 28; }
          else { int q = (sh >> 1) - (seam ? 55 : 0); r = 176 + q; gg = 124 + q; bb = 70; }
        } else if (bridge) {
          if (au < 6960) { if (seam) { r = 66; gg = 44; bb = 28; } else { r = 150 + sh; gg = 108 + sh; bb = 68; } }
          else { r = 46; gg = 100 + (b >> 2); bb = 128 + (b >> 2) + ((n & 31) == 0 ? 90 : 0); }
        } else if (au + (b - 128) * 8 < 7800) {
          int q = sh + (au > 1650 && au < 3250 ? -20 : 0) + (((n >> 16) & 15) == 0 && grain > 120 ? 46 : 0);
          r = dirt[0] + q; gg = dirt[1] + q; bb = dirt[2] + q;
        } else {
          int q = sh + (((n >> 21) & 7) == 0 ? 30 : 0);
          r = grass[0] + q; gg = grass[1] + q; bb = grass[2] + q;
        }
        if (edgeLine && au < 7800) { r = 250; gg = 200; bb = 50; }
        r = frB(r); gg = frB(gg); bb = frB(bb);
        r += (frHaze[0] - r) * fk >> 8; gg += (frHaze[1] - gg) * fk >> 8; bb += (frHaze[2] - bb) * fk >> 8;
        out[x] = out[x + 1] = frRGB(r, gg, bb);
      }
    }

    float turn0 = frTurn(g, g.z + d0), turn1 = frTurn(g, base + i + 1);
    bool wall = fabsf(turn0) > 0.03f || fabsf(turn1) > 0.03f;
    float out = (turn0 + turn1) > 0 ? -1.0f : 1.0f;     // стенка с внешней стороны поворота
    if (wall) {
      static const float U[5] = {0.5f, 1.15f, 1.8f, 2.4f, 2.8f};
      for (int j = 0; j < 4; j++) {
        float px[4] = { x0 + out * U[j] * s0, x1 + out * U[j] * s1, x1 + out * U[j + 1] * s1, x0 + out * U[j + 1] * s0 };
        float py[4] = { y0 - frWallH(turn0, U[j]) * s0, y1 - frWallH(turn1, U[j]) * s1,
                        y1 - frWallH(turn1, U[j + 1]) * s1, y0 - frWallH(turn0, U[j + 1]) * s0 };
        int q = j * 14 - 18 + ((base + i) & 1 ? 9 : -9);
        frQuad(px, py, frCol(frTh->dirt, q, d1));
        if (j == 3) frLine(px[3], py[3], px[2], py[2], 0.05f * s0, 0.05f * s1,
                           ((base + i) & 1) ? frFog(240, 236, 224, d1) : frFog(220, 56, 40, d1));   // бордюр по верху
      }
    }

    int k = base + i + 1;
    float d = d1, sc = s1;
    bool water = bridge;
    for (int side = -1; side <= 1; side += 2) {
      for (int row = i < 24 ? 1 : 0; row >= 0; row--) {             // два ряда деревьев
        uint32_t h = frHash(k, g.seed * 5 + side + row * 7 + 3);
        if ((h & 3) == 0 && !water) frPine(x1 + side * (4.0f + row * 4.5f + (h >> 3 & 31) * 0.12f) * sc, y1, sc, d, h);
      }
      uint32_t h = frHash(k, g.seed * 3 + side + 2);
      bool clear = !(wall && side == out);                // на стенке нет травы и камней
      if (clear && !water && !gap && (h & 3) == 0) {            // трава, папоротник
        float bx = x1 + side * (2.4f + (h >> 14 & 7) * 0.2f) * sc;
        for (int b = -3; b <= 3; b++)
          frLine(bx, y1, bx + b * 0.14f * sc, y1 - (0.55f - abs(b) * 0.1f) * sc, 0, 0, frCol(frTh->grass, 34 + b * 6, d));
      }
      if (clear && !water && (h >> 9 & 15) == 0) frStone(x1 + side * (3.3f + (h >> 17 & 7) * 0.2f) * sc, y1, sc, d);
      if (bridge && (k % 2) == 0) {                    // перила моста
        frLine(x1 + side * 1.9f * sc, y1, x1 + side * 1.9f * sc, y1 - 0.8f * sc, 0.05f * sc, 0.05f * sc, frFog(96, 64, 40, d));
        frLine(x1 + side * 1.9f * sc, y1 - 0.8f * sc, x0 + side * 1.9f * s0, y0 - 0.8f * s0, 0, 0, frFog(160, 116, 74, d));
      }
      if (ramp && rs < 1) frLine(x1 + side * 2.0f * sc, y1, x1 + side * 2.0f * sc, y1 - 2.0f * sc, 0.06f * sc, 0.06f * sc, frFog(214, 40, 36, d));  // флаги
      if (ramp && rs < 1) frRect((int)(x1 + side * 2.0f * sc) - (side > 0 ? (int)(0.6f * sc) : 0), (int)(y1 - 2.0f * sc), (int)(0.6f * sc) + 1, (int)(0.4f * sc) + 1, frFog(240, 60, 44, d));
    }
  }
}

// ---------- вращение вида при сальто (от первого лица) ----------
static void frPitchView(const uint16_t* src, uint16_t* dst, float pitch) {
  for (int y = 0; y < FR_H; y++) {
    float e = remainderf(pitch + atanf((FR_HOR - y) / FR_F), FR_PI2);
    bool back = fabsf(e) > FR_PI2 / 4;
    if (back) e = (e > 0 ? FR_PI2 / 2 : -FR_PI2 / 2) - e;
    float sy = FR_HOR - FR_F * tanf(frClamp(e, -1.45f, 1.45f));
    uint16_t* out = dst + y * FR_W;
    if (sy >= 0 && sy < FR_H) {
      const uint16_t* row = src + (int)sy * FR_W;
      for (int x = 0; x < FR_W; x++) out[x] = row[back ? FR_W - 1 - x : x];
    } else if (sy < 0) {                                 // небо в зените с облаками
      for (int x = 0; x < FR_W; x++) {
        bool cloud = (frHash(x / 28, (int)(e * 9)) & 7) == 0;
        out[x] = cloud ? frRGB(214, 230, 246) : frRGB(frTh->top[0], frTh->top[1], frTh->top[2]);
      }
    } else {                                             // земля прямо под нами
      for (int x = 0; x < FR_W; x++) {
        int sh = (int)(frHash(x / 3, (int)(e * 30)) % 30) - 15;
        float persp = 0.75f + 0.5f * y / FR_H;
        int edge = (int)(88 * persp) + (int)(frHash(y / 3, (int)(e * 20)) % 7) - 3;
        bool stone = (frHash(x / 4, (int)(e * 22) + 91) & 15) == 0;
        if (abs(x - FR_W / 2) >= edge) out[x] = frCol(frTh->grass, sh, 0);
        else if (stone) out[x] = frRGB(196 + sh, 170 + sh, 132 + sh);
        else out[x] = frCol(frTh->dirt, sh - (abs(abs(x - FR_W / 2) - 32) < 10 ? 20 : 0), 0);
      }
    }
  }
}

// ---------- вращение вида при 360 ----------
// Спереди и сзади берётся готовый кадр, по бокам рисуется лес из того же неба, что и впереди.
static void frYawView(const uint16_t* src, uint16_t* dst, float yaw) {
  static int16_t col[FR_W], sky[FR_W];
  for (int x = 0; x < FR_W; x++) {
    float dir = remainderf(yaw + atanf((x - FR_W / 2) / FR_F), FR_PI2);
    float back = remainderf(dir - FR_PI2 / 2, FR_PI2);
    float e = fabsf(dir) <= FR_PI2 / 8 ? dir : fabsf(back) <= FR_PI2 / 8 ? back : 9;
    col[x] = e < 9 ? (int16_t)frClamp(FR_W / 2 + FR_F * tanf(e), 0, FR_W - 1) : -1;
    sky[x] = (int)((dir / FR_PI2 + 1) * FR_BGW) & (FR_BGW - 1);
  }
  frBuf = dst;
  for (int y = 0; y < FR_H; y++)                        // небо и трава вокруг
    for (int x = 0; x < FR_W; x++)
      dst[y * FR_W + x] = y < FR_HOR + 4 ? frBg[y * FR_BGW + sky[x]]
                          : frCol(frTh->grass, (int)(frHash(sky[x] / 4, 2000 / (y - FR_HOR)) % 34) - 17, 600.0f / (y - FR_HOR));
  for (int pass = 0; pass < 2; pass++)                  // лес по кругу: сначала дальний
    for (int k = 0; k < 28; k++) {
      uint32_t h = frHash(k, 40 + pass);
      float rel = remainderf((k + (h >> 8 & 15) / 16.0f) * FR_PI2 / 28 - yaw, FR_PI2);
      if (fabsf(rel) > 1.25f) continue;
      float d = pass ? 6.0f + h % 5 : 14.0f + h % 9, sc = FR_F / d;
      frPine(FR_W / 2 + FR_F * tanf(rel), FR_HOR + FR_CAM * sc, sc, d, h);
    }
  for (int y = 0; y < FR_H; y++)                        // спереди и сзади — настоящая трасса
    for (int x = 0; x < FR_W; x++)
      if (col[x] >= 0) dst[y * FR_W + x] = src[y * FR_W + col[x]];
}

static void frBike(const FrGame& g) {
  // Руль, вилка и руки — битмап 320x100 из freeride_bars.h, рисуется 1:1 у нижнего края. Чёрный (0x0000) — прозрачный.
  // Руль качается: ход, крен в поворотах, тряска.
  float steer = g.vx / 4.2f;
  float bob = g.comp * 12 + sinf(g.t * g.v * 3.1f) * (g.air ? 0 : 1.2f) + sinf(g.t * 47) * g.shake * 1.4f;
  int xo = (int)lroundf(steer * 12);
  const int BW = freeride_bars_width, BH = freeride_bars_height;
  float y0 = FR_H - BH + bob - frClamp(g.h * 4, 0, 6);
  float slope = steer * 4 * 0.0195f;                    // наклон руля при повороте
  for (int dx = 0; dx < FR_W; dx++) {
    int sx = dx - xo;
    if (sx < 0 || sx >= BW) continue;
    int top = (int)lroundf(y0 + (dx - FR_W / 2) * slope);
    for (int dy = top < 0 ? 0 : top; dy < FR_H; dy++) {
      int sy = dy - top;
      if (sy > BH - 4) sy = BH - 4;                      // ниже картинки тянем нижнюю строку вилки: обрыв не виден при тряске и наклоне
      uint16_t p = pgm_read_word(&freeride_bars[sy * BW + sx]);
      if (p) frBuf[dy * FR_W + dx] = p;
    }
  }
}

// ---------- HUD: рисуется поверх готового кадра штатным шрифтом панели (см. frHud) ----------
// tmp — второй буфер 320x170 для сальто
static void frRender(const FrGame& g, uint16_t* out, uint16_t* tmp) {
  bool turned = fabsf(remainderf(g.pitch, FR_PI2)) > 0.02f;
  frBuf = out;
  if (g.fps > 0 && g.fps < 32) frLowRes = true; else if (g.fps > 46) frLowRes = false;
  frWorld(g);
  if (fabsf(remainderf(g.yaw, FR_PI2)) > 0.02f) { memcpy(tmp, out, FR_W * FR_H * 2); frYawView(tmp, out, g.yaw); }
  if (turned) { memcpy(tmp, out, FR_W * FR_H * 2); frPitchView(tmp, out, g.pitch); }
  else {                                                 // крен камеры в поворотах
    float roll = g.vx * 0.024f + (g.air ? 0 : 0.14f * frTurn(g, g.z + 2));   // в вираже камера ложится в поворот
    int off[FR_W]; bool any = false;
    for (int x = 0; x < FR_W; x++) { off[x] = (int)lroundf((x - FR_W / 2) * roll); any |= off[x] != 0; }
    if (any) {                       // строками, а не столбцами: так PSRAM читается через кэш в разы быстрее
      memcpy(tmp, out, FR_W * FR_H * 2);
      for (int y = 0; y < FR_H; y++)
        for (int x = 0; x < FR_W; x++) {
          int yy = y + off[x];
          out[y * FR_W + x] = tmp[(yy < 0 ? 0 : yy >= FR_H ? FR_H - 1 : yy) * FR_W + x];
        }
    }
  }
  if (!g.air && g.comp > 0.05f)                          // пыль после приземления
    for (int i = 0; i < (int)(g.comp * 90); i++) {
      uint32_t h = frHash(i, (int)(g.t * 30));
      frDisc((i & 1 ? 50 : 270) + (int)(h % 81) - 40, FR_H - 12 - (int)(h >> 8) % 38, (h >> 16) % 3 * 1.4f, frRGB(186, 154, 116));
    }
  if (!g.crashed) frBike(g);
  if (!g.crashed && g.v > 13) {                          // линии скорости по краям
    for (int i = 0; i < 6; i++) {
      uint32_t h = frHash(i, (int)(g.t * 20));
      float sx = (i & 1) ? 300 : 18, sy = 16 + h % 116;
      frLine(sx, sy, sx + (sx - FR_W / 2) * 0.18f, sy + (sy - FR_HOR) * 0.18f, 0, 0, frRGB(228, 238, 250));
    }
  }
}

// HUD поверх кадра: метры, скорость, FPS, подсказка о следующем элементе и всплывающие очки (родным шрифтом панели)
static void frHud(const FrGame& g) {
  char b[32];
  auto shadowText2 = [&](int x, int y, const char* t, uint16_t c, bool right = false, bool center = false) {
    int w = (int)strlen(t) * 12;
    if (right) x -= w; if (center) x -= w / 2;
    uiText2(x + 1, y + 1, t, 0);
    uiText2(x, y, t, c);
  };
  auto note = [&](const char* t, uint16_t c) {           // середина верхней строки
    if (strlen(t) <= 13) shadowText2(FR_W / 2, 5, t, c, false, true);
    else {                                               // длинная надпись — мелким шрифтом, чтобы не налезать
      const int x = FR_W / 2 - (int)strlen(t) * 3;
      uiText(x + 1, 10, t, 0);
      uiText(x, 9, t, c);
    }
  };
  snprintf(b, sizeof(b), "%dM", frMeters(g));
  shadowText2(6, 5, b, 0xFFFF);
  snprintf(b, sizeof(b), "%dKM/H", (int)(g.v * 3.6f));
  shadowText2(FR_W - 6, 5, b, frRGB(255, 214, 72), true);
  snprintf(b, sizeof(b), "%dFPS", (int)(g.fps + 0.5f));
  uiText(7, 25, b, 0);
  uiText(6, 24, b, frRGB(150, 255, 150));
  int c = frCellOf(g.z);                                 // подсказка о следующем элементе
  float left = c * FR_CELL + FR_START - g.z;
  FrFeat f = frFeat(g, c);
  static const char* nm[] = {"", "KICKER", "DROP", "TABLE", "GAP", "ROLLERS", "BRIDGE", "DOUBLE DROP", "BERM", "S-BEND", "BIG HILL", "STEPDOWN", "STEPUP"};
  if (g.popupT <= 0 && !g.air && f.type && left > 0 && left < 18) {
    if (f.type == FE_BERM) snprintf(b, sizeof(b), f.dir > 0 ? "BERM > %dM" : "< BERM %dM", (int)left);
    else snprintf(b, sizeof(b), "%s %dM", nm[f.type], (int)left);
    note(b, frRGB(255, 255, 255));
  }
  if (g.popupT > 0) {
    if (g.popupVal) {
      if (g.popupN > 1) snprintf(b, sizeof(b), "%s x%d +%d", g.popup, g.popupN, g.popupVal);
      else snprintf(b, sizeof(b), "%s +%d", g.popup, g.popupVal);
    } else snprintf(b, sizeof(b), "%s", g.popup);
    note(b, g.crashed ? frRGB(255, 70, 60) : frRGB(255, 240, 90));
  }
}
#pragma GCC pop_options
