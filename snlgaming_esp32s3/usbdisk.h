#pragma once
// ============================================================================
//  usbdisk.h — режим флешки: компьютер видит SD-карту как USB-диск (USB MSC).
//  Нужны те же настройки, что и для USB-геймпада: USB Mode -> USB-OTG (TinyUSB),
//  USB CDC On Boot -> Disabled. Пока режим включён, прошивка к карте не обращается.
// ============================================================================
static bool udOn = false, udEjected = false;
static const char* udErr = nullptr;
static int  udShown = -1;                  // что уже нарисовано на экране
static bool udExitPending = false;            // BACK нажат во время записи
static volatile uint32_t udWriteAt = 0;

#if SNL_USB_JOYSTICK
#include "USB.h"
#include "USBMSC.h"
static USBMSC udMsc;                         // должен существовать до USB.begin()
extern "C" bool tud_disconnect(void);
extern "C" bool tud_connect(void);

static int32_t udRead(uint32_t lba, uint32_t offset, void* buf, uint32_t size) {
  if (!udOn || offset || size % 512) return -1;
  for (uint32_t i = 0; i < size / 512; i++)
    if (!SD.readRAW((uint8_t*)buf + i * 512, lba + i)) return -1;
  return size;
}
static int32_t udWrite(uint32_t lba, uint32_t offset, uint8_t* buf, uint32_t size) {
  if (!udOn || offset || size % 512) return -1;
  udWriteAt = millis();
  for (uint32_t i = 0; i < size / 512; i++)
    if (!SD.writeRAW(buf + i * 512, lba + i)) return -1;
  return size;
}
static bool udStartStop(uint8_t, bool start, bool eject) {
  if (eject && !start) udEjected = true;     // «Извлечь» на компьютере
  return true;
}

static void usbDiskBoot() {                  // в setup(), ДО USB.begin()
  udMsc.vendorID("SNL");
  udMsc.productID("SD CARD");
  udMsc.productRevision(SNL_FW_NUM);
  udMsc.onRead(udRead);
  udMsc.onWrite(udWrite);
  udMsc.onStartStop(udStartStop);
  udMsc.mediaPresent(false);
  udMsc.begin(0, 512);
}
#endif

static void initUsbDisk() {
  udEjected = udExitPending = false; udErr = nullptr; udWriteAt = 0;
#if SNL_USB_JOYSTICK
  mp3Stop(); radioStop();                    // никто не должен держать файлы открытыми
  snlSdUnmount(true);
  if (!snlSdMount() || SD.sectorSize() != 512) { udErr = "NO SD CARD"; return; }
  udOn = true; snlSdLocked = true;
  udMsc.begin(SD.numSectors(), 512);
  udMsc.mediaPresent(true);
  // переподключаемся к шине: ПК заново опрашивает устройство и сразу видит карту
  tud_disconnect();
  delay(150);
  tud_connect();
  udShown = -1;
#else
  udErr = "NEEDS USB-OTG BUILD";
#endif
}

static void usbDiskExit() {
  if (!udOn) return;
#if SNL_USB_JOYSTICK
  udMsc.mediaPresent(false);
  udOn = false;
  delay(200);                                // дать закончиться текущей операции
#endif
  snlSdLocked = false;
  snlSdUnmount(true);                        // при следующем обращении карта перечитается заново
}

static void runUsbDisk() {
  if (nesPress(PIN_BTN_BACK)) udExitPending = true;
  const bool busy = udWriteAt && millis() - udWriteAt < 1500;
  if (udExitPending && (!udOn || udEjected || !busy)) {      // идёт запись — выйдем сразу после неё
    while (digitalRead(PIN_BTN_BACK) == LOW) { delay(10); feedLoopWDT(); }
    changeState(UTILS_MENU);
    lastButtonPress = millis();              // то же нажатие не должно закрыть и меню
    return;
  }
  // Экран и SD сидят на одной шине SPI: рисуем только при изменениях, иначе ПК долго читает карту
#if SNL_USB_JOYSTICK
  const bool pc = tud_mounted() && !tud_suspended();
#else
  const bool pc = false;
#endif
  const int state = (pc ? 1 : 0) | (busy ? 2 : 0) | (udEjected ? 4 : 0) | (udExitPending ? 8 : 0) | (udErr ? 16 : 0);
  static uint32_t drawnAt = 0;
  if (state == udShown && millis() - drawnAt < 3000) { delay(5); return; }
  udShown = state; drawnAt = millis();
  uiRefreshPalette(); uiClear();
  uiHeader("USB DRIVE", uiP.accent);
  if (udErr)          uiTextC(UI_W / 2, 80, udErr, uiP.bad);
  else if (udEjected) uiTextC(UI_W / 2, 80, "SAFE TO EXIT", uiP.fg);
  else {
    const char* msg = busy ? "WRITING..."
                    : pc   ? (langRU ? "ПК ПОДКЛЮЧЁН" : "PC CONNECTED")
                           : (langRU ? "ПОДКЛЮЧИ К ПК ПО USB" : "CONNECT TO PC VIA USB");
    uiTextC(UI_W / 2, 75, msg, busy ? uiP.warn : uiP.fg);
    if (udExitPending) uiTextC(UI_W / 2, 115, "EXIT AFTER WRITE", uiP.bad);
  }
  uiFooter("BACK");
  display.display();
}
