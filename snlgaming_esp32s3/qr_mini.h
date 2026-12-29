#pragma once
// Мини-генератор QR для адресов веб-приложений: версии 1-4, коррекция L, байтовый режим, маска 0.
#include <stdint.h>
#include <string.h>

#define QRM_MAX 33

static uint8_t qrmMod[QRM_MAX][QRM_MAX], qrmFix[QRM_MAX][QRM_MAX];

static uint8_t qrmMul(uint8_t a, uint8_t b) {
  int r = 0;
  for (int i = 7; i >= 0; i--) { r = (r << 1) ^ ((r >> 7) * 0x11D); r ^= ((b >> i) & 1) * a; }
  return (uint8_t)r;
}
static void qrmSet(int x, int y, bool dark) { qrmMod[y][x] = dark; qrmFix[y][x] = 1; }

// возвращает сторону кода в модулях, 0 — строка слишком длинная
static int qrmEncode(const char* text) {
  static const uint8_t DATA[4] = {19, 34, 55, 80}, ECC[4] = {7, 10, 15, 20};
  const int len = (int)strlen(text);
  int v = 0;
  while (v < 4 && len > DATA[v] - 2) v++;
  if (v == 4) return 0;
  const int n = DATA[v], e = ECC[v], size = 21 + 4 * v;

  uint8_t cw[100];
  memset(cw, 0, sizeof(cw));
  int bit = 0;
  auto put = [&](int val, int cnt) { for (int i = cnt - 1; i >= 0; i--, bit++) cw[bit / 8] |= ((val >> i) & 1) << (7 - bit % 8); };
  put(4, 4); put(len, 8);
  for (int i = 0; i < len; i++) put((uint8_t)text[i], 8);
  put(0, 4);
  for (int i = bit / 8, p = 0; i < n; i++, p++) cw[i] = (p & 1) ? 0x11 : 0xEC;

  // Рид-Соломон (один блок)
  uint8_t div[20] = {0}, rem[20] = {0}, root = 1;
  div[e - 1] = 1;
  for (int i = 0; i < e; i++) {
    for (int j = 0; j < e; j++) { div[j] = qrmMul(div[j], root); if (j + 1 < e) div[j] ^= div[j + 1]; }
    root = qrmMul(root, 2);
  }
  for (int i = 0; i < n; i++) {
    const uint8_t f = cw[i] ^ rem[0];
    memmove(rem, rem + 1, e - 1); rem[e - 1] = 0;
    for (int j = 0; j < e; j++) rem[j] ^= qrmMul(div[j], f);
  }
  memcpy(cw + n, rem, e);

  // служебные узоры
  memset(qrmMod, 0, sizeof(qrmMod)); memset(qrmFix, 0, sizeof(qrmFix));
  for (int i = 0; i < size; i++) { qrmSet(6, i, !(i & 1)); qrmSet(i, 6, !(i & 1)); }
  const int fx[3] = {3, size - 4, 3}, fy[3] = {3, 3, size - 4};
  for (int k = 0; k < 3; k++)
    for (int dy = -4; dy <= 4; dy++)
      for (int dx = -4; dx <= 4; dx++) {
        const int x = fx[k] + dx, y = fy[k] + dy, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, d = ax > ay ? ax : ay;
        if (x >= 0 && y >= 0 && x < size && y < size) qrmSet(x, y, d != 2 && d != 4);
      }
  if (v > 0)
    for (int dy = -2; dy <= 2; dy++)
      for (int dx = -2; dx <= 2; dx++) {
        const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        qrmSet(size - 7 + dx, size - 7 + dy, (ax > ay ? ax : ay) != 1);
      }
  const int fmt = 0x77C4;                                   // уровень L, маска 0
  for (int i = 0; i <= 5; i++) qrmSet(8, i, (fmt >> i) & 1);
  qrmSet(8, 7, (fmt >> 6) & 1); qrmSet(8, 8, (fmt >> 7) & 1); qrmSet(7, 8, (fmt >> 8) & 1);
  for (int i = 9; i < 15; i++) qrmSet(14 - i, 8, (fmt >> i) & 1);
  for (int i = 0; i < 8; i++) qrmSet(size - 1 - i, 8, (fmt >> i) & 1);
  for (int i = 8; i < 15; i++) qrmSet(8, size - 15 + i, (fmt >> i) & 1);
  qrmSet(8, size - 8, true);

  // данные змейкой + маска 0
  int k = 0;
  for (int right = size - 1; right >= 1; right -= 2) {
    if (right == 6) right = 5;
    for (int vert = 0; vert < size; vert++)
      for (int j = 0; j < 2; j++) {
        const int x = right - j, y = ((right + 1) & 2) ? vert : size - 1 - vert;
        if (qrmFix[y][x]) continue;
        bool dark = false;
        if (k < (n + e) * 8) { dark = (cw[k / 8] >> (7 - k % 8)) & 1; k++; }
        if (((x + y) & 1) == 0) dark = !dark;
        qrmMod[y][x] = dark;
      }
  }
  return size;
}
