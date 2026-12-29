#pragma once
// Круглые цифры: линия постоянной толщины со скруглёнными концами и сглаженными краями.
#include <math.h>

struct CdPath { float x[96], y[96]; bool move[96]; int n; };
static void cdPt(CdPath& p, float x, float y, bool move = false) {
  if (p.n < 96) { p.x[p.n] = x; p.y[p.n] = y; p.move[p.n] = move; p.n++; }
}
// дуга эллипса, углы в градусах: 0 — вправо, 90 — вниз
static void cdArc(CdPath& p, float cx, float cy, float rx, float ry, int a0, int a1, bool move = false) {
  const int st = (abs(a1 - a0) + 14) / 15;
  for (int i = 0; i <= st; i++) {
    const float a = (a0 + (a1 - a0) * (float)i / st) * 0.0174533f;
    cdPt(p, cx + cosf(a) * rx, cy + sinf(a) * ry, move && i == 0);
  }
}
// цифра в сетке 100 x 160
static void cdBuild(CdPath& p, int d) {
  p.n = 0;
  switch (d) {
    case 0: cdArc(p, 50, 52, 50, 52, 180, 360, true); cdArc(p, 50, 108, 50, 52, 0, 180); cdPt(p, 0, 52); break;
    case 1: cdPt(p, 18, 36, true); cdPt(p, 62, 0); cdPt(p, 62, 160); break;
    case 2: cdArc(p, 50, 46, 48, 46, 185, 395, true); cdPt(p, 2, 160); cdPt(p, 100, 160); break;
    case 3: cdArc(p, 50, 40, 44, 40, 205, 450, true); cdArc(p, 50, 120, 50, 40, 270, 515); break;
    case 4: cdPt(p, 76, 160, true); cdPt(p, 76, 0); cdPt(p, 0, 112); cdPt(p, 100, 112); break;
    case 5: cdPt(p, 90, 0, true); cdPt(p, 14, 0); cdPt(p, 8, 78); cdArc(p, 48, 108, 52, 52, 220, 510); break;
    case 6: cdArc(p, 82, 108, 82, 108, 266, 180, true); cdArc(p, 50, 108, 50, 52, 180, 540, true); break;
    case 7: cdPt(p, 0, 0, true); cdPt(p, 100, 0); cdPt(p, 36, 160); break;
    case 8: cdArc(p, 50, 39, 41, 39, 0, 360, true); cdArc(p, 50, 119, 50, 41, 0, 360, true); break;
    default: cdArc(p, 18, 52, 82, 108, 86, 0, true); cdArc(p, 50, 52, 50, 52, 0, 360, true); break;
  }
}
// (x, y) и w x h — по осевой линии; r — половина толщины
static void clockDigit(int x, int y, int w, int h, float r, int d, uint16_t col, uint16_t bg) {
  static CdPath p;
  cdBuild(p, d);
  for (int i = 0; i < p.n; i++) { p.x[i] = x + p.x[i] * w / 100.0f; p.y[i] = y + p.y[i] * h / 160.0f; }
  const int pad = (int)r + 2;
  for (int py = y - pad; py <= y + h + pad; py++)
    for (int px = x - pad; px <= x + w + pad; px++) {
      float best = 1e9f;
      const float fx = px + 0.5f, fy = py + 0.5f;
      for (int i = 1; i < p.n; i++) {
        if (p.move[i]) continue;
        const float vx = p.x[i] - p.x[i - 1], vy = p.y[i] - p.y[i - 1], wx = fx - p.x[i - 1], wy = fy - p.y[i - 1];
        const float l2 = vx * vx + vy * vy;
        float t = l2 > 1e-6f ? (wx * vx + wy * vy) / l2 : 0;
        t = t < 0 ? 0 : (t > 1 ? 1 : t);
        const float dx = wx - vx * t, dy = wy - vy * t, q = dx * dx + dy * dy;
        if (q < best) best = q;
      }
      const float a = r + 0.5f - sqrtf(best);
      if (a >= 1) display.drawPixel(px, py, col);
      else if (a > 0) display.drawPixel(px, py, uiMix(bg, col, a));
    }
}
