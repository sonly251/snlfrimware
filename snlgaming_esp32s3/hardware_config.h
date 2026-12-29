#ifndef _snl_hardware_config_h
#define _snl_hardware_config_h
// ============================================================================
//  SNL GAMING — ESP32-S3 N16R8 (16 MB Flash, 8 MB OPI PSRAM), дисплей IPS 1.9" 170x320 (ST7789)
//  hardware_config.h — ЕДИНСТВЕННОЕ место, где задаются GPIO и параметры железа.
//
//  Занятые чипом пины, которые НЕЛЬЗЯ использовать на N16R8:
//    GPIO26..GPIO32  — SPI-flash,   GPIO35..GPIO37 — Octal PSRAM (N16R8),
//    GPIO19/20       — USB D-/D+,   GPIO45/46      — strapping (не используются здесь).
//  Ни один из пинов ниже в этот список не попадает.
// ============================================================================

#include <Arduino.h>

// Версия прошивки — меняется ТОЛЬКО здесь (О устройстве, BIOS, snldo ver/info, USB-диск, веб-рабочий стол).
#define SNL_FW_NUM      "14.0"
#define SNL_FW_VERSION  "v" SNL_FW_NUM

// Метка «где была прошивка» — переживает перезагрузку, видна в BIOS -> Last Reset (после "@").
// 1 netKeepAlive, 2 веб-пульт, 3 DNS, 4 MP3/радио, 5 экран приложения, 6 веб-сервер во время вывода кадра
RTC_NOINIT_ATTR static uint8_t snlStage;
static uint8_t snlPrevStage = 0;

// ---------------------------------------------------------------- Дисплей ST7789 (1.9" IPS, 170x320)
// Общая SPI-шина (FSPI / SPI2) с SD-картой: SCK и MOSI общие, у каждого свой CS.
#define PIN_SPI_SCK      12   // дисплей SCL  + SD CLK
#define PIN_SPI_MOSI     11   // дисплей SDA  + SD MOSI
#define PIN_SPI_MISO     39   // только SD (у дисплея MISO нет)

#define PIN_TFT_CS       13
#define PIN_TFT_DC        9
#define PIN_TFT_RST      10
#define PIN_TFT_BLK      14   // подсветка, ШИМ (активный HIGH)

// ---------------------------------------------------------------- SD-карта (SPI)
#define PIN_SD_CS        40

// ---------------------------------------------------------------- Аудио MAX98357A (I2S)
#define PIN_I2S_LRC       4   // LRCLK / WS
#define PIN_I2S_BCLK      5   // BCLK
#define PIN_I2S_DIN       6   // DIN (данные в усилитель)
#define PIN_AMP_SD       42   // SD усилителя: HIGH = работает, LOW = shutdown
// GAIN усилителя подключён к GND аппаратно (фиксированное усиление) — программно не меняется.

// ---------------------------------------------------------------- Кнопки (второй контакт — GND, внутренняя подтяжка)
#define PIN_BTN_LEFT     15
#define PIN_BTN_RIGHT    16
#define PIN_BTN_UP       17
#define PIN_BTN_DOWN     18
#define PIN_BTN_OK       21
#define PIN_BTN_BACK     47
#define PIN_BTN_BOOT      0   // штатная кнопка BOOT

// Пин пробуждения из deep sleep (только RTC-пины 0..21): кнопка OK.
#define PIN_WAKE         PIN_BTN_OK

// ---------------------------------------------------------------- Встроенный RGB-светодиод (WS2812)
// В вашей сборке светодиод на GPIO48 (на DevKitC-1 v1.1 он на GPIO38). Управляется приложением
// Утилиты -> LED (ledapp.h) и в фоне из loop(). Это адресный светодиод: ему нужен не digitalWrite, а RMT (rgbLedWrite).
#define PIN_RGB_LED      48

// ---------------------------------------------------------------- Веб-пульт
// 1 = веб-пульт стартует сразу при включении (удобно для отладки без экрана): точка доступа SNL_AP_SSID / SNL_AP_PASS (см. ниже),
// страница http://192.168.4.1. Данные для подключения дублируются в Serial каждые 10 с.
// 0 = только вручную (Утилиты -> WEB или команда `snldo web`).
#define WEB_REMOTE_AUTOSTART 0

// Точка доступа веб-пульта. Android/Samsung запоминают пароль под именем сети: если телефон раньше подключался к «SNLGAMING»
// с другим паролем, он молча подставляет старый и пишет «Неправильный пароль» — тогда на телефоне нужно «Забыть сеть» и ввести заново.
// Пароль — не короче 8 символов (требование WPA2).
#define SNL_AP_SSID      "SNLGAMING"
#define SNL_AP_PASS      "12345678"

// ---------------------------------------------------------------- Bluetooth-джойстик
// 0 = на время Joystick Wi-Fi выключается (проверено, работает стабильно), после выхода возвращается сам.
// 1 = пробовать держать Wi-Fi включённым вместе с BLE. ЭКСПЕРИМЕНТАЛЬНО: на вашей сборке не хватает внутренней ОЗУ,
//     устройство перезагружалось при входе в Joystick. Включать только после освобождения ОЗУ.
#define BLE_KEEP_WIFI     0

// Приложение Joystick: 1 = USB-геймпад через родной USB-порт (usbpad.h; нужны Tools -> USB Mode -> «USB-OTG (TinyUSB)»
// и USB CDC On Boot -> «Disabled»), Wi-Fi при этом не выключается. 0 = прежний BLE-геймпад.
#ifndef SNL_USB_JOYSTICK
#define SNL_USB_JOYSTICK  1
#endif

// ---------------------------------------------------------------- Параметры дисплея
// Физическая панель 1.9" IPS 170x320 (ST7789, SPI). Интерфейс работает в ЛАНДШАФТЕ: 320 в ширину, 170 в высоту.
// Ничего не масштабируется: каждый экран рисуется сразу в родном разрешении 320x170.
#define SCREEN_WIDTH    320
#define SCREEN_HEIGHT   170

// Смещения окна в памяти контроллера ST7789 (240x320) для панели 170x320. В портрете окно сдвинуто на 35 строк
// (240-170=70, поровну сверху и снизу), поэтому в ландшафте оба поворота дают X=0, Y=35. Если по краю видна
// «полоска мусора» — подстройте: сверху/слева -> УМЕНЬШИТЬ, снизу/справа -> УВЕЛИЧИТЬ.
#define TFT_R3_X_OFFSET   0
#define TFT_R3_Y_OFFSET  35
#define TFT_R1_X_OFFSET   0
#define TFT_R1_Y_OFFSET  35

// ST7789 IPS почти всегда требует включённую инверсию (без неё цвета «негативные»). Если у вашей панели наоборот — 0.
#define TFT_INVERT        1
// 1 = порядок цветов BGR. У большинства модулей 1.9" ST7789 — RGB (0). Если красный и синий поменялись — переключите.
#define TFT_BGR           0
// Поворот: 1 = штатный ландшафт (разъём слева), 3 = перевёрнутый на 180°
#define TFT_ROTATION      1

// Частота SPI дисплея. ST7789 уверенно держит 40 МГц (кадр 320x170 уходит за ~22 мс); при артефактах — 27/20 МГц.
// Кадр отправляется только изменившимися строками, поэтому реальная нагрузка на шину обычно намного ниже.
#define TFT_SPI_HZ       40000000UL
#define FR_TFT_SPI_HZ    80000000UL   // только Freeride (для 30 FPS); мусор на экране — поставьте 40000000UL
#define DOOM_TFT_SPI_HZ  80000000UL   // только Doom; мусор на экране — поставьте 40000000UL
#define SD_SPI_HZ        20000000UL
#define SD_SPI_HZ_SLOW    4000000UL

// ---------------------------------------------------------------- Подсветка (LEDC)
#define BLK_PWM_FREQ     5000
#define BLK_PWM_BITS        8

// ---------------------------------------------------------------- Аудио
#define AUDIO_I2S_PORT      I2S_NUM_0
#define AUDIO_SAMPLE_RATE   44100      // базовая частота; для MP3 подстраивается под файл
#define AUDIO_BLOCK_FRAMES  256        // кадров за один проход аудио-задачи
#define AUDIO_TASK_CORE       0
#define AUDIO_TASK_PRIO       5
#define AUDIO_TASK_STACK  (20 * 1024)


// ---------------------------------------------------------------- Проверка конфликтов GPIO на этапе компиляции
// 1) ни один пин не назначен дважды; 2) ни один пин не попадает на flash (26..32), octal PSRAM (35..37) и USB (19/20).
// SCK/MOSI общие у дисплея и SD — это одни и те же макросы, поэтому дублей в списке нет.
static constexpr int SNL_PINS[] = {
  PIN_SPI_SCK, PIN_SPI_MOSI, PIN_SPI_MISO, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST, PIN_TFT_BLK, PIN_SD_CS,
  PIN_I2S_LRC, PIN_I2S_BCLK, PIN_I2S_DIN, PIN_AMP_SD,
  PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_OK, PIN_BTN_BACK, PIN_BTN_BOOT,
  PIN_RGB_LED
};
static constexpr int SNL_PIN_COUNT = (int)(sizeof(SNL_PINS) / sizeof(SNL_PINS[0]));
static constexpr bool snlPinsUnique() {
  for (int i = 0; i < SNL_PIN_COUNT; i++)
    for (int j = i + 1; j < SNL_PIN_COUNT; j++)
      if (SNL_PINS[i] == SNL_PINS[j]) return false;
  return true;
}
static constexpr bool snlPinsAllowed() {
  for (int i = 0; i < SNL_PIN_COUNT; i++) {
    int p = SNL_PINS[i];
    if ((p >= 26 && p <= 32) || (p >= 35 && p <= 37) || p == 19 || p == 20 || p < 0 || p > 48) return false;
  }
  return true;
}
static_assert(snlPinsUnique(),  "hardware_config.h: один и тот же GPIO назначен двум функциям");
static_assert(snlPinsAllowed(), "hardware_config.h: GPIO занят flash/PSRAM/USB ESP32-S3 N16R8");
static_assert(PIN_WAKE <= 21,   "PIN_WAKE должен быть RTC-пином (GPIO0..21) для пробуждения из deep sleep");

#endif
