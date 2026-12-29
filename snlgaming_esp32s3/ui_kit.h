#ifndef _snl_ui_kit_h
#define _snl_ui_kit_h
// ============================================================================
//  ui_kit.h — общий набор для цветного интерфейса 320x170 (родное разрешение панели, без масштабирования):
//  палитра (тёмная/светлая тема), шапка со статус-иконками, подвал с подсказками,
//  векторные глифы (play/pause/stop/…), ползунки, бегущая строка, события кнопок с автоповтором.
//  Подключается после объявления `display`, `whiteTheme` и макроса digitalRead (Web Remote).
// ============================================================================

#include <WiFi.h>
#include "audio_engine.h"
#include "sd_shared.h"

#define UI_W        SCREEN_WIDTH
#define UI_H        SCREEN_HEIGHT
// Раскладка 320x170: шапка 22 px (заголовок крупным шрифтом), подвал 16 px, между ними рабочая область 131 px.
#define UI_HDR_H    22      // шапка: y = 0..21 (линия на y = 22)
#define UI_FTR_H    16      // подвал: y = 154..169
#define UI_BODY_Y   (UI_HDR_H + 2)
#define UI_BODY_H   (UI_H - UI_HDR_H - UI_FTR_H - 1)
#define UI_ROW_H    16      // высота строки списка
#define UI_PAD      8       // боковой отступ содержимого
#define UI_LIST_ROWS (UI_BODY_H / UI_ROW_H)   // сколько строк списка помещается (8)

static inline uint16_t uiRGB(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

struct UiPal { uint16_t bg, panel, panelHi, fg, dim, line, accent, accent2, ok, warn, bad, icon, cursor; };
static UiPal uiP;

// Стиль меню «рабочий стол» включает тему Windows 95 во всех экранах (кроме игр). Выбор темы пользователя
// не меняется и возвращается при смене стиля.
static inline bool uiWin95() { return menuStyle == MENU_DESKTOP; }
#define W95_SHADOW uiRGB(160, 160, 164)
static void uiWin95Pal(UiPal& P) {
  P.bg = uiRGB(192, 192, 192);   P.panel = 0xFFDF;              P.panelHi = W95_SHADOW;
  P.fg = 0x0001;                 P.dim = uiRGB(56, 56, 56);     P.line = uiRGB(128, 128, 128);
  P.accent = uiRGB(0, 0, 128);   P.accent2 = uiRGB(128, 0, 128);
  P.ok = uiRGB(0, 112, 0);       P.warn = uiRGB(128, 96, 0);    P.bad = uiRGB(152, 0, 0);
  P.icon = P.fg;                 P.cursor = P.accent;
}

// ============================================================================
//  ТЕМЫ. Каждая тема — ОДИН цвет (оттенок) в разных яркостях и насыщенностях: фон, панели, линии, текст и акценты
//  одного семейства (зелёная тема — всё зелёное, но разных оттенков). Светлая версия — тот же оттенок на светлом фоне.
//  Выбор: Настройки -> THEME (◄/► цвет, OK — тёмная/светлая). Переменные themeId, userWhite, whiteTheme и флаги
//  игр (uiGameMode …) объявлены в основном скетче.
//  В ИГРАХ (uiGameMode) палитра фиксированная и от темы не зависит: «аркадные» естественные цвета
//  (зелёная змейка, красное яблоко, жёлтые бонусы, классические цвета Тетриса …).
// ============================================================================
// 16 цветов (индекс 7 — серая тема без цвета; порядок первых восьми не менять: от него зависят сохранённые настройки)
static const char* const themeNames[THEME_COUNT] = {"GREEN", "BLUE", "RED", "ORANGE", "PURPLE", "CYAN", "PINK", "GRAY",
                                                    "YELLOW", "LIME", "MINT", "SKY", "INDIGO", "VIOLET", "ROSE", "CORAL"};
static const uint16_t themeHue[THEME_COUNT]       = {145, 218, 352, 28, 268, 187, 325, 0,
                                                     49, 88, 165, 202, 242, 292, 342, 10};
// второй цвет темы: дополнительные акценты и градиент плиток (серая тема остаётся без цвета)
static const uint16_t themeHue2[THEME_COUNT]      = {185, 185, 32, 50, 322, 292, 190, 0,
                                                     20, 60, 212, 258, 312, 195, 40, 45};
#define THEME_GRAY 7
#define THEME_LIME 9
// 6 оттенков каждого цвета: множитель насыщенности, множитель яркости акцентов, сдвиг цвета (градусы)
#define THEME_SHADES 6
static const char* const themeShadeNames[THEME_SHADES] = {"STANDARD", "SOFT", "VIVID", "DEEP", "WARM", "COOL"};
static const float themeShadeS[THEME_SHADES] = {1.00f, 0.62f, 1.30f, 1.00f, 1.00f, 1.00f};
static const float themeShadeV[THEME_SHADES] = {1.00f, 1.00f, 1.00f, 0.74f, 1.00f, 1.00f};
static const float themeShadeH[THEME_SHADES] = {0.0f,  0.0f,  0.0f,  0.0f,  16.0f, -16.0f};
static inline float uiHueOf(int id, int shade) {
  float h = (float)themeHue[id % THEME_COUNT] + themeShadeH[shade % THEME_SHADES];
  while (h < 0) h += 360.0f;
  while (h >= 360.0f) h -= 360.0f;
  return h;
}

// Палитра не должна попадать в чистые 0xFFFF / 0x0000 — их «карта монохрома» превращает в цвета темы
static inline uint16_t uiSafe(uint16_t c) { return c == 0xFFFF ? 0xFFDF : (c == 0x0000 ? 0x0841 : c); }

static uint16_t uiHSV(float h, float s, float v) {
  h = fmodf(h, 360.0f); if (h < 0) h += 360.0f;
  if (s < 0) s = 0; if (s > 1) s = 1; if (v < 0) v = 0; if (v > 1) v = 1;
  float c = v * s, x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f)), m = v - c, r, g, b;
  switch ((int)(h / 60.0f)) {
    case 0:  r = c; g = x; b = 0; break;
    case 1:  r = x; g = c; b = 0; break;
    case 2:  r = 0; g = c; b = x; break;
    case 3:  r = 0; g = x; b = c; break;
    case 4:  r = x; g = 0; b = c; break;
    default: r = c; g = 0; b = x; break;
  }
  return uiSafe(uiRGB((uint8_t)((r + m) * 255.0f + 0.5f), (uint8_t)((g + m) * 255.0f + 0.5f), (uint8_t)((b + m) * 255.0f + 0.5f)));
}

// воспринимаемая яркость цвета 0..1
static float uiLum(uint16_t c) {
  float r = (c >> 11) / 31.0f, g = ((c >> 5) & 63) / 63.0f, b = (c & 31) / 31.0f;
  return 0.2126f * r * r + 0.7152f * g * g + 0.0722f * b * b;
}
// Яркий цвет, который остаётся читаемым: на тёмном фоне синие/фиолетовые чуть светлеют,
// на светлом фоне жёлтые/салатовые/голубые чуть темнеют.
static uint16_t uiVivid(float h, float s, float v, bool white) {
  uint16_t c = uiHSV(h, s, v);
  if (white) { while (uiLum(c) > 0.26f && v > 0.30f) { v -= 0.02f; c = uiHSV(h, s, v); } }
  else       { while (uiLum(c) < 0.19f && s > 0.35f) { s -= 0.02f; c = uiHSV(h, s, v); } }
  return c;
}
// второй цвет темы с учётом оттенка
static float uiHue2Of(int id, int shade) {
  float h = (float)themeHue2[id % THEME_COUNT] + themeShadeH[shade % THEME_SHADES];
  return fmodf(h + 360.0f, 360.0f);
}

static bool uiPalValid = false;
static uint16_t uiPalKey = 0;

// ---------------- своя тема: редактор в custom_theme.h ----------------
enum { CT_BG, CT_FG, CT_ACCENT, CT_CURSOR, CT_ICON, CT_PANEL, CT_DIM, CT_LINE, CT_N };
static bool    ctOn = false;           // включена своя тема (EEPROM, EE_CUSTOM_ON)
static bool    ctHasData = false;      // цвета уже заданы
static uint8_t ctHSV[CT_N][3];         // тон 0..179 (шаг 2°), насыщенность 0..50, яркость 0..50 (NVS)

static uint16_t ctColor(int i) { return uiHSV(ctHSV[i][0] * 2.0f, ctHSV[i][1] / 50.0f, ctHSV[i][2] / 50.0f); }

static void ctSave() {
  Preferences p;
  if (p.begin("snltheme", false)) { p.putBytes("c", ctHSV, sizeof(ctHSV)); p.end(); }
  ctHasData = true;
}

static void ctLoad() {
  Preferences p;
  ctHasData = false;
  if (p.begin("snltheme", true)) {
    ctHasData = p.getBytesLength("c") == sizeof(ctHSV) && p.getBytes("c", ctHSV, sizeof(ctHSV)) == sizeof(ctHSV);
    p.end();
  }
  ctOn = ctHasData && EEPROM.read(EE_CUSTOM_ON) == 1;
}

static void uiBuildThemePal(UiPal& P, bool white);

// Переносит цвета текущей готовой темы в свою (отправная точка для правки).
static void ctCopyPreset() {
  const bool was = ctOn;
  ctOn = false;
  UiPal P;
  uiBuildThemePal(P, userWhite);
  ctOn = was;
  const uint16_t src[CT_N] = {P.bg, P.fg, P.accent, P.cursor, P.icon, P.panel, P.dim, P.line};
  for (int i = 0; i < CT_N; i++) {
    float r = (src[i] >> 11) / 31.0f, g = ((src[i] >> 5) & 63) / 63.0f, b = (src[i] & 31) / 31.0f;
    float mx = max(r, max(g, b)), mn = min(r, min(g, b)), d = mx - mn, h = 0;
    if (d > 0) h = 60.0f * (mx == r ? fmodf((g - b) / d + 6.0f, 6.0f) : mx == g ? (b - r) / d + 2.0f : (r - g) / d + 4.0f);
    ctHSV[i][0] = (uint8_t)(h / 2.0f + 0.5f) % 180;
    ctHSV[i][1] = (uint8_t)(mx > 0 ? d / mx * 50.0f + 0.5f : 0);
    ctHSV[i][2] = (uint8_t)(mx * 50.0f + 0.5f);
  }
  ctHasData = true;
  uiPalValid = false;
}

static void ctSetOn(bool on) {
  ctOn = on;
  EEPROM.write(EE_CUSTOM_ON, on ? 1 : 0);
  EEPROM.commit();
  uiPalValid = false;
}

// Палитра ТЕМЫ (по выбору пользователя) в произвольную структуру: нужна и играм (шапка/HUD в цветах темы).
static void uiBuildThemePal(UiPal& P, bool white) {
  if (uiWin95()) { uiWin95Pal(P); return; }
  const int   sh = themeShade % THEME_SHADES;
  const float h  = uiHueOf(themeId, sh);
  const bool  gray = (themeId % THEME_COUNT == THEME_GRAY);                    // серая тема — без цвета
  const float k  = gray ? 0.0f : 1.0f;
  const float sm = themeShadeS[sh], vm = themeShadeV[sh];
  auto S = [&](float x) { float v = x * k * sm; return v > 1.0f ? 1.0f : v; };   // насыщенность с учётом оттенка
  auto V = [&](float x) { float v = x * vm;     return v > 1.0f ? 1.0f : v; };   // яркость акцентов
  const float h2 = uiHue2Of(themeId, sh);
  if (white) {   // тёмный текст на почти белом фоне того же оттенка
    P.bg    = uiHSV(h, S(0.10f), 1.00f);   P.panel = uiHSV(h, S(0.04f), 1.00f);   P.panelHi = uiHSV(h, S(0.22f), 1.00f);
    P.line  = uiHSV(h, S(0.45f), 0.80f);   P.dim   = uiHSV(h, S(0.80f), 0.36f);   P.fg      = uiHSV(h, S(0.95f), 0.16f);
    P.accent  = uiHSV(h, S(1.00f), V(0.50f));  P.accent2 = uiHSV(h, S(0.90f), V(0.38f));
    P.ok    = P.accent;                    P.warn  = P.accent2;                   P.bad     = uiHSV(h, S(1.00f), 0.28f);
  } else {       // светлый текст на глубоком фоне того же оттенка
    P.bg    = uiHSV(h, S(0.65f), 0.07f);   P.panel = uiHSV(h, S(0.60f), 0.13f);   P.panelHi = uiHSV(h, S(0.65f), 0.24f);
    P.line  = uiHSV(h, S(0.60f), 0.42f);   P.dim   = uiHSV(h, S(0.25f), 0.78f);   P.fg      = uiHSV(h, S(0.07f), 1.00f);
    P.accent  = uiHSV(h, S(0.55f), V(1.00f));  P.accent2 = uiHSV(h, S(0.32f), V(1.00f));
    P.ok    = P.accent;                    P.warn  = P.accent2;                   P.bad     = uiHSV(h, S(0.45f), V(0.90f));
  }
  P.icon = P.fg; P.cursor = P.accent;
  if (ctOn) {
    P.bg = ctColor(CT_BG);         P.fg = ctColor(CT_FG);         P.accent = ctColor(CT_ACCENT);
    P.cursor = ctColor(CT_CURSOR); P.icon = ctColor(CT_ICON);     P.panel = ctColor(CT_PANEL);
    P.dim = ctColor(CT_DIM);       P.line = ctColor(CT_LINE);
    P.panelHi = P.line; P.accent2 = P.accent; P.ok = P.accent; P.warn = P.accent;
  }
}
static UiPal uiT;          // палитра темы — всегда актуальна, даже внутри игры (где uiP фиксирована)

static void uiBuildPalette() {
  if (uiGameMode) {
    // Фиксированная палитра игр (одна для всех тем)
    uiP.bg = uiRGB(9, 12, 24);       uiP.panel = uiRGB(20, 26, 46);    uiP.panelHi = uiRGB(36, 46, 76);
    uiP.fg = uiRGB(238, 243, 255);   uiP.dim = uiRGB(130, 142, 172);   uiP.line = uiRGB(48, 60, 96);
    uiP.accent = uiRGB(64, 196, 255); uiP.accent2 = uiRGB(255, 160, 64);
    uiP.ok = uiRGB(84, 214, 112);    uiP.warn = uiRGB(255, 214, 72);   uiP.bad = uiRGB(255, 84, 92);
    uiP.icon = uiP.fg;               uiP.cursor = uiP.accent;
  } else {
    uiBuildThemePal(uiP, whiteTheme);
  }
  uiBuildThemePal(uiT, userWhite);
}

static void uiRefreshPalette() {
  if (!uiGameMode) whiteTheme = userWhite || uiWin95();
  uint16_t key = (uint16_t)((uiWin95() ? 0x400 : 0) | (uiGameMode ? 0x200 : 0) | (whiteTheme ? 0x100 : 0) | (userWhite ? 0x80 : 0) | ((themeShade & 7) << 4) | (themeId & 0x0F));
  if (!uiPalValid || key != uiPalKey) { uiBuildPalette(); uiPalKey = key; uiPalValid = true; }
  display.compatFrameColor = uiP.accent;   // рамка окна совместимости в цвет темы
  // Старые экраны красят всё в WHITE/BLACK: приводим их к теме (или к цветам конкретной игры)
  if (uiGameMode)       display.setMonoMap(uiGameMono, uiGameInk, uiGameBgc);
  else                  display.setMonoMap(true, whiteTheme ? uiP.bg : uiP.fg, whiteTheme ? uiP.fg : uiP.bg);
}

// Смешивание двух цветов RGB565 (t = 0 -> a, t = 1 -> b)
static uint16_t uiMix(uint16_t a, uint16_t b, float t) {
  if (t < 0) t = 0;
  if (t > 1) t = 1;
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  int r = ar + (int)((br - ar) * t + 0.5f), g = ag + (int)((bg - ag) * t + 0.5f), bl = ab + (int)((bb - ab) * t + 0.5f);
  return (uint16_t)((r << 11) | (g << 5) | bl);
}
// Цвет пункта меню / плитки. В меню — 8 оттенков ОДНОГО цвета темы; в играх — фиксированные классические цвета
// (порядок как у фигур Тетриса: I, O, T, S, Z, L, J + серый).
static uint16_t uiTileColor(int i) {
  i &= 7;
  if (!uiGameMode && uiWin95()) return (i & 1) ? uiRGB(0, 96, 96) : uiP.accent;
  if (uiGameMode) {
    static const uint8_t cl[8][3] = {{0,220,240},{250,220,40},{170,80,230},{70,215,90},{240,70,70},{255,150,40},{70,110,250},{170,175,190}};
    return uiRGB(cl[i][0], cl[i][1], cl[i][2]);
  }
  if (ctOn) return uiMix(uiP.accent, uiP.fg, (i & 3) * 0.15f);      // своя тема: оттенки акцента
  // плитки: восемь ступеней одного оттенка
  static const float st[8] = {0.0f, 1.0f, 0.30f, 0.70f, 0.15f, 0.85f, 0.45f, 0.60f};
  const bool gray = (themeId % THEME_COUNT == THEME_GRAY);
  const int sh = themeShade % THEME_SHADES;
  const float t = st[i];
  float sat = gray ? 0.0f : (whiteTheme ? 1.0f : 0.35f + 0.45f * t) * themeShadeS[sh];
  if (sat > 1.0f) sat = 1.0f;
  return uiHSV(uiHueOf(themeId, sh), sat, whiteTheme ? 0.28f + 0.30f * t : 1.0f - 0.22f * t);
}

// ---- анимация ----
static inline float uiEase(float t) { if (t < 0) t = 0; if (t > 1) t = 1; return t * t * (3.0f - 2.0f * t); }
static inline float uiApproach(float cur, float target, float k) { return cur + (target - cur) * k; }

// ---- текст ----
static inline int uiTextW(const char* s) { return (int)trLen(trs(s)) * 6; }
static void uiText(int x, int y, const char* s, uint16_t col) {
  display.setTextSize(1);
  display.setTextColor(col);
  display.setCursor(x, y);
  display.print(s);
}
static void uiTextC(int cx, int y, const char* s, uint16_t col) {
  int w = uiTextW(s);
  uiText(cx - w / 2, y, s, col);
}
static void uiTextR(int rx, int y, const char* s, uint16_t col) {
  uiText(rx - uiTextW(s), y, s, col);
}
// Заголовочный шрифт: тот же 5x7, размер 2 (12x16 px). Используется для названий разделов и крупных значений.
static inline int uiTextW2(const char* s) { return (int)trLen(trs(s)) * 12; }
static void uiText2(int x, int y, const char* s, uint16_t col) {
  display.setTextSize(2);
  display.setTextColor(col);
  display.setCursor(x, y);
  display.print(s);
  display.setTextSize(1);
}
static void uiText2C(int cx, int y, const char* s, uint16_t col) { uiText2(cx - uiTextW2(s) / 2, y, s, col); }
static void uiText2R(int rx, int y, const char* s, uint16_t col) { uiText2(rx - uiTextW2(s), y, s, col); }
// Бегущая строка в окне шириной w (если строка короче — просто выводится)
static void uiMarquee(int x, int y, int w, const char* s, uint16_t col, uint32_t t) {
  int tw = (int)trLen(s) * 6;
  display.setTextSize(1);
  display.setTextColor(col);
  if (tw <= w) { display.setCursor(x, y); display.print(s); return; }
  const int gap = 40;
  const int off = (int)((uint64_t)t * 34 / 1000 % (uint32_t)(tw + gap));   // 34 px/с, без остановок
  display.setClipRect(x, y, w, 8);
  display.setCursor(x - off, y);            display.print(s);
  display.setCursor(x - off + tw + gap, y); display.print(s);
  display.clearClipRect();
}

// Крупный текст по центру (size = 2, 3 …)
static void uiTextBigC(int cx, int y, const char* s, uint16_t col, int size) {
  display.setTextSize(size);
  display.setTextColor(col);
  int w = (int)trLen(trs(s)) * 6 * size;
  display.setCursor(cx - w / 2, y);
  display.print(s);
  display.setTextSize(1);
}
// Карточка: скруглённая панель, у выбранной — рамка акцентного цвета
static void uiCard(int x, int y, int w, int h, bool selected, uint16_t accent) {
  display.fillRoundRect(x, y, w, h, 6, uiP.panel);
  display.drawRoundRect(x, y, w, h, 6, selected ? accent : uiP.line);
}
// Шкала из n сегментов: заполнено filled, цвет плавно меняется от lo к hi
static void uiSegments(int x, int y, int n, int filled, int segW, int segH, int pitch, uint16_t lo, uint16_t hi) {
  for (int i = 0; i < n; i++) {
    uint16_t c = i < filled ? uiMix(lo, hi, n > 1 ? (float)i / (n - 1) : 1.0f) : uiP.panelHi;
    display.fillRoundRect(x + i * pitch, y, segW, segH, segH > 5 ? 2 : 1, c);
  }
}

// ---- глифы (векторные, размер s пикселей) ----
static void uiGlyphPlay(int x, int y, int s, uint16_t c) {         // симметричный треугольник построчно
  for (int r = 0; r < s; r++) {
    const int d = r < s - 1 - r ? r : s - 1 - r;
    display.drawFastHLine(x, y + r, 2 + d * (s - 2) / ((s - 1) / 2), c);
  }
}
// «Пауза»: две одинаковые планки, пара по центру квадрата s x s (чтобы совпадала с центром кнопки)
static void uiGlyphPause(int x, int y, int s, uint16_t c) {
  int w = s * 3 / 10; if (w < 2) w = 2;
  const int gap = w > 2 ? w - 1 : 2, off = (s - 2 * w - gap) / 2, r = w / 3;
  display.fillRoundRect(x + off, y, w, s, r, c);
  display.fillRoundRect(x + off + w + gap, y, w, s, r, c);
}
static void uiGlyphStop(int x, int y, int s, uint16_t c)  { display.fillRect(x, y, s, s, c); }
static void uiGlyphNext(int x, int y, int s, uint16_t c)  { display.fillTriangle(x, y, x, y + s - 1, x + s - 2, y + s / 2, c); display.fillRect(x + s - 2, y, 2, s, c); }
static void uiGlyphPrev(int x, int y, int s, uint16_t c)  { display.fillTriangle(x + s - 1, y, x + s - 1, y + s - 1, x + 1, y + s / 2, c); display.fillRect(x, y, 2, s, c); }
static void uiGlyphSpeaker(int x, int y, uint16_t c, int level) {   // 8x8, level 0..3 «волн»
  display.fillRect(x, y + 2, 3, 4, c);
  display.fillTriangle(x + 3, y + 2, x + 3, y + 5, x + 6, y + 7, c);
  display.fillTriangle(x + 3, y + 2, x + 6, y, x + 6, y + 7, c);
  if (level <= 0) { display.drawLine(x + 7, y + 1, x + 7, y + 6, c); return; }
  if (level >= 1) display.drawPixel(x + 8, y + 3, c), display.drawPixel(x + 8, y + 4, c);
  if (level >= 2) display.drawFastVLine(x + 9, y + 2, 4, c);
  if (level >= 3) display.drawFastVLine(x + 10, y + 1, 6, c);
}
static void uiGlyphNote(int x, int y, uint16_t c) {                 // две восьмые, 14x15
  display.fillRect(x + 4, y, 10, 3, c);
  display.fillRect(x + 4, y, 2, 12, c);
  display.fillRect(x + 12, y, 2, 11, c);
  display.fillCircle(x + 2, y + 12, 2, c);
  display.fillRect(x + 3, y + 10, 3, 5, c);
  display.fillCircle(x + 10, y + 11, 2, c);
  display.fillRect(x + 11, y + 9, 3, 5, c);
}
static void uiGlyphSd(int x, int y) {       // 13x16: цветная SD-карта (скошенный угол, чёрные контакты, буквы SD)
  const uint16_t body = uiP.accent, edge = uiMix(uiP.accent, uiP.fg, 0.45f), pins = 0x0841, ink = uiP.bg;   // корпус в цвет темы, контакты чёрные
  display.fillRect(x, y + 3, 13, 13, body);
  display.fillRect(x, y, 10, 3, body);
  display.fillTriangle(x + 9, y, x + 9, y + 3, x + 12, y + 3, body);
  display.drawFastVLine(x, y + 1, 14, edge);
  for (int i = 0; i < 4; i++) display.fillRect(x + 2 + i * 2, y + 1, 1, 4, pins);
  // «SD» 3x5
  static const uint8_t S[5] = {7, 4, 7, 1, 7}, D[5] = {6, 5, 5, 5, 6};
  for (int r = 0; r < 5; r++)
    for (int c = 0; c < 3; c++) {
      if (S[r] & (4 >> c)) display.drawPixel(x + 3 + c, y + 8 + r, ink);
      if (D[r] & (4 >> c)) display.drawPixel(x + 7 + c, y + 8 + r, ink);
    }
}
static void uiGlyphWifi(int x, int y, uint16_t c) {                 // 15x13: четыре столбика
  for (int i = 0; i < 4; i++) display.fillRect(x + i * 4, y + 9 - i * 3, 3, 4 + i * 3, c);
}
static void uiGlyphRepeat(int x, int y, uint16_t c, bool one) {     // 9x7
  display.drawRoundRect(x, y, 9, 7, 2, c);
  display.fillTriangle(x + 6, y - 1, x + 6, y + 3, x + 9, y + 1, c);
  if (one) display.drawPixel(x + 4, y + 3, c);
}
static void uiGlyphShuffle(int x, int y, uint16_t c) {              // 9x7
  display.drawLine(x, y + 5, x + 3, y + 5, c);
  display.drawLine(x + 3, y + 5, x + 6, y + 1, c);
  display.drawLine(x, y + 1, x + 3, y + 1, c);
  display.drawLine(x + 3, y + 1, x + 6, y + 5, c);
  display.fillTriangle(x + 6, y, x + 6, y + 3, x + 9, y + 1, c);
  display.fillTriangle(x + 6, y + 3, x + 6, y + 6, x + 9, y + 5, c);
}

// ---- элементы ----
static void uiBar(int x, int y, int w, int h, float frac, uint16_t col, uint16_t back) {
  if (frac < 0) frac = 0;
  if (frac > 1) frac = 1;
  display.fillRoundRect(x, y, w, h, h / 2, back);
  int fw = (int)(w * frac + 0.5f);
  if (fw > 0) display.fillRoundRect(x, y, fw < h ? h : fw, h, h / 2, col);
}
static void uiScrollbar(int x, int y, int h, int count, int index, uint16_t col, uint16_t back) {
  display.fillRect(x, y, 3, h, back);
  if (count < 2) return;
  int th = h / count; if (th < 8) th = 8;
  int ty = y + (h - th) * index / (count - 1);
  display.fillRect(x, ty, 3, th, col);
}

// SD найдена при старте (ставит главное меню); карту может монтировать и файловый менеджер (snlSdMounted)
static bool uiSdKnown = false;

// Ширина блока иконок состояния в шапке (0, если иконок нет): по ней другие надписи шапки отступают влево.
static int uiStatusIconsWidth() {
  const bool hasSd = (uiSdKnown || snlSdMounted);
  const bool hasWifi = (WiFi.status() == WL_CONNECTED);
  const AudioMusicState ms = audioMusicState();
  const bool hasMusic = (ms == AM_PLAYING || ms == AM_PAUSED);
  int total = 0, n = 0;
  if (hasSd)    { total += 13; n++; }
  if (hasWifi)  { total += 15; n++; }
  if (hasMusic) { total += 14; n++; }
  return n ? total + (n - 1) * 8 : 0;
}

// Иконки состояния справа в шапке, по порядку слева направо: SD-карта, Wi-Fi, музыка. Прижаты к правому краю.
static void uiStatusIcons() {
  const bool hasSd = (uiSdKnown || snlSdMounted);
  const bool hasWifi = (WiFi.status() == WL_CONNECTED);
  const AudioMusicState ms = audioMusicState();
  const bool hasMusic = (ms == AM_PLAYING || ms == AM_PAUSED);
  const int gap = 8;
  int total = 0, n = 0;
  if (hasSd)    { total += 13; n++; }
  if (hasWifi)  { total += 15; n++; }
  if (hasMusic) { total += 14; n++; }
  int x = UI_W - UI_PAD - total - (n > 1 ? (n - 1) * gap : 0);
  const int iy = (UI_HDR_H - 8) / 2;
  if (hasSd)    { uiGlyphSd(x, iy - 4); x += 13 + gap; }
  if (hasWifi)  { uiGlyphWifi(x, iy - 3, uiP.ok); x += 15 + gap; }
  if (hasMusic) {
    if (ms == AM_PLAYING) uiGlyphNote(x, iy - 4 + ((millis() / 250) & 1), uiP.accent2);
    else uiGlyphPause(x, iy - 3, 14, uiP.dim);
  }
}

// Шапка: заголовок слева, статус-иконки справа (SD, Wi-Fi, музыка)
static void uiHeader(const char* title, uint16_t accent) {
  (void)accent;
  const uint16_t ink = whiteTheme ? BLACK : WHITE;      // чёрный на светлой теме, белый на тёмной
  display.fillRect(0, 0, UI_W, UI_HDR_H + 1, uiP.bg);
  display.drawFastHLine(0, UI_HDR_H, UI_W, ink);
  const UiPal keep = uiP;
  uint16_t titleInk = ink;
  if (uiWin95() && !uiGameMode) {                       // синяя полоса заголовка окна
    display.fillRect(2, 2, UI_W - 4, UI_HDR_H - 3, uiP.accent);
    titleInk = uiP.accent = uiP.ok = uiP.accent2 = uiP.dim = 0xFFDF;
    uiP.bg = keep.accent;
  }
  // заголовок: крупным шрифтом, если помещается рядом со статус-иконками, иначе обычным
  const int avail = UI_W - UI_PAD * 2 - uiStatusIconsWidth() - 8;
  if (uiTextW2(title) <= avail) uiText2(UI_PAD, (UI_HDR_H - 16) / 2 + 1, title, titleInk);
  else                          uiText(UI_PAD, (UI_HDR_H - 8) / 2 + 1, title, titleInk);
  uiStatusIcons();
  uiP = keep;
}

static void uiFooter(const char* hint) {
  display.fillRect(0, UI_H - UI_FTR_H, UI_W, UI_FTR_H, uiP.panel);
  display.drawFastHLine(0, UI_H - UI_FTR_H, UI_W, uiP.line);
  uiTextC(UI_W / 2, UI_H - UI_FTR_H + (UI_FTR_H - 8) / 2 + 1, hint, uiP.dim);
}

static bool (*uiBgHook)() = nullptr;   // обои меню
static void uiClear() { if (!uiBgHook || !uiBgHook()) display.fillScreen(uiP.bg); }

// Центрированное сообщение с иконкой-кругом (ошибки/пустые состояния)
static void uiMessage(const char* l1, const char* l2, uint16_t col) {
  const int cy = UI_BODY_Y + 40;
  display.fillCircle(UI_W / 2, cy, 18, col);
  display.fillRect(UI_W / 2 - 2, cy - 10, 4, 12, uiP.bg);
  display.fillRect(UI_W / 2 - 2, cy + 5, 4, 4, uiP.bg);
  uiTextC(UI_W / 2, cy + 28, l1, uiP.fg);
  if (l2 && l2[0]) uiTextC(UI_W / 2, cy + 42, l2, uiP.dim);
}

// ---- события кнопок с автоповтором ----
struct UiKey { bool st; bool longDone; uint32_t tDown; uint32_t tRep; };
#define UI_KEY_NONE   0
#define UI_KEY_PRESS  1
#define UI_KEY_REPEAT 2
#define UI_KEY_LONG   3

static void uiKeyInit(UiKey& k, int pin) {       // нажатая при входе кнопка «игнорируется» до отпускания
  k.st = (digitalRead(pin) == LOW); k.longDone = true; k.tDown = millis(); k.tRep = 0;
}
// repeatable: после firstMs удержания шлёт REPEAT каждые everyMs. longMs>0: через longMs удержания один раз шлёт LONG
// (в этом случае короткое нажатие регистрируется по ОТПУСКАНИЮ, чтобы не путать с долгим).
static uint8_t uiKey(UiKey& k, int pin, bool repeatable, uint16_t firstMs = 380, uint16_t everyMs = 90, uint16_t longMs = 0) {
  bool down = (digitalRead(pin) == LOW);
  uint32_t now = millis();
  uint8_t ev = UI_KEY_NONE;
  if (down && !k.st) {
    k.st = true; k.longDone = false; k.tDown = now; k.tRep = now;
    if (!longMs) ev = UI_KEY_PRESS;
  } else if (down && k.st) {
    if (longMs) {
      if (!k.longDone && now - k.tDown >= longMs) { k.longDone = true; ev = UI_KEY_LONG; }
    } else if (repeatable && now - k.tDown >= firstMs && now - k.tRep >= everyMs) {
      k.tRep = now; ev = UI_KEY_REPEAT;
    }
  } else if (!down && k.st) {
    k.st = false;
    if (longMs && !k.longDone && now - k.tDown >= 25) ev = UI_KEY_PRESS;
  }
  return ev;
}


// Строка списка высотой UI_ROW_H (16 px): у выбранной — плашка и акцентная полоска; right — значение справа (может быть NULL)
static void uiRow(int y, bool sel, const char* label, const char* right, uint16_t rightCol) {
  if (sel) {
    display.fillRoundRect(UI_PAD / 2, y, UI_W - UI_PAD - 6, UI_ROW_H - 1, 4, uiP.panelHi);
    display.fillRect(UI_PAD / 2, y + 3, 3, UI_ROW_H - 7, uiP.accent);
  }
  uiText(UI_PAD + 6, y + (UI_ROW_H - 8) / 2, label, sel ? uiP.fg : uiP.dim);
  if (right && right[0]) uiTextR(UI_W - UI_PAD - 10, y + (UI_ROW_H - 8) / 2, right, rightCol);
}

// ---- экранная клавиатура 8x5 (320x170, цвета темы): Wi-Fi и командная строка ----
// roleAt: 0 — обычная клавиша, 1 — стереть (DEL), 2 — смена раскладки (подпись modeTag), 3 — ввод (OK).
// fx/fy — плавная позиция плашки-курсора в клетках; selX/selY — выбранная клавиша.
#define KB_X0     4          // левый край сетки клавиш
#define KB_Y0     48         // верх сетки клавиш
#define KB_PX     26         // шаг по X (8 колонок: 8 + 8*38 = 312)
#define KB_PY     21         // шаг по Y (5 рядов: 48 + 5*21 = 153)
#define KB_KW     25         // ширина клавиши
#define KB_KH     19         // высота клавиши
static void uiKbLabel(char* lbl, uint8_t r, int y, int x, void (*keyAt)(int, int, char[3]), const char* modeTag) {
  lbl[0] = 0;
  if (r == 1) strcpy(lbl, "DEL");
  else if (r == 2) strcpy(lbl, modeTag);
  else if (r == 3) strcpy(lbl, "OK");
  else if (r == 4) strcpy(lbl, "Aa");
  else if (r == 5) return;
  else keyAt(y, x, lbl);
}
// Подпись клавиши по центру: одиночный символ — крупно (12x16), служебные слова — обычным шрифтом (6x8)
static void uiKbPrint(int kx, int ky, int kw, const char* lbl, uint16_t col) {
  const int n = sharedKbChars(lbl);
  const int sz = (n <= 1) ? 2 : 1;
  display.setTextSize(sz); display.setTextColor(col);
  display.setCursor(kx + (kw - n * 6 * sz) / 2, ky + (KB_KH - 8 * sz) / 2);
  display.printRaw(lbl);
  display.setTextSize(1);
}
static void uiKbRect(int y, int x, int &px, int &py, int &pw) {
  int x0, w; sharedKbSpan(y, x, x0, w);
  px = KB_X0 + x0 * KB_PX; py = KB_Y0 + y * KB_PY; pw = KB_KW + (w - 1) * KB_PX;
}
static void uiKbDraw(const char* title, const char* prompt, const char* text, bool mask,
                     void (*keyAt)(int, int, char[3]), uint8_t (*roleAt)(int, int),
                     float fx, float fy, int selX, int selY, const char* modeTag) {
  uiClear();
  uiHeader(title, uiP.accent);
  // строка ввода
  const int fy0 = UI_BODY_Y + 2, fh = 18;
  display.fillRoundRect(KB_X0 - 2, fy0, UI_W - 2 * KB_X0 + 4, fh, 4, uiP.panel);
  display.drawRoundRect(KB_X0 - 2, fy0, UI_W - 2 * KB_X0 + 4, fh, 4, uiP.line);
  const int pl = (int)trLen(trs(prompt));
  int maxCh = (UI_W - 2 * KB_X0 - 8) / 6 - pl;
  char buf[96];
  const int n = (int)trLen(text);                     // длина в буквах: русская буква занимает 2 байта
  int skip = n > maxCh - 1 ? n - (maxCh - 1) : 0;     // длинный текст показываем с конца
  int k = 0, shown = 0;
  for (const char* p = text; *p && k < (int)sizeof(buf) - 5;) {
    int len = 1;
    while (((uint8_t)p[len] & 0xC0) == 0x80) len++;
    if (skip > 0) skip--;
    else {
      if (mask) buf[k++] = '*'; else { memcpy(buf + k, p, len); k += len; }
      shown++;
    }
    p += len;
  }
  buf[k] = 0;
  uiText(KB_X0 + 2, fy0 + 5, prompt, uiP.dim);
  display.setTextSize(1); display.setTextColor(uiP.fg); display.setCursor(KB_X0 + 2 + pl * 6, fy0 + 5); display.printRaw(buf);   // без автоперевода
  if ((millis() / 500) % 2 == 0) display.fillRect(KB_X0 + 2 + (pl + shown) * 6, fy0 + 4, 2, 10, uiP.accent);   // черта вплотную к последней букве
  // клавиши
  (void)fx; (void)fy;
  for (int y = 0; y < 5; y++) {
    for (int x = 0; x < KB_COLS; x++) {
      int cx, cy, cw, x0, w; sharedKbSpan(y, x, x0, w);
      if (x != x0) continue;
      uiKbRect(y, x, cx, cy, cw);
      const uint8_t r = roleAt(y, x);
      char lbl[8];
      uiKbLabel(lbl, r, y, x, keyAt, modeTag);
      display.fillRoundRect(cx, cy, cw, KB_KH, 4, (r && r != 5) ? uiP.panelHi : uiP.panel);
      uiKbPrint(cx, cy, cw, lbl, r == 3 ? uiP.ok : (r ? uiP.accent2 : uiP.fg));
      if (r == 5) display.fillRect(cx + 16, cy + KB_KH - 7, cw - 32, 2, uiP.dim);
    }
  }
  // плашка-курсор плавно едет и меняет ширину
  int tx, ty, tw; uiKbRect(selY, selX, tx, ty, tw);
  static float ax = 0, ay = 0, aw = 0; static uint32_t at = 0;
  const uint32_t now = millis();
  const float ea = (now - at > 250) ? 1.0f : 1.0f - expf(-(float)(now - at) / 40.0f);
  at = now;
  ax += (tx - ax) * ea; ay += (ty - ay) * ea; aw += (tw - aw) * ea;
  const int px = (int)lroundf(ax), py = (int)lroundf(ay), pw = (int)lroundf(aw);
  display.fillRoundRect(px, py, pw, KB_KH, 4, uiP.accent);
  char lb[8];
  uiKbLabel(lb, roleAt(selY, selX), selY, selX, keyAt, modeTag);
  uiKbPrint(px, py, pw, lb, uiP.bg);
  if (roleAt(selY, selX) == 5) display.fillRect(px + 16, py + KB_KH - 7, pw - 32, 2, uiP.bg);
}



// Размеры рабочей области: вся панель 320x170, а в окне (эмуляторы) — размер окна.
static inline int scrW() { return display.inViewport() ? display.vpWidth()  : UI_W; }
static inline int scrH() { return display.inViewport() ? display.vpHeight() : UI_H; }

// Игровая шапка (GAME_HUD_H = 16 px): название слева, рекорд по центру, счёт справа. Игровое поле — с y = GAME_TOP (18),
// то есть 152 px по высоте и все 320 px по ширине.
#define GAME_HUD_H 16
#define GAME_TOP   18
static void gameHud(const char* name, int score, int best) {
  // Верхняя панель — всегда в цветах выбранной темы (поле игры при этом остаётся «игровым»)
  display.fillRect(0, 0, UI_W, GAME_HUD_H, uiT.panel);
  display.drawFastHLine(0, GAME_HUD_H, UI_W, uiT.accent);
  uiText(UI_PAD, 4, name, uiT.accent);
  char b[32];
  snprintf(b, sizeof(b), trs("HI %d"), best);
  uiTextC(UI_W / 2, 4, b, uiT.dim);
  snprintf(b, sizeof(b), "%d", score);
  uiTextR(UI_W - UI_PAD, 4, b, uiT.fg);
}

#endif
