#ifndef _snl_game_art_h
#define _snl_game_art_h
// Пиксельные спрайты: динозавр, кактусы, летун, птица. '.' — прозрачно.

static bool artMono = false;               // силуэтный режим (динозавр): один цвет «чернил»
static uint16_t artInk = 0, artPaper = 0xFFFF, artSoft = 0;
static uint16_t artCol(char c) {
  if (artMono) return c == 'w' ? artPaper : (c == 'l' ? artSoft : artInk);
  switch (c) {
    case 't': return C565(40, 200, 188);
    case 'T': return C565(18, 132, 140);
    case 'c': return C565(255, 240, 204);
    case 'M': return C565(236, 66, 148);
    case 'k': return C565(24, 34, 40);
    case 'g': return C565(84, 186, 96);
    case 'd': return C565(48, 128, 72);
    case 'l': return C565(214, 238, 150);
    case 'o': return C565(255, 146, 48);
    case 'w': return C565(255, 255, 255);
    case 'r': return C565(240, 82, 92);
    case 'R': return C565(184, 44, 70);
    case 'p': return C565(255, 196, 180);
    case 'y': return C565(255, 208, 56);
    case 'v': return C565(150, 112, 214);
    case 'V': return C565(96, 66, 156);
    case 'Y': return C565(250, 186, 48);     // цвета птицы — как на иконке Flappy
    case 'O': return C565(232, 134, 48);
    case 'C': return C565(255, 222, 150);
    case 'F': return C565(250, 56, 8);
    default:  return 0;
  }
}
static void artBlit(int x, int y, const char* const* rows, int h, int s) {
  for (int j = 0; j < h; j++) {
    const char* r = rows[j];
    for (int i = 0; r[i]; ) {
      const char c = r[i];
      int i0 = i;
      while (r[i] == c) i++;
      if (c != '.') display.fillRect(x + i0 * s, y + j * s, (i - i0) * s, s, artCol(c));
    }
  }
}

// динозавр с иконки DINO: 20x18 туловище + 4 строки ног
static const char* const ART_DINO[18] = {
  "...........kkkkkkkk.",
  "..........kkkkkkkkkk",
  "..........kkwkkkkkkk",
  "..........kkkkkkkkkk",
  "..........kkkkkkkkkk",
  "..........kkkkkkkkkk",
  "..........kkkkk.....",
  "..........kkkkkkkk..",
  "k........kkkkk......",
  "k.......kkkkkk......",
  "kk....kkkkkkkkkk....",
  "kkk..kkkkkkkkk.k....",
  "kkkkkkkkkkkkkk......",
  "kkkkkkkkkkkkkk......",
  ".kkkkkkkkkkkk.......",
  "..kkkkkkkkkkk.......",
  "...kkkkkkkkk........",
  "....kkkkkkk........."
};
static const char* const ART_DINO_LEGS[3][4] = {
  { ".....kkk.kk.........", ".....kk...k.........", ".....k....k.........", ".....kk...kk........" },
  { ".....kkk.kk.........", ".....kk...kkk.......", ".....k..............", ".....kk............." },
  { ".....kkk.kk.........", "......kkk.k.........", "..........k.........", "..........kk........" }
};
static const char* const ART_DUCK[9] = {
  "k.............kkkkkkk.",
  "kk...........kkwkkkkkk",
  "kkk..kkkkkk..kkkkkkkkk",
  "kkkkkkkkkkkkkkkkkkkkkk",
  ".kkkkkkkkkkkkkkkkkkkkk",
  "..kkkkkkkkkkkkkkkk....",
  "...kkkkkkkkkkkkkkkkk..",
  "....kkkkkkkkk.k.......",
  ".....kkkkk............"
};
static const char* const ART_DUCK_LEGS[2][2] = {
  { "....kkk..kkk..........", "....kkkk.............." },
  { "....kkk..kkk..........", ".........kkkk........." }
};

static const char* const ART_CACT_S[16] = {
  "...kk...", "..kggk..", "..kgdk..", "..kgdk.k", "k.kgdkkg", "gkkgdkgd", "gkkgdkgd", "gdkgdggd",
  "kggggddk", ".kkgdkk.", "..kgdk..", "..kgdk..", "..kgdk..", "..kgdk..", "..kgdk..", "..kgdk.." };
static const char* const ART_CACT_B[20] = {
  "....kkkk....", "...kggggk...", "...kgggdk...", "...kgggdk.kk", "...kgggdkkgd", "kk.kgggdkkgd", "gdkkgggdkkgd", "gdkkgggdkkgd",
  "gdkkgggdkggd", "gdkkgggdggdk", "ggggggggddk.", "kggggggdkk..", ".kkkgggdk...", "...kgggdk...", "...kgggdk...", "...kgggdk...",
  "...kgggdk...", "...kgggdk...", "...kgggdk...", "...kgggdk..." };
static const char* const ART_FLY[2][10] = {
  { "......kk........", ".....kvvk.......", ".....kvVvk......", "..kk.kvVVvk.....", ".kwvkkvVVVk...kk", "kvkvvvvvvvvkkvk.",
    "yykvvvvvvvvvvk..", "...kkvvvvvvkk...", ".....kkkkkk.....", "................" },
  { "................", "................", "................", "..kk............", ".kwvkkkkkkk...kk", "kvkvvvvvvvvkkvk.",
    "yykvvVVVVvvvvk..", "...kkvVVVvvkk...", ".....kvVvkk.....", "......kkk......." } };

// своя птица 17x12: три положения крыла, рисуется x2 с наклоном
static const char* const ART_BIRD[3][12] = {
  { ".....kkkkkk......", ".kkkkkCCYkwwk....", "kwwwwwkYkwwwwk...", "kwwwwwkYkwwwkwk..", "kCwwwCkYkwwwkwk..", "kkCCCkYYYkwwwwk..", "kYkkkYYYYYkkkkkk.", "kYYYYYYYYkFFFFFFk", ".kOOOOOOkFkkkkkk.", ".kOOOOOOOkFFFFFk.", "..kkOOOOOOkkkkk..", "....kkkkkk......." },
  { ".....kkkkkk......", "...kkCCCYkwwk....", "..kCYYYYkwwwwk...", ".kkkkkYYkwwwkwk..", "kwwwwwkYkwwwkwk..", "kwwwwwkYYkwwwwk..", "kCwwwCkYYYkkkkkk.", "kkCCCkYYYkFFFFFFk", ".kkkkOOOkFkkkkkk.", ".kOOOOOOOkFFFFFk.", "..kkOOOOOOkkkkk..", "....kkkkkk......." },
  { ".....kkkkkk......", "...kkCCCYkwwk....", "..kCYYYYkwwwwk...", ".kYYYYYYkwwwkwk..", "kYYYYYYYkwwwkwk..", "kkkkkkYYYkwwwwk..", "kwwwwwkYYYkkkkkk.", "kwwwwwkYYkFFFFFFk", "kCwwwCkOkFkkkkkk.", ".kCCCkOOOkFFFFFk.", "..kkkOOOOOkkkkk..", "....kkkkkk......." }
};

// птица с наклоном: каждый пиксель экрана берётся из спрайта обратным поворотом (без дыр)
static void artBird(int cx, int cy, float ang, int frame) {
  const float cs = cosf(ang), sn = sinf(ang);
  for (int dy = -20; dy <= 20; dy++)
    for (int dx = -20; dx <= 20; dx++) {
      const int u = (int)floorf((dx * cs + dy * sn) / 2.0f + 8.5f);
      const int v = (int)floorf((-dx * sn + dy * cs) / 2.0f + 6.0f);
      if (u < 0 || u >= 17 || v < 0 || v >= 12) continue;
      const char c = ART_BIRD[frame][v][u];
      if (c != '.') display.drawPixel(cx + dx, cy + dy, artCol(c));
    }
}
#endif
