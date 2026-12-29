#ifndef _snl_st7789_display_h
#define _snl_st7789_display_h
// ============================================================================
//  st7789_display.h — драйвер IPS 1.9" 170x320 (ST7789, SPI) без сторонних библиотек.
//
//  * Рисование идёт в RGB565-холст 320x170 (108.8 КБ, лежит в PSRAM, байты уже в порядке «старший первым»),
//    затем display() отправляет на панель только изменившиеся строки.
//  * Класс наследует Adafruit_GFX, поэтому весь код рисования (print, drawBitmap, fillRect, drawLine, fillCircle …)
//    работает без изменений.
//  * Никакого масштабирования: размер холста = размер панели, каждый экран рисуется в родных 320x170.
//  * SPI-шина общая с SD-картой (SCK=GPIO12, MOSI=GPIO11): у дисплея и карты свои CS, доступ к шине
//    защищён транзакциями SPIClass, поэтому аудио-задача может читать SD, пока основной цикл выводит кадр.
//  * «Окно» (setViewport) — рисование логической области меньшего размера 1:1 по центру панели (для эмуляторов).
// ============================================================================

#include <Adafruit_GFX.h>
#include <SPI.h>
#include <esp_heap_caps.h>
#include "hardware_config.h"

#ifndef WHITE
#define WHITE 0xFFFF
#endif
#ifndef BLACK
#define BLACK 0x0000
#endif

// ---- Общая SPI-шина (дисплей + SD) ------------------------------------------------------------
static bool snlSpiReady = false;
static void snlSharedSpiBegin() {
  if (snlSpiReady) return;
  pinMode(PIN_TFT_CS, OUTPUT); digitalWrite(PIN_TFT_CS, HIGH);   // обе микросхемы снимаем с шины,
  pinMode(PIN_SD_CS,  OUTPUT); digitalWrite(PIN_SD_CS,  HIGH);   // пока шина не настроена
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, -1);
  snlSpiReady = true;
}

// ---- Подсветка (LEDC) — совместимость с arduino-esp32 2.x и 3.x -------------------------------
static inline void blkAttach() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_TFT_BLK, BLK_PWM_FREQ, BLK_PWM_BITS);
#else
  ledcSetup(7, BLK_PWM_FREQ, BLK_PWM_BITS);
  ledcAttachPin(PIN_TFT_BLK, 7);
#endif
}
static inline void blkWrite(uint8_t duty) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(PIN_TFT_BLK, duty);
#else
  ledcWrite(7, duty);
#endif
}

// ---- Команды ST7789 ---------------------------------------------------------------------------
#define ST_SWRESET 0x01
#define ST_SLPIN   0x10
#define ST_SLPOUT  0x11
#define ST_NORON   0x13
#define ST_INVOFF  0x20
#define ST_INVON   0x21
#define ST_DISPOFF 0x28
#define ST_DISPON  0x29
#define ST_CASET   0x2A
#define ST_RASET   0x2B
#define ST_RAMWR   0x2C
#define ST_MADCTL  0x36
#define ST_COLMOD  0x3A
#define ST_PORCTRL 0xB2
#define ST_GCTRL   0xB7
#define ST_VCOMS   0xBB
#define ST_LCMCTRL 0xC0
#define ST_VDVVRHEN 0xC2
#define ST_VRHS    0xC3
#define ST_VDVS    0xC4
#define ST_FRCTRL2 0xC6
#define ST_PWCTRL1 0xD0
#define ST_PVGAMCTRL 0xE0
#define ST_NVGAMCTRL 0xE1

class StCanvas : public Adafruit_GFX {
 public:
  StCanvas(int16_t w, int16_t h) : Adafruit_GFX(w, h), fb(nullptr) {
    W = w; H = h;
    resetViewport();
  }

  // ------------------------------------------------------------------ инициализация панели
  bool begin() {
    if (!fb) {                                   // 108.8 КБ: холст лежит в PSRAM, внутреннюю ОЗУ (Wi-Fi/BLE) не занимаем
      fb = (uint16_t*)heap_caps_malloc((size_t)W * H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      fbPsram = (fb != nullptr);
      if (!fb) fb = (uint16_t*)heap_caps_malloc((size_t)W * H * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
      if (!fb) fb = (uint16_t*)malloc((size_t)W * H * 2);
      if (!fb) return false;
    }
    memset(fb, 0, (size_t)W * H * 2);

    snlSharedSpiBegin();
    pinMode(PIN_TFT_DC, OUTPUT);
    pinMode(PIN_TFT_RST, OUTPUT);
    blkAttach();
    blkWrite(0);                       // пока панель не готова — подсветка выключена

    digitalWrite(PIN_TFT_RST, HIGH); delay(10);
    digitalWrite(PIN_TFT_RST, LOW);  delay(20);
    digitalWrite(PIN_TFT_RST, HIGH); delay(120);

    busBegin();
    writeCmd(ST_SWRESET); busEnd(); delay(150); busBegin();
    writeCmd(ST_SLPOUT);  busEnd(); delay(120); busBegin();
    writeCmd(ST_NORON);
    writeCmd(ST_COLMOD);  writeData8(0x55);                  // 16 бит на пиксель (RGB565)
    writeCmd(ST_PORCTRL); writeData8(0x0C); writeData8(0x0C); writeData8(0x00); writeData8(0x33); writeData8(0x33);
    writeCmd(ST_GCTRL);   writeData8(0x35);
    writeCmd(ST_VCOMS);   writeData8(0x19);
    writeCmd(ST_LCMCTRL); writeData8(0x2C);
    writeCmd(ST_VDVVRHEN);writeData8(0x01);
    writeCmd(ST_VRHS);    writeData8(0x12);
    writeCmd(ST_VDVS);    writeData8(0x20);
    writeCmd(ST_FRCTRL2); writeData8(0x0F);                  // 60 Гц
    writeCmd(ST_PWCTRL1); writeData8(0xA4); writeData8(0xA1);
    {
      static const uint8_t gp[14] = {0xD0,0x04,0x0D,0x11,0x13,0x2B,0x3F,0x54,0x4C,0x18,0x0D,0x0B,0x1F,0x23};
      static const uint8_t gn[14] = {0xD0,0x04,0x0C,0x11,0x13,0x2C,0x3F,0x44,0x51,0x2F,0x1F,0x1F,0x20,0x23};
      writeCmd(ST_PVGAMCTRL); for (int i = 0; i < 14; i++) writeData8(gp[i]);
      writeCmd(ST_NVGAMCTRL); for (int i = 0; i < 14; i++) writeData8(gn[i]);
    }
    applyOrientation();
    clearControllerRam();                                      // вся память 240x320 — в чёрное, «каши» на краях не будет
    writeCmd(TFT_INVERT ? ST_INVON : ST_INVOFF);
    writeCmd(ST_DISPON);  busEnd(); delay(100);

    ready = true;
    fillScreen(0);
    display();                          // сначала чёрный кадр, затем включаем подсветку — без «мусора» на старте
    blkWrite(backlight);
    return true;
  }

  // ------------------------------------------------------------------ вывод кадра
  // Отправляются ТОЛЬКО изменившиеся строки (сравнение с «теневой» копией прошлого кадра в PSRAM), подряд идущие
  // строки склеиваются в блоки до DISP_CHUNK_ROWS строк — меньше SPI-транзакций и меньше байт на кадр. Раз в секунду,
  // после включения панели и при первом кадре уходит ПОЛНЫЙ кадр, поэтому помехи на шине сами «лечатся».
  // Шину отдаём между блоками (не держим кадр целиком): SD-карта (аудио-задача) не ждёт долго.
  #ifndef DISP_CHUNK_ROWS
  #define DISP_CHUNK_ROWS 12
  #endif
  // Игры двигают объекты ЗА КАДР, поэтому темп кадров держим ~25 мс, иначе всё ускоряется.
  // Приложения, которые считают время сами (3D), снимают лимит: setFrameCap(0).
  void setFrameCap(uint16_t ms) { frameCapMs = ms; }
  void setSpiHz(uint32_t hz) { spiHz = hz; }
  void setDiff(bool on) { diffOn = on; shadowValid = false; }   // false — всегда слать кадр целиком, без копии
  void setIdleHook(void (*f)()) { idleHook = f; }      // вызывается, пока display() ждёт конца кадра (веб-пульт отвечает чаще)
  // готовая строка на всю ширину панели, байты уже переставлены (эмулятор NES)
  void blitRow(int16_t y, const uint16_t* px) { if (y >= 0 && y < H) memcpy(fb + (size_t)y * W, px, (size_t)W * 2); }
  void invalidate() { shadowValid = false; }          // следующий display() отправит весь кадр

  // ---- вывод на ядре 0 (эмулятор NES): пока кадр уходит по SPI, ядро 1 уже считает следующий.
  // Буферы меняются местами, поэтому годится только там, где кадр каждый раз рисуется целиком.
  bool asyncBusy() const { return flushBusy; }
  void waitAsync() { while (flushBusy) delay(1); }
  void presentAsync() {
    if (!ready || flushBusy) return;
    if (!fbBack) fbBack = (uint16_t*)heap_caps_malloc((size_t)W * H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (fbBack && !flushTaskH && xTaskCreatePinnedToCore(flushTask, "lcd", 4096, this, 2, &flushTaskH, 0) != pdPASS) flushTaskH = nullptr;
    if (!fbBack || !flushTaskH) { display(); return; }   // не хватило памяти - выводим по-старому
    uint16_t* t = fb; fb = fbBack; fbBack = t;
    flushBusy = true;
    __sync_synchronize();
    xTaskNotifyGive(flushTaskH);
  }

  void display() {
    if (!ready) return;
    if (frameCapMs) {
      while ((uint32_t)(millis() - lastFrameMs) < frameCapMs) { if (idleHook) idleHook(); else delay(1); }
      lastFrameMs = millis();
    }
    if (vpActive) drawCompatFrame();
    uint32_t now = millis();
    const bool regTime = (now - lastRegRefresh >= 1000);
    refreshRegisters();

    if (!shadow && !shadowTried) {                     // теневая копия: PSRAM
      shadowTried = true;
      shadow = (uint8_t*)heap_caps_malloc((size_t)W * H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    const uint8_t* src = (const uint8_t*)fb;
    const size_t rowBytes = (size_t)W * 2;
    const bool full = !diffOn || !shadow || !shadowValid || regTime;

    if (full) {
      for (int16_t y = 0; y < H; y += DISP_CHUNK_ROWS) {
        int16_t n = (H - y < DISP_CHUNK_ROWS) ? (H - y) : DISP_CHUNK_ROWS;
        busBegin();
        setAddrWindow(0, y, W - 1, y + n - 1);
        SPI.writeBytes(src + (size_t)y * rowBytes, (uint32_t)(rowBytes * n));
        busEnd();
        if (idleHook && (y & 63) == 0) idleHook();
      }
      if (shadow && diffOn) { memcpy(shadow, src, (size_t)W * H * 2); shadowValid = true; }
      return;
    }

    int16_t y = 0;
    while (y < H) {
      if (memcmp(src + (size_t)y * rowBytes, shadow + (size_t)y * rowBytes, rowBytes) == 0) { y++; continue; }
      int16_t y0 = y, n = 1;
      y++;
      // склеиваем изменившиеся строки; одиночную неизменённую строку между ними проще отправить, чем делать новое окно
      while (y < H && n < DISP_CHUNK_ROWS) {
        bool diff = memcmp(src + (size_t)y * rowBytes, shadow + (size_t)y * rowBytes, rowBytes) != 0;
        if (!diff) {
          bool nextDiff = (y + 1 < H) && memcmp(src + (size_t)(y + 1) * rowBytes, shadow + (size_t)(y + 1) * rowBytes, rowBytes) != 0;
          if (!nextDiff) break;
        }
        n++; y++;
      }
      busBegin();
      setAddrWindow(0, y0, W - 1, y0 + n - 1);
      SPI.writeBytes(src + (size_t)y0 * rowBytes, (uint32_t)(rowBytes * n));
      busEnd();
      memcpy(shadow + (size_t)y0 * rowBytes, src + (size_t)y0 * rowBytes, rowBytes * n);
    }
  }

  // Раз в секунду заново посылаем в контроллер ориентацию, формат пикселя и инверсию: если помеха на шине исказила
  // состояние контроллера, картинка восстановится сама.
  void refreshRegisters() {
    uint32_t now = millis();
    if (now - lastRegRefresh < 1000) return;
    lastRegRefresh = now;
    busBegin();
    applyOrientation();
    writeCmd(ST_COLMOD); writeData8(0x55);
    writeCmd(((TFT_INVERT ? 1 : 0) ^ (userInvert ? 1 : 0)) ? ST_INVON : ST_INVOFF);
    writeCmd(ST_DISPON);
    busEnd();
  }

  void clearDisplay() {                      // «чёрный» с учётом темы (в тёмной теме — её фон)
    uint16_t v = swap16(mm(0x0000));
    size_t n = (size_t)W * H;
    for (size_t i = 0; i < n; i++) fb[i] = v;
  }

  // ------------------------------------------------------------------ управление панелью
  void setBacklight(uint8_t duty) { backlight = duty; if (panelOn) blkWrite(duty); }
  uint8_t getBacklight() const { return backlight; }

  void setPanelPower(bool on) {      // экран гаснет полностью (подсветка + контроллер)
    if (!ready) return;
    panelOn = on;
    if (!on) {
      blkWrite(0);
      busBegin(); writeCmd(ST_DISPOFF); writeCmd(ST_SLPIN); busEnd();
    } else {
      busBegin(); writeCmd(ST_SLPOUT); busEnd(); delay(120);
      busBegin(); writeCmd(ST_DISPON); busEnd();
      shadowValid = false;                 // RAM контроллера после сна могла потеряться — шлём кадр целиком
      blkWrite(backlight);
    }
  }
  bool isPanelOn() const { return panelOn; }

  void invertDisplay(bool i) override {   // true — «негатив» относительно штатного вида
    userInvert = i;
    if (!ready) return;
    busBegin();
    writeCmd(((TFT_INVERT ? 1 : 0) ^ (i ? 1 : 0)) ? ST_INVON : ST_INVOFF);
    busEnd();
  }

  // Вызов setRotation(2) означал «перевернуть на 180°» — переворачиваем саму панель, холст не трогаем.
  void setRotation(uint8_t r) override {
    flip180 = (r & 2) != 0;
    shadowValid = false;
    if (!ready) return;
    busBegin(); applyOrientation(); busEnd();
  }

  // Буфер кадра и так лежит в PSRAM (внутреннюю ОЗУ он не занимает) — для совместимости с прежним кодом.
  bool fbInPsram() const { return fbPsram; }
  bool fbToPsram() { return fbPsram || fb != nullptr; }
  bool fbToInternal() { return true; }
  uint8_t* getBuffer() { return (uint8_t*)fb; }       // RGB565, старший байт первым (для Web Remote)
  uint16_t getPixel(int16_t x, int16_t y) const {
    if (x < 0 || y < 0 || x >= W || y >= H) return 0;
    uint16_t v = fb[y * W + x];
    return (uint16_t)((v << 8) | (v >> 8));
  }

  void resetViewport() {
    vpActive = false; ox = 0; oy = 0;
    cx0 = bx0 = 0; cy0 = by0 = 0; cx1 = bx1 = W; cy1 = by1 = H;
  }
  // Временная прямоугольная обрезка в логических координатах (бегущая строка, прокручиваемые списки).
  void setClipRect(int16_t x, int16_t y, int16_t w, int16_t h) {
    int16_t a0 = x + ox, b0 = y + oy, a1 = a0 + w, b1 = b0 + h;
    cx0 = a0 > bx0 ? a0 : bx0;  cy0 = b0 > by0 ? b0 : by0;
    cx1 = a1 < bx1 ? a1 : bx1;  cy1 = b1 < by1 ? b1 : by1;
  }
  void clearClipRect() { cx0 = bx0; cy0 = by0; cx1 = bx1; cy1 = by1; }
  bool inViewport() const { return vpActive; }
  int16_t vpWidth() const { return vpW; }
  int16_t vpHeight() const { return vpH; }
  bool inLegacy() const { return vpActive; }
  int16_t panelW() const { return W; }
  int16_t panelH() const { return H; }


  // Цветной кадр RGB565 (старший байт первым, w*h*2 байт) прямо в буфер экрана, 1:1, без карты монохрома.
  // (x, y) — левый верхний угол в пикселях панели (0..319, 0..169); всё, что вне панели, обрезается.
  void blitRGB565BE(const uint8_t* src, int16_t w, int16_t h, int16_t x, int16_t y) {
    if (!src || !fb) return;
    for (int16_t j = 0; j < h; j++) {
      int16_t yy = y + j;
      if (yy < 0 || yy >= H) continue;
      int16_t i0 = 0, i1 = w;
      if (x < 0) i0 = -x;
      if (x + i1 > W) i1 = W - x;
      if (i1 <= i0) continue;
      memcpy(fb + yy * W + x + i0, src + ((size_t)j * w + i0) * 2, (size_t)(i1 - i0) * 2);
    }
  }

  // ---- «мировой масштаб» для ретро-игр с тайловой графикой (Apple Dash, Mario, Pacman) ----
  // Игра рисует в своей сетке (например 160x80 или 128x64), а драйвер превращает КАЖДЫЙ вызов рисования в вызов в физических
  // пикселях панели с коэффициентом wn/wd (2/1 для 160x80, 5/2 для 128x64): прямоугольники и пиксели ложатся встык без щелей,
  // а линии, круги, треугольники и скруглённые рамки растеризуются сразу в 320x170 (гладкие, без «лесенки»).
  // Готовый кадр не растягивается. (px, py) — сдвиг в физических пикселях (игра стоит по центру панели).
  void setWorldScale(int num, int den = 1, int px = 0, int py = 0) {
    wn = num < 1 ? 1 : num; wd = den < 1 ? 1 : den; wox = px; woy = py;
    wyn = wn; wyd = wd;
    ws = (wn == wd) ? 1 : 2;                                     // 1 — режим выключен
  }
  int  worldScale() const { return ws == 1 ? 1 : (wn + wd - 1) / wd; }

  void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t c) override {
    if (ws == 1) { Adafruit_GFX::drawLine(x0, y0, x1, y1, c); return; }
    const int t = thick();
    const int ax = wx(x0) + t / 2, ay = wy(y0) + t / 2, bx = wx(x1) + t / 2, by = wy(y1) + t / 2;
    const bool horiz = abs(bx - ax) >= abs(by - ay);
    ws = 1;
    for (int k = 0; k < t; k++) {                  // толщина линии = масштаб
      const int o = k - t / 2;
      if (horiz) Adafruit_GFX::drawLine(ax, ay + o, bx, by + o, c); else Adafruit_GFX::drawLine(ax + o, ay, bx + o, by, c);
    }
    ws = 2;
  }
  void drawCircle(int16_t x, int16_t y, int16_t r, uint16_t c) {
    if (ws == 1) { Adafruit_GFX::drawCircle(x, y, r, c); return; }
    const int t = thick(); ws = 1;
    for (int k = 0; k < t; k++) Adafruit_GFX::drawCircle(wx(x) + t / 2, wy(y) + t / 2, (r * wn) / wd + t / 2 - k, c);
    ws = 2;
  }
  void fillCircle(int16_t x, int16_t y, int16_t r, uint16_t c) {
    if (ws == 1) { Adafruit_GFX::fillCircle(x, y, r, c); return; }
    const int t = thick(); ws = 1;
    Adafruit_GFX::fillCircle(wx(x) + t / 2, wy(y) + t / 2, (r * wn) / wd + t / 2, c);
    ws = 2;
  }
  void fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t c) {
    if (ws == 1) { Adafruit_GFX::fillTriangle(x0, y0, x1, y1, x2, y2, c); return; }
    const int h = thick() / 2; ws = 1;
    Adafruit_GFX::fillTriangle(wx(x0) + h, wy(y0) + h, wx(x1) + h, wy(y1) + h, wx(x2) + h, wy(y2) + h, c);
    ws = 2;
  }
  void drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t c) {
    drawLine(x0, y0, x1, y1, c); drawLine(x1, y1, x2, y2, c); drawLine(x2, y2, x0, y0, c);
  }
  void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t c) {
    if (ws == 1) { Adafruit_GFX::fillRoundRect(x, y, w, h, r, c); return; }
    ws = 1;
    Adafruit_GFX::fillRoundRect(wx(x), wy(y), wx(x + w) - wx(x), wy(y + h) - wy(y), (r * wn) / wd, c);
    ws = 2;
  }
  void drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t c) {
    if (ws == 1) { Adafruit_GFX::drawRoundRect(x, y, w, h, r, c); return; }
    const int t = thick(); ws = 1;
    const int px = wx(x), py = wy(y), pw = wx(x + w) - px, ph = wy(y + h) - py;
    for (int k = 0; k < t; k++) Adafruit_GFX::drawRoundRect(px + k, py + k, pw - 2 * k, ph - 2 * k, (r * wn) / wd - k, c);
    ws = 2;
  }


  // ------------------------------------------------------------------ примитивы Adafruit_GFX
  void drawPixel(int16_t x, int16_t y, uint16_t c) override {
    if (ws != 1) { ws = 1; fillRect(wx(x), wy(y), wx(x + 1) - wx(x), wy(y + 1) - wy(y), c); ws = 2; return; }
    x += ox; y += oy;
    if (x < cx0 || x >= cx1 || y < cy0 || y >= cy1) return;
    fb[y * W + x] = swap16(mm(c));
  }

  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t c) override {
    if (ws != 1) { ws = 1; fillRect(wx(x), wy(y), wx(x + w) - wx(x), wy(y + 1) - wy(y), c); ws = 2; return; }
    if (w <= 0) return;
    x += ox; y += oy;
    if (y < cy0 || y >= cy1) return;
    int16_t x2 = x + w;
    if (x < cx0) x = cx0;
    if (x2 > cx1) x2 = cx1;
    if (x2 <= x) return;
    uint16_t v = swap16(mm(c));
    uint16_t* p = fb + y * W + x;
    for (int16_t i = x; i < x2; i++) *p++ = v;
  }

  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t c) override {
    if (ws != 1) { ws = 1; fillRect(wx(x), wy(y), wx(x + 1) - wx(x), wy(y + h) - wy(y), c); ws = 2; return; }
    if (h <= 0) return;
    x += ox; y += oy;
    if (x < cx0 || x >= cx1) return;
    int16_t y2 = y + h;
    if (y < cy0) y = cy0;
    if (y2 > cy1) y2 = cy1;
    if (y2 <= y) return;
    uint16_t v = swap16(mm(c));
    uint16_t* p = fb + y * W + x;
    for (int16_t j = y; j < y2; j++) { *p = v; p += W; }
  }

  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) override {
    if (ws != 1) { ws = 1; fillRect(wx(x), wy(y), wx(x + w) - wx(x), wy(y + h) - wy(y), c); ws = 2; return; }
    if (w <= 0 || h <= 0) return;
    x += ox; y += oy;
    int16_t x2 = x + w, y2 = y + h;
    if (x < cx0) x = cx0;
    if (y < cy0) y = cy0;
    if (x2 > cx1) x2 = cx1;
    if (y2 > cy1) y2 = cy1;
    if (x2 <= x || y2 <= y) return;
    uint16_t v = swap16(mm(c));
    for (int16_t j = y; j < y2; j++) {
      uint16_t* p = fb + j * W + x;
      for (int16_t i = x; i < x2; i++) *p++ = v;
    }
  }

  // Заливает ВСЮ панель (в режиме окна — и поля вокруг окна).
  void fillScreen(uint16_t c) override {
    uint16_t v = swap16(mm(c));
    size_t n = (size_t)W * H;
    for (size_t i = 0; i < n; i++) fb[i] = v;
  }

  // Прямая запись без учёта окна (для рамки и плашек, рисуемых поверх всего экрана)
  void rawFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) {
    int16_t sx = ox, sy = oy, a0 = cx0, b0 = cy0, a1 = cx1, b1 = cy1;
    ox = 0; oy = 0; cx0 = 0; cy0 = 0; cx1 = W; cy1 = H;
    fillRect(x, y, w, h, c);
    ox = sx; oy = sy; cx0 = a0; cy0 = b0; cx1 = a1; cy1 = b1;
  }
  void rawDrawPixel(int16_t x, int16_t y, uint16_t c) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    fb[y * W + x] = swap16(c);
  }

  uint16_t compatFrameColor = 0x07FF;     // цвет рамки вокруг окна

  // «Карта монохрома»: экраны, рисующие только WHITE и BLACK, подгоняются под тему: чистый белый превращается
  // в forWhite, чистый чёрный — в forBlack (остальные цвета не трогаем).
  void setMonoMap(bool on, uint16_t forWhite, uint16_t forBlack) { monoOn = on; monoW = forWhite; monoB = forBlack; }

 protected:
  uint16_t* fbBack = nullptr;
  TaskHandle_t flushTaskH = nullptr;
  volatile bool flushBusy = false;
  static void flushTask(void* p) {
    StCanvas* c = (StCanvas*)p;
    for (;;) {
      ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
      for (int16_t y = 0; y < c->H; y += DISP_CHUNK_ROWS) {
        const int16_t n = (c->H - y < DISP_CHUNK_ROWS) ? (c->H - y) : DISP_CHUNK_ROWS;
        c->busBegin();
        c->setAddrWindow(0, y, c->W - 1, y + n - 1);
        SPI.writeBytes((const uint8_t*)(c->fbBack + (size_t)y * c->W), (uint32_t)c->W * 2 * n);
        c->busEnd();
      }
      __sync_synchronize();
      c->flushBusy = false;
    }
  }

  static inline uint16_t swap16(uint16_t c) { return (uint16_t)((c << 8) | (c >> 8)); }
  inline uint16_t mm(uint16_t c) const { if (!monoOn) return c; return c == 0xFFFF ? monoW : (c == 0x0000 ? monoB : c); }
  bool monoOn = false; uint16_t monoW = 0xFFFF, monoB = 0x0000;

  void drawCompatFrame() {
    int16_t x0 = ox - 2, y0 = oy - 2, x1 = ox + vpW + 1, y1 = oy + vpH + 1;
    for (int16_t x = x0; x <= x1; x++) { rawDrawPixel(x, y0, compatFrameColor); rawDrawPixel(x, y1, compatFrameColor); }
    for (int16_t y = y0; y <= y1; y++) { rawDrawPixel(x0, y, compatFrameColor); rawDrawPixel(x1, y, compatFrameColor); }
  }

  // ---- шина ----
  void busBegin() {
    SPI.beginTransaction(SPISettings(spiHz, MSBFIRST, SPI_MODE0));
    digitalWrite(PIN_TFT_CS, LOW);
  }
  void busEnd() {
    digitalWrite(PIN_TFT_CS, HIGH);
    SPI.endTransaction();
  }
  void writeCmd(uint8_t c) {
    digitalWrite(PIN_TFT_DC, LOW);
    SPI.transfer(c);
    digitalWrite(PIN_TFT_DC, HIGH);
  }
  void writeData8(uint8_t d) { SPI.transfer(d); }

  void setAddrWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    uint8_t p[4];
    int16_t a = x0 + xoff, b = x1 + xoff;
    p[0] = a >> 8; p[1] = a & 0xFF; p[2] = b >> 8; p[3] = b & 0xFF;
    writeCmd(ST_CASET); SPI.writeBytes(p, 4);
    a = y0 + yoff; b = y1 + yoff;
    p[0] = a >> 8; p[1] = a & 0xFF; p[2] = b >> 8; p[3] = b & 0xFF;
    writeCmd(ST_RASET); SPI.writeBytes(p, 4);
    writeCmd(ST_RAMWR);                                   // после команды DC = HIGH, дальше идут пиксели
  }

  // Ландшафт ST7789: поворот 1 = MX+MV (0x60), поворот 3 = MY+MV (0xA0). flip180 меняет их местами.
  void applyOrientation() {
    bool r3 = (TFT_ROTATION == 3);
    if (flip180) r3 = !r3;
    uint8_t m = r3 ? (0x80 | 0x20) : (0x40 | 0x20);
    if (TFT_BGR) m |= 0x08;
    writeCmd(ST_MADCTL); writeData8(m);
    xoff = r3 ? TFT_R3_X_OFFSET : TFT_R1_X_OFFSET;
    yoff = r3 ? TFT_R3_Y_OFFSET : TFT_R1_Y_OFFSET;
  }

  // Заливает чёрным ВСЮ память контроллера (240 x 320): всё, что вне окна 320x170, остаётся чёрным.
  void clearControllerRam() {
    static const uint8_t zero[640] = {0};
    uint8_t p[4] = {0, 0, 0x01, 0x3F};                     // столбцы 0..319
    writeCmd(ST_CASET); SPI.writeBytes(p, 4);
    p[2] = 0; p[3] = 239;                                  // строки 0..239
    writeCmd(ST_RASET); SPI.writeBytes(p, 4);
    writeCmd(ST_RAMWR);
    for (int i = 0; i < 240; i++) SPI.writeBytes(zero, sizeof(zero));
  }

  uint16_t* fb;
  bool fbPsram = false;
  int16_t W, H;
  int16_t ox = 0, oy = 0, cx0, cy0, cx1, cy1, bx0, by0, bx1, by1, vpW = 0, vpH = 0;
  int ws = 1, wn = 1, wd = 1; int16_t wox = 0, woy = 0; int wyn = 1, wyd = 1;       // мировой масштаб wn/wd (ws == 1 — выключен)
  static inline int fdiv(int a, int b) { int q = a / b; if ((a % b) < 0) q--; return q; }
  inline int wx(int x) const { return wox + fdiv(x * wn, wd); }
  inline int wy(int y) const { return woy + fdiv(y * wyn, wyd); }
  inline int thick() const { int t = wn / wd; return t < 1 ? 1 : t; }
  bool vpActive = false, ready = false, panelOn = true, flip180 = false, userInvert = false;
  uint8_t backlight = 255;
  uint32_t lastRegRefresh = 0;
  uint8_t* shadow = nullptr;                                   // копия последнего отправленного кадра (PSRAM)
  bool shadowValid = false, shadowTried = false, diffOn = true;
  uint16_t frameCapMs = 16;
  uint32_t spiHz = TFT_SPI_HZ;
  void (*idleHook)() = nullptr;
  uint32_t lastFrameMs = 0;
  int16_t xoff = 0, yoff = 0;                                  // текущее смещение окна (зависит от поворота)
};

#endif
