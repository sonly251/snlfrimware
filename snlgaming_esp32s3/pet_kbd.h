#pragma once
// ============================================================================
//  Клавиатура имени питомца: РУ / EN / 123, строчные и заглавные.
//  Имя хранится в UTF-8, русская буква занимает 2 байта, лимит считается в БУКВАХ.
//  Курсор — стрелки, OK — нажать клавишу, BACK — отмена.
// ============================================================================
#define PET_NAME_MAX   10                        // букв
#define PET_NAME_BYTES (PET_NAME_MAX * 2 + 1)    // байт в буфере

enum { PKB_RU, PKB_EN, PKB_NUM };

// Раскладка общая со всеми клавиатурами (sharedKbRows).
struct PetKb {
  char text[PET_NAME_BYTES];
  uint8_t layout;
  bool caps, autoCaps, waitRelease;
  int8_t cx, cy;
  unsigned long lastMove, lastAnim;
  float sx, sy;
};
static PetKb petKb;

static int petKbChars(const char* s) {
  int n = 0;
  for (; *s; s++) if (((uint8_t)*s & 0xC0) != 0x80) n++;
  return n;
}

static void petKbKey(int y, int x, char out[3]) { sharedKbKey(petKb.layout, petKb.caps, y, x, out); }

// Пустое имя — первая буква сама заглавная.
static void petKbAutoCaps() {
  if (!petKb.text[0]) { petKb.caps = true; petKb.autoCaps = true; }
}

static void petKbOpen(const char* name, bool ru) {
  memset(&petKb, 0, sizeof(petKb));
  strncpy(petKb.text, name, sizeof(petKb.text) - 1);
  petKb.layout = (ru || (uint8_t)name[0] >= 0xC0) ? PKB_RU : PKB_EN;
  petKb.waitRelease = true;              // кнопка, которой вошли, не должна ничего набрать
  petKb.sx = petKb.cx;
  petKb.sy = petKb.cy;
  petKb.lastAnim = millis();
  petKbAutoCaps();
}

static void petKbDel() {
  int n = (int)strlen(petKb.text);
  if (!n) return;
  do { n--; } while (n > 0 && ((uint8_t)petKb.text[n] & 0xC0) == 0x80);   // стираем букву целиком
  petKb.text[n] = 0;
  petKbAutoCaps();
}

// Нажатие на выбранную клавишу. true — нажата «OK».
static bool petKbPress() {
  const uint8_t r = sharedKbRole(petKb.cy, petKb.cx);
  if (r == 1) { petKbDel(); return false; }
  if (r == 2) { petKb.layout = (petKb.layout + 1) % 3; return false; }
  if (r == 3) return true;
  if (r == 4) { if (petKb.layout != PKB_NUM) { petKb.caps = !petKb.caps; petKb.autoCaps = false; } return false; }
  char k[3];
  petKbKey(petKb.cy, petKb.cx, k);
  if (k[0] == ' ' && !petKb.text[0]) return false;            // имя не начинается с пробела
  if (petKbChars(petKb.text) >= PET_NAME_MAX) return false;
  if (strlen(petKb.text) + strlen(k) >= sizeof(petKb.text)) return false;
  strcat(petKb.text, k);
  const bool letter = (uint8_t)k[0] >= 0xC0 || isalpha((unsigned char)k[0]);
  if (letter && petKb.autoCaps) { petKb.caps = false; petKb.autoCaps = false; }
  return false;
}

// Возвращает PWKB_NONE / PWKB_OK / PWKB_CANCEL.
static int petKbStep() {
  const unsigned long now = millis();
  if (petKb.waitRelease) {
    if (pwAnyBtn()) return PWKB_NONE;
    petKb.waitRelease = false;
    lastButtonPress = now;
  }
  if (now - petKb.lastMove > 120) {
    bool moved = false;
    if (digitalRead(PIN_BTN_UP) == LOW    && petKb.cy > 0) { petKb.cy--; moved = true; }
    if (digitalRead(PIN_BTN_DOWN) == LOW  && petKb.cy < 4) { petKb.cy++; moved = true; }
    if (digitalRead(PIN_BTN_LEFT) == LOW  && sharedKbMove(petKb.cy, petKb.cx, -1) != petKb.cx) { petKb.cx = sharedKbMove(petKb.cy, petKb.cx, -1); moved = true; }
    if (digitalRead(PIN_BTN_RIGHT) == LOW && sharedKbMove(petKb.cy, petKb.cx, 1) != petKb.cx) { petKb.cx = sharedKbMove(petKb.cy, petKb.cx, 1); moved = true; }
    if (moved) { petKb.lastMove = now; lastButtonPress = now; }
  }
  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_OK) == LOW) {
      lastButtonPress = now;
      if (petKbPress()) return PWKB_OK;
    } else if (digitalRead(PIN_BTN_BACK) == LOW) {
      lastButtonPress = now;
      return PWKB_CANCEL;
    }
  }
  if (now - petKb.lastAnim >= 16) {
    petKb.lastAnim = now;
    petKb.sx += ((float)petKb.cx - petKb.sx) * 0.30f;
    petKb.sy += ((float)petKb.cy - petKb.sy) * 0.30f;
  }
  return PWKB_NONE;
}

// Текст без авто-перевода: имя «MAX» или «OK» не должно превращаться в перевод из lang.h.
static void petKbText(int x, int y, const char* s, uint16_t col) {
  display.setTextSize(1);
  display.setTextColor(col);
  display.setCursor(x, y);
  display.printRaw(s);
}

static uint8_t petKbRoleAt(int y, int x) { return sharedKbRole(y, x); }
static void petKbDraw() {
  uiRefreshPalette();
  uiKbDraw("Pet name", "> ", petKb.text, false, petKbKey, petKbRoleAt, petKb.sx, petKb.sy, petKb.cx, petKb.cy,
           petKb.layout == 0 ? "РУ" : (petKb.layout == 1 ? "EN" : "123"));
  display.display();
}
