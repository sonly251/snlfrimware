// ============================================================================
//  pet_gfx.h — цветной «живой» питомец (кот). Рисуется примитивами, поэтому масштабируется под любой размер:
//  меню питомца (S≈34), игра «ЛОВИ СЕРДЦА» (S≈24), значок в шторке (S=22).
//  Что умеет: дышит, моргает, виляет хвостом, шевелит ухом, поглядывает по сторонам, подпрыгивает от радости,
//  грустит (опущенные уши, слеза), ест сердечки, ходит (переступает лапами), жуёт и СПИТ (закрытые глаза, Zzz, дыхание).
//  Подключать ПОСЛЕ ui_kit.h и audio_engine.h.
// ============================================================================
#pragma once

#define PC_OUT    uiRGB(70, 36, 20)
static int petFur = 0;                                     // окрас: 0 серый, 1 рыжий, 2 чёрный, 3 белый, 4 кремовый
static inline uint16_t petFurC(int part) {                 // 0 шерсть, 1 полоски, 2 грудка и лапы
  static const uint8_t f[5][3][3] = {
    {{150,152,164},{102,104,118},{226,228,236}}, {{238,142,52},{190,96,28},{255,232,200}},
    {{62,60,72},{38,36,46},{150,148,160}},       {{236,236,240},{190,192,204},{255,255,255}},
    {{222,190,146},{176,138,98},{248,232,208}} };
  return uiRGB(f[petFur][part][0], f[petFur][part][1], f[petFur][part][2]);
}
#define PC_FUR    petFurC(0)
#define PC_FUR_D  petFurC(1)
#define PC_CREAM  petFurC(2)
#define PC_PINK   uiRGB(255, 124, 150)
#define PC_MOUTH  uiRGB(150, 30, 52)
#define PC_WHITE  uiRGB(255, 255, 255)
#define PC_RED    uiRGB(232, 48, 62)
#define PC_GOLD   uiRGB(255, 208, 48)
#define PC_TEAR   uiRGB(96, 196, 255)
#define PC_WHISK  uiRGB(250, 242, 224)

// Мяуканье — ваш звук: файл /meow.wav на SD-карте (pet_meow.h). Пока клип играет, рот кота открывается по громкости звука.
static inline bool petIsMeowing() { return audioSoloClip && audioMState == AM_PLAYING; }
static unsigned long petMeowFailAt = 0;                  // когда не удалось проиграть (нет SD / файла) — для подсказки
static float petMouthSm = 0.0f;
static int   petHat = 0, petGlass = 0, petNeck = 0;      // одежда (гардероб в pet_care.h)
static int   petClean = 80;                              // чистота 0..100 (сохраняется в pet_care.h)
static bool  petShowNeeds = true;                        // рисовать грязь и голод (выключается на мытье и примерке)
static bool  petZzzOff = false;                          // Zzz рисуются отдельно, после выключения света
#define PET_HUNGRY_AT 40                                  // сытость ниже - видно, что голодный
#define PET_DIRTY_AT  60                                  // чистота ниже - видно, что грязный
#include "pet_icons.h"    // цветные значки и сердечки
static bool  petSleeping = false;                        // питомец спит в меню питомца (во сне голод растёт медленнее)

static unsigned long petBlinkNext = 0, petBlinkEnd = 0;
static unsigned long petLookNext = 0, petLookEnd = 0;
static int           petLookDir = 0;
static unsigned long petEarNext = 0, petEarEnd = 0;

// Вызывать каждый кадр на экранах питомца: таймеры моргания / взгляда / уха.
static void petAnimService() {
  unsigned long now = millis();
  if ((long)(now - petBlinkNext) >= 0) { petBlinkEnd = now + 130; petBlinkNext = now + 1800 + random(0, 3200); }
  if ((long)(now - petLookNext)  >= 0) { petLookDir = random(-1, 2); petLookEnd = now + 700 + random(0, 700); petLookNext = now + 2400 + random(0, 3600); }
  if ((long)(now - petEarNext)   >= 0) { petEarEnd = now + 170; petEarNext = now + 3000 + random(0, 5000); }
}

struct PetPose { int emo = 0; bool blink = false; int look = 0; float mouth = 0.0f; int earTw = 0; int level = 1; bool sleep = false; };

#define PK(f) ((int)((f) * S + 0.5f))

// Бейсболка: купол из клиньев, белая передняя вставка с лапкой, пуговка и изогнутый козырёк.
// cx - центр головы, ht - верх головы.
static void petDrawCap(int cx, int ht, int S) {
  const uint16_t red = uiRGB(226, 52, 60), dk = uiRGB(150, 24, 40), lt = uiRGB(255, 118, 112), white = uiRGB(248, 246, 240);
  const int rw = PK(.27f), h = PK(.21f), base = ht + PK(.05f);
  for (int j = 0; j <= h; j++) {                           // купол
    const float t = (float)j / (h + 1);
    const int w = (int)(rw * sqrtf(1.0f - t * t * 0.92f));
    display.drawFastHLine(cx - w, base - j, 2 * w + 1, red);
    const int fw = w * 9 / 16;                             // белая вставка спереди
    if (j < h - 1) display.drawFastHLine(cx - fw, base - j, 2 * fw + 1, white);
    display.drawPixel(cx - w, base - j, PC_OUT); display.drawPixel(cx + w, base - j, PC_OUT);
    display.drawPixel(cx - w + 1, base - j, dk); display.drawPixel(cx + w - 1, base - j, dk);
    if (j > h / 3 && j < h) display.drawPixel(cx - w + 3, base - j, lt);
  }
  const int tw = (int)(rw * sqrtf(0.08f));
  display.drawFastHLine(cx - tw - 2, base - h - 1, 2 * tw + 5, PC_OUT);
  display.fillCircle(cx, base - h - 2, max(1, PK(.03f)), dk);
  const int py = base - h / 3, pr = max(1, PK(.035f));    // лапка на вставке
  display.fillCircle(cx, py, pr, red);
  for (int k = -1; k <= 1; k++) display.fillCircle(cx + k * (pr + 1), py - pr - 2 + abs(k), max(1, pr / 2), red);
  const int vw = PK(.34f), vh = PK(.075f);                 // козырёк
  for (int j = 0; j <= vh; j++) {
    const float t = (float)j / (vh + 1);
    const int w = (int)(vw * sqrtf(1.0f - t * t * 0.7f));
    display.drawFastHLine(cx - w, base + j, 2 * w + 1, j == 0 ? lt : (j < vh - 1 ? red : dk));
    display.drawPixel(cx - w, base + j, PC_OUT); display.drawPixel(cx + w, base + j, PC_OUT);
  }
  const int bw = (int)(vw * sqrtf(1.0f - 0.7f * vh * vh / ((vh + 1.0f) * (vh + 1.0f))));
  display.drawFastHLine(cx - bw, base + vh + 1, 2 * bw + 1, PC_OUT);
  display.drawFastHLine(cx - rw + 1, base - 1, 2 * rw - 1, dk);
}

// Голова с ушами. cx,hy — центр головы; S — масштаб (ширина головы ≈ 0.64·S).
static void petDrawHead(int cx, int hy, int S, const PetPose& P) {
  const bool tiny = S < 30;
  const int hw = PK(.74f), hh = PK(.50f);
  const int hx = cx - hw / 2, ht = hy - hh / 2;

  // --- уши (рисуются раньше головы, основание перекрывается лбом) ---
  int tipY = (P.emo == 2) ? hy - PK(.31f) : hy - PK(.43f);
  int tipO = (P.emo == 2) ? PK(.07f) : 0;
  if (P.sleep) { tipY = hy - PK(.35f); tipO = PK(.04f); }                // во сне уши чуть опущены
  for (int s = -1; s <= 1; s += 2) {
    int tw  = (s < 0) ? P.earTw : 0;
    int bx1 = cx + s * PK(.37f), by1 = hy - PK(.05f);
    int bx2 = cx + s * PK(.08f), by2 = hy - PK(.20f);
    int tx  = cx + s * (PK(.31f) + tipO), ty = tipY + tw;
    display.fillTriangle(bx1, by1, bx2, by2, tx, ty, PC_FUR);
    display.drawLine(bx1, by1, tx, ty, PC_OUT);
    display.drawLine(tx, ty, bx2, by2, PC_OUT);
    if (!tiny) {
      display.fillTriangle(cx + s * PK(.29f), hy - PK(.09f), cx + s * PK(.15f), hy - PK(.19f),
                           tx - s * PK(.01f), ty + PK(.10f), PC_PINK);
    }
  }

  // --- голова ---
  display.fillRoundRect(hx, ht, hw, hh, PK(.20f), PC_FUR);
  display.drawRoundRect(hx, ht, hw, hh, PK(.20f), PC_OUT);
  if (!tiny) {                                            // полоски на лбу и мордочка
    display.drawFastVLine(cx, ht + 1, PK(.09f), PC_FUR_D);
    display.drawFastVLine(cx - PK(.09f), ht + 1, PK(.06f), PC_FUR_D);
    display.drawFastVLine(cx + PK(.09f), ht + 1, PK(.06f), PC_FUR_D);
    display.fillCircle(cx - PK(.07f), hy + PK(.10f), PK(.085f), PC_CREAM);
    display.fillCircle(cx + PK(.07f), hy + PK(.10f), PK(.085f), PC_CREAM);
  }

  // --- глаза ---
  const int ex = PK(.20f), ey = hy - PK(.04f);
  int re = PK(.085f); if (re < 2) re = 2;
  for (int s = -1; s <= 1; s += 2) {
    int x = cx + s * ex;
    if (P.sleep) {                                        // спит: закрытые глаза «︶»
      if (tiny) { display.drawFastHLine(x - 1, ey + 1, 3, PC_OUT); continue; }
      for (int d = 0; d < 2; d++) {
        display.drawLine(x - re, ey - 1 + d, x, ey + re / 2 + d, PC_OUT);
        display.drawLine(x, ey + re / 2 + d, x + re, ey - 1 + d, PC_OUT);
      }
      continue;
    }
    if (tiny) {
      if (P.blink)          display.drawFastHLine(x - 1, ey, 3, PC_OUT);
      else if (P.emo == 1) { display.drawPixel(x - 1, ey + 1, PC_OUT); display.drawPixel(x, ey, PC_OUT); display.drawPixel(x + 1, ey + 1, PC_OUT); }
      else                  display.fillRect(x - 1, ey - 1, 2, 3, PC_OUT);
      continue;
    }
    if (P.blink) {
      display.drawFastHLine(x - re, ey, 2 * re + 1, PC_OUT);
      display.drawFastHLine(x - re, ey + 1, 2 * re + 1, PC_OUT);
    } else if (P.emo == 1) {                              // счастливые «^ ^»
      for (int d = 0; d < 2; d++) {
        display.drawLine(x - re, ey + re / 2 + 1 + d, x, ey - re / 2 + d, PC_OUT);
        display.drawLine(x, ey - re / 2 + d, x + re, ey + re / 2 + 1 + d, PC_OUT);
      }
    } else {
      display.fillCircle(x, ey, re, PC_WHITE);
      display.drawCircle(x, ey, re, PC_OUT);
      int pr = re * 6 / 10; if (pr < 1) pr = 1;
      int px = x + P.look * (re / 3);
      int py = ey + (P.emo == 2 ? 1 : 0);
      display.fillCircle(px, py, pr, PC_OUT);
      if (pr >= 2) display.drawPixel(px - 1, py - 1, PC_WHITE);
      if (P.emo == 2) {                                   // грустные «домиком» веки + слеза
        display.fillTriangle(x + s * (re + 1), ey - re - 1, x - s * (re + 1), ey - re - 1, x + s * (re + 1), ey, PC_FUR);
        if (s > 0) display.fillCircle(x + 1, ey + re + 2, 1, PC_TEAR);
      }
    }
  }

  // --- нос и рот ---
  const int ny = hy + PK(.06f);
  int nn = PK(.04f); if (nn < 1) nn = 1;
  display.fillTriangle(cx - nn, ny, cx + nn, ny, cx, ny + nn + (nn > 1 ? 0 : 1), PC_PINK);
  const int my = ny + nn + 1;
  int mw = PK(.07f); if (mw < 2) mw = 2;
  if (P.mouth > 0.05f) {                                  // ест
    int ow = (int)(PK(.20f) * (0.6f + 0.4f * P.mouth)); if (ow < 3) ow = 3;
    int oh = (int)(PK(.17f) * P.mouth + 0.5f);           if (oh < 2) oh = 2;
    display.fillRoundRect(cx - ow / 2, my, ow, oh, oh / 2, PC_MOUTH);
    if (oh >= 4) display.fillRoundRect(cx - ow / 4, my + oh - 2, ow / 2, 2, 1, PC_PINK);
  } else if (P.emo == 1) {                                // улыбка
    display.fillRoundRect(cx - mw, my, 2 * mw + 1, mw + 1, mw / 2 + 1, PC_MOUTH);
    if (!tiny) display.fillRect(cx - mw / 2, my + mw - 1, mw, 2, PC_PINK);
  } else if (P.emo == 2) {                                // грусть
    display.drawLine(cx - mw, my + 2, cx, my, PC_OUT);
    display.drawLine(cx, my, cx + mw, my + 2, PC_OUT);
  } else {                                                // «ω»
    display.drawLine(cx, ny + nn, cx, my, PC_OUT);
    display.drawLine(cx - mw, my, cx, my + (mw > 2 ? 1 : 0), PC_OUT);
    display.drawLine(cx, my + (mw > 2 ? 1 : 0), cx + mw, my, PC_OUT);
  }

  if (!tiny) {
    int wy = hy + PK(.09f), dy = (P.emo == 2) ? 3 : 0;    // усы (у грустного опущены)
    for (int s = -1; s <= 1; s += 2) {
      display.drawLine(cx + s * PK(.26f), wy,     cx + s * PK(.54f), wy - PK(.04f) + dy, PC_WHISK);
      display.drawLine(cx + s * PK(.26f), wy + 2, cx + s * PK(.53f), wy + PK(.05f) + dy, PC_WHISK);
    }
    if (P.emo == 1) {                                     // румянец
      int br = PK(.05f); if (br < 1) br = 1;
      display.fillCircle(cx - PK(.29f), hy + PK(.11f), br, PC_PINK);
      display.fillCircle(cx + PK(.29f), hy + PK(.11f), br, PC_PINK);
    }
    // корона на третьем уровне, ошейник с бубенчиком — со второго
    if (P.level >= 2 && !petNeck) {
      int cy = ht + hh - 1, ch = PK(.05f); if (ch < 2) ch = 2;
      display.fillRoundRect(cx - PK(.18f), cy, PK(.36f), ch, 1, PC_RED);
      int bc = PK(.035f); if (bc < 1) bc = 1;
      display.fillCircle(cx, cy + ch + 1, bc, PC_GOLD);
    }
    if (petHat == 5) {
      int bt = ht - PK(.02f), h = PK(.12f), w = PK(.045f); if (w < 1) w = 1;
      display.fillRect(cx - PK(.13f), bt, PK(.26f), 2, PC_GOLD);
      for (int i = -1; i <= 1; i++) display.fillTriangle(cx + i * PK(.09f) - w, bt, cx + i * PK(.09f) + w, bt, cx + i * PK(.09f), bt - h, PC_GOLD);
      display.drawPixel(cx, bt, PC_RED);
    }
    const uint16_t blue = uiRGB(52, 108, 230), black = uiRGB(24, 22, 30), brown = uiRGB(140, 86, 40), green = uiRGB(60, 180, 90);
    switch (petHat) {
      case 1: petDrawCap(cx, ht, S); break;              // кепка
      case 2: {                                            // бантик у уха
        int bx = cx + PK(.22f), by = ht, r = PK(.11f);
        display.fillTriangle(bx, by, bx - r, by - r * 2 / 3, bx - r, by + r * 2 / 3, PC_PINK);
        display.fillTriangle(bx, by, bx + r, by - r * 2 / 3, bx + r, by + r * 2 / 3, PC_PINK);
        display.fillCircle(bx, by, PK(.035f), PC_RED); } break;
      case 3:                                              // колпак Санты
        display.fillTriangle(cx - PK(.20f), ht + PK(.02f), cx + PK(.20f), ht + PK(.02f), cx + PK(.18f), ht - PK(.27f), PC_RED);
        display.fillRoundRect(cx - PK(.23f), ht - PK(.02f), PK(.46f), PK(.08f), 2, PC_WHITE);
        display.fillCircle(cx + PK(.18f), ht - PK(.27f), PK(.055f), PC_WHITE); break;
      case 4:                                              // цилиндр
        display.fillRect(cx - PK(.14f), ht - PK(.24f), PK(.28f), PK(.25f), black);
        display.fillRect(cx - PK(.23f), ht, PK(.46f), PK(.05f), black);
        display.fillRect(cx - PK(.14f), ht - PK(.07f), PK(.28f), PK(.05f), PC_RED); break;
      case 6:                                              // праздничный колпак
        display.fillTriangle(cx - PK(.14f), ht + 2, cx + PK(.14f), ht + 2, cx, ht - PK(.28f), uiRGB(170, 80, 220));
        display.fillCircle(cx, ht - PK(.28f), PK(.045f), PC_GOLD);
        display.fillCircle(cx - PK(.04f), ht - PK(.05f), PK(.025f), PC_GOLD);
        display.fillCircle(cx + PK(.03f), ht - PK(.13f), PK(.025f), PC_WHITE); break;
      case 7:                                              // ковбойская шляпа
        display.fillRoundRect(cx - PK(.17f), ht - PK(.17f), PK(.34f), PK(.19f), PK(.07f), brown);
        display.fillRoundRect(cx - PK(.36f), ht - PK(.01f), PK(.72f), PK(.07f), PK(.03f), brown);
        display.fillRect(cx - PK(.17f), ht - PK(.04f), PK(.34f), PK(.04f), PC_GOLD); break;
      case 8:                                              // поварской колпак
        for (int k = -1; k <= 1; k++) display.fillCircle(cx + k * PK(.10f), ht - PK(.17f) - (k ? 0 : PK(.04f)), PK(.09f), PC_WHITE);
        display.fillRect(cx - PK(.15f), ht - PK(.15f), PK(.30f), PK(.18f), PC_WHITE);
        display.drawFastHLine(cx - PK(.15f), ht - PK(.02f), PK(.30f), PC_FUR_D); break;
    }
    if (petGlass == 1 || petGlass == 4) {                  // круглые очки / монокль
      for (int d = (petGlass == 4 ? 1 : -1); d <= 1; d += 2) { display.drawCircle(cx + d * ex, ey, re + 2, PC_GOLD); display.drawCircle(cx + d * ex, ey, re + 3, PC_GOLD); }
      if (petGlass == 1) display.drawFastHLine(cx - ex + re + 3, ey - 1, 2 * (ex - re - 3) + 1, PC_GOLD);
      else display.drawLine(cx + ex + re + 2, ey + 2, cx + PK(.36f), hy + PK(.34f), PC_GOLD);
    } else if (petGlass == 2) {                            // тёмные очки
      for (int d = -1; d <= 1; d += 2) {
        display.fillRoundRect(cx + d * ex - re - 3, ey - re - 1, 2 * re + 7, 2 * re + 3, re, black);
        display.drawLine(cx + d * ex - re, ey + 1, cx + d * ex, ey - re + 1, PC_WHITE);
      }
      display.fillRect(cx - ex, ey - re, 2 * ex, 2, black);
    }
    const int ny2 = ht + hh - 1;
    if (petNeck == 1) {                                    // бабочка
      int r = PK(.11f), by = ny2 + PK(.05f);
      display.fillTriangle(cx, by, cx - r, by - r / 2, cx - r, by + r / 2, blue);
      display.fillTriangle(cx, by, cx + r, by - r / 2, cx + r, by + r / 2, blue);
      display.fillCircle(cx, by, PK(.03f), PC_GOLD);
    } else if (petNeck == 2) {                             // шарф
      display.fillRoundRect(cx - PK(.29f), ny2 - 1, PK(.58f), PK(.09f), 3, PC_RED);
      display.fillRoundRect(cx + PK(.09f), ny2 + PK(.05f), PK(.11f), PK(.22f), 2, PC_RED);
      for (int k = -2; k <= 2; k++) display.drawFastVLine(cx + k * PK(.11f), ny2, PK(.07f), PC_WHITE);
    } else if (petNeck == 4) {                             // жемчуг
      for (int k = -4; k <= 4; k++) display.fillCircle(cx + k * PK(.06f), ny2 + PK(.10f) - k * k * PK(.10f) / 16, PK(.03f), PC_WHITE);
    } else if (petNeck == 5) {                             // застёжка накидки
      display.fillRoundRect(cx - PK(.20f), ny2, PK(.40f), PK(.05f), 2, green); display.fillCircle(cx, ny2 + PK(.02f), PK(.045f), PC_GOLD);
    }
  }
}

static void petDrawHeartSm(int x, int y) { petImage(x + 2, y + 2, petImgHeartSm); }

// Затемнить прямоугольник (выключенный свет): k = 0..1
static void petDim(int x, int y, int w, int h, float k) {
  const int mr = 256 - (int)(k * 186), mg = 256 - (int)(k * 180), mb = 256 - (int)(k * 140);
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) {
      const uint16_t c = display.getPixel(i, j);
      display.drawPixel(i, j, (uint16_t)(((((c >> 11) & 31) * mr >> 8) << 11) | ((((c >> 5) & 63) * mg >> 8) << 5) | ((c & 31) * mb >> 8)));
    }
}

// Кот целиком. cx — центр, by — линия пола (низ лап), S — масштаб.
// lookOverride: -1/0/1 — смотреть влево/прямо/вправо, -2 — «как придётся».
// mouthForce: <0 — по ситуации (мяу), 0..1 — принудительно открыть рот (ловит сердечко).
// sleeping: кот спит (глаза закрыты, медленное дыхание, Zzz). walk: -1/0/1 — идёт влево/стоит/вправо (переступает лапами).
static void petDrawZ(int x, int y, int n, uint16_t c) {   // маленькая буква «Z» n×n
  display.drawFastHLine(x, y, n, c);
  display.drawLine(x + n - 1, y, x, y + n - 1, c);
  display.drawFastHLine(x, y + n - 1, n, c);
}

static void petDrawSleepZ(int cx, int headY, int S, uint16_t fg, uint16_t bg) {
  const unsigned long now = millis();
  for (int i = 0; i < 3; i++) {
    int ph = (int)((now / 45 + i * 30) % 90);
    int n  = 4 + ph / 45;
    int zx = cx + PK(.32f) + ph / 4 + i * 2;
    int zy = headY - PK(.18f) - ph / 6;
    if (zy < UI_HDR_H + 2) continue;
    float k = ph > 66 ? (ph - 66) / 24.0f : 0.0f;
    petDrawZ(zx, zy, n, uiMix(fg, bg, k));
  }
}

static void petBlot(int x, int y, int r) {               // грязное пятно неровной формы
  const uint16_t mud = uiRGB(112, 76, 38), mud2 = uiRGB(78, 50, 24);
  display.fillCircle(x, y, r, mud);
  display.fillCircle(x + r, y + 1, max(1, r * 2 / 3), mud);
  display.fillCircle(x - r / 2, y + r, max(1, r / 2), mud2);
  display.drawPixel(x + r + 3, y - 2, mud2); display.drawPixel(x - r - 2, y - 1, mud);
}

static void petDrawDirt(int cx, int headY, int fy, int S, unsigned long now) {
  const int lvl = petClean < 15 ? 3 : (petClean < 35 ? 2 : 1);
  const int r = max(2, PK(.04f));
  petBlot(cx + PK(.22f), headY - PK(.13f), r);             // щека/лоб
  petBlot(cx - PK(.34f), fy - PK(.22f), r);                // бок
  if (lvl >= 2) { petBlot(cx - PK(.27f), headY + PK(.08f), r); petBlot(cx + PK(.31f), fy - PK(.30f), r + 1); petBlot(cx + PK(.02f), fy - PK(.10f), r); }
  if (lvl >= 3) {
    petBlot(cx - PK(.12f), headY - PK(.20f), r); petBlot(cx - PK(.16f), fy - PK(.18f), r + 1);
    for (int s = -1; s <= 1; s += 2)                       // свалявшаяся шерсть
      for (int k = 0; k < 3; k++) display.drawLine(cx + s * PK(.44f), fy - PK(.14f) - k * 7, cx + s * PK(.53f), fy - PK(.18f) - k * 7, PC_OUT);
  }
  if (lvl >= 2) {                                          // волны запаха
    const uint16_t stink = uiRGB(96, 150, 40);
    for (int s = -1; s <= 1; s += 2) {
      const int x = cx + s * PK(.62f), rise = (int)((now / 90 + (s > 0 ? 7 : 0)) % 10);
      for (int j = 0; j < PK(.26f); j++) {
        const int dx = (int)(sinf((j + now / 60.0f) / 2.6f) * 2.5f);
        display.fillRect(x + dx, fy - PK(.28f) - j - rise, 2, 1, stink);
      }
    }
  }
  const int flies = lvl;                                   // мухи кружат
  for (int i = 0; i < flies; i++) {
    const float a = now / (260.0f + i * 70) + i * 2.3f;
    const int x = cx + (int)(cosf(a) * S * (0.50f + i * 0.07f)), y = headY - PK(.10f) + (int)(sinf(a * 1.7f) * S * 0.24f) + i * 6;
    const int flap = (int)((now / 60 + i) & 1);
    display.fillCircle(x - 2, y - 2 - flap, 2, uiRGB(210, 230, 255));
    display.fillCircle(x + 2, y - 2 - flap, 2, uiRGB(210, 230, 255));
    display.fillRoundRect(x - 2, y - 1, 5, 4, 2, uiRGB(20, 20, 24));
  }
}

// Голод: слюна и урчащий живот
static void petDrawHunger(int cx, int headY, int fy, int S, unsigned long now) {
  const int drop = (int)((now / 110) % 12);                // слюна
  const int mx = cx + PK(.07f), my = headY + PK(.19f);
  display.drawFastVLine(mx, my, 2 + drop / 3, uiRGB(150, 214, 255));
  display.fillCircle(mx, my + 3 + drop / 2, 2, uiRGB(150, 214, 255));
  if ((now / 500) % 3 != 0)                                // урчание
    for (int s = -1; s <= 1; s += 2)
      for (int k = 0; k < 2; k++) {
        const int x = cx + s * (PK(.50f) + k * 5), y = fy - PK(.20f);
        display.drawLine(x, y - 5, x + s * 3, y, PC_OUT); display.drawLine(x + s * 3, y, x, y + 5, PC_OUT);
      }
}

static void petDrawCat(int cx, int by, int S, int emo, int lookOverride = -2, float mouthForce = -1.0f, bool sleeping = false, int walk = 0) {
  unsigned long now = millis();
  const bool tiny = S < 30;
  PetPose P;
  if (sleeping) { emo = 0; walk = 0; mouthForce = -1.0f; }
  const bool hungry = petShowNeeds && !tiny && petHunger < PET_HUNGRY_AT;
  const bool dirty  = petShowNeeds && !tiny && petClean < PET_DIRTY_AT;
  if (!sleeping && mouthForce < 0.0f) {      // грязному и голодному не до веселья
    if ((hungry || dirty) && emo == 1) emo = 0;
    if ((petShowNeeds && petHunger < 25) || (petShowNeeds && petClean < 25)) emo = 2;
  }
  P.emo   = emo;
  P.level = petLevel;
  P.sleep = sleeping;
  P.blink = !sleeping && (long)(petBlinkEnd - now) > 0;
  P.look  = (lookOverride > -2) ? lookOverride : (((long)(petLookEnd - now) > 0) ? petLookDir : 0);
  P.earTw = (!sleeping && (long)(petEarEnd - now) > 0) ? (S >= 30 ? 2 : 1) : 0;

  int yoff = 0;
  P.mouth = 0.0f;
  if (sleeping) {
    petMouthSm = 0.0f;
  } else if (petIsMeowing()) {
    float lvl = (float)audioPeak / 20000.0f; if (lvl > 1.0f) lvl = 1.0f;     // громкость звука «сейчас»
    petMouthSm += (lvl - petMouthSm) * 0.55f;
    P.mouth = (petMouthSm < 0.15f) ? 0.0f : (0.18f + petMouthSm * 0.17f);   // лишь слегка приоткрыт, не «орёт»
    yoff = 0;
  } else {
    petMouthSm = 0.0f;
    if (emo == 1) {                                       // радостные прыжки
      unsigned long ph = now % 2600;
      if (ph < 420) yoff = -(int)(sinf(ph / 420.0f * 3.14159f) * S * 0.12f);
    }
    if (walk) yoff = -(int)(fabsf(sinf(now / 75.0f)) * S * 0.05f + 0.5f);   // на ходу слегка подпрыгивает
  }
  if (mouthForce >= 0.0f && P.mouth < mouthForce) P.mouth = mouthForce;

  const int br = sleeping ? (int)((sinf(now / 800.0f) + 1.0f) * (tiny ? 0.6f : 1.3f))   // во сне — медленное глубокое дыхание
                          : (int)((sinf(now / 450.0f) + 1.0f) * (tiny ? 0.5f : 0.9f));   // дыхание: 0..1 px
  const int fy = by + yoff;                                                      // пол с учётом прыжка

  if (petNeck == 5 && !tiny) {                              // накидка супергероя (за телом)
    const int fl = (int)(sinf(now / 260.0f) * 3);
    display.fillTriangle(cx, fy - PK(.66f), cx - PK(.66f) + fl, fy - 2, cx + PK(.66f) + fl, fy - 2, uiRGB(60, 180, 90));
    display.fillTriangle(cx - PK(.30f), fy - PK(.55f), cx - PK(.66f) + fl, fy - 2, cx, fy - 2, uiRGB(40, 140, 68));
  }

  // --- хвост (за телом) ---
  float up   = (emo == 1) ? 1.0f : (emo == 2 ? 0.20f : 0.72f);
  float amp  = (emo == 1) ? 0.20f * S : (emo == 2 ? 0.02f * S : 0.09f * S);
  float spd  = (emo == 1) ? 150.0f : (emo == 2 ? 900.0f : 360.0f);
  if (walk)     { up = 0.90f; amp = 0.14f * S; spd = 170.0f; }          // на ходу хвост трубой и машет
  if (sleeping) { up = 0.10f; amp = 0.02f * S; spd = 1600.0f; }         // во сне хвост лежит
  float wag  = sinf(now / spd);
  int tbx = cx + PK(.36f), tby = fy - PK(.10f);
  int tr = PK(.055f); if (tr < 1) tr = 1;
  int tx[7], ty[7];
  for (int i = 0; i < 7; i++) {
    float t = i / 6.0f;
    tx[i] = tbx + PK(.04f) + (int)(t * PK(.20f)) + (int)(wag * amp * t);
    ty[i] = tby - (int)(sinf(t * 1.9f) * PK(.40f) * up);
  }
  for (int i = 0; i < 7; i++) display.fillCircle(tx[i], ty[i], tr + 1, PC_OUT);
  for (int i = 0; i < 7; i++) display.fillCircle(tx[i], ty[i], tr, i == 6 ? PC_CREAM : ((i == 3 && !tiny) ? PC_FUR_D : PC_FUR));

  // --- тело ---
  const int bw = PK(hungry && petHunger < 25 ? .76f : .90f), bh = PK(sleeping ? .46f : .52f) + br, bx0 = cx - bw / 2, bt = fy - bh;
  display.fillRoundRect(bx0, bt, bw, bh, PK(.26f), PC_FUR);
  display.drawRoundRect(bx0, bt, bw, bh, PK(.26f), PC_OUT);
  display.fillRoundRect(cx - PK(.22f), bt + PK(.10f), PK(.44f), bh - PK(.11f), PK(.16f), PC_CREAM);
  if (!tiny) {
    for (int j = 0; j < 2; j++) {
      display.drawFastHLine(bx0 + 1, bt + PK(.10f) + j * PK(.10f), PK(.10f), PC_FUR_D);
      display.drawFastHLine(bx0 + bw - 1 - PK(.10f), bt + PK(.10f) + j * PK(.10f), PK(.10f), PC_FUR_D);
    }
  }
  // лапки
  int pw = PK(.18f), ph2 = PK(.09f); if (ph2 < 2) ph2 = 2;
  int lift = walk ? (sinf(now / 75.0f) > 0 ? 1 : 0) : 0;             // шаг: лапки поднимаются по очереди
  int lL = walk ? lift : 0, lR = walk ? 1 - lift : 0;
  display.fillRoundRect(cx - PK(.30f), fy - ph2 - lL, pw, ph2, PK(.04f), PC_CREAM);
  display.fillRoundRect(cx + PK(.30f) - pw, fy - ph2 - lR, pw, ph2, PK(.04f), PC_CREAM);
  display.drawRoundRect(cx - PK(.30f), fy - ph2 - lL, pw, ph2, PK(.04f), PC_OUT);
  display.drawRoundRect(cx + PK(.30f) - pw, fy - ph2 - lR, pw, ph2, PK(.04f), PC_OUT);

  // --- голова ---
  const int headY = sleeping ? bt - PK(.07f) : bt - PK(.12f) + (emo == 2 ? PK(.04f) : 0);   // во сне голова лежит на лапах
  petDrawHead(cx, headY, S, P);

  if (dirty) petDrawDirt(cx, headY, fy, S, now);
  if (hungry && !sleeping && mouthForce < 0.0f) petDrawHunger(cx, headY, fy, S, now);

  // --- Zzz над спящим питомцем ---
  if (sleeping && !tiny && !petZzzOff) petDrawSleepZ(cx, headY, S, uiP.fg, uiP.bg);

  // --- сердечки над счастливым питомцем ---
  if (emo == 1 && !tiny && !sleeping) {
    for (int i = 0; i < 2; i++) {
      int ph = (int)((now / 30 + i * 40) % 80);           // 0..79
      int hx = cx + (i ? 12 : -16) * S / 34 + (int)(sinf((now + i * 700) / 260.0f) * 2);
      int hy = fy - S - 2 - ph / 6;
      if (ph < 70) petDrawHeartSm(hx, hy);
    }
  }
}


#undef PK
