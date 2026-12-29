#ifndef _snl_blepad_h
#define _snl_blepad_h
// ============================================================================
//  blepad.h — собственный BLE-геймпад (HID over GATT) прямо на NimBLE-Arduino 2.x.
//  Заменяет библиотеку BleGamepad. Что это даёт:
//    * нет отдельной задачи на 20 КБ ОЗУ и нет асинхронного старта «вслепую» — begin() синхронный и возвращает код ошибки;
//    * реклама запускается сразу в begin(), а не «когда-нибудь» из чужой задачи;
//    * выгрузка стека — штатная NimBLEDevice::deinit(true), без удаления чужих задач по имени.
//  Интерфейс сохранён (begin/isConnected/press/release/setHat1/BUTTON_x/HAT_x), остальной код не менялся.
//
//  Отчёт HID (Report ID 1, 2 байта): байт 0 — кнопки 1..8 (биты), байт 1 — хет (младшая тетрада: 0 = отпущен,
//  1..8 = Вверх, Вверх-Вправо, Вправо, Вправо-Вниз, Вниз, Вниз-Влево, Влево, Влево-Вверх).
// ============================================================================
#if !SNL_USB_JOYSTICK
#include <NimBLEDevice.h>
#endif

#define BUTTON_1 1
#define BUTTON_2 2
#define HAT_CENTERED   0
#define HAT_UP         1
#define HAT_UP_RIGHT   2
#define HAT_RIGHT      3
#define HAT_DOWN_RIGHT 4
#define HAT_DOWN       5
#define HAT_DOWN_LEFT  6
#define HAT_LEFT       7
#define HAT_UP_LEFT    8

static const uint8_t SNL_HID_REPORT_MAP[] = {
  0x05, 0x01,        // Usage Page (Generic Desktop)
  0x09, 0x05,        // Usage (Game Pad)
  0xA1, 0x01,        // Collection (Application)
  0x85, 0x01,        //   Report ID (1)
  0x05, 0x09,        //   Usage Page (Button)
  0x19, 0x01,        //   Usage Minimum (Button 1)
  0x29, 0x08,        //   Usage Maximum (Button 8)
  0x15, 0x00,        //   Logical Minimum (0)
  0x25, 0x01,        //   Logical Maximum (1)
  0x75, 0x01,        //   Report Size (1)
  0x95, 0x08,        //   Report Count (8)
  0x81, 0x02,        //   Input (Data, Var, Abs)
  0x05, 0x01,        //   Usage Page (Generic Desktop)
  0x09, 0x39,        //   Usage (Hat switch)
  0x15, 0x01,        //   Logical Minimum (1)
  0x25, 0x08,        //   Logical Maximum (8)
  0x75, 0x04,        //   Report Size (4)
  0x95, 0x01,        //   Report Count (1)
  0x81, 0x42,        //   Input (Data, Var, Abs, Null state)
  0x75, 0x04,        //   Report Size (4)
  0x95, 0x01,        //   Report Count (1)
  0x81, 0x03,        //   Input (Const) — выравнивание до байта
  0xC0               // End Collection
};

#if !SNL_USB_JOYSTICK
class SnlPad {
 public:
  // 0 = всё хорошо; иначе код шага, на котором стек не поднялся (показывается на экране Joystick как «BLE E<код>»)
  int lastError = 0;
  uint16_t txOk = 0, txFail = 0;     // диагностика: сколько отчётов реально ушло телефону / не ушло (нет подписки)

  bool begin() {
    lastError = 0;
    inputChr = nullptr;
    buttons = 0; hat = 0; lastSent[0] = 0xFF; lastSent[1] = 0xFF; txOk = txFail = 0;

    if (!NimBLEDevice::init("SNL GAMING")) { lastError = 1; return false; }
    NimBLEDevice::setSecurityAuth(true, false, true);          // bonding + Secure Connections, «Just Works»
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);

    NimBLEServer* srv = NimBLEDevice::createServer();
    if (!srv) { lastError = 2; return false; }

    // --- HID-сервис 0x1812
    NimBLEService* hid = srv->createService((uint16_t)0x1812);
    if (!hid) { lastError = 3; return false; }

    NimBLECharacteristic* c;
    c = hid->createCharacteristic((uint16_t)0x2A4A, NIMBLE_PROPERTY::READ);                   // HID Information
    if (!c) { lastError = 4; return false; }
    { static const uint8_t info[4] = {0x11, 0x01, 0x00, 0x02}; c->setValue(info, sizeof(info)); }

    c = hid->createCharacteristic((uint16_t)0x2A4B, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC);   // Report Map
    if (!c) { lastError = 5; return false; }
    c->setValue(SNL_HID_REPORT_MAP, sizeof(SNL_HID_REPORT_MAP));

    c = hid->createCharacteristic((uint16_t)0x2A4C, NIMBLE_PROPERTY::WRITE_NR);               // HID Control Point
    if (!c) { lastError = 6; return false; }

    c = hid->createCharacteristic((uint16_t)0x2A4E, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE_NR);   // Protocol Mode
    if (!c) { lastError = 7; return false; }
    { static const uint8_t pm = 0x01; c->setValue(&pm, 1); }                                   // Report Protocol

    inputChr = hid->createCharacteristic((uint16_t)0x2A4D,                                     // Input Report
                 NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::NOTIFY);
    if (!inputChr) { lastError = 8; return false; }
    {
      NimBLEDescriptor* d = inputChr->createDescriptor(NimBLEUUID((uint16_t)0x2908),          // Report Reference
                                                       NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC);
      if (!d) { lastError = 9; return false; }
      static const uint8_t rr[2] = {0x01, 0x01};                                               // Report ID 1, тип Input
      d->setValue(rr, sizeof(rr));
      uint8_t zero[2] = {0, 0};
      inputChr->setValue(zero, sizeof(zero));
    }

    // --- Device Information 0x180A
    NimBLEService* dis = srv->createService((uint16_t)0x180A);
    if (!dis) { lastError = 10; return false; }
    c = dis->createCharacteristic((uint16_t)0x2A29, NIMBLE_PROPERTY::READ);                   // Manufacturer
    if (c) c->setValue("SNL Gaming");
    c = dis->createCharacteristic((uint16_t)0x2A50, NIMBLE_PROPERTY::READ);                   // PnP ID
    if (c) { static const uint8_t pnp[7] = {0x02, 0xE5, 0x02, 0xA1, 0x00, 0x10, 0x01}; c->setValue(pnp, sizeof(pnp)); }

    // --- Battery 0x180F
    NimBLEService* bat = srv->createService((uint16_t)0x180F);
    if (!bat) { lastError = 11; return false; }
    c = bat->createCharacteristic((uint16_t)0x2A19, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    if (c) { static const uint8_t lvl = 100; c->setValue(&lvl, 1); }

    srv->start();                                               // NimBLE 2.x: сервисы регистрируются здесь

    // --- Реклама: пакеты задаём сами и запускаем сразу
    if (!startAdvertising()) { lastError = 12; return false; }
    return true;
  }

  // Задаёт пакеты рекламы и включает её. Можно вызывать повторно (после отключения клиента).
  bool startAdvertising() {
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    if (!adv) return false;
    adv->stop();
    NimBLEAdvertisementData ad, sr;
    ad.setFlags(0x06);                                          // LE General Discoverable, BR/EDR не поддерживается
    ad.setAppearance(0x03C4);                                   // Gamepad
    ad.addServiceUUID(NimBLEUUID((uint16_t)0x1812));            // HID
    sr.setName("SNL GAMING");
    adv->setAdvertisementData(ad);
    adv->setScanResponseData(sr);
    return adv->start();
  }

  bool isConnected() const {
    NimBLEServer* s = NimBLEDevice::getServer();
    return s && s->getConnectedCount() > 0;
  }

  void press(int b)   { if (b >= 1 && b <= 8) { buttons |=  (uint8_t)(1u << (b - 1)); send(); } }
  void release(int b) { if (b >= 1 && b <= 8) { buttons &= (uint8_t)~(1u << (b - 1)); send(); } }
  void setHat1(int h) { hat = (uint8_t)(h & 0x0F); send(); }

  // Отпустить всё и сбросить кэш (на новом подключении отчёт отправится заново)
  void resetState() { buttons = 0; hat = 0; lastSent[0] = 0xFF; lastSent[1] = 0xFF; }
  void end() { inputChr = nullptr; }                            // указатели освобождает NimBLEDevice::deinit(true)

 private:
  NimBLECharacteristic* inputChr = nullptr;
  uint8_t buttons = 0, hat = 0;
  uint8_t lastSent[2] = {0xFF, 0xFF};

  void send() {
    if (!inputChr || !isConnected()) return;
    if (lastSent[0] == buttons && lastSent[1] == hat) return;   // шлём только изменения
    uint8_t rep[2] = {buttons, hat};
    inputChr->setValue(rep, sizeof(rep));
    bool ok = inputChr->notify();
    if (ok) { if (txOk < 999) txOk++; } else { if (txFail < 999) txFail++; }
    lastSent[0] = buttons; lastSent[1] = hat;
  }
};
#endif

#endif
