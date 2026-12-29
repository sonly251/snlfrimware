#ifndef _snl_volume_ui_h
#define _snl_volume_ui_h
// ============================================================================
//  volume_ui.h — экран «ГРОМКОСТЬ» (Настройки -> Интерфейс -> VOLUME).
//  Две строки: SOUNDS — звуки игр, Doom, CHIP-8, SoundPad (через I2S), MUSIC — MP3-плеер.
//  UP/DOWN — выбор строки, LEFT/RIGHT — значение (с автоповтором), OK/BACK — сохранить и выйти.
// ============================================================================

#include "mp3_player.h"

static int      volRow = 0;
static UiKey    vkL, vkR, vkU, vkD, vkO, vkB;
static uint32_t volBeepAt = 0;

void initVolumeSettings() {
  volRow = 0;
  uiKeyInit(vkL, PIN_BTN_LEFT); uiKeyInit(vkR, PIN_BTN_RIGHT); uiKeyInit(vkU, PIN_BTN_UP);
  uiKeyInit(vkD, PIN_BTN_DOWN); uiKeyInit(vkO, PIN_BTN_OK);    uiKeyInit(vkB, PIN_BTN_BACK);
}

static void volDrawRow(int y, const char* label, int value, bool selected) {
  uint16_t accent = selected ? uiP.accent : uiP.line;
  display.fillRoundRect(UI_PAD, y, UI_W - 2 * UI_PAD, 56, 8, uiP.panel);
  display.drawRoundRect(UI_PAD, y, UI_W - 2 * UI_PAD, 56, 8, accent);
  uiText2(UI_PAD + 12, y + 8, label, selected ? uiP.fg : uiP.dim);
  uiGlyphSpeaker(UI_W - UI_PAD - 60, y + 10, selected ? uiP.accent : uiP.dim, value == 0 ? 0 : (value < 13 ? 1 : (value < 30 ? 2 : 3)));
  char b[8]; snprintf(b, sizeof(b), "%d", value);
  uiText2R(UI_W - UI_PAD - 12, y + 8, b, selected ? uiP.fg : uiP.dim);
  uiBar(UI_PAD + 12, y + 34, UI_W - 2 * UI_PAD - 24, 10, (float)value / AUDIO_VOL_MAX, selected ? uiP.accent : uiP.dim, uiP.panelHi);
}

void runVolumeSettings() {
  uint8_t eL = uiKey(vkL, PIN_BTN_LEFT, true, 350, 60);
  uint8_t eR = uiKey(vkR, PIN_BTN_RIGHT, true, 350, 60);
  uint8_t eU = uiKey(vkU, PIN_BTN_UP, false);
  uint8_t eD = uiKey(vkD, PIN_BTN_DOWN, false);
  uint8_t eO = uiKey(vkO, PIN_BTN_OK, false);
  uint8_t eB = uiKey(vkB, PIN_BTN_BACK, false);

  (void)eU; (void)eD;
  int d = (eR ? 1 : 0) - (eL ? 1 : 0);
  if (d) {
    audioSetSfxVolume(audioGetSfxVolume() + d);
    if (millis() - volBeepAt > 140) { volBeepAt = millis(); sfxTone(880, 70); }   // пробный сигнал
  }
  if (eO == UI_KEY_PRESS || eB == UI_KEY_PRESS) {
    mp3SaveSettings();
    changeState(SETTINGS_MENU);                       // remapMenuTarget вернёт в «Интерфейс»
    lastButtonPress = millis();
    return;
  }

  uiRefreshPalette();
  uiClear();
  uiHeader("VOLUME", uiP.accent2);
  volDrawRow(UI_BODY_Y + 36, "SOUND", audioGetSfxVolume(), true);
  uiFooter("<>:ADJUST BACK:SAVE");
  display.display();
}

#endif
