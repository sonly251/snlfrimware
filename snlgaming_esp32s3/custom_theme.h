#ifndef _snl_custom_theme_h
#define _snl_custom_theme_h
// ============================================================================
//  «Своя тема» (Настройки -> Интерфейс -> CUSTOM THEME): 8 цветов, каждый задаётся тоном, насыщенностью и яркостью.
//  Цвета и флаг «включено» читает палитра в ui_kit.h. Экран редактора рисуется ФИКСИРОВАННЫМИ цветами,
//  чтобы из него можно было выбраться даже после неудачного выбора (например, текст в цвет фона).
// ============================================================================

void changeState(int state);

#define CTU_BG    0x0841
#define CTU_FG    0xFFDF
#define CTU_DIM   0x8410
#define CTU_SEL   0x2124
#define CTU_ROWS  10        // вкл/выкл + 8 цветов + «взять из темы»
#define CTU_VIS   8

static const char* const CTU_NAMES[CT_N] = {"BACKGROUND", "TEXT", "ACCENT", "CURSOR", "ICONS", "PANELS", "SECONDARY", "LINES"};

static int     ctuSel = 0, ctuTop = 0, ctuRow = 0;
static bool    ctuEdit = false;
static uint8_t ctuBackup[3];
static bool    ctuBackupOn = false;
static UiKey   ctuL, ctuR, ctuU, ctuD, ctuO, ctuB;

static void initCustomTheme() {
  ctuSel = 0; ctuTop = 0; ctuEdit = false;
  if (!ctHasData) ctCopyPreset();                   // первый вход: начинаем с цветов текущей темы
  uiKeyInit(ctuL, PIN_BTN_LEFT);  uiKeyInit(ctuR, PIN_BTN_RIGHT);
  uiKeyInit(ctuU, PIN_BTN_UP);    uiKeyInit(ctuD, PIN_BTN_DOWN);
  uiKeyInit(ctuO, PIN_BTN_OK);    uiKeyInit(ctuB, PIN_BTN_BACK);
}

// Мини-экран, нарисованный цветами своей темы.
// Образец 92x84: так будет выглядеть интерфейс в выбранных цветах
static void ctuPreview(int x, int y) {
  display.fillRect(x, y, 92, 84, ctColor(CT_BG));
  display.drawRect(x - 1, y - 1, 94, 86, CTU_DIM);
  display.fillRect(x, y, 92, 16, ctColor(CT_PANEL));
  uiText(x + 6, y + 4, "Aa", ctColor(CT_FG));
  uiText(x + 62, y + 4, "12", ctColor(CT_DIM));
  display.drawFastHLine(x, y + 16, 92, ctColor(CT_LINE));
  display.fillRoundRect(x + 8, y + 26, 34, 34, 8, ctColor(CT_CURSOR));
  display.drawRoundRect(x + 14, y + 32, 22, 22, 4, ctColor(CT_BG));
  display.drawRoundRect(x + 52, y + 32, 22, 22, 4, ctColor(CT_ICON));
  display.fillRoundRect(x + 8, y + 68, 76, 5, 2, ctColor(CT_LINE));
  display.fillRoundRect(x + 8, y + 68, 48, 5, 2, ctColor(CT_ACCENT));
}

static void ctuHeader(const char* title) {
  display.fillScreen(CTU_BG);
  uiText2(UI_PAD, 3, title, CTU_FG);
  display.drawFastHLine(0, UI_HDR_H, UI_W, CTU_DIM);
}

static void ctuDrawList() {
  ctuHeader("CUSTOM THEME");
  if (ctuSel < ctuTop) ctuTop = ctuSel;
  if (ctuSel >= ctuTop + CTU_VIS) ctuTop = ctuSel - CTU_VIS + 1;
  for (int r = 0; r < CTU_VIS; r++) {
    int i = ctuTop + r, y = UI_BODY_Y + 2 + r * UI_ROW_H;
    if (i >= CTU_ROWS) break;
    if (i == ctuSel) display.fillRoundRect(UI_PAD / 2, y, 200, UI_ROW_H - 1, 4, CTU_SEL);
    if (i == 0)                 uiText(UI_PAD + 4, y + 4, ctOn ? "CUSTOM: ON" : "CUSTOM: OFF", CTU_FG);
    else if (i == CTU_ROWS - 1) uiText(UI_PAD + 4, y + 4, "FROM PRESET", CTU_FG);
    else {
      display.fillRect(UI_PAD + 4, y + 3, 10, 10, ctColor(i - 1));
      display.drawRect(UI_PAD + 3, y + 2, 12, 12, CTU_DIM);
      uiText(UI_PAD + 24, y + 4, CTU_NAMES[i - 1], CTU_FG);
    }
  }
  ctuPreview(UI_W - 104, UI_BODY_Y + 8);
  uiText(UI_PAD, UI_H - 12, "OK: SELECT   BACK", CTU_DIM);
}

static void ctuDrawPicker() {
  const int c = ctuSel - 1;
  const uint8_t* v = ctHSV[c];
  ctuHeader(CTU_NAMES[c]);
  static const char* const LBL[3] = {"HUE", "SAT", "VAL"};
  for (int row = 0; row < 3; row++) {
    int y = UI_BODY_Y + 6 + row * 32;
    if (row == ctuRow) display.fillRoundRect(UI_PAD / 2, y - 4, 204, 28, 5, CTU_SEL);
    uiText(UI_PAD + 4, y + 6, LBL[row], row == ctuRow ? CTU_FG : CTU_DIM);
    const int bx = 48, bw = 150;
    for (int i = 0; i < bw; i++) {                  // градиент показывает, что даст эта позиция
      float t = i / (float)(bw - 1);
      float h = row == 0 ? t * 358.0f : v[0] * 2.0f;
      float s = row == 1 ? t : (row == 0 ? 1.0f : v[1] / 50.0f);
      float b = row == 2 ? t : 1.0f;                // тон и насыщенность видно даже у тёмного цвета
      display.drawFastVLine(bx + i, y + 2, 16, uiHSV(h, s, b));
    }
    int mx = bx + (int)v[row] * (bw - 1) / (row == 0 ? 179 : 50);
    display.drawRect(mx - 2, y - 1, 5, 22, CTU_FG);
  }
  ctuPreview(UI_W - 104, UI_BODY_Y + 8);
  uiText(UI_PAD, UI_H - 12, "OK: SAVE  BACK: CANCEL", CTU_DIM);
}

static void runCustomTheme() {
  const uint8_t evL = uiKey(ctuL, PIN_BTN_LEFT, true, 350, 50),  evR = uiKey(ctuR, PIN_BTN_RIGHT, true, 350, 50);
  const uint8_t evU = uiKey(ctuU, PIN_BTN_UP, true, 350, 120),   evD = uiKey(ctuD, PIN_BTN_DOWN, true, 350, 120);
  const bool ok   = uiKey(ctuO, PIN_BTN_OK, false) == UI_KEY_PRESS;
  const bool back = uiKey(ctuB, PIN_BTN_BACK, false) == UI_KEY_PRESS;

  if (!ctuEdit) {
    if (evU) ctuSel = (ctuSel + CTU_ROWS - 1) % CTU_ROWS;
    if (evD) ctuSel = (ctuSel + 1) % CTU_ROWS;
    if (ok) {
      if (ctuSel == 0) ctSetOn(!ctOn);
      else if (ctuSel == CTU_ROWS - 1) { ctCopyPreset(); ctSave(); }
      else {
        ctuEdit = true; ctuRow = 0;
        memcpy(ctuBackup, ctHSV[ctuSel - 1], 3);
        ctuBackupOn = ctOn;
        if (!ctOn) ctSetOn(true);                   // чтобы изменения было видно сразу
      }
    }
    if (back) { lastButtonPress = millis(); changeState(INTERFACE_MENU); return; }
  } else {
    uint8_t* v = ctHSV[ctuSel - 1];
    if (evU) ctuRow = (ctuRow + 2) % 3;
    if (evD) ctuRow = (ctuRow + 1) % 3;
    const int dir = (evR ? 1 : 0) - (evL ? 1 : 0);
    if (dir) {
      if (ctuRow == 0) v[0] = (v[0] + 180 + dir * 3) % 180;            // тон по кругу, шаг 6°
      else v[ctuRow] = constrain((int)v[ctuRow] + dir * 2, 0, 50);     // шаг 4%
      uiPalValid = false;
    }
    if (ok) { ctSave(); ctuEdit = false; }
    else if (back) {
      memcpy(v, ctuBackup, 3);
      if (ctOn != ctuBackupOn) ctSetOn(ctuBackupOn);
      uiPalValid = false; ctuEdit = false;
    }
  }

  uiRefreshPalette();
  if (ctuEdit) ctuDrawPicker(); else ctuDrawList();
  display.display();
}
#endif
