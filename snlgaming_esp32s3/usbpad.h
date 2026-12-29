// ============================================================================
//  usbpad.h — USB-геймпад (HID) через родной USB ESP32-S3 (GPIO19/20, разъём USB «OTG»).
//  Тот же отчёт, что и у BLE-версии (blepad.h): 8 кнопок + хет, Report ID 1, 2 байта — компьютер/телефон/приставка видят
//  обычный «Game Pad». Интерфейс класса совпадает с SnlPad, остальной код Joystick почти не менялся.
//
//  ТРЕБУЕТСЯ настройка сборки Arduino IDE:   Tools -> USB Mode -> «USB-OTG (TinyUSB)»,   USB CDC On Boot -> «Disabled».
//  USB-стек поднимается один раз в setup() (bootUsb) и остаётся до перезагрузки: HID-интерфейс нельзя убрать «на лету».
//  Вне приложения Joystick геймпад просто молчит (нейтральный отчёт). Serial при этом идёт на UART0 (GPIO43/44), а не в USB;
//  чтобы перепрошить по USB, удерживайте BOOT при подключении кабеля (режим загрузчика).
// ============================================================================
#pragma once
#include "blepad.h"     // SNL_HID_REPORT_MAP, BUTTON_x, HAT_x

#if SNL_USB_JOYSTICK
#if !defined(ARDUINO_USB_MODE) || (ARDUINO_USB_MODE != 0)
#error "USB-джойстик: в Arduino IDE выберите Tools -> USB Mode -> USB-OTG (TinyUSB). Либо поставьте SNL_USB_JOYSTICK 0 в hardware_config.h (BLE)."
#endif
#if defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT
#error "USB-джойстик: выберите Tools -> USB CDC On Boot -> Disabled (USB поднимает usbpad.h)."
#endif
#include "USB.h"
#include "USBHID.h"
extern "C" bool tud_mounted(void);
extern "C" bool tud_suspended(void);

class SnlUsbPad : public USBHIDDevice {
 public:
  int lastError = 0;
  uint16_t txOk = 0, txFail = 0;      // диагностика: сколько отчётов ушло хосту / не ушло

  SnlUsbPad() { hid.addDevice(this, sizeof(SNL_HID_REPORT_MAP)); }

  uint16_t _onGetDescriptor(uint8_t* buffer) {
    memcpy(buffer, SNL_HID_REPORT_MAP, sizeof(SNL_HID_REPORT_MAP));
    return sizeof(SNL_HID_REPORT_MAP);
  }

  // Один раз при старте прошивки.
  void bootUsb() {
    if (started) return;
    USB.productName("SNL GAMING");
    USB.manufacturerName("SNL Gaming");
    hid.begin();
    started = USB.begin();
    if (!started) lastError = 1;
  }

  bool begin() { lastError = started ? 0 : 1; resetState(); return started; }
  bool startAdvertising() { return true; }                   // для совместимости с BLE-кодом
  void end() {}

  // На платах без линии VBUS ESP32-S3 не знает, что кабель вынули, и tud_mounted() остаётся true.
  // Зато хост перестаёт слать SOF — шина «замолкает», TinyUSB уходит в suspend. Это и считаем отключением
  // (так же будет и когда компьютер уснул — для геймпада это то же самое).
  bool isConnected() const { return started && tud_mounted() && !tud_suspended(); }

  void press(int b)   { if (b >= 1 && b <= 8) { buttons |=  (uint8_t)(1u << (b - 1)); send(); } }
  void release(int b) { if (b >= 1 && b <= 8) { buttons &= (uint8_t)~(1u << (b - 1)); send(); } }
  void setHat1(int h) { hat = (uint8_t)(h & 0x0F); send(); }
  void resetState()   { buttons = 0; hat = 0; lastSent[0] = 0xFF; lastSent[1] = 0xFF; }

 private:
  USBHID hid;
  bool started = false;
  uint8_t buttons = 0, hat = 0;
  uint8_t lastSent[2] = {0xFF, 0xFF};

  void send() {
    if (!isConnected()) return;
    if (lastSent[0] == buttons && lastSent[1] == hat) return;   // шлём только изменения
    uint8_t rep[2] = {buttons, hat};
    if (hid.SendReport(1, rep, sizeof(rep))) {
      lastSent[0] = buttons; lastSent[1] = hat;
      if (txOk < 999) txOk++;
    } else {
      if (txFail < 999) txFail++;                               // хост занят — повторим со следующим кадром
    }
  }
};
#endif
