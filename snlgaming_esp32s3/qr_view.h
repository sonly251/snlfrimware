#pragma once
// Показ адреса веб-приложения в виде QR. Кнопка ВПРАВО открывает и закрывает код.
#include "qr_mini.h"

static bool snlQrOn = false;

// true — нажата ВПРАВО и экран надо перерисовать. Если экран закрывали, QR сбрасывается сам.
static bool snlQrToggle() {
  static bool prev = true;
  static unsigned long seen = 0, at = 0;
  const unsigned long now = millis();
  const bool down = digitalRead(PIN_BTN_RIGHT) == LOW;
  if (now - seen > 700) { snlQrOn = false; prev = down; }
  seen = now;
  const bool press = down && !prev && now - at > 200;
  prev = down;
  if (press) { at = now; snlQrOn = !snlQrOn; }
  return press;
}

// Рисует QR на весь экран. Цвета не чистые 0/0xFFFF, чтобы тема их не подменяла.
static void snlQrDraw(const char* url) {
  const int size = qrmEncode(url);
  display.fillScreen(uiP.bg);
  if (size) {
    const int s = 150 / (size + 4), box = s * (size + 4), x0 = (UI_W - box) / 2, y0 = 2;
    display.fillRect(x0, y0, box, box, 0xFFDF);
    for (int y = 0; y < size; y++)
      for (int x = 0; x < size; x++)
        if (qrmMod[y][x]) display.fillRect(x0 + (x + 2) * s, y0 + (y + 2) * s, s, s, 0x0001);
  }
  uiTextC(UI_W / 2, UI_H - 12, url, uiP.fg);
  display.display();
}
