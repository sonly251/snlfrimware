#include "hardware_config.h"

// Без PSRAM крупные буферы (звук 64 КБ, радио, картинки) садятся во внутреннюю ОЗУ,
// и Joystick с радио пишут "NO MEM".
#ifndef BOARD_HAS_PSRAM
#error "PSRAM выключена! Arduino IDE: Tools -> PSRAM -> OPI PSRAM"
#endif
#include <Adafruit_GFX.h>
#include <new>
#include "blepad.h"       // собственный BLE-геймпад на NimBLE (вместо библиотеки BleGamepad)
#include "usbpad.h"       // USB-геймпад (HID) на родном USB ESP32-S3 — включается SNL_USB_JOYSTICK в hardware_config.h
#if !SNL_USB_JOYSTICK
#include <NimBLEDevice.h>
#endif
#include <EEPROM.h>
#include "Arduino.h"
#include <WiFi.h>
#include <WebServer.h>
#include <SPI.h>
#include <FS.h>
#include <SD.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <esp_partition.h>
#include <time.h>
#include "driver/rtc_io.h"
#include "esp_sleep.h"
#include "esp_pm.h"
#include "esp_wifi.h"
#include "driver/gpio.h"
#include "audio_engine.h"   // I2S + MAX98357A: звуковые эффекты и музыка
#include "esp_task_wdt.h"
void changeState(int state);
bool pwIsLocked();      // password.h: устройство заблокировано (включён пароль и он ещё не введён)


void initMP3Player();
void runMP3Player();
void loadBrightness();
void initBrightness();
void runBrightnessSettings();
void initIdleSettings();
void initStyleMenu();
void runStyleMenu();
void runIdleSettings();
static void applyBrightnessLevel(uint8_t lvl);
void initFreeride();
void runFreeride();

// Дисплей: IPS 0.96" ST7735S, 160x80 (размеры и все пины — в hardware_config.h)
#include "lang.h"   // перевод интерфейса EN/RU + кириллица (класс LangDisplay)

// ========== ОБЩАЯ СТРУКТУРА КАРУСЕЛИ ДЛЯ ПОДМЕНЮ ==========
struct CarMenu { int index; float offset; float target; unsigned long last; bool anim; };

LangDisplay display(SCREEN_WIDTH, SCREEN_HEIGHT);


// Кнопки: PIN_BTN_* из hardware_config.h. BOOT (GPIO0): короткое нажатие — заставка, удержание — глубокий сон, нажатие будит.

// EEPROM addresses
#define EE_SNAKE 0
#define EE_PONG 1
#define EE_CAR 2
#define EE_DINO 3
#define EE_SHOOTER 4
#define EE_THEME 5
#define EE_FLAPPY 6
#define EE_ARKANOID 7
#define EE_TANKS 8
#define EE_SIGNATURE 9
#define EE_RANDOM_MIN 10
#define EE_RANDOM_MAX 11
#define EE_PET_HUNGER 12
#define EE_PET_MOOD 13  
#define EE_PET_SCORE 14
#define EE_PET_LEVEL 15
#define EE_BOOT_MUSIC 16
#define EE_BOOT_SPEED 17
#define EE_TETRIS_HIGH 18
#define EE_FREERIDE_LO 20
#define EE_FREERIDE_HI 21
#define EE_BRIGHT 22
#define EE_LANG 23         // 0 = English, 1 = Русский (0xFF = ещё не записано)
#define EE_PACMAN_LO 24
#define EE_PACMAN_HI 25
#define EE_TOWER 26
#define EE_MENU_STYLE 38   // 0 = сетка, 1 = карусель, 2 = список, 3 = боковое, 4 = рабочий стол (0xFF = ещё не записано); новый адрес, чтобы у всех включилась сетка
#define EE_CUSTOM_ON 39    // 1 = включена своя тема
#define EE_IDLE 28         // таймаут заставки-часов в шагах по 5 с (0 = выключено, 0xFF = не записано)
#define EE_MP3_VOL 29      // громкость MP3-плеера 0..30
#define EE_SFX_VOL 30      // громкость звуков игр 0..30
#define EE_MP3_MODE 31     // режим плеера: 0 все, 1 один, 2 случайно
#define EE_THEME_HUE 32    // цвет темы 0..15 (0xFF = не записано -> зелёная)
#define EE_THEME_SHADE 33  // оттенок темы 0..5 (0xFF = не записано -> STANDARD)
#define EE_MARIO_LO 34     // рекорд Mario (2 байта; 0xFFFF = не записано)
#define EE_MARIO_HI 35
#define EE_SHOOTER_HI 36   // старший байт рекорда Apple Dash (младший — EE_SHOOTER; 0xFF = не записано)


//settings

//apps

//games


// Иконка GAMES (24x24)
const unsigned char iconGames[] PROGMEM = { 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x81, 0xc0, 0xe0, 0x40, 0x83, 0x7f, 0xb0, 0x40, 0x86, 0x00, 0x18, 0x40, 
 0x8c, 0x80, 0x4c, 0x40, 0x98, 0x80, 0x06, 0x40, 0x93, 0xe1, 0x52, 0x40, 0x90, 0x80, 0x02, 0x40, 
 0x90, 0x80, 0x42, 0x40, 0xb0, 0x00, 0x03, 0x40, 0xb0, 0x1e, 0x03, 0x40, 0xa0, 0x33, 0x01, 0x40, 
 0xa0, 0x61, 0x81, 0x40, 0xa0, 0xc0, 0xc1, 0x40, 0xa1, 0x80, 0x61, 0x40, 0xb3, 0x00, 0x33, 0x40, 
 0x9e, 0x00, 0x1e, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};


// Иконка SETTINGS (24x24)
const unsigned char iconSettings[] PROGMEM = {0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x3f, 0x00, 0x80, 0x80, 0x61, 0x80, 0x40, 
 0x83, 0xe1, 0xf0, 0x40, 0x86, 0x00, 0x18, 0x40, 0x8c, 0x00, 0x0c, 0x40, 0x88, 0x00, 0x04, 0x40, 
 0x88, 0x1e, 0x04, 0x40, 0x98, 0x21, 0x06, 0x40, 0xb0, 0x40, 0x83, 0x40, 0xa0, 0x80, 0x41, 0x40, 
 0xa0, 0x80, 0x41, 0x40, 0xa0, 0x80, 0x41, 0x40, 0xa0, 0x80, 0x41, 0x40, 0xb0, 0x40, 0x83, 0x40, 
 0x98, 0x21, 0x06, 0x40, 0x88, 0x1e, 0x04, 0x40, 0x88, 0x00, 0x04, 0x40, 0x8c, 0x00, 0x0c, 0x40, 
 0x86, 0x00, 0x38, 0x40, 0x83, 0xe1, 0xf0, 0x40, 0x80, 0x61, 0x80, 0x40, 0x40, 0x3f, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};
 

// Иконка APPS (24x24)
const unsigned char iconApps[] PROGMEM = {
   0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x78, 0x80, 0x8f, 0xc0, 0xcc, 0x40, 
 0x98, 0x61, 0x86, 0x40, 0x90, 0x23, 0x03, 0x40, 0x90, 0x22, 0x01, 0x40, 0x90, 0x22, 0x01, 0x40, 
 0x90, 0x23, 0x03, 0x40, 0x98, 0x61, 0x86, 0x40, 0x8f, 0xc0, 0xcc, 0x40, 0x80, 0x00, 0x78, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x8f, 0xc0, 0xfc, 0x40, 
 0x98, 0x61, 0x86, 0x40, 0x90, 0x21, 0x02, 0x40, 0x90, 0x21, 0x02, 0x40, 0x90, 0x21, 0x02, 0x40, 
 0x90, 0x21, 0x02, 0x40, 0x98, 0x61, 0x86, 0x40, 0x8f, 0xc0, 0xfc, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Иконка PET (26x26)
const unsigned char iconPet[] PROGMEM = {
  0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x80, 0x80, 0x40, 
  0x81, 0x41, 0x40, 0x40, 0x81, 0x22, 0x40, 0x40, 0x83, 0x3e, 0x20, 0x40, 0x82, 0x1c, 0x20, 0x40, 
  0x86, 0x00, 0x10, 0x40, 0x84, 0x41, 0x10, 0x40, 0x84, 0xa2, 0x90, 0x40, 0x8c, 0x00, 0x08, 0x40, 
  0x8c, 0x08, 0x08, 0x40, 0x88, 0x36, 0x08, 0x40, 0x88, 0x00, 0x08, 0x40, 0x90, 0x00, 0x04, 0x40, 
  0x90, 0x00, 0x04, 0x40, 0x90, 0x00, 0x04, 0x40, 0x90, 0x22, 0x04, 0x40, 0x91, 0x22, 0x44, 0x40, 
  0x91, 0x22, 0x44, 0x40, 0x89, 0x22, 0x48, 0x40, 0x87, 0x3e, 0x78, 0x40, 0x41, 0xe3, 0xc0, 0x80, 
  0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

 // ========== ИКОНКИ ДЛЯ APPS (26x26) ==========
// Секундомер
const unsigned char iconStopwatch[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x3f, 0x00, 0x80, 0x80, 0x3f, 0x00, 0x40, 
 0x82, 0x12, 0x10, 0x40, 0x85, 0x7f, 0xa8, 0x40, 0x89, 0xc0, 0xe4, 0x40, 0x87, 0x00, 0x38, 0x40, 
 0x86, 0x04, 0x18, 0x40, 0x8c, 0x04, 0x0c, 0x40, 0x88, 0x04, 0x04, 0x40, 0x88, 0x04, 0x04, 0x40, 
 0x98, 0x04, 0x02, 0x40, 0x90, 0x04, 0x02, 0x40, 0x90, 0x07, 0xe2, 0x40, 0x90, 0x00, 0x02, 0x40, 
 0x98, 0x00, 0x02, 0x40, 0x88, 0x00, 0x06, 0x40, 0x88, 0x00, 0x04, 0x40, 0x8c, 0x00, 0x0c, 0x40, 
 0x86, 0x00, 0x18, 0x40, 0x83, 0x00, 0x30, 0x40, 0x81, 0xc0, 0x60, 0x40, 0x40, 0x7f, 0x80, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Фонарик
const unsigned char iconFlashlight[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x41, 0xff, 0xe0, 0x80, 0x80, 0xff, 0xc0, 0x40, 
 0x80, 0x7f, 0x80, 0x40, 0x87, 0xff, 0xf8, 0x40, 0x84, 0x00, 0x08, 0x40, 0x84, 0x00, 0x08, 0x40, 
 0x86, 0x00, 0x18, 0x40, 0x83, 0x00, 0x30, 0x40, 0x81, 0x80, 0x60, 0x40, 0x80, 0x80, 0x40, 0x40, 
 0x80, 0x80, 0x40, 0x40, 0x80, 0x8c, 0x40, 0x40, 0x80, 0x8c, 0x40, 0x40, 0x80, 0x8c, 0x40, 0x40, 
 0x80, 0x80, 0x40, 0x40, 0x80, 0x80, 0x40, 0x40, 0x80, 0x80, 0x40, 0x40, 0x80, 0x80, 0x40, 0x40, 
 0x80, 0x80, 0x40, 0x40, 0x80, 0x80, 0x40, 0x40, 0x80, 0x7f, 0x80, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Кубик Рубика
const unsigned char iconRubik[] PROGMEM = {
 0x00, 0x00, 0x00, 0x00,
 0x0f, 0xff, 0xff, 0xf0,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x0f, 0xff, 0xff, 0xf0,
 0x0f, 0xff, 0xff, 0xf0,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x0f, 0xff, 0xff, 0xf0,
 0x0f, 0xff, 0xff, 0xf0,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x08, 0x18, 0x18, 0x10,
 0x0f, 0xff, 0xff, 0xf0,
 0x00, 0x00, 0x00, 0x00
};

// LED (RGB-светодиод)
const unsigned char iconLed[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x04, 0x01, 0x00, 0x40, 0x04, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x88, 0x1f, 0x02, 0x40, 0x84, 0x71, 0xc4, 0x40, 0x80, 0xc0, 0x60, 0x40, 0x80, 0x80, 0x20, 0x40, 
 0x81, 0x8a, 0x30, 0x40, 0x81, 0x11, 0x10, 0x40, 0x99, 0x1f, 0x13, 0x40, 0x81, 0x0a, 0x10, 0x40, 
 0x81, 0x80, 0x30, 0x40, 0x80, 0x80, 0x20, 0x40, 0x80, 0xc0, 0x60, 0x40, 0x84, 0x71, 0xc4, 0x40, 
 0x80, 0x3f, 0x80, 0x40, 0x80, 0x20, 0x80, 0x40, 0x80, 0x3f, 0x80, 0x40, 0x80, 0x20, 0x80, 0x40, 
 0x80, 0x1f, 0x00, 0x40, 0x80, 0x11, 0x00, 0x40, 0x80, 0x0e, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Калькулятор
const unsigned char iconNotepad[128] PROGMEM = {0};
const unsigned char iconAlarm[128] PROGMEM = {0};
const unsigned char iconWallpaper[128] PROGMEM = {0};
const unsigned char iconCalculator[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x80, 0x00, 0x40, 0x80, 0x80, 0x00, 0x40, 0x83, 0xe1, 0xf0, 0x40, 
 0x80, 0x80, 0x00, 0x40, 0x80, 0x80, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x01, 0xf0, 0x40, 0x80, 0x83, 0xf8, 0x40, 
 0x80, 0x03, 0x18, 0x40, 0x83, 0xe3, 0xf8, 0x40, 0x80, 0x03, 0x18, 0x40, 0x80, 0x83, 0xf8, 0x40, 
 0x80, 0x01, 0xf0, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Генератор случайных чисел
const unsigned char iconRandom[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x0c, 0x00, 0x80, 0xc0, 0x3f, 0x00, 0x40, 
 0x80, 0xff, 0xc0, 0x40, 0x81, 0xc7, 0xe0, 0x40, 0x83, 0xbb, 0xf0, 0x40, 0x8f, 0xfb, 0xfc, 0x40, 
 0x83, 0xfe, 0xf0, 0x40, 0x91, 0xff, 0xc6, 0x40, 0x9c, 0x7f, 0x8e, 0x40, 0x9f, 0x1e, 0x3e, 0x40, 
 0x9d, 0xc0, 0xfe, 0x40, 0x9e, 0xe1, 0xce, 0x40, 0x9f, 0x73, 0xae, 0x40, 0x9f, 0x73, 0xee, 0x40, 
 0x9e, 0x73, 0xde, 0x40, 0x9f, 0xf3, 0xfe, 0x40, 0x86, 0xf3, 0xdc, 0x40, 0x83, 0xf3, 0xf0, 0x40, 
 0x81, 0xf3, 0xe0, 0x40, 0x80, 0x73, 0x80, 0x40, 0x80, 0x33, 0x00, 0x40, 0x40, 0x12, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Command Line
const unsigned char iconCmd[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x8f, 0xff, 0xfc, 0x40, 0x88, 0x01, 0x24, 0x40, 0x88, 0x00, 0x04, 0x40, 
 0x88, 0x08, 0x04, 0x40, 0x89, 0x88, 0x04, 0x40, 0x8a, 0x28, 0x04, 0x40, 0x8a, 0x0c, 0x04, 0x40, 
 0x8a, 0x06, 0x04, 0x40, 0x8a, 0x22, 0x04, 0x40, 0x89, 0x82, 0xf4, 0x40, 0x88, 0x02, 0x04, 0x40,
 0x88, 0x00, 0x04, 0x40, 0x88, 0x00, 0x04, 0x40, 0x88, 0x00, 0x04, 0x40, 0x8f, 0xff, 0xfc, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// SoundPad
const unsigned char iconSoundPad[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x7f, 0x80, 0x40, 0x81, 0xc0, 0xe0, 0x40, 0x83, 0x1e, 0x30, 0x40, 
 0x82, 0x61, 0x90, 0x40, 0x84, 0xc0, 0xc8, 0x40, 0x84, 0x98, 0x48, 0x40, 0x85, 0x9c, 0x68, 0x40, 
 0x87, 0x1e, 0x38, 0x40, 0x85, 0x1f, 0x28, 0x40, 0x87, 0x1e, 0x38, 0x40, 0x81, 0x9c, 0x68, 0x40, 
 0x80, 0x98, 0x48, 0x40, 0x80, 0xc0, 0xd0, 0x40, 0x80, 0x61, 0x90, 0x40, 0x80, 0x1e, 0x30, 0x40, 
 0x80, 0x00, 0xe0, 0x40, 0x80, 0x00, 0xe0, 0x40, 0x80, 0x00, 0xe0, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// MP3 Player
const unsigned char iconMp3[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x83, 0xff, 0xf0, 0x40, 
 0x84, 0x00, 0x08, 0x40, 0x84, 0x1f, 0x88, 0x40, 0x84, 0x20, 0x88, 0x40, 0x84, 0x3f, 0x88, 0x40, 
 0x84, 0x20, 0x88, 0x40, 0x84, 0xe3, 0x88, 0x40, 0x84, 0xa2, 0x88, 0x40, 0x84, 0xe3, 0x88, 0x40, 
 0x84, 0x00, 0x08, 0x40, 0x87, 0xff, 0xf8, 0x40, 0x84, 0x00, 0x08, 0x40, 0x84, 0x0c, 0x08, 0x40, 
 0x84, 0x0c, 0x08, 0x40, 0x85, 0xbf, 0x68, 0x40, 0x85, 0xbf, 0x68, 0x40, 0x84, 0x0c, 0x08, 0x40, 
 0x84, 0x0c, 0x08, 0x40, 0x84, 0x00, 0x08, 0x40, 0x83, 0xff, 0xf0, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// ========== ИКОНКИ ДЛЯ GAMES (26x26) ==========
// Змейка
const unsigned char iconSnake[] PROGMEM = {
	0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x0f, 0xe0, 0x80, 0x80, 0x30, 0x10, 0x40, 
	0x80, 0xc0, 0x08, 0x40, 0x81, 0x00, 0x48, 0x40, 0x81, 0x01, 0x08, 0x40, 0x82, 0x0e, 0xf4, 0x40, 
	0x82, 0x10, 0x0e, 0x40, 0x82, 0x0f, 0x02, 0x40, 0x82, 0x00, 0xe0, 0x40, 0x82, 0x00, 0x10, 0x40, 
	0x82, 0x00, 0x08, 0x40, 0x81, 0x80, 0x04, 0x40, 0x80, 0x7f, 0x04, 0x40, 0x80, 0x00, 0x84, 0x40, 
	0x80, 0x00, 0x84, 0x40, 0x87, 0xe3, 0x04, 0x40, 0x88, 0x1c, 0x08, 0x40, 0x88, 0x00, 0x08, 0x40, 
	0x88, 0x00, 0x10, 0x40, 0x87, 0x80, 0xe0, 0x40, 0x80, 0x7f, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
	0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Понг
const unsigned char iconPong[] PROGMEM = {
  0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x4e, 0x03, 0x00, 0x80, 0x9f, 0x0c, 0xe0, 0x40, 
	0x9f, 0x10, 0x10, 0x40, 0x9f, 0x20, 0x08, 0x40, 0x8e, 0x20, 0x04, 0x40, 0x80, 0x40, 0x04, 0x40, 
	0x80, 0x40, 0x02, 0x40, 0x80, 0x40, 0x02, 0x40, 0x80, 0x80, 0x02, 0x40, 0x80, 0x80, 0x02, 0x40, 
	0x80, 0xc0, 0x02, 0x40, 0x80, 0x20, 0x04, 0x40, 0x81, 0x90, 0x04, 0x40, 0x81, 0x50, 0x08, 0x40, 
	0x82, 0x48, 0x08, 0x40, 0x82, 0x24, 0x30, 0x40, 0x82, 0x37, 0xc0, 0x40, 0x83, 0xc0, 0x00, 0x40, 
	0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
	0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Гонки
const unsigned char iconRacer[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x40, 0x00, 0x00, 0x80,
 0x40, 0x00, 0x19, 0x80, 0x40, 0x00, 0xe6, 0x80, 0x40, 0x03, 0x0f, 0x80, 0x40, 0x04, 0x1b, 0x80,
 0x40, 0x18, 0x3e, 0x80, 0x40, 0x30, 0x3c, 0x80, 0x40, 0x60, 0x18, 0x80, 0x40, 0xc0, 0x00, 0x80,
 0x40, 0x80, 0xc0, 0x80, 0x41, 0x01, 0xe0, 0x80, 0x42, 0x01, 0x40, 0x80, 0x42, 0x03, 0xc0, 0x80,
 0x44, 0xf3, 0xc3, 0x80, 0x44, 0xf7, 0x8c, 0x80, 0x44, 0xa1, 0x90, 0x80, 0x48, 0xe0, 0x20, 0x80,
 0x48, 0xe0, 0x40, 0x80, 0x48, 0xe0, 0x40, 0x80, 0x48, 0x00, 0x80, 0x80, 0x48, 0x00, 0x80, 0x80,
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Динозаврик
const unsigned char iconDino[] PROGMEM = {
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7e, 0x00,
  0x00, 0x03, 0xff, 0x00, 0x00, 0x03, 0xff, 0x00,
  0x00, 0x03, 0xbf, 0xc0, 0x00, 0x03, 0xff, 0xc0,
  0x00, 0x07, 0xff, 0xc0, 0x00, 0x07, 0xf8, 0x40,
  0x00, 0x07, 0xff, 0xc0, 0x01, 0xff, 0xff, 0x00,
  0x71, 0xff, 0xf0, 0x00, 0x77, 0xff, 0xf8, 0x00,
  0x7f, 0xff, 0xc0, 0x00, 0x7f, 0xff, 0xc0, 0x00,
  0x7f, 0xff, 0x80, 0x00, 0x3f, 0xff, 0x80, 0x00,
  0x3f, 0xff, 0x80, 0x00, 0x07, 0xff, 0x80, 0x00,
  0x07, 0xff, 0xc0, 0x00, 0x07, 0xff, 0xc0, 0x00,
  0x01, 0xff, 0xc0, 0x00, 0x00, 0xe1, 0xc0, 0x00,
  0x01, 0xf9, 0xf8, 0x00, 0x01, 0xf9, 0xf8, 0x00,
  0x01, 0xf8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

// Apple Dash: иконка 26x26 (пользовательский битмап)
const unsigned char iconPlatformer[] PROGMEM = {
  0x1f, 0xff, 0xfe, 0x00,
  0x20, 0x00, 0x01, 0x00,
  0x40, 0x00, 0x00, 0x80,
  0x80, 0x00, 0x00, 0x40,
  0x80, 0x00, 0x00, 0x40,
  0x80, 0x66, 0x00, 0x40,
  0x80, 0x96, 0x00, 0x40,
  0x80, 0x48, 0x00, 0x40,
  0x80, 0x3b, 0x00, 0x40,
  0x80, 0x44, 0x80, 0x40,
  0x80, 0x80, 0xc0, 0x40,
  0x9d, 0x0a, 0x4e, 0x40,
  0x81, 0x0a, 0x5b, 0x40,
  0xb9, 0x00, 0x51, 0x40,
  0x80, 0x80, 0x9b, 0x40,
  0x9c, 0x41, 0x0e, 0x40,
  0x81, 0xbe, 0x00, 0x40,
  0x83, 0xf3, 0x30, 0x40,
  0x87, 0x01, 0xf0, 0x40,
  0x86, 0x00, 0xe0, 0x40,
  0x80, 0x00, 0xc0, 0x40,
  0x80, 0x00, 0x00, 0x40,
  0x80, 0x00, 0x00, 0x40,
  0x40, 0x00, 0x00, 0x80,
  0x20, 0x00, 0x01, 0x00,
  0x1f, 0xff, 0xfe, 0x00
};

// Flappy Bird
const unsigned char iconFlappy[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x1f, 0x80, 0x40, 0x80, 0x63, 0xc0, 0x40, 0x80, 0x87, 0xe0, 0x40, 0x83, 0xc7, 0xb0, 0x40, 
 0x87, 0xe7, 0xb0, 0x40, 0x85, 0xb3, 0xf0, 0x40, 0x86, 0x31, 0xf8, 0x40, 0x83, 0xe1, 0x04, 0x40,
 0x81, 0xc1, 0xfc, 0x40, 0x81, 0x01, 0x08, 0x40, 0x80, 0xc3, 0xf0, 0x40, 0x80, 0x3f, 0xc0, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Arkanoid
const unsigned char iconArkanoid[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x41, 0xdd, 0xdc, 0x80, 0x81, 0xdd, 0xdc, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x87, 0x77, 0x70, 0x40, 0x87, 0x77, 0x70, 0x40, 0x80, 0x00, 0x00, 0x40, 
 0x81, 0xdd, 0xc0, 0x40, 0x81, 0xdd, 0xc0, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0xee, 0x00, 0x40, 
 0x80, 0xee, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x60, 0x40, 0x80, 0x00, 0xf0, 0x40, 
 0x80, 0x00, 0xf0, 0x40, 0x80, 0x00, 0x60, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x1f, 0xf8, 0x40, 0x80, 0x1f, 0xf8, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Танки
const unsigned char iconTanks[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x0c, 0x00, 0x80, 0x80, 0x0c, 0x00, 0x40, 
 0x80, 0x0c, 0x00, 0x40, 0x80, 0x0c, 0x00, 0x40, 0x8e, 0x0c, 0x1c, 0x40, 0x8a, 0x7f, 0x94, 0x40, 
 0x8a, 0x80, 0x54, 0x40, 0x8b, 0x9e, 0x74, 0x40, 0x8b, 0xa1, 0x74, 0x40, 0x8b, 0xa1, 0x74, 0x40, 
 0x8b, 0xa1, 0x74, 0x40, 0x8b, 0xa1, 0x74, 0x40, 0x8b, 0xa1, 0x74, 0x40, 0x8b, 0x9e, 0x74, 0x40, 
 0x8a, 0x80, 0x54, 0x40, 0x8a, 0x80, 0x54, 0x40, 0x8a, 0x7f, 0x94, 0x40, 0x8e, 0x00, 0x1c, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// ========== ИКОНКИ ДЛЯ SETTINGS (26x26) ==========
// Рекорды
const unsigned char iconRecords[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0xff, 0xc0, 0x40, 0x80, 0x80, 0x40, 0x40, 0x87, 0x80, 0x78, 0x40, 0x84, 0x80, 0x48, 0x40, 
 0x82, 0x40, 0x98, 0x40, 0x82, 0x40, 0x90, 0x40, 0x83, 0x61, 0xb0, 0x40, 0x81, 0xe1, 0xe0, 0x40, 
 0x80, 0x33, 0x08, 0x40, 0x80, 0x1e, 0x1c, 0x40, 0x84, 0x0c, 0x08, 0x40, 0x8e, 0x0c, 0x00, 0x40, 
 0x9f, 0x0c, 0x00, 0x40, 0x8e, 0x1e, 0x00, 0x40, 0x84, 0x33, 0x00, 0x40, 0x80, 0x61, 0x80, 0x40, 
 0x80, 0x7f, 0x80, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Тема
const unsigned char iconTheme[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x5f, 0xff, 0xfe, 0x80, 0xbf, 0xff, 0xfe, 0x40, 
 0xbf, 0xff, 0xfc, 0x40, 0xbf, 0xff, 0xf8, 0x40, 0xbf, 0xff, 0xf0, 0x40, 0xbf, 0xff, 0xe0, 0x40, 
 0xbf, 0xff, 0xc0, 0x40, 0xbf, 0xc0, 0x00, 0x40, 0xbf, 0x80, 0x80, 0x40, 0xbf, 0x81, 0x80, 0x40, 
 0xbf, 0x83, 0x80, 0x40, 0xbf, 0x87, 0x80, 0x40, 0xbf, 0x8f, 0x80, 0x40, 0xbf, 0x9f, 0x80, 0x40, 
 0xbf, 0xbf, 0x00, 0x40, 0xbf, 0x80, 0x00, 0x40, 0xbf, 0x00, 0x00, 0x40, 0xbe, 0x00, 0x00, 0x40, 
 0xbc, 0x00, 0x00, 0x40, 0xb8, 0x00, 0x00, 0x40, 0xb0, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Код
const unsigned char iconCode[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x02, 0x00, 0x40, 0x80, 0x02, 0x00, 0x40, 0x80, 0x02, 0x00, 0x40, 
 0x81, 0x82, 0x60, 0x40, 0x83, 0x02, 0x30, 0x40, 0x86, 0x06, 0x18, 0x40, 0x8c, 0x04, 0x0c, 0x40, 
 0x98, 0x04, 0x06, 0x40, 0x8c, 0x04, 0x0c, 0x40, 0x86, 0x04, 0x18, 0x40, 0x83, 0x0c, 0x30, 0x40, 
 0x81, 0x88, 0x60, 0x40, 0x80, 0x08, 0x00, 0x40, 0x80, 0x08, 0x00, 0x40, 0x80, 0x08, 0x00, 0x40, 
 0x80, 0x08, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Password (замок)
const unsigned char iconPassword[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x3f, 0x00, 0x40, 0x80, 0x61, 0x80, 0x40, 0x80, 0x61, 0x80, 0x40, 0x80, 0x61, 0x80, 0x40, 
 0x80, 0x61, 0x80, 0x40, 0x80, 0x61, 0x80, 0x40, 0x80, 0x61, 0x80, 0x40, 0x81, 0xff, 0xe0, 0x40, 
 0x81, 0xff, 0xe0, 0x40, 0x81, 0xff, 0xe0, 0x40, 0x81, 0xf3, 0xe0, 0x40, 0x81, 0xf3, 0xe0, 0x40, 
 0x81, 0xf3, 0xe0, 0x40, 0x81, 0xf3, 0xe0, 0x40, 0x81, 0xf3, 0xe0, 0x40, 0x81, 0xff, 0xe0, 0x40, 
 0x81, 0xff, 0xe0, 0x40, 0x81, 0xff, 0xe0, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// About
const unsigned char iconAbout[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x0c, 0x00, 0x40, 0x80, 0x1e, 0x00, 0x40, 0x80, 0x3f, 0x00, 0x40, 0x80, 0x3f, 0x00, 0x40, 
 0x80, 0x1e, 0x00, 0x40, 0x80, 0x0c, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x81, 0xfc, 0x00, 0x40, 
 0x80, 0xfe, 0x00, 0x40, 0x80, 0x3f, 0x00, 0x40, 0x80, 0x3f, 0x00, 0x40, 0x80, 0x3f, 0x00, 0x40, 
 0x80, 0x3f, 0x00, 0x40, 0x80, 0x3f, 0x00, 0x40, 0x80, 0x3f, 0x00, 0x40, 0x80, 0x3f, 0x00, 0x40, 
 0x80, 0x3f, 0x00, 0x40, 0x80, 0x1f, 0xc0, 0x40, 0x80, 0x0f, 0xe0, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Boot Music (включена)
const unsigned char iconBootMusicOn[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x00, 0xf0, 0x40, 0x80, 0x03, 0xf0, 0x40, 0x80, 0x1f, 0xb0, 0x40, 0x80, 0x7e, 0x30, 0x40, 
 0x81, 0xf8, 0xf0, 0x40, 0x81, 0xe3, 0xb0, 0x40, 0x81, 0x8e, 0x30, 0x40, 0x81, 0xf8, 0x30, 0x40, 
 0x81, 0x80, 0x30, 0x40, 0x81, 0x80, 0x30, 0x40, 0x81, 0x80, 0x30, 0x40, 0x81, 0x80, 0x30, 0x40, 
 0x81, 0x80, 0x30, 0x40, 0x81, 0x80, 0x30, 0x40, 0x81, 0x80, 0xf0, 0x40, 0x87, 0x81, 0xf0, 0x40, 
 0x8f, 0x81, 0xe0, 0x40, 0x8f, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Boot Music (выключена)
const unsigned char iconBootMusicOff[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x8c, 0x00, 0xf0, 0x40, 0x86, 0x03, 0xf0, 0x40, 0x83, 0x1f, 0xb0, 0x40, 0x81, 0xfe, 0x30, 0x40, 
 0x81, 0xf8, 0xf0, 0x40, 0x81, 0xe3, 0xb0, 0x40, 0x81, 0xbe, 0x30, 0x40, 0x81, 0xf8, 0x30, 0x40,
 0x81, 0x8c, 0x30, 0x40, 0x81, 0x86, 0x30, 0x40, 0x81, 0x83, 0x30, 0x40, 0x81, 0x81, 0xb0, 0x40, 
 0x81, 0x80, 0xf0, 0x40, 0x81, 0x80, 0x70, 0x40, 0x81, 0x80, 0xf8, 0x40, 0x87, 0x81, 0xfc, 0x40, 
 0x8f, 0x81, 0xe6, 0x40, 0x8f, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Boot Speed
const unsigned char iconBootSpeed[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x7f, 0x80, 0x80, 0x80, 0x80, 0x40, 0x40, 
 0x81, 0x00, 0x20, 0x40, 0x82, 0x00, 0x90, 0x40, 0x82, 0x21, 0x10, 0x40, 0x82, 0x12, 0x10, 0x40, 
 0x82, 0x0c, 0x10, 0x40, 0x82, 0x0c, 0x10, 0x40, 0x82, 0x00, 0x10, 0x40, 0x82, 0x00, 0x10, 0x40, 
 0x82, 0x00, 0x10, 0x40, 0x81, 0x00, 0x20, 0x40, 0x80, 0x80, 0x40, 0x40, 0x80, 0x7f, 0x80, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x8f, 0xff, 0xfc, 0x40, 0x98, 0x03, 0xfe, 0x40, 
 0x8f, 0xff, 0xfc, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};


const unsigned char iconOthers[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x83, 0xfe, 0x00, 0x40, 0x82, 0x05, 0x00, 0x40, 0x82, 0x04, 0x80, 0x40, 0x82, 0x04, 0x40, 0x40, 
 0x82, 0x04, 0x20, 0x40, 0x82, 0x04, 0x10, 0x40, 0x82, 0x07, 0xf0, 0x40, 0x82, 0x00, 0x10, 0x40, 
 0x82, 0x00, 0x10, 0x40, 0x82, 0x0c, 0x10, 0x40, 0x82, 0x12, 0x10, 0x40, 0x82, 0x02, 0x10, 0x40, 
 0x82, 0x04, 0x10, 0x40, 0x82, 0x08, 0x10, 0x40, 0x82, 0x00, 0x10, 0x40, 0x82, 0x08, 0x10, 0x40, 
 0x82, 0x00, 0x10, 0x40, 0x82, 0x00, 0x10, 0x40, 0x83, 0xff, 0xf0, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// 'Без названия146_20260624200659', 26x26px
const unsigned char iconTetris[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x87, 0xff, 0x00, 0x40, 0x84, 0x21, 0x00, 0x40, 0x84, 0x21, 0x00, 0x40, 0x84, 0x21, 0x00, 0x40, 
 0x84, 0x21, 0x00, 0x40, 0x87, 0xff, 0x00, 0x40, 0x84, 0x20, 0x0f, 0xc0, 0x84, 0x20, 0x08, 0x40, 
 0x84, 0x20, 0x08, 0x40, 0x84, 0x20, 0x08, 0x40, 0x87, 0xe0, 0x08, 0x40, 0x80, 0x01, 0xff, 0xc0, 
 0x80, 0x01, 0x08, 0x40, 0x80, 0x01, 0x08, 0x40, 0x80, 0x01, 0x08, 0x40, 0x80, 0x01, 0x08, 0x40, 
 0xff, 0xff, 0xff, 0xc0, 0x84, 0x21, 0x08, 0x40, 0x84, 0x21, 0x08, 0x40, 0x44, 0x21, 0x08, 0x80, 
 0x24, 0x21, 0x09, 0x00, 0x1f, 0xff, 0xfe, 0x00
};


// Game states
#define FLAPPY_BIRD_H 12

// Иконки новых пунктов (26x26)
const unsigned char iconPaint[] PROGMEM = {
0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x0c, 0x00, 0x40, 
 0x80, 0x0c, 0x00, 0x40, 0x80, 0x0c, 0x00, 0x40, 0x80, 0x12, 0x00, 0x40, 0x80, 0x21, 0x00, 0x40, 
 0x80, 0x21, 0x00, 0x40, 0x80, 0x21, 0x00, 0x40, 0x80, 0x40, 0x80, 0x40, 0x80, 0x40, 0x80, 0x40, 
 0x80, 0xff, 0xc0, 0x40, 0x80, 0x80, 0x40, 0x40, 0x80, 0x80, 0x40, 0x40, 0x80, 0xff, 0xc0, 0x40, 
 0x80, 0x80, 0x40, 0x40, 0x80, 0x80, 0x40, 0x40, 0x80, 0x80, 0x40, 0x40, 0x80, 0x80, 0x40, 0x40, 
 0x80, 0x80, 0x40, 0x40, 0x80, 0x80, 0x40, 0x40, 0x80, 0x80, 0x40, 0x40, 0x40, 0x80, 0x40, 0x80, 
 0x20, 0x80, 0x41, 0x00, 0x1f, 0xff, 0xfe, 0x00
};
const unsigned char iconBrightness[] PROGMEM = {
	0x1f, 0xff, 0xff, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x0c, 0x00, 0x80, 0x83, 0x0c, 0x30, 0x40, 
	0x83, 0x8c, 0x70, 0x40, 0x81, 0xcc, 0xe1, 0x40, 0x98, 0x80, 0x47, 0x40, 0x9c, 0x3f, 0x0e, 0x40, 
	0x8e, 0x7f, 0x9c, 0x40, 0x84, 0xff, 0xc8, 0x40, 0x81, 0xff, 0xe0, 0x40, 0x83, 0xff, 0xf0, 0x40, 
	0xbb, 0xff, 0xf7, 0x40, 0xb7, 0xff, 0xfb, 0x40, 0x87, 0xff, 0xf8, 0x40, 0x80, 0x00, 0x00, 0x40, 
	0x9f, 0xff, 0xfe, 0x40, 0xa0, 0x00, 0x71, 0x40, 0xa0, 0x00, 0x71, 0x40, 0xa0, 0x00, 0x71, 0x40, 
	0x9f, 0xff, 0xfe, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
	0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

const unsigned char iconPacman[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x7f, 0x80, 0x40, 
 0x81, 0xff, 0xe0, 0x40, 0x83, 0xff, 0xf0, 0x40, 0x87, 0xfc, 0x78, 0x40, 0x8f, 0xfc, 0x7c, 0x40, 
 0x8f, 0xfc, 0x7c, 0x40, 0x9f, 0xff, 0xf0, 0x40, 0x9f, 0xff, 0x80, 0x40, 0x9f, 0xfc, 0x00, 0x40, 
 0x9f, 0xf8, 0x00, 0x40, 0x9f, 0xf8, 0x00, 0x40, 0x9f, 0xfc, 0x00, 0x40, 0x9f, 0xff, 0x80, 0x40, 
 0x9f, 0xff, 0xf0, 0x40, 0x8f, 0xff, 0xfc, 0x40, 0x8f, 0xff, 0xfc, 0x40, 0x87, 0xff, 0xf8, 0x40, 
 0x83, 0xff, 0xf0, 0x40, 0x81, 0xff, 0xe0, 0x40, 0x80, 0x7f, 0x80, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

const unsigned char iconScreensaver[] PROGMEM = {
	0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x7f, 0x80, 0x40, 
	0x81, 0x80, 0x60, 0x40, 0x82, 0x00, 0x10, 0x40, 0x84, 0x08, 0x08, 0x40, 0x88, 0x08, 0x04, 0x40, 
	0x88, 0x08, 0x04, 0x40, 0x90, 0x08, 0x02, 0x40, 0x90, 0x08, 0x02, 0x40, 0x90, 0x08, 0x02, 0x40, 
	0x90, 0x0c, 0x02, 0x40, 0x80, 0x0c, 0x02, 0x40, 0x90, 0x10, 0x02, 0x40, 0x80, 0x20, 0x02, 0x40, 
	0x90, 0x40, 0x02, 0x40, 0x80, 0x00, 0x04, 0x40, 0x88, 0x00, 0x04, 0x40, 0x80, 0x00, 0x08, 0x40, 
	0x82, 0x00, 0x10, 0x40, 0x80, 0x80, 0x60, 0x40, 0x80, 0x2b, 0x80, 0x40, 0x40, 0x00, 0x00, 0x80, 
	0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

const unsigned char iconMenuStyle[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40,
 0x8f, 0x80, 0x0c, 0x40, 0x88, 0x80, 0x0c, 0x40, 0x88, 0x9f, 0x8c, 0x40, 0x88, 0x80, 0x0c, 0x40,
 0x8f, 0x80, 0x0c, 0x40, 0x80, 0x00, 0x0c, 0x40, 0x8f, 0x80, 0x0c, 0x40, 0x8f, 0x80, 0x0c, 0x40,
 0x8f, 0x9f, 0xcc, 0x40, 0x8f, 0x80, 0x0c, 0x40, 0x8f, 0x80, 0x0c, 0x40, 0x80, 0x00, 0x0c, 0x40,
 0x8f, 0x80, 0x0c, 0x40, 0x88, 0x80, 0x0c, 0x40, 0x88, 0x9f, 0x8c, 0x40, 0x88, 0x80, 0x0c, 0x40,
 0x8f, 0x80, 0x0c, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80,
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Своя тема (палитра)
const unsigned char iconCustomTheme[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40,
 0x80, 0x00, 0x00, 0x40, 0x80, 0x3f, 0x00, 0x40, 0x80, 0xfb, 0xc0, 0x40, 0x81, 0xf1, 0xe0, 0x40,
 0x83, 0xf1, 0xf0, 0x40, 0x87, 0x3b, 0x98, 0x40, 0x86, 0x1f, 0x08, 0x40, 0x87, 0x3f, 0x98, 0x40,
 0x87, 0xff, 0xf8, 0x40, 0x87, 0xff, 0xf8, 0x40, 0x87, 0xbf, 0x88, 0x40, 0x87, 0x1f, 0x00, 0x40,
 0x87, 0x1e, 0x00, 0x40, 0x83, 0xbe, 0x00, 0x40, 0x81, 0xfe, 0x00, 0x40, 0x80, 0xff, 0x00, 0x40,
 0x80, 0x3f, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80,
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00,
};

const unsigned char iconLanguage[] PROGMEM = {
0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x3f, 0x00, 0x40, 
 0x80, 0xed, 0xc0, 0x40, 0x83, 0xcc, 0xf0, 0x40, 0x86, 0x8c, 0x58, 0x40, 0x84, 0x8c, 0x48, 0x40, 
 0x8f, 0xff, 0xfc, 0x40, 0x88, 0x8c, 0x44, 0x40, 0x98, 0x8c, 0x46, 0x40, 0x90, 0x8c, 0x42, 0x40, 
 0x9f, 0xff, 0xfe, 0x40, 0x9f, 0xff, 0xfe, 0x40, 0x90, 0x8c, 0x42, 0x40, 0x98, 0x8c, 0x46, 0x40, 
 0x88, 0x8c, 0x44, 0x40, 0x8f, 0xff, 0xfc, 0x40, 0x84, 0x8c, 0x48, 0x40, 0x86, 0x8c, 0x58, 0x40, 
 0x83, 0xcc, 0xf0, 0x40, 0x80, 0xed, 0xc0, 0x40, 0x80, 0x3f, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

const unsigned char iconFreeride[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0xe0, 0x80, 0x80, 0x00, 0xe0, 0x40, 
 0x80, 0x00, 0xe0, 0x40, 0x80, 0x01, 0x00, 0x40, 0x80, 0x06, 0x80, 0x40, 0x80, 0x18, 0x40, 0x40, 
 0x80, 0x10, 0x20, 0x40, 0x80, 0x3c, 0x10, 0x40, 0x87, 0x73, 0xe0, 0x40, 0x8c, 0xd0, 0xc0, 0x40, 
 0x89, 0xd1, 0x40, 0x40, 0x93, 0x52, 0x60, 0x40, 0x98, 0xfc, 0x78, 0x40, 0x88, 0xd8, 0xe4, 0x40, 
 0xbf, 0x80, 0xb6, 0x40, 0x83, 0x80, 0x92, 0x40, 0x90, 0x78, 0x86, 0x40, 0x82, 0x07, 0xcc, 0x40, 
 0x80, 0x40, 0xf8, 0x40, 0x90, 0x08, 0x1c, 0x40, 0x82, 0x01, 0x03, 0x40, 0x40, 0x40, 0x20, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

const unsigned char iconJoystick[] PROGMEM = {
0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x83, 0x00, 0x30, 0x40, 0x8c, 0xff, 0xcc, 0x40, 0x90, 0x00, 0x02, 0x40, 
 0x96, 0x00, 0x32, 0x40, 0xa6, 0x00, 0x79, 0x40, 0xa1, 0x80, 0x79, 0x40, 0xa1, 0xbf, 0x31, 0x40, 
 0xa0, 0x21, 0x01, 0x40, 0xa0, 0x21, 0x01, 0x40, 0xa0, 0x40, 0x81, 0x40, 0xa0, 0x40, 0x81, 0x40, 
 0xa0, 0x80, 0x41, 0x40, 0xa0, 0x80, 0x41, 0x40, 0xa0, 0x80, 0x41, 0x40, 0x9f, 0x00, 0x3e, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

const unsigned char iconSdGames[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0xff, 0xc0, 0x80, 0x80, 0xff, 0xc0, 0x40,
 0x80, 0x00, 0x00, 0x40, 0x80, 0xff, 0xc0, 0x40, 0x80, 0xff, 0xc0, 0x40, 0x80, 0xff, 0xc0, 0x40,
 0x80, 0x00, 0x00, 0x40, 0x87, 0x00, 0x00, 0x40, 0x87, 0x06, 0x0c, 0x40, 0x9f, 0xcf, 0x1e, 0x40,
 0x9f, 0xdf, 0xbf, 0x40, 0x9f, 0xdf, 0xbf, 0x40, 0x87, 0x0f, 0x1e, 0x40, 0x87, 0x06, 0x0c, 0x40,
 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0xff, 0xc0, 0x40, 0x80, 0x8c, 0x40, 0x40,
 0x80, 0xff, 0xc0, 0x40, 0x80, 0xff, 0xc0, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80,
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00,
};


// Режим флешки
const unsigned char iconUsbDisk[] PROGMEM = {
 0x00, 0x00, 0x00, 0x00, 0x00, 0x7f, 0x80, 0x00, 0x00, 0x7f, 0x80, 0x00, 0x00, 0x4c, 0x80, 0x00,
 0x00, 0x4c, 0x80, 0x00, 0x00, 0x4c, 0x80, 0x00, 0x00, 0x7f, 0x80, 0x00, 0x00, 0x7f, 0x80, 0x00,
 0x00, 0x7f, 0x80, 0x00, 0x03, 0xff, 0xf0, 0x00, 0x03, 0xff, 0xf0, 0x00, 0x03, 0xff, 0xf0, 0x00,
 0x03, 0x80, 0x70, 0x00, 0x03, 0x8c, 0x70, 0x00, 0x03, 0x8c, 0x70, 0x00, 0x03, 0x8c, 0x70, 0x00,
 0x03, 0x8c, 0x70, 0x00, 0x03, 0x8c, 0x70, 0x00, 0x03, 0x8c, 0x70, 0x00, 0x03, 0x8c, 0x70, 0x00,
 0x03, 0x8c, 0x70, 0x00, 0x03, 0x80, 0x70, 0x00, 0x03, 0xff, 0xf0, 0x00, 0x03, 0xff, 0xf0, 0x00,
 0x03, 0xff, 0xf0, 0x00, 0x00, 0x00, 0x00, 0x00,
};

// Интернет-радио
const unsigned char iconRadio[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 
 0x20, 0x00, 0x01, 0x00, 
 0x40, 0x01, 0xc0, 0x80, 
 0x80, 0x02, 0x00, 0x40, 
 0x80, 0x04, 0x00, 0x40, 
 0x80, 0x08, 0x00, 0x40, 
 0x80, 0x10, 0x00, 0x40, 
 0x80, 0x20, 0x00, 0x40, 
 0x80, 0x40, 0x00, 0x40, 
 0x80, 0x80, 0x00, 0x40, 
 0x8f, 0xff, 0xfc, 0x40, 
 0x88, 0x00, 0x04, 0x40, 
 0x88, 0x01, 0x54, 0x40, 
 0x89, 0xf9, 0xf4, 0x40, 
 0x88, 0x00, 0x04, 0x40, 
 0x89, 0xf9, 0xe4, 0x40, 
 0x88, 0x03, 0x1c, 0x40, 
 0x89, 0xfa, 0x0c, 0x40, 
 0x88, 0x02, 0x4c, 0x40, 
 0x89, 0xfa, 0x0c, 0x40, 
 0x88, 0x03, 0x1c, 0x40, 
 0x8f, 0xff, 0xfc, 0x40, 
 0x80, 0x00, 0x00, 0x40, 
 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 
 0x1f, 0xff, 0xfe, 0x00
};

const unsigned char iconTower[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x9f, 0xc0, 0x00, 0x40, 
 0x9f, 0xc0, 0x00, 0x40, 0x9f, 0xc0, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x3f, 0xc0, 0x40, 0x80, 0x3f, 0xc0, 0x40, 0x80, 0x3f, 0xc0, 0x40, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x7f, 0xc0, 0x40, 0x80, 0x7f, 0xc0, 0x40, 0x80, 0x7f, 0xc0, 0x40, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x7f, 0xe0, 0x40, 0x80, 0x7f, 0xe0, 0x40, 0x80, 0x7f, 0xe0, 0x40, 0x80, 0x00, 0x00, 0x40, 
 0x81, 0xff, 0xf8, 0x40, 0x81, 0xff, 0xf8, 0x40, 0x81, 0xff, 0xf8, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

// Mario: голова в профиль — кепка с «M», козырёк, глаз, нос, усы, ухо (26x26)
const unsigned char iconMario[104] PROGMEM = {
  0x1f, 0xff, 0xfe, 0x00,
  0x20, 0x00, 0x01, 0x00,
  0x40, 0x00, 0x00, 0x80,
  0x80, 0x0f, 0xe0, 0x40,
  0x80, 0x3f, 0xf8, 0x40,
  0x80, 0xe3, 0xfe, 0x40,
  0x81, 0xd5, 0xfe, 0x40,
  0x83, 0xdd, 0xff, 0x40,
  0x87, 0xd5, 0xff, 0x40,
  0x8f, 0xe3, 0xff, 0x40,
  0x9f, 0xff, 0xff, 0x40,
  0xbf, 0xff, 0xff, 0x40,
  0x80, 0x01, 0xf8, 0x40,
  0x83, 0xfe, 0xfc, 0x40,
  0x9f, 0xce, 0xfc, 0x40,
  0xbf, 0xce, 0xfc, 0x40,
  0xbf, 0xce, 0xf8, 0x40,
  0xbf, 0xfe, 0xc8, 0x40,
  0x8e, 0x07, 0xd8, 0x40,
  0x80, 0x0f, 0xf0, 0x40,
  0x81, 0xff, 0x80, 0x40,
  0x80, 0xfe, 0x00, 0x40,
  0x80, 0x00, 0x00, 0x40,
  0x40, 0x00, 0x00, 0x80,
  0x20, 0x00, 0x01, 0x00,
  0x1f, 0xff, 0xfe, 0x00
};

enum MainState { STARTUP, MAIN_MENU, GAMES_MENU, SETTINGS_MENU, APPS_MENU,
                 SNAKE, PONG, CAR, DINO, SHOOTER, STOPWATCH, ABOUT, SHOW_RECORDS, THEME_SETTINGS,
                 FLAPPY, ARKANOID, TANKS, RANDOM_GEN, CODE_VIEWER, PET_MENU, PET_FEED, FLASHLIGHT, CALCULATOR,
                 CMD_LINE, CMD_RESULT,SOUND_PAD, BOOT_SPEED_SETTINGS, MP3_PLAYER, RENDER_3D, TETRIS, DOOM,
                 CLOCK, WIFI_SETUP, JOYSTICK_APP, BOOT_LOGO_SETTINGS, FILE_MANAGER,
                 FREERIDE, BRIGHTNESS_SETTINGS, PAINT, WEB_REMOTE, PACMAN, TOWER, WEATHER_APP,
                 UTILS_MENU, FUN_MENU, INTERFACE_MENU, IDLE_SETTINGS, STYLE_MENU, FW_UPDATE, NES_APP, VOLUME_SETTINGS, BIOS_SETUP, MARIO,
                 PASSWORD_MENU, LOCK_SCREEN, LED_APP, CUSTOM_THEME, RADIO_APP, USB_DISK, NOTEPAD, WALLPAPER, ALARM_APP, RUBIK };
void runRubik();
static void rbSave();
MainState currentState = STARTUP;
int recordsPage = 0;


// ========== ГЛАВНОЕ МЕНЮ (КАРУСЕЛЬ) ==========
#define MENU_ITEMS 5
#define ICON_SIZE 26
const char* menuNames[MENU_ITEMS] = {"< GAMES >", "< SETTINGS >", "< PET >", "< UTILITIES >", "< ENTERTAINMENT >"};
const unsigned char* menuIcons[MENU_ITEMS];
int menuIndex = 0;
float carouselOffset = 0;
float targetOffset = 0;
unsigned long lastCarouselAnim = 0;
bool carouselAnimating = false;

// ========== ПАНЕЛЬ СОСТОЯНИЯ ГЛАВНОГО МЕНЮ ==========
bool mainStatusPanelOpen = false;
float mainStatusPanelY = -76.0f;
unsigned long lastStatusPanelAnim = 0;
bool mainStatusPanelInputReady = false;
// Доп. меню шторки (выезжает вниз при ещё одном нажатии DOWN): громкость звуков и музыки
bool  statusExtOpen = false;
float statusExtAnim = 0.0f;       // 0..1 — насколько выехало доп. меню
int   statusExtRow = 0;           // 0 = SOUNDS, 1 = MUSIC
bool  statusExtDirty = false;     // громкость менялась — записать при закрытии
#define STATUS_BASE_H 74
#define STATUS_EXT_H  26
#define STATUS_HIDE_Y 76.0f      // шторка спрятана выше экрана на столько px


// ========== UTILITIES МЕНЮ (КАРУСЕЛЬ) ==========
#define UTILS_ITEMS 14
const char* utilsNames[UTILS_ITEMS];
const unsigned char* utilsIcons[UTILS_ITEMS];
CarMenu utilsMenu = {0, 0, 0, 0, false};

// ========== ENTERTAINMENT МЕНЮ (КАРУСЕЛЬ) ==========
#define FUN_ITEMS 8
const char* funNames[FUN_ITEMS];
const unsigned char* funIcons[FUN_ITEMS];
CarMenu funMenu = {0, 0, 0, 0, false};

// ========== GAMES МЕНЮ (КАРУСЕЛЬ) ==========
#define GAMES_ITEMS 14
#define GAMES_ICON_SIZE 26
const char* gamesNames[GAMES_ITEMS];
const unsigned char* gamesIcons[GAMES_ITEMS];
int gamesIndex = 0;
float gamesOffset = 0;
float gamesTargetOffset = 0;
unsigned long lastGamesAnim = 0;
bool gamesAnimating = false;

// ========== SETTINGS МЕНЮ (КАРУСЕЛЬ): Интерфейс / Wi-Fi / О прошивке / Рекорды ==========
#define SETTINGS_ITEMS 6
const char* settingsNames[SETTINGS_ITEMS];
const unsigned char* settingsIcons[SETTINGS_ITEMS];
CarMenu settingsMenu = {0, 0, 0, 0, false};

// ========== INTERFACE МЕНЮ (КАРУСЕЛЬ) ==========
#define INTERFACE_ITEMS 10
const char* interfaceNames[INTERFACE_ITEMS];
const unsigned char* interfaceIcons[INTERFACE_ITEMS];
CarMenu interfaceMenu = {0, 0, 0, 0, false};


// Random generator variables
int randomMin = 1;
int randomMax = 100;
int randomResult = 0;
int randomEditMode = 0;

// Code viewer
int codeLine = 0;
bool codeScrolling = false;
unsigned long lastCodeScroll = 0;

// Pet variables
int petHunger = 50;
int petMood = 50;
int petScore = 0;
int petLevel = 1;           // уровень (начинается с 1)
int petEmotion = 0;         // 0-нормальное, 1-счастливый, 2-грустный
unsigned long petLastUpdate = 0;

// Snake variables
bool gameActive = false;
// большая еда (редкая): +3 к длине и счёту

// Pong variables
int paddleY;
int ballX, ballY;
int ballDX, ballDY;
int pongScore;
unsigned long pongLastUpdate = 0;
int ballSpeed = 30;

// City drive (игра «гонки» с видом сверху) — состояние в самой игре
void initCarGame(); void runCarGame();   // реализация гонок — racer.h
void initSnake(); void runSnake();   // змейка — snake.h
int carScore = 0;
bool carGameActive = false;

// Dino game variables
bool isJumping = false;
int dinoScore = 0;
bool dinoCrouch = false;

// Flappy Bird variables
int flappyBirdY = 32;
int flappyBirdVelocity = 0;
int flappyPipeX = 128;
int flappyPipeGap = 40;
int flappyPipeTopHeight = 20;
int flappyScore = 0;
bool flappyActive = false;
bool flappyPassed = false;      // труба уже пройдена (очко засчитано)
unsigned long lastFlappyUpdate = 0;
int flappySpeed = 60;

// Arkanoid variables
int arkanoidPaddleX = 132;
int arkanoidBallX = 64, arkanoidBallY = 50;
int arkanoidBallDX = 1, arkanoidBallDY = -1;
#define ARK_ROWS 6
#define ARK_COLS 12
int arkanoidBricks[ARK_ROWS][ARK_COLS];   // 0 = нет кирпича, 1..3 = сколько ударов осталось
// --- уровни Arkanoid с SD-карты (папка /arkanoid, файлы *.txt / *.lvl) ---
#define ARK_MAX_LEVELS 16
#define ARK_NAME_LEN   24
char arkLevelNames[ARK_MAX_LEVELS][ARK_NAME_LEN];
int  arkLevelCount = 0;
bool arkSdOk = false;
bool arkInMenu = true;          // true — показываем выбор уровня
int  arkMenuSel = 0, arkMenuTop = 0;
int  arkCurLevel = -1;          // -1 = CLASSIC, иначе индекс в arkLevelNames
unsigned long arkMsgUntil = 0;
const char* arkMsg = "";
int arkanoidScore = 0;
bool arkanoidActive = false;
unsigned long lastArkanoidUpdate = 0;
int arkanoidSpeed = 30;
int arkanoidLives = 3;

void initTanks(); void runTanks(); void drawPauseScreen();   // реализация танков — tanks.h
int tankScore = 0;
bool tankGameActive = false;

// ========== APPLE DASH / платформер (внутреннее имя: SHOOTER) ==========
// Глобальные значения, которые читает gameOver() и меню. Остальное состояние игры — внутри блока SHOOTER (ниже).
int sPlayerHealth = 3;                // жизни игрока (Apple Dash)
int sScore = 0;                       // счёт
int sKillCount = 0;                   // побеждено врагов
bool sGameActive = false;             // активна ли игра


// ========== КАЛЬКУЛЯТОР ==========
String calcExpression = "";
String calcResult = "";
bool calcResultDisplay = false;

// Позиция курсора (целевая)
int calcCursorX = 0, calcCursorY = 0;

// Плавное движение курсора
float calcSmoothX = 0, calcSmoothY = 0;
int calcTargetX = 0, calcTargetY = 0;
unsigned long lastCalcMove = 0;
unsigned long lastCalcAnim = 0;

// Клавиатура 6x4: r — корень, q — квадрат, < — стереть символ
char calcButtons[4][8] = {
  {'7', '8', '9', '/', '(', ')', 's', 'c'},
  {'4', '5', '6', '*', '^', 'r', 't', 'l'},
  {'1', '2', '3', '-', 'q', '%', 'g', '!'},
  {'0', '.', '<', '+', 'C', '=', '|', 'p'}
};


// Stopwatch variables
unsigned long stopwatchStartTime = 0;
unsigned long stopwatchElapsed = 0;
bool stopwatchRunning = false;

// Button debounce
unsigned long lastButtonPress = 0;
#define DEBOUNCE_DELAY 200

// ========== WEB REMOTE: виртуальные кнопки ==========
// Веб-страница (webremote.h) "нажимает" кнопки так, что digitalRead() по пинам кнопок
// возвращает LOW, пока виртуальная кнопка удерживается. Весь остальной код не меняется.
// Порядок: UP, DOWN, LEFT, RIGHT, SELECT, BACK.
bool wrHeld[6] = {false, false, false, false, false, false};   // кнопка сейчас "зажата" с веба
bool wrSeen[6] = {false, false, false, false, false, false};   // прошивка уже прочитала это нажатие
bool wrRel[6]  = {false, false, false, false, false, false};   // веб просит отпустить
uint32_t wrMinAt[6] = {0, 0, 0, 0, 0, 0};
uint32_t wrMaxAt[6] = {0, 0, 0, 0, 0, 0};
static const uint8_t WR_PINS[6] = {PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_OK, PIN_BTN_BACK};
inline int wrRawRead(uint8_t pin) {          // состояние кнопки как есть
  for (uint8_t i = 0; i < 6; i++) {
    if (wrHeld[i] && WR_PINS[i] == pin) { wrSeen[i] = true; return LOW; }
  }
  return digitalRead(pin);   // настоящий digitalRead (макрос ещё не определён)
}

// Нажатие, которое уже сработало, «гасится»: кнопка читается как отпущенная, пока её реально не отпустят.
static uint8_t btnLatch = 0;                   // биты в порядке WR_PINS
inline int wrDigitalRead(uint8_t pin) {
  const int v = wrRawRead(pin);
  if (!btnLatch) return v;
  for (uint8_t i = 0; i < 6; i++) {
    if (WR_PINS[i] != pin || !(btnLatch & (1 << i))) continue;
    if (v != LOW) { btnLatch &= ~(1 << i); return v; }
    return HIGH;
  }
  return v;
}
static void btnConsume(uint8_t i) { if (wrRawRead(WR_PINS[i]) == LOW) btnLatch |= (1 << i); }
static void btnConsumeHeld() { for (uint8_t i = 0; i < 6; i++) btnConsume(i); }
static void btnLatchService() {
  for (uint8_t i = 0; i < 6; i++) if ((btnLatch & (1 << i)) && wrRawRead(WR_PINS[i]) != LOW) btnLatch &= ~(1 << i);
}
static int  goReplayState = -1;                // игра, которую надо запустить заново после GAME OVER
static void goReplay(int state);
static bool rndPadOpen = false;                // открыта цифровая клавиатура генератора чисел
#define digitalRead(pin) wrDigitalRead(pin)

// Стиль меню (глобально для всех меню): 0 = сетка 4x2, 1 = карусель, 2 = список, 3 = боковое (иконки слева, названия справа)
#define MENU_STYLES 5
#define MENU_DESKTOP 4   // рабочий стол с мышкой (desktop.h)
uint8_t menuStyle = 0;

// ========== ТЕМА ==========
// userWhite/themeId — выбор пользователя (EEPROM). whiteTheme — ДЕЙСТВУЮЩАЯ светлая тема: в играх всегда false,
// потому что цвета игр фиксированные и от темы не зависят (см. themeSync()).
#define THEME_COUNT 16     // GREEN BLUE RED ORANGE PURPLE CYAN PINK GRAY + YELLOW LIME MINT SKY INDIGO VIOLET ROSE CORAL
bool whiteTheme = false;
bool userWhite = false;
uint8_t themeId = 0;
uint8_t themeShade = 0;     // оттенок темы 0..5 (STANDARD SOFT VIVID DEEP WARM COOL)
static bool themeDirty = false;          // выбор темы изменён, но ещё не записан в EEPROM
static unsigned long themeDirtyAt = 0;
bool uiGameMode = false;                 // сейчас открыта игра: палитра фиксированная
bool uiGameMono = false;                 // у старой (128x64, бело-чёрной) игры свои цвета «чернил» и фона
uint16_t uiGameInk = 0xFFFF, uiGameBgc = 0x0000;
#define C565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
void initDinoGame();            // из dino.h
void loadBrightness();
void runDinoGame();

static bool stateIsFixedColor(int s) {
  switch (s) {
    case SNAKE: case PONG: case CAR: case DINO: case SHOOTER: case FLAPPY: case ARKANOID: case TANKS:
    case TETRIS: case FREERIDE: case PACMAN: case TOWER: case MARIO:
      return true;
    default: return false;
  }
}
// Пауза и «Game Over» рисуются в цветах ТЕМЫ, хотя идут внутри игры (on=true — тема, on=false — вернуть цвета игры)
static void uiRefreshPalette();
static void themeOverlay(bool on) {
  if (on) { uiGameMode = false; whiteTheme = userWhite; uiGameMono = false; }
  else themeSync();
  uiRefreshPalette();
}
// Вызывается при каждой смене экрана и при смене темы: в играх — фиксированные цвета, в остальных экранах — тема.
static void themeSync() {
  bool g = stateIsFixedColor(currentState);
  uiGameMode = g;
  whiteTheme = (userWhite || menuStyle == MENU_DESKTOP) && !g;   // стол Win95 всегда светлый
  uiGameMono = false;
  if (!g) return;
  switch (currentState) {          // старые игры 128x64: пара цветов «чернила / фон» вместо чистых белого и чёрного
    case SHOOTER:  break;                                                             // полноцветная игра: без моно-палитры
    case TANKS:    uiGameMono = true; uiGameInk = C565(226, 192, 124); uiGameBgc = C565(24, 17, 8);  break;
    case CAR:      uiGameMono = true; uiGameInk = C565(228, 234, 246); uiGameBgc = C565(14, 18, 26); break;
    case FREERIDE: uiGameMono = true; uiGameInk = C565(255, 208, 124); uiGameBgc = C565(10, 20, 42); break;
    case PACMAN:   break;                                                             // эмулятор: свои цвета
    case TOWER:    uiGameMono = true; uiGameInk = C565(92, 214, 255);  uiGameBgc = C565(8, 12, 30);  break;
    case MARIO:    break;                                                             // эмулятор: свои цвета
    default: break;
  }
}

// Заставка-часы: таймаут в шагах по 5 с (0 = выключена), по умолчанию 15 с
uint8_t idleUnits = 3;
bool idleActive = false;
unsigned long idleLastAct = 0;
int idleLastDrawSec = -2;

// Единая раскладка экранной клавиатуры для всех полей ввода.
static const char* const sharedKbRows[3][2][5] = {
  { { "1234567890-_", "йцукенгшщзхъ", "фывапролджэё", "ячсмитьбю.,?", "            " },
    { "1234567890-_", "ЙЦУКЕНГШЩЗХЪ", "ФЫВАПРОЛДЖЭЁ", "ЯЧСМИТЬБЮ.,?", "            " } },
  { { "1234567890-_", "qwertyuiop[]", "asdfghjkl:;'", "zxcvbnm,.?!/", "            " },
    { "1234567890-_", "QWERTYUIOP[]", "ASDFGHJKL:;'", "ZXCVBNM,.?!/", "            " } },
  { { "1234567890-_", "!@#$%^&*()+=", "[]{}<>\\|~`'\"", ";:/?,._-+*=%", "            " },
    { "1234567890-_", "!@#$%^&*()+=", "[]{}<>\\|~`'\"", ";:/?,._-+*=%", "            " } }
};
static void sharedKbKey(uint8_t layout, bool caps, int y, int x, char out[3]) {
  const char* q = sharedKbRows[layout % 3][caps ? 1 : 0][y];
  while (x-- > 0) q += ((uint8_t)*q >= 0xC0) ? 2 : 1;
  const int n = ((uint8_t)*q >= 0xC0) ? 2 : 1;
  out[0] = q[0]; out[1] = n == 2 ? q[1] : 0; out[2] = 0;
}
static int sharedKbChars(const char* s) {
  int n = 0; for (; *s; ++s) if (((uint8_t)*s & 0xC0) != 0x80) ++n; return n;
}
static void sharedKbBackspace(char* s) {
  int n = (int)strlen(s); if (!n) return;
  do { --n; } while (n > 0 && (((uint8_t)s[n] & 0xC0) == 0x80));
  s[n] = 0;
}
static uint8_t sharedKbRole(int y, int x) {
  if (y != 4) return 0;
  if (x < 2)  return 2;   // раскладка
  if (x < 3)  return 4;   // Aa
  if (x < 9)  return 5;   // длинный пробел по центру
  if (x < 11) return 1;   // DEL
  return 3;               // OK
}
#define KB_COLS 12
// начало и ширина (в колонках) клавиши, в которой стоит курсор
static void sharedKbSpan(int y, int x, int &x0, int &w) {
  x0 = x; w = 1;
  if (y != 4) return;
  const uint8_t r = sharedKbRole(y, x);
  while (x0 > 0 && sharedKbRole(y, x0 - 1) == r) x0--;
  w = 1;
  while (x0 + w < KB_COLS && sharedKbRole(y, x0 + w) == r) w++;
}
static int sharedKbMove(int y, int x, int dir) {   // шаг влево/вправо сразу на соседнюю клавишу
  int x0, w; sharedKbSpan(y, x, x0, w);
  if (dir > 0) return x0 + w < KB_COLS ? x0 + w : x;
  return x0 > 0 ? x0 - 1 : x;
}

// CMD/Wi-Fi use the shared pet-name keyboard layout.
uint8_t cmdLayout = 1;
bool cmdCaps = true;
String cmdLast = "";
bool cmdScreenOff = false;
bool cmdFlipped = false;
#define CMD_MAX_LINES 48
String cmdLines[CMD_MAX_LINES];
int cmdLineCount = 0;
int cmdScroll = 0;
void cmdKeyAt(int y, int x, char out[3]) { sharedKbKey(cmdLayout, cmdCaps, y, x, out); }

void runJoystickApp();

// Forward declarations for drawing helpers used by netapps.h.
// Their implementations are below the #include "netapps.h" line.
inline void setDrawColor();
inline void setInverseColor();
inline void drawRect(int x, int y, int w, int h, bool fill);
inline void drawLine(int x1, int y1, int x2, int y2);

// Bluetooth LE gamepad
// Объект геймпада создаётся заново при КАЖДОМ входе в Joystick. NimBLE при deinit(true) удаляет колбэки сервера, на которые
// ссылается BleGamepad, — при повторном begin() на старом объекте они «висели в воздухе» (мусорное «подключено», краши
// после нескольких заходов). Старый объект не разрушаем (его внутренности уже могли быть освобождены стеком) — это пара сотен байт.
#if SNL_USB_JOYSTICK
static SnlUsbPad bleGpObj;
#else
static SnlPad bleGpObj;
#endif
static auto* bleGp = &bleGpObj;
static void bleGpCreate() { bleGpObj.resetState(); }
#define bleGamepad (*bleGp)
bool bleJoystickActive = false;
bool blePrevUp = false;
bool blePrevDown = false;
bool blePrevLeft = false;
bool blePrevRight = false;
bool blePrevSelect = false;
bool blePrevBack = false;

void updateBLEGamepad() {
  if (!bleJoystickActive) return;
  if (!bleGamepad.isConnected()) {
    bleGamepad.resetState();
    blePrevUp = blePrevDown = blePrevLeft = blePrevRight = false;
    blePrevSelect = blePrevBack = false;
    return;
  }

  bool up = digitalRead(PIN_BTN_UP) == LOW;
  bool down = digitalRead(PIN_BTN_DOWN) == LOW;
  bool left = digitalRead(PIN_BTN_LEFT) == LOW;
  bool right = digitalRead(PIN_BTN_RIGHT) == LOW;
  bool select = digitalRead(PIN_BTN_OK) == LOW;
  bool back = digitalRead(PIN_BTN_BACK) == LOW;

  // D-pad (HAT)
  signed char hat = HAT_CENTERED;
  if (up && right) hat = HAT_UP_RIGHT;
  else if (up && left) hat = HAT_UP_LEFT;
  else if (down && right) hat = HAT_DOWN_RIGHT;
  else if (down && left) hat = HAT_DOWN_LEFT;
  else if (up) hat = HAT_UP;
  else if (down) hat = HAT_DOWN;
  else if (left) hat = HAT_LEFT;
  else if (right) hat = HAT_RIGHT;
  bleGamepad.setHat1(hat);

  // SELECT = A, BACK = B
  if (select != blePrevSelect) {
    if (select) bleGamepad.press(BUTTON_1);
    else bleGamepad.release(BUTTON_1);
    blePrevSelect = select;
  }
  if (back != blePrevBack) {
    if (back) bleGamepad.press(BUTTON_2);
    else bleGamepad.release(BUTTON_2);
    blePrevBack = back;
  }

  blePrevUp = up;
  blePrevDown = down;
  blePrevLeft = left;
  blePrevRight = right;
}

#include "ui_kit.h"       // палитра, шапка/подвал, глифы, кнопки с автоповтором (160x80)
#include "qr_view.h"      // QR-код адреса для приложений с веб-сервером
#include "pet_gfx.h"      // цветной живой кот: меню питомца, игра кормления, шторка
#include "mp3_player.h"  // MP3-плеер: SD -> Helix -> I2S -> MAX98357A
#include "volume_ui.h"   // экран «ГРОМКОСТЬ»: звуки игр и музыка
#include "radio.h"       // интернет-радио: Wi-Fi -> буфер PSRAM -> Helix MP3 -> I2S
#include "pet_sfx.h"     // звуки питомца: еда, мытьё, мурчание
#include "pet_meow.h"    // мяуканье питомца вашим файлом "system files/meow.wav" с SD
#include "doom_sd.h"
#include "pac_arcade.h"
#include "tower.h"
#include "netapps.h"
#include "bootlogo.h"
#include "wifi_ap.h"      // общий менеджер точки доступа (веб-пульт / Paint / проводник): Wi-Fi не «падает» при вкл/выкл
#include "filemanager.h"
#include "paint.h"
#include "webremote.h"
#include "weather.h"
#include "fwupdate.h"   // смена прошивки с устройства: OTA с SD, бэкап, переключение слотов
#include "ledapp.h"     // LED: встроенный RGB-светодиод (GPIO48), фоновые эффекты ledService()

// High scores
int highSnake = 0, highPong = 0, highCar = 0, highDino = 0, highShooter = 0;
// Старшие байты 16-битных значений (младшие остаются на прежних адресах, старые сохранения читаются как раньше)
#define EE_DINO_HI       55
#define EE_FLAPPY_HI     56
#define EE_PONG_HI       57
#define EE_ARKANOID_HI   58
#define EE_TETRIS_HI     59
#define EE_PET_SCORE_HI  60
#define EE_RANDOM_MIN_HI 61
#define EE_RANDOM_MAX_HI 62

static int ee16Read(int lo, int hi) {
  int h = EEPROM.read(hi);
  if (h == 0xFF) h = 0;                       // старший байт ещё не записывался
  return EEPROM.read(lo) | (h << 8);
}
static void ee16Write(int lo, int hi, int v) {
  EEPROM.write(lo, v & 0xFF);
  EEPROM.write(hi, (v >> 8) & 0xFF);
}
// Адрес старшего байта рекорда; -1 = рекорд однобайтовый
static int recHiAddr(int lo) {
  switch (lo) {
    case EE_PONG:        return EE_PONG_HI;
    case EE_DINO:        return EE_DINO_HI;
    case EE_FLAPPY:      return EE_FLAPPY_HI;
    case EE_ARKANOID:    return EE_ARKANOID_HI;
    case EE_TETRIS_HIGH: return EE_TETRIS_HI;
    case EE_SHOOTER:     return EE_SHOOTER_HI;
    case EE_FREERIDE_LO: return EE_FREERIDE_HI;
    case EE_PACMAN_LO:   return EE_PACMAN_HI;
    case EE_MARIO_LO:    return EE_MARIO_HI;
    default:             return -1;
  }
}
// Рекорд Mario больше 65535, поэтому целиком хранится в NVS
int highMario = 0;
static void marSaveRecord() {
  Preferences p; p.begin("snlrec", false); p.putInt("mario", highMario); p.end();
}

// Сохраняет рекорд, если он побит
void storeRecord(int lo, int score, int &highScore) {
  if (lo == EE_MARIO_LO) {
    if (score > highScore) { highScore = score; marSaveRecord(); }
    return;
  }
  if (score > 65534) score = 65534;
  const int hi = recHiAddr(lo);
  if (hi < 0) {                                   // однобайтовый рекорд: раньше при переборе не сохранялся совсем
    const int lim = (lo == EE_TOWER) ? 254 : 255;  // 0xFF у Tower = «ячейка пустая»
    if (score > lim) score = lim;
  }
  if (score <= highScore) return;
  highScore = score;
  if (hi >= 0) ee16Write(lo, hi, score);
  else EEPROM.write(lo, score);
  EEPROM.commit();
}
int highFlappy = 0, highArkanoid = 0, highTanks = 0;

// Boot animation
unsigned long bootStartTime = 0;
bool eepromInitialized = false;
// Feed game variables (питомец вместо корзины)
int petX = 60;           // X позиция питомца (было basketX)
int heartX = -100, heartY = -100;
bool heartActive = false;
unsigned long lastHeartMove = 0;
unsigned long lastHeartSpawn = 0;
bool feedGameActive = false;
bool showCatchMessage = false;
unsigned long catchMessageTime = 0;
int tempBootSpeed = 3;  

// ========== CMD ==========
String cmdInput = "";
String cmdOutput = "";
int cmdCursorX = 0, cmdCursorY = 0;
bool cmdActive = false;

// ========== SOUND PAD ==========
int soundSelection = 0;
unsigned long lastSoundTime = 0;

// Звуки (генерируемые)
const char* soundNames[] = {"COIN", "BEEP", "LASER", "EXPLODE", "POWERUP", "ERROR", "BOING", "VICTORY"};

// Settings variables
bool bootMusic = true;
int bootSpeed = 3;  // 1-10 (1 = 500ms, 10 = 5000ms)


// ========== ПАУЗА ==========
bool gamePaused = false;

// ========== FREERIDE / ЯРКОСТЬ ==========
int highFreeride = 0;
uint8_t brightLevel = 10;       // 1..10

#include "platformer.h"  // игра «APPLE DASH» (внутреннее имя SHOOTER): лес, яблочко, лестницы, монеты, боссы
#include "password.h"   // пароль устройства: NVS, экран блокировки, экранная клавиатура, индивидуальный номер
#include "nes_emu.h"    // эмулятор NES / Dendy
#include "mario.h"      // настоящий Super Mario Bros на ядре эмулятора
#include "usbdisk.h"    // режим флешки (USB MSC)
#include "custom_theme.h"  // своя тема: редактор цветов
#include "bios.h"       // BIOS SETUP UTILITY: вход — 3 раза BACK во время загрузки
uint8_t tempBrightLevel = 10;


// ========== 3D РЕНДЕР ==========
float cubeAngleX = 0, cubeAngleY = 0;
float pyramidAngleX = 0, pyramidAngleY = 0;
float rectAngleX = 0, rectAngleY = 0;
float renderSpeed = 0.5;
int renderFPS = 0;
unsigned long lastRenderFPSTime = 0;
int renderFrameCount = 0;
int renderShapeIndex = 0;  // 0 - куб, 1 - пирамида, 2 - прямоугольник

// ========== МОДЕЛИ ==========
// Куб (8 вершин, 12 рёбер)
const float cubeVerts[8][3] = {
  {-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
  {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}
};
const int cubeEdges[12][2] = {
  {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}
};

// Пирамида (5 вершин, 8 рёбер)
const float pyramidVerts[5][3] = {
  {-1, -1, -1}, {1, -1, -1}, {1, -1, 1}, {-1, -1, 1}, {0, 1, 0}
};
const int pyramidEdges[8][2] = {
  {0,1},{1,2},{2,3},{3,0},{0,4},{1,4},{2,4},{3,4}
};

// Прямоугольник (8 вершин, 12 рёбер)
const float rectVerts[8][3] = {
  {-1.5, -1, -1}, {1.5, -1, -1}, {1.5, 1, -1}, {-1.5, 1, -1},
  {-1.5, -1, 1}, {1.5, -1, 1}, {1.5, 1, 1}, {-1.5, 1, 1}
};
const int rectEdges[12][2] = {
  {0,1},{1,2},{2,3},{3,0},
  {4,5},{5,6},{6,7},{7,4},
  {0,4},{1,5},{2,6},{3,7}
};

// ========== ТЕТРИС ==========
#define TETRIS_WIDTH 10
#define TETRIS_HEIGHT 18
#define TETRIS_OFFSET_X 24
#define TETRIS_OFFSET_Y (GAME_TOP + 4)   // стакан 10x18 клеток по 8 px: 80x144
#define TETRIS_CELL 8

int tetrisField[TETRIS_HEIGHT][TETRIS_WIDTH];
int tetrisScore = 0;
int tetrisHighScore = 0;
static int tetrisPrevBest = 0;   // рекорд на начало партии — для подсветки нового
int tetrisLevel = 1;
int tetrisLines = 0;
int tetrisSpeed = 600;
bool tetrisActive = false;
bool tetrisPaused = false;

// 7 фигур
const unsigned char tetrisShapes[7][4][4] = {
  // I
  {{0,0,0,0},{1,1,1,1},{0,0,0,0},{0,0,0,0}},
  // O
  {{1,1,0,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},
  // T
  {{0,1,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
  // S
  {{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},
  // Z
  {{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},
  // L
  {{1,0,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
  // J
  {{0,0,1,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}}
};

int currentShape[4][4];
int nextShape[4][4];
int currentX = 3, currentY = 0;
int currentShapeType = 0;
int nextShapeType = 0;
unsigned long tetrisLastDrop = 0;

bool bleAdvertisingSuppressed = false;
bool bleStackStarted = false;   // BLE-стек поднят или ещё нет
static char bleErr[24] = "";          // почему BLE не поднялся (показывается в приложении Joystick)
static bool bleSrvUp = false;          // библиотека создала GATT-сервер (стек реально поднялся)
static unsigned long bleStartMs = 0;
static bool bleWifiSuspended = false;  // Wi-Fi выключали ради памяти под BLE — после выхода из Joystick вернём
static uint8_t bleAdvFails = 0;         // сколько раз подряд adv->start() вернул false (показывается на экране Joystick)
static bool bleAdvLastOk = false;
static bool bleAdvCfgDone = false;      // данные рекламы уже заданы для текущего запуска стека
static unsigned long bleAdvKickAt = 0;   // когда после первого begin() проверить, что реклама включена (стек стартует асинхронно)

static unsigned long bleWifiRestoreAt = 0;   // когда после выхода из Joystick можно возвращать Wi-Fi
static bool bleFbMoved = false;            // буфер кадра сейчас в PSRAM (ради BLE) — вернуть во внутреннюю ОЗУ после выхода

// Останавливает всё, что работает через Wi-Fi, и ждёт, пока оно отпустит сокеты (иначе выключение Wi-Fi под ними — краш).
static void bleQuiesceNetwork() {
  if (radioActive || radioTaskRunning || radioWant >= 0) radioStop();
  unsigned long t0 = millis();
  while ((radioTaskRunning || wxBusy) && millis() - t0 < 6000) { delay(25); feedLoopWDT(); }
}

// Doom: Wi-Fi выключается только если иначе не хватает памяти; вернёт его bleWifiRestoreService().
static void snlDoomNetOff() {
  wrSuspend();
  bleQuiesceNetwork();
  if (WiFi.getMode() != WIFI_OFF) {
    if (wifiDnsUp) { wifiDns.stop(); wifiDnsUp = false; }
    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);
    bleWifiSuspended = true;
  }
}
static void snlDoomNetOn() { bleWifiRestoreAt = millis() + 300; }

// Ждёт, пока задача BleGamepad поднимет сервер (стек стартует асинхронно).
#if !SNL_USB_JOYSTICK
static void bleWaitReady(unsigned long maxMs) {
  unsigned long t0 = millis();
  while (millis() - t0 < maxMs) {
    if (NimBLEDevice::getServer()) { delay(400); return; }       // сервер есть — даём задаче достроить HID и рекламу
    delay(25); feedLoopWDT();
  }
  Serial.println("[BLE] WARN: server not ready before unload");
}
#endif

// Возвращает буфер кадра во внутреннюю ОЗУ (когда BLE выгружен и Wi-Fi уже поднят). Не вышло — не страшно, останется в PSRAM.
static void bleFbRestore() {
  if (!bleFbMoved) return;
  static unsigned long nextAt = 0;
  static uint8_t tries = 0;
  unsigned long now = millis();
  if (now < nextAt) return;
  nextAt = now + 2000;
  if (display.fbToInternal() || ++tries >= 8) { bleFbMoved = false; tries = 0; }
}

// Возврат Wi-Fi после Joystick. Ждём, пока куча освободится (макс. 6 с), поднимаем сохранённую сеть и ПРОВЕРЯЕМ, что радио
// реально включилось: если нет памяти, WiFi.mode() молча не срабатывает, режим остаётся OFF, а netKeepAlive() при OFF ничего
// не делает — Wi-Fi тогда не возвращался никогда. Теперь повторяем попытки (до 20 раз с паузой 1.5 с).
static void bleWifiRestoreService() {
  if (bleJoystickActive || bleStackStarted) return;
  if (!bleWifiSuspended) { bleFbRestore(); return; }
  static unsigned long firstMs = 0, lastMs = 0;
  static uint8_t tries = 0;
  unsigned long now = millis();
  if (bleWifiRestoreAt && now < bleWifiRestoreAt) return;
  if (!firstMs) firstMs = now;
  if (now - lastMs < 500) return;
  lastMs = now;
  size_t fr = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  size_t lg = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if ((fr < 60u * 1024u || lg < 24u * 1024u) && now - firstMs < 6000) return;
  Serial.printf("[BLE] wifi restore #%u: free=%u largest=%u\n", (unsigned)tries, (unsigned)fr, (unsigned)lg);
  startSavedWifi();
  const bool nothingToRestore = isWifiDisabledByUser() || getSavedWifiCount() <= 0;
  if (WiFi.getMode() == WIFI_OFF && !nothingToRestore && ++tries < 20) {
    bleWifiRestoreAt = now + 1500;                         // радио не поднялось (мало памяти) — пробуем ещё раз
    return;
  }
  bleWifiSuspended = false;
  firstMs = 0; tries = 0; bleWifiRestoreAt = 0;
  bleFbRestore();                                          // Wi-Fi поднят — пробуем вернуть буфер кадра во внутреннюю ОЗУ
}

bool wrRadioBusy() { return bleJoystickActive || bleStackStarted || bleWifiSuspended; }

static bool bleHeapOk(size_t minFree, size_t minLargest) {
  return heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >= minFree &&
         heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >= minLargest;
}

// Поднимает BLE-стек и рекламу. true — всё запустилось. При сбое в bleErr остаётся код шага.
#if !SNL_USB_JOYSTICK
static bool bleStartStack() {
  bleStackStarted = true;
  bleAdvCfgDone = false;
  bleAdvFails = 0; bleAdvLastOk = false;
  bleSrvUp = false;
  bleStartMs = millis();
  bool ok = bleGamepad.begin();                            // синхронный старт: при сбое известен точный шаг
  if (!ok) {
    snprintf(bleErr, sizeof(bleErr), "BLE E%d", bleGamepad.lastError);
    Serial.printf("[BLE] begin FAILED at step %d free=%u largest=%u\n", bleGamepad.lastError,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    if (bleGamepad.lastError == 1) bleStackStarted = false;   // init() не прошёл — выгружать нечего
  } else {
    Serial.println("[BLE] begin OK, advertising");
  }
  bleAdvKickAt = millis() + 500;
  return ok;
}
#endif

// Откат неудачной попытки «BLE при включённом Wi-Fi»: выгружаем стек и сбрасываем ошибку, чтобы повторить уже без Wi-Fi.
#if !SNL_USB_JOYSTICK
static void bleAbortStart() {
  if (bleStackStarted) {
    NimBLEAdvertising* a = NimBLEDevice::getAdvertising();
    if (a) a->stop();
    bleGamepad.end();
    NimBLEDevice::deinit(true);
    delay(150);
  }
  bleStackStarted = false; bleSrvUp = false; bleAdvCfgDone = false; bleAdvKickAt = 0; bleErr[0] = 0;
}
#endif

// Реклама BLE нужна только в приложении Joystick. Библиотека сама включает её после begin() и при каждом
// отключении клиента, а реклама каждые 20-40 мс отнимает эфир у Wi-Fi: телефон не мог подключиться к точке SNL-GAMING.
static void bleAdvWatch() {
#if !SNL_USB_JOYSTICK
  if (!bleStackStarted) return;
  static unsigned long chkAt = 0;
  unsigned long now = millis();
  if (bleJoystickActive) {
    // Раз в секунду: если стек поднят, телефон не подключён, а реклама НЕ идёт — настраиваем и запускаем её сами.
    static unsigned long watchAt = 0;
    if (bleAdvKickAt && now < bleAdvKickAt) return;
    if (now - watchAt < 1000) return;
    watchAt = now;
    bleAdvKickAt = 0;
    NimBLEServer* srv = NimBLEDevice::getServer();
    bleSrvUp = (srv != nullptr);
    if (!srv) {
      Serial.printf("[BLE] GATT-server not created yet (%lu ms) free=%u largest=%u\n", now - bleStartMs,
                    (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                    (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
      return;
    }
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    if (adv && !bleGamepad.isConnected() && !adv->isAdvertising() && !bleErr[0]) {
      bool ok = bleGamepad.startAdvertising();              // пакеты рекламы задаются заново каждый раз
      bleAdvLastOk = ok;
      if (ok) bleAdvFails = 0; else if (bleAdvFails < 250) bleAdvFails++;
      Serial.printf("[BLE] adv start -> %d fails=%u (free=%u largest=%u)\n", (int)ok, (unsigned)bleAdvFails,
                    (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                    (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    }
    return;
  }
  if (now - chkAt < 700) return;
  chkAt = now;
  if (!NimBLEDevice::getServer()) return;                  // стек ещё поднимается (задача BleGamepad) — трогать рекламу рано
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  if (adv && adv->isAdvertising()) adv->stop();
#endif
}

// ========== Theme Drawing Functions ==========
inline void setDrawColor() {
  if (whiteTheme) display.setTextColor(BLACK);
  else display.setTextColor(WHITE);
}

inline void setInverseColor() {
  if (whiteTheme) display.setTextColor(WHITE);
  else display.setTextColor(BLACK);
}

inline void drawRect(int x, int y, int w, int h, bool fill) {
  if (fill) {
    if (whiteTheme) display.fillRect(x, y, w, h, BLACK);
    else display.fillRect(x, y, w, h, WHITE);
  } else {
    if (whiteTheme) display.drawRect(x, y, w, h, BLACK);
    else display.drawRect(x, y, w, h, WHITE);
  }
}

inline void drawCircle(int x, int y, int r, bool fill) {
  if (fill) {
    if (whiteTheme) display.fillCircle(x, y, r, BLACK);
    else display.fillCircle(x, y, r, WHITE);
  } else {
    if (whiteTheme) display.drawCircle(x, y, r, BLACK);
    else display.drawCircle(x, y, r, WHITE);
  }
}

inline void drawTriangle(int x1, int y1, int x2, int y2, int x3, int y3, bool fill) {
  if (fill) {
    if (whiteTheme) display.fillTriangle(x1, y1, x2, y2, x3, y3, BLACK);
    else display.fillTriangle(x1, y1, x2, y2, x3, y3, WHITE);
  } else {
    if (whiteTheme) display.drawTriangle(x1, y1, x2, y2, x3, y3, BLACK);
    else display.drawTriangle(x1, y1, x2, y2, x3, y3, WHITE);
  }
}

inline void drawLine(int x1, int y1, int x2, int y2) {
  if (whiteTheme) display.drawLine(x1, y1, x2, y2, BLACK);
  else display.drawLine(x1, y1, x2, y2, WHITE);
}

// ========== EEPROM Functions ==========
void loadTetrisHighScore();

void initEEPROM() {
  EEPROM.begin(64);
  int signature = EEPROM.read(EE_SIGNATURE);
  if (signature != 0xAA) {
    EEPROM.write(EE_SNAKE, 0);
    EEPROM.write(EE_PONG, 0);
    EEPROM.write(EE_CAR, 0);
    EEPROM.write(EE_DINO, 0);
    EEPROM.write(EE_SHOOTER, 0);
    EEPROM.write(EE_SHOOTER_HI, 0);
    EEPROM.write(EE_FLAPPY, 0);
    EEPROM.write(EE_ARKANOID, 0);
    EEPROM.write(EE_TANKS, 0);
    EEPROM.write(EE_TETRIS_HIGH, 0);  
    EEPROM.write(EE_THEME, 0);
    EEPROM.write(EE_RANDOM_MIN, 1);
    EEPROM.write(EE_RANDOM_MAX, 100);
    EEPROM.write(EE_PET_SCORE, 0);
    EEPROM.write(EE_PET_HUNGER, 50);
    EEPROM.write(EE_PET_MOOD, 50);
    EEPROM.write(EE_PET_LEVEL, 1);    
    EEPROM.write(EE_BOOT_MUSIC, 1);   
    EEPROM.write(EE_BOOT_SPEED, 3);   
    EEPROM.write(EE_FREERIDE_LO, 0);
    EEPROM.write(EE_FREERIDE_HI, 0);
    EEPROM.write(EE_BRIGHT, 10);
    EEPROM.write(EE_SIGNATURE, 0xAA);
    EEPROM.commit();
  }
  // Новые ячейки (язык, рекорд Pac-Man) на уже прошитых устройствах содержат 0xFF — обнуляем один раз
  if (EEPROM.read(EE_LANG) == 0xFF) {
    EEPROM.write(EE_LANG, 0);
    EEPROM.commit();
  }
  // Стиль меню и таймаут заставки (новые ячейки) — значения по умолчанию один раз
  if (EEPROM.read(EE_MENU_STYLE) == 0xFF) { EEPROM.write(EE_MENU_STYLE, 1); EEPROM.commit(); }
  if (EEPROM.read(EE_IDLE) == 0xFF)       { EEPROM.write(EE_IDLE, 3);       EEPROM.commit(); }   // 15 с
  eepromInitialized = true;
}


void loadHighScores() {
  initEEPROM();
  
  highSnake = EEPROM.read(EE_SNAKE);
  highPong = ee16Read(EE_PONG, EE_PONG_HI);
  highCar = EEPROM.read(EE_CAR);
  highDino = ee16Read(EE_DINO, EE_DINO_HI);
  { int hi = EEPROM.read(EE_SHOOTER_HI); if (hi == 0xFF) hi = 0;     // старые прошивки: старшего байта не было
    highShooter = EEPROM.read(EE_SHOOTER) | (hi << 8); }
  highFlappy = ee16Read(EE_FLAPPY, EE_FLAPPY_HI);
  highArkanoid = ee16Read(EE_ARKANOID, EE_ARKANOID_HI);
  highTanks = EEPROM.read(EE_TANKS);
  loadTetrisHighScore();
  highFreeride = EEPROM.read(EE_FREERIDE_LO) | (EEPROM.read(EE_FREERIDE_HI) << 8);
  if (highFreeride == 0xFFFF) highFreeride = 0;   // ячейки ещё не записывались
  highPacman = EEPROM.read(EE_PACMAN_LO) | (EEPROM.read(EE_PACMAN_HI) << 8);
  if (highPacman == 0xFFFF) highPacman = 0;
  highTower = EEPROM.read(EE_TOWER);
  if (highTower == 0xFF) highTower = 0;          // ячейка ещё не записывалась
  highMario = EEPROM.read(EE_MARIO_LO) | (EEPROM.read(EE_MARIO_HI) << 8);
  if (highMario == 0xFFFF) highMario = 0;
  { Preferences p; p.begin("snlrec", false); highMario = p.getInt("mario", highMario); p.end(); }
  langRU = (EEPROM.read(EE_LANG) == 1);
  
  // Валидация тетриса
  
  userWhite = (EEPROM.read(EE_THEME) == 1);
  themeId = EEPROM.read(EE_THEME_HUE);
  if (themeId >= THEME_COUNT) themeId = 0;
  themeShade = EEPROM.read(EE_THEME_SHADE);
  if (themeShade >= THEME_SHADES) themeShade = 0;
  ctLoad();
  whiteTheme = userWhite;
  randomMin = ee16Read(EE_RANDOM_MIN, EE_RANDOM_MIN_HI);
  randomMax = ee16Read(EE_RANDOM_MAX, EE_RANDOM_MAX_HI);
  
  // ========== ЗАГРУЗКА ДАННЫХ ПИТОМЦА ==========
  petHunger = EEPROM.read(EE_PET_HUNGER);
  petMood = EEPROM.read(EE_PET_MOOD);
  petScore = ee16Read(EE_PET_SCORE, EE_PET_SCORE_HI);
  petLevel = EEPROM.read(EE_PET_LEVEL);
  
  // ========== ВАЛИДАЦИЯ ==========
  if (petHunger < 0 || petHunger > 100) petHunger = 50;
  if (petMood < 0 || petMood > 100) petMood = 50;
  if (petScore < 0) petScore = 0;
  if (petScore > 9999) petScore = 9999;
  if (petLevel < 1 || petLevel > 20) petLevel = 1;
  
  // ========== ОБНОВЛЯЕМ УРОВЕНЬ ПО ОЧКАМ ==========
  updatePetLevel();  // <--- ДОБАВИТЬ ЭТУ СТРОКУ
  
  // Валидация остальных рекордов
  if (highSnake > 255) highSnake = 0;
  if (highCar > 255) highCar = 0;
  if (highTanks > 255) highTanks = 0;
  
  if (randomMin < 1) randomMin = 1;
  if (randomMax < randomMin) randomMax = randomMin + 1;
  if (randomMax > 999) randomMax = 999;
}


void saveTheme() {
  EEPROM.write(EE_THEME, userWhite ? 1 : 0);
  EEPROM.write(EE_THEME_HUE, themeId);
  EEPROM.write(EE_THEME_SHADE, themeShade);
  EEPROM.commit();
}

void saveRandomRange() {
  ee16Write(EE_RANDOM_MIN, EE_RANDOM_MIN_HI, randomMin);
  ee16Write(EE_RANDOM_MAX, EE_RANDOM_MAX_HI, randomMax);
  EEPROM.commit();
}

void savePetData() {
  EEPROM.write(EE_PET_HUNGER, petHunger);
  EEPROM.write(EE_PET_MOOD, petMood);
  ee16Write(EE_PET_SCORE, EE_PET_SCORE_HI, petScore);
  EEPROM.write(EE_PET_LEVEL, petLevel);  
  EEPROM.commit();
  delay(10); 
}


// ========== PET FUNCTIONS ==========
void updatePetLevel() {
  const int newLevel = constrain(1 + petScore / 100, 1, 20);   // каждые 100 опыта, до 20 уровня
  if (newLevel != petLevel) {
    petLevel = newLevel;
    savePetData();
  }
}


static void petCareTick();     // pet_care.h
static void petRecalcMood();
static void petCareReward(int coins);

void updatePet() {
  if (millis() - petLastUpdate > 60000) {
    petLastUpdate = millis();
    petHunger -= petSleeping ? 1 : 2;          // во сне голод растёт вдвое медленнее
    if (petHunger < 0) petHunger = 0;
    
    // ========== ОБНОВЛЯЕМ УРОВЕНЬ ==========
    updatePetLevel(); 
    
    petCareTick();       // чистота, радость, силы и настроение
    
    // ========== СОХРАНЯЕМ ==========
    savePetData();       
  }
}


// ========== ИМЯ ПИТОМЦА ==========
// Хранится в NVS (namespace "pet"), а не в EEPROM: там свободных ячеек почти не осталось.
// Можно по-русски и по-английски, до PET_NAME_MAX букв (клавиатура и лимит — в pet_kbd.h).
#include "pet_kbd.h"
static char petName[PET_NAME_BYTES] = "";
static bool petNameLoaded = false;

static void petNameLoad() {
  petNameLoaded = true;
  Preferences p;
  if (!p.begin("pet", false)) return;
  String s = p.getString("name", "");
  p.end();
  strncpy(petName, s.c_str(), PET_NAME_BYTES - 1);
  petName[PET_NAME_BYTES - 1] = 0;
}

static void petNameSave(const char* nm) {
  strncpy(petName, nm, PET_NAME_BYTES - 1);
  petName[PET_NAME_BYTES - 1] = 0;
  Preferences p;
  if (!p.begin("pet", false)) return;
  p.putString("name", petName);                                      // пустая строка = имя сброшено
  p.end();
}

// ========== PET MENU ==========
#include "pet_care.h"   // меню питомца: действия, мытьё, клубок, гардероб
static void saveRecordOnExit();
#include "alarm.h"      // будильник с глубоким сном

// ========== FEED GAME (родные координаты 320x170; цвета — по теме) ==========
// Питомец теперь крупный (S=30, как в меню — с усами, полосками и всем остальным): переступает лапами при ходьбе,
// следит глазами за сердечком, открывает рот когда оно рядом, жуёт и подпрыгивает после поимки, грустит если упустил,
// а если долго ничего не нажимать — сворачивается и засыпает (сердечки на это время не падают).
#define FEED_S          64                 // масштаб кота
#define FEED_FLOOR_Y    (UI_H - 6)         // низ лап питомца
#define FEED_HEAD_TOP   (FEED_FLOOR_Y - 58) // верх головы (уши выше): сюда «долетает» сердечко
#define FEED_STEP       6                  // шаг питомца за кадр, px
#define FEED_CATCH_R    30                 // радиус ловли сердечка по X, px
#define FEED_FALL       5                  // падение сердечка за такт, px
#define FEED_AUTOSLEEP  15000UL            // без нажатий столько — питомец засыпает
static unsigned long feedLastMove = 0, feedLastInput = 0, feedMissTime = 0;
static bool feedSleeping = false;
static int  feedWalk = 0;                  // -1 / 0 / 1 — куда идёт сейчас
void initFeedGame() {
  petX = UI_W / 2;
  heartActive = false;
  heartX = -100;
  heartY = -100;
  showCatchMessage = false;
  lastHeartSpawn = millis();
  lastHeartMove = millis();
  feedLastMove = millis();
  feedLastInput = millis();
  feedMissTime = 0;
  feedSleeping = false;
  feedWalk = 0;
}

void drawFeedGame() {
  unsigned long now = millis();
  petShowNeeds = true;
  // Пол
  display.fillRect(0, FEED_FLOOR_Y - 8, UI_W, UI_H - FEED_FLOOR_Y + 8, uiMix(uiP.bg, uiP.ok, 0.30f));
  display.drawFastHLine(0, FEED_FLOOR_Y - 8, UI_W, uiMix(uiP.bg, uiP.ok, 0.60f));

  // Настроение: после поимки — счастлив, после промаха — грустит, иначе по сытости
  int emo = petEmotion;
  bool justCaught = showCatchMessage && now - catchMessageTime < 700;
  bool justMissed = feedMissTime && now - feedMissTime < 900;
  if (justCaught) emo = 1;
  else if (justMissed) emo = 2;

  int look = feedWalk;                                      // смотрит куда идёт; при сердечке — на него
  float mouth = -1.0f;
  int jump = 0;
  if (justCaught) {
    unsigned long dt = now - catchMessageTime;
    mouth = (dt < 600) ? (0.25f + 0.65f * fabsf(sinf(dt / 70.0f))) : 0.0f;    // жуёт
    if (dt < 380) jump = (int)(sinf(dt / 380.0f * 3.14159f) * 12.0f);          // подпрыгивает от радости
    look = 0;
  } else if (heartActive && !feedSleeping) {
    look = (heartX > petX + 6) ? 1 : (heartX < petX - 6 ? -1 : 0);
    if (heartY > FEED_HEAD_TOP - 40 && abs(heartX - petX) < FEED_CATCH_R + 4) mouth = 0.9f;  // тянется ртом к сердечку
  }
  if (feedSleeping) {
    petZzzOff = true;
    petDrawCat(petX, FEED_FLOOR_Y, FEED_S, 0, -2, -1.0f, true, 0);
    petZzzOff = false;
    petDim(0, UI_BODY_Y, UI_W, UI_H - UI_BODY_Y, 1.0f);      // свет выключен
    petDrawSleepZ(petX, FEED_FLOOR_Y - 45, FEED_S, uiRGB(220, 232, 255), uiRGB(60, 60, 90));
    uiTextC(UI_W / 2, UI_BODY_Y + 8, "ANY KEY: WAKE UP", uiRGB(220, 232, 255));
  } else {
    petDrawCat(petX, FEED_FLOOR_Y - jump, FEED_S, emo, look, mouth, false, feedWalk);
  }

  // Падающее сердечко
  if (heartActive && heartY > UI_HDR_H) {
    petImage(heartX, heartY, petImgHeart);
  }

  // «+1» над питомцем после поимки
  if (justCaught) {
    uiText2C(petX, FEED_HEAD_TOP - 28 - (int)((now - catchMessageTime) / 40), "+1", uiP.accent);
  } else {
    showCatchMessage = false;
  }
}

void updateFeedGame() {
  unsigned long now = millis();
  bool l = digitalRead(PIN_BTN_LEFT) == LOW, r = digitalRead(PIN_BTN_RIGHT) == LOW;
  bool anyKey = l || r || digitalRead(PIN_BTN_UP) == LOW || digitalRead(PIN_BTN_DOWN) == LOW || digitalRead(PIN_BTN_OK) == LOW;
  if (anyKey) feedLastInput = now;

  // Сон: любая кнопка будит; пока спит — сердечки не падают
  if (feedSleeping) {
    feedWalk = 0;
    if (anyKey) { feedSleeping = false; lastHeartSpawn = now; feedLastMove = now; }
    else { lastHeartSpawn = now; return; }
  } else if (!heartActive && now - feedLastInput > FEED_AUTOSLEEP) {
    feedSleeping = true;
    return;
  }

  // Управление питомцем (по времени, а не по кадрам)
  feedWalk = l ? -1 : (r ? 1 : 0);
  if (now - feedLastMove >= 16) {
    feedLastMove = now;
    if (l) { petX -= FEED_STEP; if (petX < 36) petX = 36; }
    if (r) { petX += FEED_STEP; if (petX > UI_W - 36) petX = UI_W - 36; }
  }

  // Спавн сердечка
  if (!heartActive && now - lastHeartSpawn > 1500) {
    heartActive = true;
    heartX = random(24, UI_W - 24);
    heartY = UI_BODY_Y + 8;
    lastHeartSpawn = now;
  }

  // Движение сердечка
  if (heartActive && now - lastHeartMove > 50) {
    lastHeartMove = now;
    heartY += FEED_FALL;

    // Поймали: сердечко долетело до головы питомца
    if (heartY + 8 >= FEED_HEAD_TOP + 4 && abs(heartX - petX) < FEED_CATCH_R) {
      heartActive = false;
      petScore++;
      petHunger = min(100, petHunger + 5);
      petCareReward(1);
      petRecalcMood();
      updatePetLevel();
      savePetData();
      showCatchMessage = true;
      catchMessageTime = now;
      feedMissTime = 0;
      heartX = -100;
      heartY = -100;
    } else if (heartY > FEED_FLOOR_Y - 8) {      // упало мимо — питомец расстраивается
      heartActive = false;
      feedMissTime = now;
      heartX = -100;
      heartY = -100;
    }
  }
}

void runFeedGame() {
  if (!feedGameActive) {
    initFeedGame();
    feedGameActive = true;
    return;
  }

  petAnimService();
  static bool upPrevF = false;                              // ВВЕРХ — мяу и в игре
  bool upNowF = (digitalRead(PIN_BTN_UP) == LOW);
  if (upNowF && !upPrevF && !petIsMeowing() && !feedSleeping) petMeow();
  upPrevF = upNowF;
  updateFeedGame();

  uiRefreshPalette();
  uiClear();
  uiHeader("CATCH HEARTS!", uiP.accent);
  drawFeedGame();
  display.display();

  if (digitalRead(PIN_BTN_BACK) == LOW) {
    feedGameActive = false;
    feedSleeping = false;
    savePetData();
    changeState(PET_MENU);
    lastButtonPress = millis();
  }
}

// ========== УНИВЕРСАЛЬНАЯ КАРУСЕЛЬ ИКОНОК (плавный заезд/выезд) ==========
#define CAROUSEL_DIST 96      // расстояние между плитками карусели, px
#define CAROUSEL_MS   180  // длительность перелистывания, мс

// Один шаг анимации: ease-in-out по времени. startMs — момент старта анимации.
static void carouselAdvance(float &offset, float &target, bool &animating, int &index, int count, unsigned long &startMs) {
  if (!animating) return;
  float t = (float)(millis() - startMs) / (float)CAROUSEL_MS;
  if (t >= 1.0f) {
    index = (index + (target < 0 ? 1 : count - 1)) % count;
    offset = 0;
    animating = false;
    return;
  }
  if (t < 0) t = 0;
  float e = t * t * (3.0f - 2.0f * t);          // smoothstep
  offset = (target < 0 ? -1.0f : 1.0f) * CAROUSEL_DIST * e;
}

// Название пункта без « < » и « > » (перевод учитывается).
static void menuPlainName(const char* raw, char* out, size_t n) {
  const char* t = trs(raw);
  while (*t == ' ' || *t == '<') t++;
  size_t len = strlen(t);
  while (len && (t[len - 1] == ' ' || t[len - 1] == '>')) len--;
  if (len >= n) len = n - 1;
  memcpy(out, t, len);
  out[len] = 0;
}

// Подпись выбранного пункта по центру; меняется на середине перелистывания. Крупным шрифтом, если помещается.
static void menuDrawLabel(const char* const* names, int count, int index, float offset, int y, uint16_t col) {
  float p = fabsf(offset) / (float)CAROUSEL_DIST;
  int showIdx = index;
  if (p >= 0.5f) showIdx = ((index + (offset < 0 ? 1 : -1)) % count + count) % count;
  char buf[64];
  menuPlainName(names[showIdx], buf, sizeof(buf));
  if (uiTextW2(buf) <= UI_W - 40) uiText2C(UI_W / 2, y, buf, col);
  else uiTextC(UI_W / 2, y + 4, buf, col);
}

// Индикатор страниц: точки внизу экрана (для длинных меню — короткая полоска)
static void menuDrawDots(int count, int index, float offset, uint16_t on, uint16_t off) {
  if (count > 14) { uiBar(UI_W / 2 - 40, UI_H - 8, 80, 4, (float)index / (count - 1), on, off); return; }
  int pitch = 10, x0 = UI_W / 2 - (count * pitch) / 2 + 1;
  for (int i = 0; i < count; i++) display.fillRoundRect(x0 + i * pitch, UI_H - 8, 6, 4, 2, i == index ? on : off);
}

// Смещение содержимого всех меню (карусель/список/боковое) вниз от шапки, px.
#define MENU_DY 6

// ---- Стиль 0: СЕТКА 4x2 — иконки, по ним ходит курсор ----
#define GRID_COLS 4
#define GRID_PAGE 8

static bool menuPanelBlocked = false;     // DOWN занят курсором сетки — шторку пока не открывать

// Есть ли под выбранным пунктом нижний ряд на этой странице.
static bool menuGridCanDown(int index, int count) {
  return index % GRID_PAGE < GRID_COLS && index - index % GRID_PAGE + GRID_COLS < count;
}

// Ввод меню в стиле «сетка»: влево/вправо — по пунктам (с переходом между страницами), вверх/вниз — между рядами.
static void menuGridInput(int &index, int count) {
  if (digitalRead(PIN_BTN_RIGHT) == LOW)      index = (index + 1) % count;
  else if (digitalRead(PIN_BTN_LEFT) == LOW)  index = (index + count - 1) % count;
  else if (digitalRead(PIN_BTN_UP) == LOW && index % GRID_PAGE >= GRID_COLS) index -= GRID_COLS;
  else if (digitalRead(PIN_BTN_DOWN) == LOW && menuGridCanDown(index, count)) {
    index = min(index + GRID_COLS, count - 1);
    mainStatusPanelInputReady = false;        // то же нажатие не должно открыть шторку
  } else return;
  lastButtonPress = millis();
}

// Шторка открывается по DOWN, только когда курсору некуда идти вниз.
static bool menuPanelInput(int index, int count) {
  menuPanelBlocked = (menuStyle == 0) && menuGridCanDown(index, count);
  return handleStatusPanelInput();
}

// иконки, определённые ниже по файлу (для таблицы соответствия цветным векторным)
extern const unsigned char iconUtilities[104];
extern const unsigned char iconEntertainment[104];
extern const unsigned char iconInterface[104];
extern const unsigned char iconVolume[104];
#include "iconvec.h"

// Плитка сетки: 72x64, в ней цветная векторная иконка (iconvec.h) и подпись. Курсор — скруглённая плашка в цвет темы.
#define GRID_CELL_W 72
#define GRID_CELL_H 64
#define GRID_GAP_X  8
#define GRID_GAP_Y  6
#define GRID_X0     ((UI_W - GRID_COLS * GRID_CELL_W - (GRID_COLS - 1) * GRID_GAP_X) / 2)
#define GRID_Y0     (UI_HDR_H + 8)
#define GRID_CUR_W  GRID_CELL_W
#define GRID_CUR_H  GRID_CELL_H
#define GRID_CUR_R  10

// Насколько пиксель (px, py) накрыт скруглённым курсором: 0..1, дробные значения — сглаженный край.
static float menuCursorCover(int px, int py, int cx, int cy) {
  float qx = fabsf(px + 0.5f - (cx + GRID_CUR_W * 0.5f)) - (GRID_CUR_W * 0.5f - GRID_CUR_R);
  float qy = fabsf(py + 0.5f - (cy + GRID_CUR_H * 0.5f)) - (GRID_CUR_H * 0.5f - GRID_CUR_R);
  float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
  float in = qx > qy ? qx : qy;
  float d = sqrtf(ox * ox + oy * oy) + (in < 0 ? in : 0) - GRID_CUR_R;     // расстояние до края
  float k = 0.5f - d;
  return k < 0 ? 0 : (k > 1 ? 1 : k);
}

static void menuDrawCursor(int cx, int cy) {
  for (int y = cy; y < cy + GRID_CUR_H; y++)
    for (int x = cx; x < cx + GRID_CUR_W; x++) {
      float k = menuCursorCover(x, y, cx, cy);
      if (k > 0) display.drawPixel(x, y, uiMix(display.getPixel(x, y), uiP.cursor, k));   // край смешивается с тем, что под ним
    }
}

// Иконка 26x26 с рамкой; пиксели, попавшие под курсор, инвертируются.
static void menuDrawIcon(const unsigned char* icon, int x, int y, int cx, int cy) {
  for (int j = 0; j < 26; j++)
    for (int i = 0; i < 26; i++)
      if (pgm_read_byte(icon + j * 4 + i / 8) & (0x80 >> (i % 8)))
        display.drawPixel(x + i, y + j, uiMix(uiP.icon, uiP.bg, menuCursorCover(x + i, y + j, cx, cy)));
}

// Крупная иконка 52x52: тот же рисунок 26x26, но контуры сглажены алгоритмом Scale2x (углы скругляются, а не «ступенят»).
// Иконка 26x26 рисуется 1:1 (родные пиксели) на круглой подложке — без масштабирования.
static void menuDrawIconBadge(const unsigned char* icon, int cx, int cy, int r, uint16_t badge, uint16_t ink) {
  display.fillCircle(cx, cy, r, badge);
  display.drawBitmap(cx - 13, cy - 13, icon, 26, 26, ink);
}


static void menuDrawGrid(const unsigned char* const* icons, const char* const* names, int count, int index) {
  static float curX = 0, curY = 0;
  static const void* lastIcons = nullptr;
  static int lastPage = -1;
  static uint32_t lastMs = 0;

  static int selPrev = -1;
  static uint32_t selT = 0;                     // когда курсор встал на пункт
  if (index != selPrev || lastIcons != (const void*)icons || millis() - lastMs > 200) { selPrev = index; selT = millis(); }
  const int page = index / GRID_PAGE, first = page * GRID_PAGE;
  const int colW = GRID_CELL_W + GRID_GAP_X, rowH = GRID_CELL_H + GRID_GAP_Y;
  float tx = GRID_X0 + (index - first) % GRID_COLS * colW;
  float ty = GRID_Y0 + (index - first) / GRID_COLS * rowH;

  // курсор плавно доезжает; при входе в меню и смене страницы ставится сразу
  if (lastIcons != (const void*)icons || lastPage != page || millis() - lastMs > 200) { curX = tx; curY = ty; }
  const float kk = 1.0f - expf(-(float)(millis() - lastMs) / 45.0f);
  curX += (tx - curX) * kk;  if (fabsf(tx - curX) < 0.6f) curX = tx;
  curY += (ty - curY) * kk;  if (fabsf(ty - curY) < 0.6f) curY = ty;
  lastIcons = (const void*)icons; lastPage = page; lastMs = millis();

  const int cx = (int)roundf(curX), cy = (int)roundf(curY);
  // «пустые» плитки: тонкая рамка под каждым пунктом страницы — видно сетку целиком
  for (int i = first; i < count && i < first + GRID_PAGE; i++) {
    int x = GRID_X0 + (i - first) % GRID_COLS * colW;
    int y = GRID_Y0 + (i - first) / GRID_COLS * rowH;
    if (x == cx && y == cy) continue;                 // под стоящим курсором плитка не нужна: её углы торчали бы из-под него
    display.fillRoundRect(x, y, GRID_CELL_W, GRID_CELL_H, GRID_CUR_R, uiP.panel);
  }
  menuDrawCursor(cx, cy);
  for (int i = first; i < count && i < first + GRID_PAGE; i++) {
    int x = GRID_X0 + (i - first) % GRID_COLS * colW;
    int y = GRID_Y0 + (i - first) / GRID_COLS * rowH;
    {
      const int idv = iconVecId(icons[i]), bx = x + GRID_CELL_W / 2, by = y + 27;
      if (idv != IV_NONE) iconVecDraw(idv, bx, y + 28, 46);                              // цветная иконка-плитка
      else menuDrawIcon(icons[i], x + (GRID_CELL_W - 26) / 2, y + 14, cx, cy);
    }
    char raw[48];
    menuPlainName(names[i], raw, sizeof(raw));
    const float cov = menuCursorCover(x + GRID_CELL_W / 2, y + 57, cx, cy);
    const uint16_t lc = uiMix(i == index ? uiP.fg : uiP.dim, uiP.bg, cov);
    if (trLen(raw) <= (size_t)((GRID_CELL_W - 4) / 6)) uiTextC(x + GRID_CELL_W / 2, y + 54, raw, lc);
    else if (i == index) uiMarquee(x + 2, y + 54, GRID_CELL_W - 4, raw, lc, millis() - selT);   // крутится только под курсором
    else {                                                    // остальные стоят: начало названия и ".."
      const int w = ((GRID_CELL_W - 4) / 6 - 2) * 6;
      display.setTextSize(1); display.setTextColor(lc);
      display.setClipRect(x + 2, y + 54, w, 8);
      display.setCursor(x + 2, y + 54); display.print(raw);
      display.clearClipRect();
      display.setCursor(x + 2 + w, y + 54); display.print("..");
    }
  }

  const int pages = (count + GRID_PAGE - 1) / GRID_PAGE;       // точки страниц справа
  if (pages > 1)
    for (int i = 0; i < pages; i++) display.fillRoundRect(UI_W - 4, UI_H / 2 + 6 - pages * 6 + i * 12, 3, 7, 1, i == page ? uiP.accent : uiP.line);
}

// ---- Стиль 1: КАРУСЕЛЬ — цветные плитки, центральная увеличивается и принимает цвет пункта ----
static void menuDrawCarousel(const unsigned char* const* icons, const char* const* names, int count,
                             int index, float offset, int size) {
  (void)size;
  const int cx = UI_W / 2, cy = UI_HDR_H + 58 + MENU_DY;
  for (int pass = 0; pass < 2; pass++) {                    // сначала боковые, потом центральная — она поверх
    for (int slot = -2; slot <= 2; slot++) {
      float x = cx + slot * CAROUSEL_DIST + offset;
      float d = fabsf(x - cx) / (float)CAROUSEL_DIST;       // 0 — в фокусе
      if (d > 1.7f) continue;
      bool center = d < 0.5f;
      if ((pass == 0) == center) continue;
      int idx = ((index + slot) % count + count) % count;
      float k = 1.0f - (d > 1.0f ? 1.0f : d);               // 1 — в фокусе, 0 — далеко
      int ts = 60 + (int)(28.0f * k + 0.5f);                // 60..88 px
      int tx = (int)(x - ts / 2.0f), ty = cy - ts / 2;
      uint16_t base = uiTileColor(idx);
      {
        const int idv = iconVecId(icons[idx]);
        if (idv != IV_NONE) iconVecDrawScaled(idv, (int)x, cy, ts, 88);      // только сама иконка, без подложки и рамок
        else {
          display.fillRoundRect(tx, ty, ts, ts, 12, uiMix(uiP.panel, base, k * k));
          menuDrawIconBadge(icons[idx], (int)x, cy, 17 + (int)(8 * k), uiMix(uiP.panelHi, base, k * k), uiMix(uiP.dim, uiP.bg, k));
        }
      }
    }
  }
  if (offset == 0)                                          // в покое готовим соседей, чтобы листание не спотыкалось
    for (int n = 1; n <= 3; n++) {
      const int a = iconVecId(icons[(index + n) % count]), b = iconVecId(icons[(index + count - n % count) % count]);
      if (a != IV_NONE && iconVecWarm(a, 88)) break;
      if (b != IV_NONE && iconVecWarm(b, 88)) break;
    }
  menuDrawLabel(names, count, index, offset, cy + 52, uiP.fg);
  menuDrawDots(count, index, offset, uiTileColor(index), uiP.line);
}

// ---- Стиль 2: СПИСОК — строки, плавная прокрутка, неподвижная цветная полоса выбора ----
static void menuDrawList(const char* const* names, int count, int index, float offset, int top) {
  const int rowH = 22, rows = 6;
  const int selSlot = 2;
  int slotY = top + selSlot * rowH;
  int shift = (int)roundf(offset / (float)CAROUSEL_DIST * rowH);
  char buf[64];
  display.setClipRect(0, top, UI_W, rows * rowH);
  display.fillRoundRect(6, slotY, UI_W - 20, rowH - 1, 5, uiTileColor(index));
  for (int r = -1; r <= rows; r++) {
    int y = top + r * rowH + shift;
    if (y + rowH <= top || y >= top + rows * rowH) continue;
    int idx = ((index + r - selSlot) % count + count) % count;
    bool inBar = abs(y - slotY) < rowH / 2;
    menuPlainName(names[idx], buf, sizeof(buf));
    char num[6]; snprintf(num, sizeof(num), "%02d", idx + 1);
    const uint16_t c1 = inBar ? uiP.bg : uiP.dim, c2 = inBar ? uiP.bg : uiP.fg;
    uiText(16, y + 7, num, c1);
    if (uiTextW2(buf) <= UI_W - 90) uiText2(46, y + 3, buf, c2);
    else uiText(46, y + 7, buf, c2);
  }
  display.clearClipRect();
  uiScrollbar(UI_W - 8, top, rows * rowH - 1, count, index, uiTileColor(index), uiP.line);
}

// ---- Стиль 3: БОКОВОЕ — крупная плитка слева (листается вверх/вниз) и название справа ----
static void menuDrawSide(const unsigned char* const* icons, const char* const* names, int count,
                         int index, float offset, int size, int top) {
  (void)size;
  int regionH = UI_H - top;
  const int spacing = regionH;
  const int ts = 96;
  int baseY = top + (regionH - ts) / 2 + MENU_DY / 2;
  int shift = (int)roundf(offset / (float)CAROUSEL_DIST * spacing);
  char buf[64];
  display.setClipRect(0, top, UI_W, regionH);
  for (int slot = -1; slot <= 1; slot++) {
    int y = baseY + slot * spacing + shift;
    if (y >= UI_H || y + ts <= top) continue;
    int idx = ((index + slot) % count + count) % count;
    uint16_t base = uiTileColor(idx);
    {
      const int idv = iconVecId(icons[idx]);
      if (idv != IV_NONE) iconVecDraw(idv, 16 + ts / 2, y + ts / 2, ts);
      else {
        display.fillRoundRect(16, y, ts, ts, 14, base);
        menuDrawIconBadge(icons[idx], 16 + ts / 2, y + ts / 2, 32, uiMix(base, uiP.fg, 0.35f), uiP.bg);
      }
    }
    menuPlainName(names[idx], buf, sizeof(buf));
    int line = 0, start = 0, ty = y + ts / 2 - 22;                // название — до двух строк по 15 символов
    char row[64];                                   // 15 СИМВОЛОВ, а кириллица — 2 байта: row[20] переполнялся (падение в RU)
    while (buf[start] && line < 2) {
      int chars = 0, bytes = 0;
      while (buf[start + bytes]) {
        if (((uint8_t)buf[start + bytes] & 0xC0) != 0x80) { if (chars == 15) break; chars++; }
        bytes++;
      }
      int cut = bytes;
      if (buf[start + bytes]) { for (int k = bytes - 1; k > 0; k--) if (buf[start + k] == ' ') { cut = k; break; } }
      memcpy(row, buf + start, cut); row[cut] = 0;
      uiText2(134, ty + line * 20, row, uiP.fg);
      start += cut; while (buf[start] == ' ') start++;
      line++;
    }
    char cnt[12]; snprintf(cnt, sizeof(cnt), "%d/%d", idx + 1, count);
    uiText(134, ty + (line > 1 ? 50 : 30), cnt, base);
  }
  display.clearClipRect();
  uiScrollbar(UI_W - 8, top, regionH - 1, count, index, uiTileColor(index), uiP.line);
}

// Общая отрисовка пункта меню: стиль выбирается глобально (Настройки -> Интерфейс -> STYLE).
// Сигнатура прежняя — её вызывают все меню. iconY/textY остались для совместимости и не используются.
static void carouselDraw(const unsigned char* const* icons, const char* const* names, int count,
                         int index, float offset, int size, int iconY, int textY) {
  (void)iconY; (void)textY;
  if (menuStyle == 0)      menuDrawGrid(icons, names, count, index);
  else if (menuStyle == 2) menuDrawList(names, count, index, offset, UI_BODY_Y + 2 + MENU_DY);
  else if (menuStyle == 3) menuDrawSide(icons, names, count, index, offset, size, UI_BODY_Y + 1);
  else                     menuDrawCarousel(icons, names, count, index, offset, size);
}

// ========== СОСТОЯНИЕ SD (проверяется 1 раз) ==========
static bool sdChecked = false;
static bool sdMounted = false;

static void runDesktop();
bool dtwinWantsBack();
static void gamesOpen(int i);
static void settingsOpen(int i);
static void interfaceOpen(int i);
static void utilsOpen(int i);
static void funOpen(int i);

void runMainMenu() {
  // BACK, удержанный 7 с в главном меню, открывает BIOS
  {
    static uint32_t since = 0, seen = 0;
    static bool armed = false;                 // нажатие должно начаться уже в главном меню
    const uint32_t now = millis();
    if (now - seen > 500) { armed = false; since = 0; }
    seen = now;
    if (digitalRead(PIN_BTN_BACK) != LOW) { armed = true; since = 0; }
    else if (armed) {
      if (!since) since = now;
      else if (now - since >= 7000) { armed = false; since = 0; changeState(BIOS_SETUP); return; }
    }
  }
  if (menuStyle == MENU_DESKTOP) { runDesktop(); return; }
  // Обработка кнопок шторки (открыть/закрыть DOWN/UP).
  // Если шторка "съела" нажатие — выходим из кадра.
  if (menuPanelInput(menuIndex, MENU_ITEMS)) return;

  // Управление каруселью (при открытой шторке игнорируем)
  if (millis() - lastButtonPress > DEBOUNCE_DELAY && !mainStatusPanelOpen) {
    if (menuStyle == 0) menuGridInput(menuIndex, MENU_ITEMS);
    else if (digitalRead(PIN_BTN_RIGHT) == LOW && !carouselAnimating) {
      targetOffset = -1;
      carouselAnimating = true; lastCarouselAnim = millis();
      lastButtonPress = millis();
    }
    if (menuStyle != 0 && digitalRead(PIN_BTN_LEFT) == LOW && !carouselAnimating) {
      targetOffset = 1;
      carouselAnimating = true; lastCarouselAnim = millis();
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_OK) == LOW && !carouselAnimating) {
      switch (menuIndex) {
        case 0: changeState(GAMES_MENU); break;
        case 1: changeState(SETTINGS_MENU); break;
        case 2: changeState(PET_MENU); break;
        case 3: changeState(UTILS_MENU); break;
        case 4: changeState(FUN_MENU); break;
      }
      lastButtonPress = millis();
      return;
    }
  }

  // Плавная анимация карусели
  carouselAdvance(carouselOffset, targetOffset, carouselAnimating, menuIndex, MENU_ITEMS, lastCarouselAnim);

  // Отрисовка
  uiRefreshPalette();
  uiClear();

  // ========== ВЕРХНЯЯ ПАНЕЛЬ: логотип SNL GAMING + статус ==========
  {
    const uint16_t ink = whiteTheme ? BLACK : WHITE;
    display.fillRect(0, 0, UI_W, UI_HDR_H + 1, uiP.bg);
    display.drawFastHLine(0, UI_HDR_H, UI_W, ink);
  }

  // ============================================================
  // ЧАСЫ (кешированные — не блокируют кадр)
  // ============================================================
  // Раньше здесь был getLocalTime(&t, 20) каждый кадр — это давало
  // до 20 мс блокировки на кадр, особенно когда Wi-Fi НЕ подключён
  // (NTP-синк никогда не завершается, таймаут всегда срабатывает).
  // Теперь время обновляется раз в 500 мс, а между обновлениями
  // рисуется закешированная строка.
  static char cachedTime[9] = "--:--:--";
  static unsigned long lastTimeUpdate = 0;

  if (millis() - lastTimeUpdate > 250) {
    lastTimeUpdate = millis();

    // NTP-синк запускаем только при реальном подключении к Wi-Fi
    // и только если он ещё не был выполнен.
    if (WiFi.status() == WL_CONNECTED) {
      if (!clockNtpSynced && millis() - clockNtpTryAt > 500) {
        configTzTime(CLOCK_TIMEZONES[clockCityIndex],
                     "pool.ntp.org", "time.nist.gov", "time.google.com");
        clockNtpTryAt = millis();
        clockNtpSynced = true;
      }

      // Короткий таймаут (5 мс) — если время ещё не пришло,
      // оставляем прошлое значение, не тормозим кадр.
      struct tm panelTime;
      if (getLocalTime(&panelTime, 5)) {
        strftime(cachedTime, sizeof(cachedTime), "%H:%M:%S", &panelTime);
      }
    }
    // Если Wi-Fi не подключён — cachedTime остаётся прежним
    // ("--:--:--" или последнее известное время).
  }

  // --- Проверка SD-карты ---
  if (!sdChecked) {
    sdMounted = fmSdMount();
    if (sdMounted) {
      fmSdUnmount();
    }
    sdChecked = true;
  }

  // Слева: часы (ЧЧ:ММ:СС). Справа по порядку: SD-карта, Wi-Fi, музыка.
  uiText2(UI_PAD, (UI_HDR_H - 16) / 2 + 1, cachedTime, whiteTheme ? BLACK : WHITE);
  uiSdKnown = (sdMounted || snlSdMounted);
  uiStatusIcons();

  // Карусель / список / боковое меню
  carouselDraw(menuIcons, menuNames, MENU_ITEMS, menuIndex, carouselOffset, ICON_SIZE, 0, 0);

  // Шторка (внутри сама анимируется и рисуется поверх меню)
  drawStatusPanel();

  display.display();
}

// Возвращает true, если нажатие "съедено" шторкой.
// Шторка закрыта: DOWN — открыть.
// Шторка открыта: DOWN — выдвинуть доп. меню громкости (дальше DOWN/UP — выбор строки, ◄/► — значение),
//                 UP — закрыть (из доп. меню сначала убирает его), OK — пауза/продолжить музыку.
static void statusExtSave() {
  if (statusExtDirty) { mp3SaveSettings(); statusExtDirty = false; }
}
static void statusPanelAdjust(int d) {
  if (statusExtRow == 0) {
    audioSetSfxVolume(audioGetSfxVolume() + d);               // без пробного сигнала
  } else {
    audioSetMusicVolume(audioGetMusicVolume() + d);
  }
  statusExtDirty = true;
}

bool handleStatusPanelInput() {
  bool downNow  = (digitalRead(PIN_BTN_DOWN)  == LOW);
  bool upNow    = (digitalRead(PIN_BTN_UP)    == LOW);
  bool okNow    = (digitalRead(PIN_BTN_OK)    == LOW);
  bool leftNow  = (digitalRead(PIN_BTN_LEFT)  == LOW);
  bool rightNow = (digitalRead(PIN_BTN_RIGHT) == LOW);
  static bool pO = false;
  static bool lrHeld = false;
  static uint32_t lrNext = 0;
  bool okEdge = okNow && !pO;
  pO = okNow;

  if (!mainStatusPanelOpen) { statusExtOpen = false; lrHeld = false; }

  // Ждём отпускания кнопок после входа в меню,
  // чтобы удерживаемая DOWN не открыла панель сразу.
  if (!mainStatusPanelInputReady) {
    if (!downNow && !upNow) mainStatusPanelInputReady = true;
    return false;
  }

  if (mainStatusPanelOpen) {
    // OK — пауза / продолжить трек (если музыки ещё нет — запускает выбранный/первый трек)
    if (okEdge) {
      mp3TogglePlay();
      lastButtonPress = millis();
      return false;                                // кадр рисуется дальше — значок обновится сразу
    }
    // ◄/► — громкость выбранной строки (с автоповтором)
    if (statusExtOpen && (leftNow || rightNow) && !(leftNow && rightNow)) {
      uint32_t now = millis();
      if (!lrHeld) { lrHeld = true; lrNext = now + 350; statusPanelAdjust(rightNow ? 1 : -1); }
      else if (now >= lrNext) { lrNext = now + 60; statusPanelAdjust(rightNow ? 1 : -1); }
      lastButtonPress = now;
      return false;                                // не «съедаем» кадр: полоса громкости двигается сразу, не после отпускания
    }
    if (!leftNow && !rightNow) lrHeld = false;
  }

  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (downNow && !mainStatusPanelOpen && !menuPanelBlocked) {
      mainStatusPanelOpen = true;
      lastButtonPress = millis();
      mainStatusPanelInputReady = false;
      return true;
    }
    if (downNow && mainStatusPanelOpen) {
      if (!statusExtOpen) { statusExtOpen = true; statusExtRow = 0; }       // шторка остаётся, выезжает доп. меню
      else if (statusExtRow == 0) statusExtRow = 0;
      lastButtonPress = millis();
      mainStatusPanelInputReady = false;
      return true;
    }
    if (upNow && mainStatusPanelOpen) {
      if (statusExtOpen && statusExtRow == 1) statusExtRow = 0;
      else if (statusExtOpen) { statusExtOpen = false; statusExtSave(); }
      else mainStatusPanelOpen = false;
      lastButtonPress = millis();
      mainStatusPanelInputReady = false;
      return true;
    }
  }
  return false;
}

void drawStatusPanel() {
  // Плавная анимация выезда/заезда
  if (millis() - lastStatusPanelAnim > 8) {
    lastStatusPanelAnim = millis();
    float targetY = mainStatusPanelOpen ? 0.0f : -STATUS_HIDE_Y;
    float delta = targetY - mainStatusPanelY;
    if (fabs(delta) > 0.15f) mainStatusPanelY += delta * 0.22f;
    else mainStatusPanelY = targetY;
    if (!mainStatusPanelOpen) { if (statusExtOpen) statusExtSave(); statusExtOpen = false; }
    float et = (mainStatusPanelOpen && statusExtOpen) ? 1.0f : 0.0f;
    float ed = et - statusExtAnim;
    if (fabs(ed) > 0.02f) statusExtAnim += ed * 0.3f; else statusExtAnim = et;
  }
  if (mainStatusPanelY <= -STATUS_HIDE_Y) { statusExtAnim = 0.0f; return; }       // спрятана — ничего не рисуем
  if (mainStatusPanelY >= (float)UI_H)  return;

  const int PH = STATUS_BASE_H;
  int drawY = (int)round(mainStatusPanelY);
  uiRefreshPalette();
  const UiPal keepPal = uiP;
  if (uiWin95()) { uiP.panel = uiP.bg; uiP.panelHi = W95_SHADOW; }
  display.fillRect(0, drawY, UI_W, PH, uiP.panel);
  display.fillRect(0, drawY + PH - 3, UI_W, 3, uiP.accent);

  // Время и дата (кешируются: Wi-Fi/NTP не должны тормозить кадр)
  static char cachedTimePanel[9] = "--:--:--";
  static char cachedDatePanel[11] = "--.--.----";
  static unsigned long lastPanelTimeUpdate = 0;
  if (millis() - lastPanelTimeUpdate > 500) {
    lastPanelTimeUpdate = millis();
    if (WiFi.status() == WL_CONNECTED) {
      if (!clockNtpSynced && millis() - clockNtpTryAt > 500) {
        configTzTime(CLOCK_TIMEZONES[clockCityIndex], "pool.ntp.org", "time.nist.gov", "time.google.com");
        clockNtpTryAt = millis();
        clockNtpSynced = true;
      }
      struct tm panelTime;
      if (getLocalTime(&panelTime, 5)) {
        strftime(cachedTimePanel, sizeof(cachedTimePanel), "%H:%M:%S", &panelTime);
        strftime(cachedDatePanel, sizeof(cachedDatePanel), "%d.%m.%Y", &panelTime);
      }
    }
  }
  // Время крупно (размер 3 = 18x24), дата под ним
  display.setTextSize(3);
  display.setTextColor(uiP.fg);
  display.setCursor(UI_PAD + 2, drawY + 8);
  display.print(cachedTimePanel);
  display.setTextSize(1);
  uiText(UI_PAD + 2, drawY + 40, cachedDatePanel, uiP.dim);

  // Питомец
  const char* face = petEmotion == 1 ? "(^>-<^)" : (petEmotion == 2 ? "(^-_-^)" : "(^._.^)");
  uiText(UI_PAD + 2, drawY + 54, "PET", uiP.accent2);
  uiText(UI_PAD + 2 + uiTextW("PET") + 8, drawY + 54, face, uiP.fg);   // правее надписи: по-русски «ПИТОМЕЦ» не перекрывает лицо

  // Иконки состояния (справа вверху)
  int ix = UI_W - UI_PAD;
  if (snlSdMounted || sdMounted) { uiGlyphSd(ix - 13, drawY + 6); ix -= 23; }
  if (WiFi.status() == WL_CONNECTED) { uiGlyphWifi(ix - 15, drawY + 8, uiP.ok); ix -= 25; }
  if (audioMusicState() == AM_PLAYING) uiGlyphNote(ix - 14, drawY + 6, uiP.accent2);
  else if (audioMusicState() == AM_PAUSED) uiGlyphPause(ix - 14, drawY + 7, 14, uiP.dim);

  // Память: внутренняя куча и PSRAM
  char mem[16];
  snprintf(mem, sizeof(mem), "RAM %uK", (unsigned)(ESP.getFreeHeap() / 1024));
  uiTextR(UI_W - UI_PAD, drawY + 40, mem, uiP.dim);
  snprintf(mem, sizeof(mem), "PSRAM %.1fM", ESP.getFreePsram() / 1048576.0f);
  uiTextR(UI_W - UI_PAD, drawY + 54, mem, uiP.dim);

  // Доп. меню: громкость звуков (SOUNDS) и музыки (MUSIC) — выезжает под шторкой
  int eh = (int)(STATUS_EXT_H * statusExtAnim + 0.5f);
  if (eh > 0) {
    int ey = drawY + STATUS_BASE_H;
    display.setClipRect(0, ey, UI_W, eh);
    display.fillRect(0, ey, UI_W, STATUS_EXT_H, uiP.panel);
    display.fillRect(0, ey + STATUS_EXT_H - 3, UI_W, 3, uiP.accent);
    for (int r = 0; r < 1; r++) {
      int y = ey + 5 + r * 18;
      bool sel = (statusExtRow == r);
      int v = r == 0 ? audioGetSfxVolume() : audioGetMusicVolume();
      if (sel) display.drawRoundRect(4, y - 3, UI_W - 8, 17, 5, uiP.accent);
      uiText(UI_PAD + 4, y + 2, "SOUND", sel ? uiP.fg : uiP.dim);
      uiBar(96, y + 3, 170, 7, (float)v / AUDIO_VOL_MAX, sel ? uiP.accent : uiP.dim, uiP.panelHi);
      char nb[6]; snprintf(nb, sizeof(nb), "%d", v);
      uiTextR(UI_W - UI_PAD - 4, y + 2, nb, sel ? uiP.fg : uiP.dim);
    }
    display.clearClipRect();
  }
  uiP = keepPal;
}


// ========== GAME OVER FUNCTION ==========
void gameOver(String game, int score, int eeAddr, int &highScore) {
  display.setWorldScale(1);                   // экран итогов рисуется в физических пикселях
  gameActive = false;
  carGameActive = false;
  flappyActive = false;
  arkanoidActive = false;
  tankGameActive = false;
  sGameActive = false;
  tetrisActive = false;

  // ========== ОЧКИ ПИТОМЦУ ==========
  petScore += 10;
  petHunger += 5;
  if (petHunger > 100) petHunger = 100;
  if (petScore > 9999) petScore = 9999;
  updatePetLevel();
  savePetData();
  petCareReward(2);

  // ========== РЕКОРД ==========
  bool isTetris = (game == "TETRIS");
  int prevBest = isTetris ? tetrisPrevBest : highScore;   // тетрис растит рекорд прямо во время игры
  storeRecord(eeAddr, score, highScore);
  int best = isTetris ? tetrisHighScore : highScore;
  bool newBest = score > prevBest && score > 0;

  display.resetViewport();                    // экран итогов рисуется на всей панели
  themeOverlay(true);                         // экран итогов — в цветах темы (changeState() ниже вернёт обычный режим)
  btnConsumeHeld();                           // кнопки, зажатые в момент проигрыша, не считаются
  unsigned long startTime = millis();
  while (millis() - startTime < 5000) {
    wrService();
    uiRefreshPalette();
    uiClear();
    unsigned long t = millis() - startTime;
    int off = (int)((1.0f - uiEase(t / 380.0f)) * 170.0f);         // карточка выезжает снизу
    const int cw = 240, cx0 = (UI_W - cw) / 2, cy0 = 12 + off, ch = 140;
    display.fillRoundRect(cx0, cy0, cw, ch, 12, uiP.panel);
    display.drawRoundRect(cx0, cy0, cw, ch, 12, newBest ? uiP.warn : uiP.bad);
    display.drawRoundRect(cx0 + 1, cy0 + 1, cw - 2, ch - 2, 11, newBest ? uiP.warn : uiP.bad);

    display.setTextSize(3);
    display.setTextColor(uiP.bad);
    display.setCursor((UI_W - 18 * (int)trLen(trs("GAME OVER"))) / 2, cy0 + 12);
    display.print("GAME OVER");
    display.setTextSize(1);

    uiTextC(UI_W / 2, cy0 + 46, game.c_str(), uiP.dim);
    display.drawFastHLine(cx0 + 20, cy0 + 60, cw - 40, uiP.line);
    uiText2(cx0 + 24, cy0 + 70, "Score: ", uiP.dim);
    char nb[16]; snprintf(nb, sizeof(nb), "%d", score);
    uiText2R(cx0 + cw - 24, cy0 + 70, nb, uiP.fg);
    uiText2(cx0 + 24, cy0 + 92, "BEST", uiP.dim);
    snprintf(nb, sizeof(nb), "%d", best);
    uiText2R(cx0 + cw - 24, cy0 + 92, nb, newBest ? uiP.warn : uiP.fg);
    uiTextC(UI_W / 2, cy0 + 120, "OK: AGAIN   BACK: MENU", uiP.dim);
    display.display();

    if (t > 400 && digitalRead(PIN_BTN_OK) == LOW) {   // после выезда карточки
      goReplayState = currentState;
      changeState(GAMES_MENU);
      return;
    }
    if (digitalRead(PIN_BTN_BACK) == LOW) {
      changeState(GAMES_MENU);
      return;
    }
    delay(5);
  }

  changeState(GAMES_MENU);
}


// ========== Setup ==========
// Пользовательские иконки категорий меню (26x26 px, 4 байта на строку)
const unsigned char iconUtilities[104] PROGMEM = {
  0x1f,0xff,0xfe,0x00, 0x20,0x00,0x01,0x00, 0x40,0x00,0x00,0x80, 0x87,0x03,0xfe,0x40,
  0x84,0x81,0x04,0x40, 0x82,0x41,0x04,0x40, 0xb1,0x21,0x04,0x40, 0xaa,0x20,0x88,0x40,
  0xa4,0x20,0x50,0x40, 0x90,0x20,0x50,0x40, 0x88,0x20,0x88,0x40, 0x87,0x11,0x24,0x40,
  0x80,0x89,0x74,0x40, 0x80,0x45,0x74,0x40, 0x9f,0xff,0xfe,0x40, 0x90,0x00,0x02,0x40,
  0x90,0x00,0x02,0x40, 0x90,0x3f,0x02,0x40, 0x90,0x12,0x02,0x40, 0x90,0x0c,0x02,0x40,
  0x90,0x00,0x02,0x40, 0x88,0x00,0x04,0x40, 0x87,0xff,0xf8,0x40, 0x40,0x00,0x00,0x80,
  0x20,0x00,0x01,0x00, 0x1f,0xff,0xfe,0x00
};
const unsigned char iconEntertainment[104] PROGMEM = {
  0x1f,0xff,0xfe,0x00, 0x20,0x01,0x09,0x00, 0x41,0x81,0x08,0x80, 0x83,0x01,0x08,0x40,
  0x82,0x19,0x08,0x40, 0x86,0x31,0x08,0x40, 0x8a,0x61,0x08,0x40, 0x84,0x41,0xf8,0x40,
  0x80,0x41,0x08,0x40, 0x80,0x41,0x08,0x40, 0x83,0xc1,0xf8,0x40, 0x86,0xc1,0x08,0x40,
  0x84,0x40,0x90,0x40, 0x86,0xc0,0x90,0x40, 0x83,0x80,0x60,0x40, 0x80,0x00,0x60,0x40,
  0x80,0x00,0x00,0x40, 0x8e,0x1c,0x1c,0x40, 0x82,0x37,0xf6,0x40, 0x82,0x22,0x22,0x40,
  0x84,0x37,0xf6,0x40, 0x84,0x3c,0x1e,0x40, 0x80,0x24,0x12,0x40, 0x44,0x38,0x0e,0x80,
  0x20,0x00,0x01,0x00, 0x1f,0xff,0xfe,0x00
};
const unsigned char iconInterface[104] PROGMEM = {
  0x1f,0xff,0xfe,0x00, 0x20,0x00,0x01,0x00, 0x40,0x00,0x00,0x80, 0x80,0x00,0x00,0x40,
  0x80,0x00,0x00,0x40, 0x80,0x00,0x1c,0x40, 0x87,0xff,0xf4,0x40, 0x87,0xff,0xf4,0x40,
  0x80,0x00,0x1c,0x40, 0x80,0x00,0x00,0x40, 0x80,0x00,0x00,0x40, 0x80,0x01,0xc0,0x40,
  0x87,0xff,0x40,0x40, 0x87,0xff,0x40,0x40, 0x80,0x01,0xc0,0x40, 0x80,0x00,0x00,0x40,
  0x80,0x00,0x00,0x40, 0x80,0x00,0x38,0x40, 0x87,0xff,0xe8,0x40, 0x87,0xff,0xe8,0x40,
  0x80,0x00,0x38,0x40, 0x80,0x00,0x00,0x40, 0x80,0x00,0x00,0x40, 0x40,0x00,0x00,0x80,
  0x20,0x00,0x01,0x00, 0x1f,0xff,0xfe,0x00
};

const unsigned char iconVolume[104] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x00, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x08, 0x40, 0x80, 0x04, 0x0c, 0x40, 0x80, 0x0c, 0x04, 0x40, 
 0x80, 0x3c, 0x26, 0x40, 0x80, 0x7c, 0x32, 0x40, 0x8f, 0xfc, 0x33, 0x40, 0x8f, 0xfc, 0x13, 0x40, 
 0x8f, 0xfc, 0x13, 0x40, 0x8f, 0xfc, 0x13, 0x40, 0x8f, 0xfc, 0x33, 0x40, 0x80, 0x7c, 0x32, 0x40, 
 0x80, 0x3c, 0x26, 0x40, 0x80, 0x1c, 0x04, 0x40, 0x80, 0x0c, 0x0c, 0x40, 0x80, 0x04, 0x08, 0x40, 
 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80, 
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};

static bool snlWallHook();

void setup() {
  Serial.begin(115200);
  uiBgHook = snlWallHook;
  snlPrevStage = esp_reset_reason() == ESP_RST_POWERON ? 0 : snlStage;
  snlStage = 0;
  alarmBootCheck();   // тихое пробуждение будильника: может сразу уснуть снова, не включая экран
#if SNL_USB_JOYSTICK
  usbDiskBoot();
  bleGpObj.bootUsb();                  // USB-геймпад: стек поднимается один раз, до остального
#endif
  
  // Страховка от «зависаний»: если loop() не возвращает управление 20 с, плата перезагружается
  // (вместо вечного зависания) и пишет в Serial, где остановилась. Долгие операции кормят таймер feedLoopWDT().
  {
    esp_task_wdt_config_t twdt = {};
    twdt.timeout_ms = 20000;
    twdt.idle_core_mask = 0;
    twdt.trigger_panic = true;
    esp_task_wdt_reconfigure(&twdt);
    enableLoopWDT();
  }

  snlSharedSpiBegin();                 // общая SPI-шина дисплея и SD-карты
  if (!display.begin()) {              // ST7789 320x170
    Serial.println("Display init failed");
    for (;;) delay(1000);
  }

  if (psramFound()) heap_caps_malloc_extmem_enable(1024);   // всё крупнее 1 КБ — в PSRAM

  if (!psramFound()) {                 // включена, но не запустилась (например, выбран QSPI вместо OPI)
    Serial.println("PSRAM not found: select Tools -> PSRAM -> OPI PSRAM");
    display.fillScreen(0);
    display.setTextColor(0xFFFF);
    display.setCursor(0, 0);
    display.println("NO PSRAM!");
    display.println("Tools > PSRAM >");
    display.println("OPI PSRAM");
    display.display();
    delay(4000);
  }

  pinMode(PIN_BTN_UP, INPUT_PULLUP);
  pinMode(PIN_BTN_DOWN, INPUT_PULLUP);
  pinMode(PIN_BTN_LEFT, INPUT_PULLUP);
  pinMode(PIN_BTN_RIGHT, INPUT_PULLUP);
  pinMode(PIN_BTN_OK, INPUT_PULLUP);
  pinMode(PIN_BTN_BACK, INPUT_PULLUP);
  pinMode(PIN_BTN_BOOT, INPUT_PULLUP);

  randomSeed(esp_random() ^ micros());
  loadHighScores();
  ledInit();     // светодиод GPIO48: погасить
  themeSync();
  uiRefreshPalette();
  loadBrightness();       // применяем сохранённую яркость сразу после старта дисплея
  loadSettings();
  pwBegin();              // пароль + индивидуальный номер из NVS (при первом запуске номер создаётся)
  biosBoot();             // BIOS: частота CPU и сторожевой таймер с самого старта
  audioBegin();           // I2S + MAX98357A: звук игр и музыка
  radioPrewarm();         // сетевая задача радио (стек 14 КБ) создаётся сразу, пока ОЗУ не фрагментирована, и больше не отдаётся
  mp3LoadSettings();      // громкость и режим плеера из EEPROM
  loadCustomBootLogo();   // boot-логотип, выбранный из /pictures на SD (копия во flash)
  fwBoot();               // запоминаем, какая прошивка работает в текущем слоте

  // Автоматически подключаемся к последней сохранённой Wi-Fi сети.
  initClock();
  if (biosWebAutostart()) wrStart();             // BIOS -> Advanced -> Peripheral Config -> Web Remote

#if WEB_REMOTE_AUTOSTART
  wrStart();                                   // веб-пульт сразу при включении (см. hardware_config.h)
  Serial.println(wrInfoText());
#endif
  
  bootStartTime = millis();
  petLastUpdate = millis();


  // ИНИЦИАЛИЗАЦИЯ ИКОНОК ГЛАВНОГО МЕНЮ
  menuIcons[0] = iconGames;
  menuIcons[1] = iconSettings;
  menuIcons[2] = iconPet;
  menuIcons[3] = iconUtilities;
  menuIcons[4] = iconApps;

  // Инициализация UTILITIES меню (порядок важен)
utilsNames[0] = "< FILES >";
utilsNames[1] = "< WEB INTERFACE >";
utilsNames[2] = "< WEATHER >";
utilsNames[3] = "< CLOCK >";
utilsNames[4] = "< COMMAND LINE >";
utilsNames[5] = "< STOPWATCH >";
utilsNames[6] = " < FLASHLIGHT > ";
utilsNames[7] = "< LED >";
utilsNames[8] = "< CALCULATOR >";
utilsNames[9] = "< 3D RENDER >";
utilsNames[10] = "< CODE >";
utilsNames[11] = "< USB DRIVE >";

utilsIcons[0] = iconFiles;
utilsIcons[1] = iconWeb;
utilsIcons[2] = iconWeather;
utilsIcons[3] = iconClock;
utilsIcons[4] = iconCmd;
utilsIcons[5] = iconStopwatch;
utilsIcons[6] = iconFlashlight;
utilsIcons[7] = iconLed;
utilsIcons[8] = iconCalculator;
utilsIcons[9] = iconOthers;
utilsIcons[10] = iconCode;
utilsIcons[11] = iconUsbDisk;
utilsNames[12] = "< NOTEPAD >";
utilsIcons[12] = iconNotepad;
utilsNames[13] = "< ALARM >";
utilsIcons[13] = iconAlarm;

// Инициализация ENTERTAINMENT меню
funNames[0] = "< JOYSTICK >";
funNames[1] = "< PAINT >";
funNames[2] = "< RANDOM GENERATOR >";
funNames[3] = "< SOUNDPAD >";
funNames[4] = "< MP3 PLAYER >";
funNames[5] = "< DENDY >";
funNames[6] = "< RADIO >";
funNames[7] = "< RUBIK CUBE >";

funIcons[0] = iconJoystick;
funIcons[1] = iconPaint;
funIcons[2] = iconRandom;
funIcons[3] = iconSoundPad;
funIcons[4] = iconMp3;
funIcons[5] = iconSdGames;
funIcons[6] = iconRadio;
funIcons[7] = iconRubik;

// Инициализация GAMES меню (названия игр)
gamesNames[0] = "< SNAKE >";
gamesNames[1] = "< PONG >";
gamesNames[2] = "< FLAPPY BIRD >";
gamesNames[3] = "< DINO >";
gamesNames[4] = "< TOWER >";
gamesNames[5] = "< ARKANOID >";
gamesNames[6] = "< RACING >";
gamesNames[7] = "< APPLE DASH >";
gamesNames[8] = "< TETRIS >";
gamesNames[9] = "< TANKS >";
gamesNames[10] = "< PACMAN >";
gamesNames[11] = "< MARIO >";
gamesNames[12] = "< FREERIDE >";
gamesNames[13] = "< DOOM >";


// Указатели на иконки
gamesIcons[0] = iconSnake;
gamesIcons[1] = iconPong;
gamesIcons[2] = iconFlappy;
gamesIcons[3] = iconDino;
gamesIcons[4] = iconTower;
gamesIcons[5] = iconArkanoid;
gamesIcons[6] = iconRacer;
gamesIcons[7] = iconPlatformer;
gamesIcons[8] = iconTetris;
gamesIcons[9] = iconTanks;
gamesIcons[10] = iconPacman;
gamesIcons[11] = iconMario;
gamesIcons[12] = iconFreeride;
gamesIcons[13] = iconDoom;


// Инициализация SETTINGS меню
settingsNames[0] = "< INTERFACE >";
settingsNames[1] = "< WIFI >";
settingsNames[2] = "< ABOUT >";
settingsNames[3] = "< RECORDS >";
settingsNames[4] = "< FIRMWARE >";
settingsNames[5] = "< PASSWORD >";

settingsIcons[0] = iconInterface;
settingsIcons[1] = iconWifi;
settingsIcons[2] = iconAbout;
settingsIcons[3] = iconRecords;
settingsIcons[4] = iconFirmware;
settingsIcons[5] = iconPassword;

// Инициализация INTERFACE меню (BOOT MUSIC и LANGUAGE обновляются динамически)
interfaceNames[0] = "< BOOT LOGO >";
interfaceNames[1] = "< BOOT SPEED >";
interfaceNames[2] = "< THEME >";
interfaceNames[3] = "< LANGUAGE: EN >";
interfaceNames[4] = "< BRIGHTNESS >";
interfaceNames[5] = "< STYLE >";
interfaceNames[6] = "< SCREENSAVER >";
interfaceNames[7] = "< VOLUME >";
interfaceNames[8] = "< CUSTOM THEME >";

interfaceIcons[0] = iconBootLogo;
interfaceIcons[1] = iconBootSpeed;
interfaceIcons[2] = iconTheme;
interfaceIcons[3] = iconLanguage;
interfaceIcons[4] = iconBrightness;
interfaceIcons[5] = iconMenuStyle;
interfaceIcons[6] = iconScreensaver;
interfaceIcons[7] = iconVolume;
interfaceIcons[8] = iconCustomTheme;
interfaceNames[9] = "< WALLPAPER >";
interfaceIcons[9] = iconWallpaper;


// Калькулятор — курсор на C (строка 3, столбец 1)
calcTargetX = 4;
calcTargetY = 3;
calcCursorX = 4;
calcCursorY = 3;
calcSmoothX = 5 + 4 * 39;  // как targetPixelX в runCalculator
calcSmoothY = 74 + 3 * 21;
lastCalcMove = millis();
lastCalcAnim = millis();

// --- BLE ---
  // Стек BLE поднимается лениво (только в Joystick) — до этого рекламу глушить нечем и незачем:
  // вызов ble_gap_adv_stop() до init() обращается к неинициализированному стеку.
#if !SNL_USB_JOYSTICK
  if (bleStackStarted && !bleJoystickActive && NimBLEDevice::getServer()) {   // только когда стек уже поднят и Joystick не открыт
    delay(100);
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    if (adv) adv->stop();
  }
#endif
}


// ========== Boot Animation ==========


void runBootAnimation() {
  // BIOS: три нажатия BACK во время загрузки. После первого нажатия окно загрузки продлевается,
  // чтобы успеть нажать остальные.
  static uint8_t biosTaps = 0;
  static bool prevBack = (digitalRead(PIN_BTN_BACK) == LOW);
  static unsigned long lastTap = 0;
  bool backNow = (digitalRead(PIN_BTN_BACK) == LOW);
  if (backNow && !prevBack) { biosTaps++; lastTap = millis(); }
  prevBack = backNow;
  if (biosTaps >= 3) {
    biosTaps = 0;
    sfxNoTone();
    freeBootLogoColor();
    changeState(BIOS_SETUP);
    return;
  }

  bool logoOn = biosLogoEnabled();
  unsigned long bootDuration = logoOn ? (unsigned long)(500 + (bootSpeed - 1) * 500) : 900UL;  // speed=1 → 500ms, speed=10 → 5000ms
  unsigned long endAt = bootStartTime + bootDuration;
  if (biosTaps > 0 && lastTap + 1200UL > endAt) endAt = lastTap + 1200UL;

  
  display.clearDisplay();
  if (whiteTheme) display.fillScreen(WHITE);
  setDrawColor();
  
  if (logoOn) {
    drawBootLogo(whiteTheme ? BLACK : WHITE);
  } else {                                        // POST-экран вместо логотипа (как у настоящего BIOS)
    display.setTextSize(1);
    display.setTextColor(whiteTheme ? BLACK : WHITE);
    display.setCursor(12, 12); display.print("SNL BIOS v" BIOS_VER);
    display.setCursor(12, 28); display.print("ESP32-S3  CPU ");
    display.print((unsigned)getCpuFrequencyMhz());
    display.setCursor(12, 44); display.print("RAM ");
    display.print((unsigned)(ESP.getFreePsram() / 1024));
    display.print("K OK");
  }
  display.display();
  
  if (millis() >= endAt) {
    biosTaps = 0;
    startSavedWifi();
    freeBootLogoColor();   // цветной логотип (25 КБ) после загрузки больше не нужен

    changeState(biosBootTarget());
  }
}
static bool ntpStarted = false;
// ========== Loop ==========
// ============================================================
// ЗАСТАВКА-ЧАСЫ в духе тактических наручных часов.
//  * крупное время ЧЧ:ММ толстыми 7-сегментными штрихами (2 px);
//  * вертикальная черта отделяет время от блока секунд;
//  * блок даты: DATE/ДАТА, день/месяц/год, день недели — с переводом на RU;
//  * справа: секунды крупно и подпись SEC/СЕК;
//  * фон — как у темы (чёрная/белая), всё одним цветом.
// Таймаут — Настройки -> Интерфейс -> SCREENSAVER (можно выключить).
// Любая кнопка будит экран (само нажатие дальше не передаётся).
// ============================================================
static bool anyButtonDown() {
  static const uint8_t pins[7] = {PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_OK, PIN_BTN_BACK, PIN_BTN_BOOT};
  for (int i = 0; i < 7; i++) if (digitalRead(pins[i]) == LOW) return true;
  return false;
}

static bool isIdleMenuState(int st) {
  return st == MAIN_MENU || st == GAMES_MENU || st == SETTINGS_MENU ||
         st == UTILS_MENU || st == FUN_MENU || st == INTERFACE_MENU;
}

#include "notepad.h"

#define IDLE_DIG_W 40
#define IDLE_DIG_H 78
#define IDLE_ST    7        // толщина штриха сегмента

static long long idleKey = -1;   // секунда*2 + половина секунды

static void idleClockReset() { idleKey = -1; }

// 7-сегментная цифра, штрих IDLE_ST
static void idleDigit(int x, int y, uint8_t d, uint16_t col) {
  static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  uint8_t m = SEG[d % 10];
  const int st = IDLE_ST, mid = y + IDLE_DIG_H / 2;
  const int w2 = IDLE_DIG_W - 2 * st;
  const int vh = mid - y - st - st / 2;                                              // высота вертикального штриха
  if (m & 0x01) display.fillRoundRect(x + st, y, w2, st, 2, col);                              // A
  if (m & 0x40) display.fillRoundRect(x + st, mid - st / 2, w2, st, 2, col);                   // G
  if (m & 0x08) display.fillRoundRect(x + st, y + IDLE_DIG_H - st, w2, st, 2, col);            // D
  if (m & 0x20) display.fillRoundRect(x, y + st, st, vh + 2, 2, col);                          // F
  if (m & 0x02) display.fillRoundRect(x + IDLE_DIG_W - st, y + st, st, vh + 2, 2, col);        // B
  if (m & 0x10) display.fillRoundRect(x, mid + st / 2 - 1, st, vh + 2, 2, col);                // E
  if (m & 0x04) display.fillRoundRect(x + IDLE_DIG_W - st, mid + st / 2 - 1, st, vh + 2, 2, col); // C
}

// текст с разрядкой; понимает UTF-8 (кириллица — 2 байта на символ)
static void idleText(int x, int y, const char* s, uint8_t size, uint8_t sp, uint16_t col) {
  display.setTextSize(size);
  display.setTextColor(col);
  int cx = x;
  while (*s) {
    int n = ((uint8_t)*s >= 0xC0) ? 2 : 1;
    char ch[3] = {s[0], (char)(n == 2 ? s[1] : 0), 0};
    display.setCursor(cx, y);
    display.print(ch);
    cx += (6 + sp) * size;
    s += n;
  }
}

static bool wallBlit();            // из notepad.h
static bool wallFlag(int i);
static void drawIdleClock() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);                              // секунды и микросекунды из одних часов
  const bool colonOn = tv.tv_usec < 500000;                // ":" загорается ровно с новой секундой
  const long long key = (long long)tv.tv_sec * 2 + (colonOn ? 0 : 1);
  if (key == idleKey) { delay(2); return; }
  idleKey = key;

  const bool win95 = menuStyle == MENU_DESKTOP;
  uint16_t fg = win95 ? (uint16_t)0xFFDF : whiteTheme ? BLACK : WHITE;

  time_t now = tv.tv_sec;
  struct tm t;
  bool ok = false;
  if (now > 1600000000L) { localtime_r(&now, &t); ok = true; }           // время после NTP

  display.clearDisplay();
  if (wallFlag(0) && wallBlit()) {                                                      // выбранные обои
    uint16_t* fb = (uint16_t*)display.getBuffer();                       // чуть затемняем, чтобы цифры читались
    for (int p = 0; p < UI_W * UI_H; p++) {
      const uint16_t c = __builtin_bswap16(fb[p]);
      fb[p] = __builtin_bswap16((uint16_t)((c >> 1) & 0x7BEF));
    }
    fg = 0xFFDF;
  }
  else if (win95) display.fillScreen(uiRGB(0, 128, 128));
  else if (whiteTheme) display.fillScreen(WHITE);                        // фон = тема

  // ---- время ЧЧ:ММ (цифры 40x78) ----
  int x = 12;
  const int y = 10;
  for (int i = 0; i < 4; i++) {
    if (ok) {
      uint8_t d = (i == 0) ? t.tm_hour / 10 : (i == 1) ? t.tm_hour % 10
                : (i == 2) ? t.tm_min / 10  : t.tm_min % 10;
      idleDigit(x, y, d, fg);
    } else {
      display.fillRect(x + 6, y + IDLE_DIG_H / 2 - 3, IDLE_DIG_W - 12, 6, fg);   // прочерк
    }
    x += IDLE_DIG_W + 8;
    if (i == 1) {                                                        // двоеточие
      if (!ok || colonOn) {
        display.fillRoundRect(x + 2, y + 22, 8, 8, 2, fg);
        display.fillRoundRect(x + 2, y + 48, 8, 8, 2, fg);
      }
      x += 20;
    }
  }

  // ---- линии-разделители: горизонталь под временем и вертикаль к секундам ----
  display.drawFastHLine(10, 100, 214, fg);
  display.drawFastVLine(236, 10, 150, fg);

  // ---- дата (всё переводится вместе с интерфейсом) ----
  static const char* WD_EN[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  static const char* WD_RU[7] = {"ВС", "ПН", "ВТ", "СР", "ЧТ", "ПТ", "СБ"};
  static const char* MN_EN[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                  "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  static const char* MN_RU[12] = {"ЯНВ", "ФЕВ", "МАР", "АПР", "МАЙ", "ИЮН",
                                  "ИЮЛ", "АВГ", "СЕН", "ОКТ", "НОЯ", "ДЕК"};
  idleText(12, 108, langRU ? "ДАТА" : "DATE", 1, 2, fg);
  if (ok) {
    char db[20];
    snprintf(db, sizeof(db), "%02d %s %04d", t.tm_mday,
             langRU ? MN_RU[t.tm_mon] : MN_EN[t.tm_mon], t.tm_year + 1900);
    idleText(12, 124, db, 2, 1, fg);
    idleText(12, 146, langRU ? WD_RU[t.tm_wday] : WD_EN[t.tm_wday], 2, 1, fg);
  }

  // ---- секунды справа ----
  char ss[3];
  if (ok) snprintf(ss, sizeof(ss), "%02d", t.tm_sec); else strcpy(ss, "--");
  display.setTextSize(4);
  display.setTextColor(fg);
  display.setCursor(250, 20);
  display.print(ss);
  display.setTextSize(1);
  idleText(252, 64, langRU ? "СЕК" : "SEC", 1, 3, fg);
  display.display();
}

// true — кадр обработан заставкой (в loop() надо выйти)
static bool idleForced = false;   // заставка запущена кнопкой BOOT (только из разрешённых меню)

static bool idleService() {
  if (!isIdleMenuState(currentState) && !idleForced) { idleActive = false; idleLastAct = millis(); return false; }
  bool any = anyButtonDown();
  if (idleActive) {
    if (!any) { drawIdleClock(); return true; }
    idleActive = false;                            // пробуждение: ждём отпускания кнопки
    idleForced = false;
    unsigned long w = millis();
    while (millis() - w < 1500 && anyButtonDown()) delay(10);
    lastButtonPress = millis();
    idleLastAct = millis();
    mainStatusPanelOpen = false; mainStatusPanelY = -STATUS_HIDE_Y; mainStatusPanelInputReady = false;
    display.resetViewport();                       // меню рисуются на всей панели
    return true;
  }
  if (any) { idleLastAct = millis(); return false; }
  if (idleUnits && millis() - idleLastAct >= (unsigned long)idleUnits * 5000UL) {
    idleActive = true;
    idleLastDrawSec = -2;
    idleClockReset();                              // начинаем полёт из угла
    mainStatusPanelOpen = false; mainStatusPanelY = -STATUS_HIDE_Y;
    drawIdleClock();
    return true;
  }
  return false;
}

// ---------- экран настройки таймаута ----------
static const uint8_t IDLE_PRESETS[] = {0, 1, 2, 3, 4, 6, 9, 12, 18, 24, 36, 60};   // шаги по 5 с: выкл,5,10,15,20,30,45,60,90,120,180,300 с
#define IDLE_PRESET_COUNT (sizeof(IDLE_PRESETS) / sizeof(IDLE_PRESETS[0]))
static int idleTmpIdx = 3;

void initIdleSettings() {
  idleTmpIdx = 3;
  for (size_t i = 0; i < IDLE_PRESET_COUNT; i++) if (IDLE_PRESETS[i] == idleUnits) idleTmpIdx = i;
}

void runIdleSettings() {
  if (millis() - lastButtonPress > 150) {
    if ((digitalRead(PIN_BTN_UP) == LOW || digitalRead(PIN_BTN_RIGHT) == LOW) && idleTmpIdx < (int)IDLE_PRESET_COUNT - 1) {
      idleTmpIdx++; lastButtonPress = millis();
    }
    if ((digitalRead(PIN_BTN_DOWN) == LOW || digitalRead(PIN_BTN_LEFT) == LOW) && idleTmpIdx > 0) {
      idleTmpIdx--; lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_OK) == LOW) {
      idleUnits = IDLE_PRESETS[idleTmpIdx];
      EEPROM.write(EE_IDLE, idleUnits);
      EEPROM.commit();
      changeState(SETTINGS_MENU);
      lastButtonPress = millis();
      return;
    }
  }

  uiRefreshPalette();
  uiClear();
  uiHeader("SCREENSAVER", uiP.accent);
  uiText(UI_PAD + 4, UI_BODY_Y + 8, "IDLE TIME:", uiP.dim);
  int sec = IDLE_PRESETS[idleTmpIdx] * 5;
  char v[16];
  if (sec == 0)            snprintf(v, sizeof(v), "%s", trs("OFF"));
  else if (sec < 60)       snprintf(v, sizeof(v), "%d s", sec);
  else if (sec % 60 == 0)  snprintf(v, sizeof(v), "%d min", sec / 60);
  else                     snprintf(v, sizeof(v), "%d:%02d min", sec / 60, sec % 60);
  uiTextBigC(UI_W / 2, UI_BODY_Y + 36, v, uiP.accent, 4);
  const int n = (int)IDLE_PRESET_COUNT;                      // ряд точек: где мы среди вариантов
  int pitch = 20, x0 = (UI_W - (n - 1) * pitch) / 2;
  for (int i = 0; i < n; i++) {
    int cx = x0 + i * pitch;
    if (i == idleTmpIdx) display.fillCircle(cx, UI_BODY_Y + 100, 6, uiP.accent);
    else display.fillCircle(cx, UI_BODY_Y + 100, 3, i < idleTmpIdx ? uiP.dim : uiP.line);
  }
  uiFooter("UP/DOWN:CHANGE  OK:SAVE");
  display.display();
}

// ---------- экран выбора вида меню ----------
static int styleCursor = 0;

void initStyleMenu() { styleCursor = menuStyle % MENU_STYLES; }

// Схематичный предпросмотр вида меню (140x104 px) в правой части экрана
static void drawStylePreview(int st, int x, int y) {
  const int w = 150, h = 112;
  display.fillRoundRect(x, y, w, h, 8, uiP.panel);
  display.drawRoundRect(x, y, w, h, 8, uiP.line);
  if (st == 0) {                                  // сетка 4x2 с курсором
    for (int i = 0; i < 8; i++) {
      int px = x + 10 + (i % 4) * 34, py = y + 14 + (i / 4) * 46;
      if (i == 1) display.fillRoundRect(px - 2, py - 2, 32, 42, 6, uiP.accent);
      display.fillRoundRect(px + 4, py + 4, 20, 20, 3, i == 1 ? uiP.bg : uiP.dim);
      display.fillRect(px + 4, py + 29, 20, 3, i == 1 ? uiP.bg : uiP.line);
    }
  } else if (st == 1) {                           // карусель: ряд плиток, центральная крупнее и цветная
    display.fillRoundRect(x + 8,  y + 26, 32, 32, 6, uiP.panelHi);
    display.fillRoundRect(x + 54, y + 16, 44, 44, 8, uiTileColor(1));
    display.fillRoundRect(x + 110, y + 26, 32, 32, 6, uiP.panelHi);
    display.fillRoundRect(x + 48, y + 72, 56, 6, 3, uiP.dim);
    for (int i = 0; i < 5; i++) display.fillRoundRect(x + 48 + i * 12, y + 92, 7, 4, 2, i == 2 ? uiP.accent : uiP.line);
  } else if (st == 2) {                           // список: строки, средняя выделена цветной полосой
    for (int i = 0; i < 5; i++) {
      int ry = y + 8 + i * 19;
      if (i == 2) display.fillRoundRect(x + 8, ry - 2, w - 26, 16, 4, uiTileColor(1));
      else display.fillRoundRect(x + 16, ry + 4, (i & 1) ? 70 : 92, 4, 2, uiP.dim);
    }
    display.fillRect(x + w - 10, y + 10, 4, 92, uiP.line);
    display.fillRect(x + w - 10, y + 44, 4, 24, uiP.accent);
  } else if (st == 4) {                           // рабочий стол: значки, список и стрелка
    for (int i = 0; i < 5; i++) display.fillRoundRect(x + 8 + i * 18, y + 8, 16, 16, 4, uiTileColor(i));
    display.fillRoundRect(x + 8, y + 28, 70, 72, 4, uiP.panelHi);
    for (int i = 0; i < 5; i++) display.fillRect(x + 14, y + 36 + i * 13, 50, 3, i == 1 ? uiP.accent : uiP.dim);
    display.fillTriangle(x + 58, y + 49, x + 58, y + 68, x + 72, y + 62, uiP.fg);
  } else {                                        // боковое: крупная плитка слева, название справа
    display.fillRoundRect(x + 10, y + 12, 52, 88, 8, uiTileColor(1));
    display.fillRoundRect(x + 72, y + 34, 60, 6, 3, uiP.fg);
    display.fillRoundRect(x + 72, y + 48, 40, 6, 3, uiP.fg);
    display.fillRoundRect(x + 72, y + 66, 24, 6, 3, uiTileColor(1));
  }
}

void runStyleMenu() {
  if (millis() - lastButtonPress > 150) {
    if ((digitalRead(PIN_BTN_UP) == LOW || digitalRead(PIN_BTN_LEFT) == LOW) && styleCursor > 0) {
      styleCursor--; lastButtonPress = millis();
    }
    if ((digitalRead(PIN_BTN_DOWN) == LOW || digitalRead(PIN_BTN_RIGHT) == LOW) && styleCursor < MENU_STYLES - 1) {
      styleCursor++; lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_OK) == LOW) {
      menuStyle = styleCursor;
      EEPROM.write(EE_MENU_STYLE, menuStyle);
      EEPROM.commit();
      changeState(SETTINGS_MENU);                 // -> меню «Интерфейс», уже в новом виде
      lastButtonPress = millis();
      return;
    }
  }

  static const char* const NAMES[MENU_STYLES] = {"GRID", "CAROUSEL", "LIST", "SIDEBAR", "WINDOWS 95"};
  uiRefreshPalette();
  uiClear();
  uiHeader("STYLE", uiP.accent);
  for (int i = 0; i < MENU_STYLES; i++) {
    int y = UI_BODY_Y + 2 + i * 25;
    bool cur = (i == styleCursor);
    display.fillRoundRect(UI_PAD, y, 140, 23, 7, cur ? uiTileColor(i) : uiP.panel);
    display.drawRoundRect(UI_PAD, y, 140, 23, 7, cur ? uiTileColor(i) : uiP.line);
    uiText2(UI_PAD + 10, y + 4, NAMES[i], cur ? uiP.bg : uiP.fg);
    if (i == menuStyle) display.fillCircle(UI_PAD + 126, y + 11, 4, cur ? uiP.bg : uiP.ok);       // применённый сейчас вид
  }
  drawStylePreview(styleCursor, 164, UI_BODY_Y + 8);
  uiFooter("OK:SET  BACK:CANCEL");
  display.display();
}

// ============================================================
// Wi-Fi и время: держим подключение и синхронизацию с ЛЮБОГО экрана,
// а не только в приложении часов. Вызывается из loop() каждую итерацию.
// ============================================================
static unsigned long netNtpTryMs  = 0;

static void netKeepAlive() {
  if (WiFi.getMode() == WIFI_OFF) return;              // Wi-Fi выключен пользователем/на время распаковки
  if (WiFi.status() == WL_CONNECTED) {
    if (netWifiNext > 0) netWifiGood = netWifiNext - 1;   // запоминаем рабочую сеть
    // время ещё не получено — повторяем запрос к NTP, пока часы не встанут
    if (time(nullptr) < 1600000000L && millis() - netNtpTryMs > 20000) {
      netNtpTryMs = millis();
      configTzTime(CLOCK_TIMEZONES[clockCityIndex], "pool.ntp.org", "time.google.com", "time.cloudflare.com");
      ntpStarted = true;
    }
    return;
  }
  // Точка веб-пульта поднята всегда (WEB_REMOTE_AUTOSTART), поэтому мешаем ей только если к ней никто не подключён
  const bool apBusy = (WiFi.getMode() & WIFI_MODE_AP) && WiFi.softAPgetStationNum() > 0;
  if (currentState == NES_APP && nesSys) return;        // во время игры не трогаем радио: это дёргает звук
  if (wrEnabled && (WiFi.getMode() & WIFI_MODE_AP)) return;   // при веб-интерфейсе роутер не переподключаем
  if (currentState == WIFI_SETUP) return;              // пользователь сам сканирует/подключается — WiFi.begin() сорвал бы скан
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
  if (millis() - netWifiTryMs < (apBusy ? 60000UL : 15000UL)) return;   // с телефоном на точке пробуем реже         // пробуем переподключиться раз в 15 с
  netWifiTryMs = millis();
  const int count = getSavedWifiCount();
  if (count <= 0 || isWifiDisabledByUser()) return;
  WiFi.disconnect(false, false);                       // сбрасываем зависшую попытку
  delay(100);                                          // отключение асинхронное - даём ему завершиться
  startSavedWifiIndex(netWifiNext % count);            // по очереди все сохранённые сети
}

// ---------- кнопка BOOT (GPIO0) ----------
//  короткое нажатие в разрешённых меню -> заставка; в JOYSTICK BOOT выходит в меню развлечений
//  удержание > 1 с   -> сон, только в меню (главное/игры/настройки/утилиты/развлечения); проснуться — нажать BOOT
static bool bootArmed = false;      // после пробуждения/включения ждём, пока BOOT отпустят
static bool bootDown = false, bootLongDone = false, bootWasIdle = false;
static bool bootAllowedAtPress = false;
static bool bootPressedInJoystick = false;
static unsigned long bootT0 = 0;

static volatile bool bootWakeFlag = false;
static void IRAM_ATTR bootWakeIsr() { bootWakeFlag = true; }

// Сон с ВКЛЮЧЁННЫМ Wi-Fi: соединение не рвётся.
// Экран гаснет, CPU падает до 80 МГц, Wi-Fi уходит в modem-sleep. Если в ядре есть Power Management
// (esp_pm_configure вернул OK) — включается автоматический light sleep между задачами (минимальный ток).
// BOOT будит; состояние, RAM и Wi-Fi сохраняются, перезагрузки нет.
static void bootDeepSleep() {
  display.setPanelPower(false);            // экран гаснет сразу
  mp3PauseForSleep();                                                            // музыка — на паузу
  fmSdUnmount();                                                                 // карта не должна быть смонтирована
  ledForceOff();                                                                 // светодиод гаснет на время сна
  while (digitalRead(PIN_BTN_BOOT) == LOW) delay(10);          // ждём, пока BOOT отпустят
  delay(150);

  uint32_t oldCpu = getCpuFrequencyMhz();
  wifi_ps_type_t oldPs = WIFI_PS_MIN_MODEM;
  bool wifiOn = (WiFi.getMode() != WIFI_OFF);
  if (wifiOn) { esp_wifi_get_ps(&oldPs); esp_wifi_set_ps(WIFI_PS_MAX_MODEM); }   // Wi-Fi остаётся, но «дремлет» между маяками

  esp_pm_config_t pm;
  memset(&pm, 0, sizeof(pm));
  pm.max_freq_mhz = 80;
  pm.min_freq_mhz = 80;
  pm.light_sleep_enable = true;
  bool pmOk = (esp_pm_configure(&pm) == ESP_OK);           // авто light sleep (если ядро собрано с CONFIG_PM_ENABLE)
  if (!pmOk && oldCpu > 80) setCpuFrequencyMhz(80);        // иначе просто понижаем частоту

  gpio_wakeup_enable((gpio_num_t)PIN_BTN_BOOT, GPIO_INTR_LOW_LEVEL);     // BOOT будит CPU из light sleep
  esp_sleep_enable_gpio_wakeup();
  bootWakeFlag = false;
  attachInterrupt(digitalPinToInterrupt(PIN_BTN_BOOT), bootWakeIsr, FALLING);

  while (!bootWakeFlag && digitalRead(PIN_BTN_BOOT) != LOW && !alarmDue()) {   // будильник тоже будит
    netKeepAlive();                                        // Wi-Fi/NTP продолжают жить
    delay(50);                                             // во время delay() чип спит
  }

  detachInterrupt(digitalPinToInterrupt(PIN_BTN_BOOT));
  gpio_wakeup_disable((gpio_num_t)PIN_BTN_BOOT);
  if (pmOk) {
    pm.max_freq_mhz = oldCpu; pm.min_freq_mhz = oldCpu; pm.light_sleep_enable = false;
    esp_pm_configure(&pm);
  } else if (oldCpu > 80) setCpuFrequencyMhz(oldCpu);
  if (wifiOn) esp_wifi_set_ps(oldPs);

  while (digitalRead(PIN_BTN_BOOT) == LOW) delay(10);          // дождаться отпускания BOOT после пробуждения
  delay(150);
  display.setPanelPower(true);
  bootDown = false;
  bootArmed = false;                                       // новое нажатие BOOT учитываем только после отпускания
  idleActive = false; idleForced = false; idleLastAct = millis();   // вернулись туда, где были
}

// Кнопка BOOT (короткое нажатие: заставка, долгое: сон)
// работает только в этих шести меню — ни в приложениях, ни в играх,
// ни в настройках отдельных функций заставка не запускается.
static bool bootScreensaverAllowed() {
  return currentState == MAIN_MENU || currentState == GAMES_MENU ||
         currentState == SETTINGS_MENU || currentState == UTILS_MENU ||
         currentState == FUN_MENU || currentState == INTERFACE_MENU;
}
static bool bootSleepAllowed() {
  return bootScreensaverAllowed();
}

static void bootScreensaver() {
  idleForced = true;
  idleActive = true;
  idleLastDrawSec = -2;
  idleClockReset();
  mainStatusPanelOpen = false; mainStatusPanelY = -STATUS_HIDE_Y;
  drawIdleClock();
}

static void bootButtonService() {
  bool low = (digitalRead(PIN_BTN_BOOT) == LOW);
  if (!bootArmed) { if (!low) bootArmed = true; return; }   // после пробуждения BOOT ещё нажат — не реагируем
  if (currentState == STARTUP || cmdScreenOff) { bootDown = false; return; }
  if (low && !bootDown) {
    bootDown = true; bootLongDone = false; bootT0 = millis();
    bootWasIdle = idleActive;
    // Разрешение фиксируем именно в момент нажатия, а не отпускания:
    // выход из приложения в меню той же кнопкой не должен запускать заставку.
    bootPressedInJoystick = (currentState == JOYSTICK_APP);
    bootAllowedAtPress = bootScreensaverAllowed();
  } else if (low && bootDown) {
    if (!bootPressedInJoystick && bootAllowedAtPress && !bootLongDone &&
        millis() - bootT0 >= 1000 && bootSleepAllowed()) {
      bootLongDone = true;
      bootDeepSleep();
    }
  } else if (!low && bootDown) {
    bootDown = false;
    unsigned long held = millis() - bootT0;
    if (!bootPressedInJoystick && bootAllowedAtPress && !bootLongDone &&
        held >= 40 && !bootWasIdle && !idleActive &&
        bootScreensaverAllowed()) bootScreensaver();
    bootAllowedAtPress = false;
    bootPressedInJoystick = false;
  }
}

static void saveRecordOnExit();
static bool pauseOkArmed = false;   // OK нажат на паузе, ждём отпускания

static void loopFrame();

void loop() {
  btnLatchService();
  const unsigned long mark = lastButtonPress;
  loopFrame();
  // Кто-то обработал нажатие, а BACK всё ещё держат — это же нажатие второй раз не сработает.
  // Кроме джойстика и игры в Dendy: там удержание BACK — это удержание кнопки B.
  if (lastButtonPress != mark && currentState != JOYSTICK_APP &&
      !(currentState == NES_APP && nesMode == NES_PLAY)) btnConsume(5);
  if (goReplayState >= 0) { const int s = goReplayState; goReplayState = -1; goReplay(s); }
}

static void loopFrame() {
  // Раньше здесь рекламу глушили сразу после begin(): задача BleGamepad ещё не успевала поднять стек, и «стоп»
  // ломал запуск (в Joystick горело «НЕ ВИДЕН»). Вне Joystick рекламу гасит bleAdvWatch() — уже когда стек поднят.
  updateBLEGamepad();

  fwTick();      // подтверждение OTA-прошивки после нескольких секунд стабильной работы (откат при сбое)

  ledService();  // светодиод GPIO48: эффекты работают в фоне, даже когда приложение LED закрыто
  snlStage = 2;
  wrService();   // веб-пульт: обслуживание сервера и виртуальных кнопок (если включён командой snldo web)
  snlStage = 3;
  wifiApService();   // мини-DNS точки доступа (телефоны проверяют «есть ли интернет»)
  bleWifiRestoreService();   // вернуть Wi-Fi после выхода из Joystick (когда освободилась память)
  bleAdvWatch();     // реклама BLE только в приложении Joystick — иначе она отнимает эфир у Wi-Fi
#if WEB_REMOTE_AUTOSTART
  {
    static unsigned long wrInfoAt = 0;         // напоминание в Serial: как подключиться, если экрана нет
    if (wrEnabled && millis() - wrInfoAt > 10000) { wrInfoAt = millis(); Serial.println(wrInfoText()); }
  }
#endif

  snlStage = 1;
  netKeepAlive();   // Wi-Fi + NTP с любого экрана (меню, игры, заставка, boot)

  snlStage = 4;
  mp3Service();     // автопереход на следующий трек (музыка играет и вне экрана плеера)
  radioService();   // интернет-радио: запуск/остановка потока, ошибки (работает и вне экрана радио)

  snlStage = 5;
  bootButtonService();   // кнопка BOOT: заставка / глубокий сон
  alarmService();        // будильник: звонок с любого экрана

  // snldo screen off: экран погашен, любая кнопка включает его обратно (само нажатие не передаётся дальше)
  if (cmdScreenOff) {
    const uint8_t offPins[6] = {PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_OK, PIN_BTN_BACK};
    bool anyDown = false;
    for (int i = 0; i < 6; i++) if (digitalRead(offPins[i]) == LOW) anyDown = true;
    if (!anyDown) { delay(20); return; }
    display.setPanelPower(true);
    cmdScreenOff = false;
    unsigned long wakeAt = millis();
    while (millis() - wakeAt < 1500) {          // дождаться отпускания кнопки
      bool still = false;
      for (int i = 0; i < 6; i++) if (digitalRead(offPins[i]) == LOW) still = true;
      if (!still) break;
      delay(10);
    }
    lastButtonPress = millis();
    return;
  }

  // NTP и переподключение Wi-Fi обслуживает netKeepAlive() выше

  if (currentState == STARTUP) {
    runBootAnimation();
    return;
  }
  
  updatePet();

  if (idleService()) return;   // заставка-часы после простоя в меню

  // ========== ПАУЗА В ИГРАХ ==========
if (currentState == SNAKE || currentState == PONG || currentState == CAR || 
    currentState == DINO || currentState == SHOOTER || currentState == FLAPPY || 
    currentState == ARKANOID || currentState == TANKS || currentState == TETRIS ||
    currentState == FREERIDE || currentState == TOWER) {
  
  if (currentState == ARKANOID && arkInMenu && digitalRead(PIN_BTN_BACK) == LOW && millis() - lastButtonPress > DEBOUNCE_DELAY) {
    changeState(GAMES_MENU);
    lastButtonPress = millis();
    return;
  }
  if (digitalRead(PIN_BTN_BACK) == LOW && millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (gamePaused) {
      saveRecordOnExit();
      pauseOkArmed = false;
      gamePaused = false;
      gameActive = false;
      changeState(GAMES_MENU);
      lastButtonPress = millis();
      return;
    } else {
      gamePaused = true;
      lastButtonPress = millis();
      return;
    }
  }
  
  if (gamePaused && digitalRead(PIN_BTN_OK) == LOW && millis() - lastButtonPress > DEBOUNCE_DELAY) pauseOkArmed = true;
  if (gamePaused && pauseOkArmed && digitalRead(PIN_BTN_OK) != LOW) {
    pauseOkArmed = false;
    gamePaused = false;
    lastButtonPress = millis();
    return;
  }
  
  if (gamePaused) {
    // Рисуем паузу ПОВЕРХ игры (без очистки)
    drawPauseScreen();
    display.display();  // ← обновляем экран, чтобы показать паузу
    return;
  }
}

  if (digitalRead(PIN_BTN_BACK) == LOW && millis() - lastButtonPress > DEBOUNCE_DELAY) {
    // Специальная обработка для CMD и CMD_RESULT
    if (currentState == CMD_LINE) {
      changeState(APPS_MENU);
      lastButtonPress = millis();
      return;
    }
    if (currentState == CMD_RESULT) {
      changeState(CMD_LINE);
      lastButtonPress = millis();
      return;
    }
     if (currentState == SOUND_PAD) {        
      changeState(APPS_MENU);
      lastButtonPress = millis();
      return;
    }
    if (currentState == INTERFACE_MENU || currentState == IDLE_SETTINGS || currentState == STYLE_MENU) {
      changeState(SETTINGS_MENU);
      lastButtonPress = millis();
      return;
    }
    if (currentState == BRIGHTNESS_SETTINGS) {
      applyBrightnessLevel(brightLevel);   // отмена: возвращаем сохранённую яркость
      changeState(SETTINGS_MENU);
      lastButtonPress = millis();
      return;
    }
    if (currentState == BOOT_SPEED_SETTINGS) {    
      changeState(SETTINGS_MENU);
      lastButtonPress = millis();
      return;
    }
    if (currentState == RENDER_3D) {    
      changeState(APPS_MENU);
      lastButtonPress = millis();
      return;
    }

}
  if (digitalRead(PIN_BTN_BACK) == LOW && millis() - lastButtonPress > DEBOUNCE_DELAY && !dtwinWantsBack() && !rndPadOpen) {
    if (currentState != MAIN_MENU && currentState != STARTUP && currentState != PET_MENU && currentState != PET_FEED && currentState != WIFI_SETUP && currentState != JOYSTICK_APP && currentState != BOOT_LOGO_SETTINGS && currentState != FILE_MANAGER && currentState != WEATHER_APP && currentState != PAINT && currentState != FW_UPDATE && currentState != NES_APP && currentState != MP3_PLAYER && currentState != RADIO_APP && currentState != VOLUME_SETTINGS && currentState != BIOS_SETUP && currentState != PASSWORD_MENU && currentState != LOCK_SCREEN && currentState != LED_APP && currentState != CUSTOM_THEME && currentState != USB_DISK && currentState != NOTEPAD && currentState != WALLPAPER && currentState != DOOM && currentState != PACMAN && currentState != MARIO && currentState != ALARM_APP && currentState != RUBIK) {
      if (currentState == SNAKE || currentState == PONG || currentState == CAR || 
          currentState == DINO || currentState == SHOOTER || currentState == FLAPPY || 
          currentState == ARKANOID || currentState == TANKS ) {
        changeState(GAMES_MENU);
      }
      else if (currentState == THEME_SETTINGS || currentState == SHOW_RECORDS || currentState == CODE_VIEWER || currentState == WEB_REMOTE) {
        changeState(SETTINGS_MENU);
      }
      else if (currentState == STOPWATCH || currentState == FLASHLIGHT || 
               currentState == CALCULATOR || currentState == RANDOM_GEN || currentState == CLOCK || currentState == WEATHER_APP) {
        changeState(APPS_MENU);
      }
      else if (currentState == ABOUT) {
        changeState(SETTINGS_MENU);
      }
      else {
        changeState(MAIN_MENU);
      }
      lastButtonPress = millis();
      return;
    }
  }
  
  if (codeScrolling && millis() - lastCodeScroll > 40) {
    lastCodeScroll = millis();
    codeLine++;
  }
  
  switch (currentState) {
    case MAIN_MENU: runMainMenu(); break;
    case GAMES_MENU: runGamesMenu(); break;
    case SETTINGS_MENU: runSettingsMenu(); break;
    case UTILS_MENU: runUtilsMenu(); break;
    case FUN_MENU: runFunMenu(); break;
    case INTERFACE_MENU: runInterfaceMenu(); break;
    case SNAKE: runSnake(); break;
    case PONG: runPong(); break;
    case CAR: runCarGame(); break;
    case DINO: runDinoGame(); break;
    case SHOOTER: runShooter(); break;
    case FLAPPY: runFlappy(); break;
    case ARKANOID: runArkanoid(); break;
    case TANKS: runTanks(); break;
    case STOPWATCH: runStopwatch(); break;
    case FLASHLIGHT: runFlashlight(); break;
    case CALCULATOR: runCalculator(); break;
    case RANDOM_GEN: runRandomGen(); break;
    case CODE_VIEWER: runCodeViewer(); break;
    case PET_MENU: runPetMenu(); break;
    case PET_FEED: runFeedGame(); break;
    case ABOUT: runAbout(); break;
    case SHOW_RECORDS: showRecords(); break;
    case THEME_SETTINGS: runThemeSettings(); break;
    case CMD_LINE: runCmdLine(); break;
    case CMD_RESULT: runCmdResult(); break;
    case SOUND_PAD: runSoundPad(); break;
    case BOOT_SPEED_SETTINGS: runBootSpeedSettings(); break;
    case MP3_PLAYER: runMP3Player(); break;
    case RADIO_APP: runRadio(); break;
    case VOLUME_SETTINGS: runVolumeSettings(); break;
    case USB_DISK: runUsbDisk(); break;
    case NOTEPAD: runNotepad(); break;
    case WALLPAPER: runWallpaper(); break;
    case ALARM_APP: runAlarm(); break;
    case RENDER_3D: runRender3D(); break;
    case TETRIS: runTetris(); break;
    case DOOM: runDoom(); break;
    case CLOCK: runClock(); break;
    case WIFI_SETUP: runWifiSetup(); break;
    case JOYSTICK_APP: runJoystickApp(); break;
    case BOOT_LOGO_SETTINGS: runBootLogoSettings(); break;
    case FILE_MANAGER: runFileManager(); break;
    case PAINT: runPaint(); break;
    case WEB_REMOTE: runWebRemote(); break;
    case FREERIDE: runFreeride(); break;
    case PACMAN: runPacman(); break;
    case TOWER: runTower(); break;
    case MARIO: runMario(); break;
    case WEATHER_APP: runWeather(); break;
    case BRIGHTNESS_SETTINGS: runBrightnessSettings(); break;
    case IDLE_SETTINGS: runIdleSettings(); break;
    case STYLE_MENU: runStyleMenu(); break;
    case FW_UPDATE: runFirmware(); break;
    case NES_APP: runNes(); break;
    case BIOS_SETUP: runBios(); break;
    case PASSWORD_MENU: runPasswordMenu(); break;
    case LOCK_SCREEN: runLockScreen(); break;
    case LED_APP: runLedApp(); break;
    case RUBIK: runRubik(); break;
    case CUSTOM_THEME: runCustomTheme(); break;
    default: break;
  }
}

// Куда вернуться из экрана: старые вызовы changeState(APPS_MENU)/changeState(SETTINGS_MENU)
// автоматически направляются в нужное новое меню.
static int remapMenuTarget(int state) {
  if (state == APPS_MENU) {
    switch (currentState) {
      case JOYSTICK_APP: case PAINT: case RANDOM_GEN: case SOUND_PAD: case MP3_PLAYER: case NES_APP: case RADIO_APP:
        return FUN_MENU;
      default: return UTILS_MENU;
    }
  }
  if (state == SETTINGS_MENU) {
    switch (currentState) {
      case THEME_SETTINGS: case BRIGHTNESS_SETTINGS: case BOOT_SPEED_SETTINGS: case BOOT_LOGO_SETTINGS: case IDLE_SETTINGS: case STYLE_MENU: case VOLUME_SETTINGS:
        return INTERFACE_MENU;
      case CODE_VIEWER: case WEB_REMOTE:
        return UTILS_MENU;
      default: return SETTINGS_MENU;
    }
  }
  return state;
}

static void frsStop();
void changeState(int state) {
  if (currentState == FREERIDE && state != FREERIDE) frsStop();
  if (currentState == ALARM_APP && state != ALARM_APP) alarmExit();
  state = remapMenuTarget(state);
  state = pwGuard(state);                                         // пока устройство заблокировано, любой переход ведёт на экран блокировки
  if (state != currentState) { btnConsumeHeld(); rndPadOpen = false; }   // кнопка, открывшая экран, в нём не действует
  if (state == LOCK_SCREEN && currentState != LOCK_SCREEN) pwLockEnter();
  if (state == ABOUT && currentState != ABOUT) pwAboutEnter();
  if (state != MAIN_MENU && state != GAMES_MENU && state != SETTINGS_MENU &&
      state != UTILS_MENU && state != FUN_MENU && state != INTERFACE_MENU) {
    idleForced = false;
    if (idleActive) { idleActive = false; idleLastAct = millis(); }
  }
  if (currentState == THEME_SETTINGS && state != THEME_SETTINGS && themeDirty) { saveTheme(); themeDirty = false; }
  if (currentState == RANDOM_GEN && state != RANDOM_GEN) saveRandomRange();
  if (currentState == RUBIK && state != RUBIK) rbSave();
  if (currentState == LED_APP && state != LED_APP && ledDirty) ledSave();       // настройки светодиода
  if (currentState == PAINT && state != PAINT) paintExit();                   // сохранить рисунок, остановить сервер, отпустить SD
  if (currentState == BOOT_LOGO_SETTINGS && state != BOOT_LOGO_SETTINGS) fmSdUnmount();   // SD после выбора boot-логотипа
  if (currentState == USB_DISK && state != USB_DISK) usbDiskExit();
  if (currentState == NES_APP && state != NES_APP) nesExit();                    // освобождаем ROM/ОЗУ эмулятора, глушим звук и отпускаем SD
  if (currentState == FW_UPDATE && state != FW_UPDATE) fwExit();               // освобождаем SD и память списка прошивок
  if (currentState == FILE_MANAGER && state != FILE_MANAGER) fmSdUnmount();   // освобождаем GPIO23 (динамик) от SPI SD-карты
  // ============================================================
  // ЛЕНИВАЯ ИНИЦИАЛИЗАЦИЯ BLE
  // Стек BLE (NimBLE + контроллер + задача на 20 КБ) занимает десятки КБ внутренней ОЗУ, которых потом
  // не хватало Wi-Fi (перезагрузка при запуске веб-сервера). Поэтому он поднимается не в главном меню,
  // а только при первом входе в Joystick (см. enteringJoystick ниже).
  // ============================================================
  
   // Сброс шторки при смене экрана
  if (state != currentState) {
    mainStatusPanelOpen = false;
    mainStatusPanelY = -STATUS_HIDE_Y;
    mainStatusPanelInputReady = false;
  }

  bool enteringJoystick = (state == JOYSTICK_APP && currentState != JOYSTICK_APP);
  bool leavingJoystick  = (state != JOYSTICK_APP && currentState == JOYSTICK_APP);

  // ============================================================
  // ВХОД В ДЖОЙСТИК — поднимаем BLE (Wi-Fi и BLE вместе в ОЗУ не помещаются, поэтому по очереди)
  // ============================================================
  if (enteringJoystick) {
    bleJoystickActive = true;
    blePrevUp = blePrevDown = blePrevLeft = blePrevRight = false;
    blePrevSelect = blePrevBack = false;
    bleErr[0] = 0;
    bleGpCreate();                                         // свежий объект геймпада на этот заход

#if SNL_USB_JOYSTICK
    bleGamepad.begin();                                    // USB: Wi-Fi не трогаем, ничего выгружать не нужно
#else
    if (!bleStackStarted) {
      Serial.printf("[BLE] enter: free=%u largest=%u wifiMode=%d\n",
                    (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                    (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (int)WiFi.getMode());

      // Буфер кадра (25.6 КБ) на время Joystick уходит в PSRAM: BLE получает больше внутренней ОЗУ.
      if (display.fbToPsram()) bleFbMoved = true;

      // 1) ПЫТАЕМСЯ ОСТАВИТЬ Wi-Fi ВКЛЮЧЁННЫМ (только режим клиента STA, без точки доступа). Если памяти хватает и BLE
      //    поднялся — Wi-Fi, радио и время продолжают работать. Иначе откат: выгружаем BLE и идём по старому пути ниже.
      bool keepWifi = (BLE_KEEP_WIFI && WiFi.getMode() == WIFI_STA);
      if (keepWifi) {
        for (int i = 0; i < 5 && !bleHeapOk(56u * 1024u, 24u * 1024u); i++) { delay(100); feedLoopWDT(); }
        if (bleHeapOk(56u * 1024u, 24u * 1024u) && bleStartStack() &&
            heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >= 14u * 1024u) {
          Serial.println("[BLE] started with Wi-Fi ON");
        } else {
          Serial.println("[BLE] not enough RAM for BLE + Wi-Fi -> falling back to Wi-Fi OFF");
          bleAbortStart();
          keepWifi = false;
        }
      }

      // 2) Не вышло (или Wi-Fi в режиме точки доступа) — Wi-Fi выключаем на время Joystick и вернём после выхода.
      if (!keepWifi && !bleStackStarted) {
        // Всё, что держит сокеты Wi-Fi, останавливаем ДО выключения Wi-Fi: задача радио/погоды с мёртвым netif — краш.
        wrSuspend();               // не wrStop(): после выхода из Joystick пульт вернётся сам
        bleQuiesceNetwork();
        if (WiFi.getMode() != WIFI_OFF) {
          if (wifiDnsUp) { wifiDns.stop(); wifiDnsUp = false; }
          WiFi.disconnect(true, false);
          WiFi.mode(WIFI_OFF);
          bleWifiSuspended = true;
        }
        // Память после Wi-Fi возвращается в кучу не мгновенно — ждём до 2 с, пока наберётся достаточно
        for (int i = 0; i < 14 && !bleHeapOk(64u * 1024u, 26u * 1024u); i++) { delay(150); feedLoopWDT(); }
        Serial.printf("[BLE] wifi off: free=%u largest=%u\n",
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                      (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        if (!bleHeapOk(64u * 1024u, 26u * 1024u)) {
          snprintf(bleErr, sizeof(bleErr), "MEM %u/%u P%u",
                   (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024),
                   (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024),
                   (unsigned)(ESP.getPsramSize() / 1048576));
        } else {
          bleStartStack();
        }
      }
    }
#endif
  }

  // ============================================================
  // ВЫХОД ИЗ ДЖОЙСТИКА — отпускаем кнопки, рвём соединение, выгружаем BLE целиком.
  // Wi-Fi вернёт bleWifiRestoreService() из loop(), когда память освободится.
  // ============================================================
  if (leavingJoystick) {
#if SNL_USB_JOYSTICK
    bleGamepad.release(BUTTON_1);
    bleGamepad.release(BUTTON_2);
    bleGamepad.setHat1(HAT_CENTERED);
    bleGamepad.resetState();
    bleJoystickActive = false;
    blePrevUp = blePrevDown = blePrevLeft = blePrevRight = false;
    blePrevSelect = blePrevBack = false;
#else
    // Стек поднимается асинхронно (~0.5-1 с). Выгружать его на полпути нельзя — зависание/краш при быстром вход-выход.
    if (bleStackStarted) bleWaitReady(4000);

    if (bleGp && bleStackStarted && bleGamepad.isConnected()) {
      bleGamepad.release(BUTTON_1);
      bleGamepad.release(BUTTON_2);
      bleGamepad.setHat1(HAT_CENTERED);
    }

    // Отключаем всех подключённых BLE-клиентов и гасим рекламу
    if (bleStackStarted && NimBLEDevice::getServer()) {
      NimBLEServer* srv = NimBLEDevice::getServer();
      auto peers = srv->getPeerDevices();
      for (auto& p : peers) {
        srv->disconnect(p);   // в новых версиях NimBLE getPeerDevices() → vector<uint16_t>
      }
      NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
      if (adv) adv->stop();
    }

    bleJoystickActive = false;
    blePrevUp = blePrevDown = blePrevLeft = blePrevRight = false;
    blePrevSelect = blePrevBack = false;

    if (bleStackStarted) {
      delay(150);                                          // дать отключению клиента дойти до конца
      bleGamepad.end();
      NimBLEDevice::deinit(true);
      delay(150);                                          // стек отдаёт память
      bleStackStarted = false;
      bleSrvUp = false;
      bleAdvCfgDone = false;
      bleErr[0] = 0;
      bleAdvKickAt = 0;
      bleAdvertisingSuppressed = false;
      Serial.printf("[BLE] unloaded: free=%u largest=%u\n",
                    (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                    (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    }
    bleWifiRestoreAt = millis() + 300;                     // Wi-Fi поднимется из loop() — не блокируя смену экрана
#endif
  }

  // ============================================================
  // ПЕРЕКЛЮЧЕНИЕ СОСТОЯНИЯ
  // ============================================================
  currentState = (MainState)state;
  display.setFrameCap(state == RENDER_3D || state == FREERIDE ? 0 : 16);   // ~60 FPS
  display.setSpiHz(stateIsFixedColor(state) ? DOOM_TFT_SPI_HZ : TFT_SPI_HZ);   // играм - быстрая шина
  { static bool torch = false;                           // фонарик светит на максимуме, потом яркость как была
    if (state == FLASHLIGHT) { display.setBacklight(255); torch = true; }
    else if (torch) { loadBrightness(); torch = false; } }
  static uint32_t frOldMhz = 0;                        // фрирайду нужны 240 МГц, после выхода возвращаем как было
  if ((stateIsFixedColor(state) || state == NES_APP) && getCpuFrequencyMhz() < 240) { frOldMhz = getCpuFrequencyMhz(); setCpuFrequencyMhz(240); }
  else if (!stateIsFixedColor(state) && state != NES_APP && frOldMhz) { setCpuFrequencyMhz(frOldMhz); frOldMhz = 0; }   // 3D считает время сам; игры привязаны к кадрам
  themeSync();
  uiRefreshPalette();
  display.resetViewport();                       // все экраны рисуются на всей панели 320x170
  display.setWorldScale(1);                      // игры с тайловой графикой включают свой масштаб сами (см. gameWorld2x)

  // Сброс панели статуса при входе в главное меню
  if (state == MAIN_MENU) {
    mainStatusPanelOpen = false;
    mainStatusPanelY = -STATUS_HIDE_Y;
    mainStatusPanelInputReady = false;
  }
}

// Шапка раздела: всегда оригинальная картинка-логотип (в обоих языках)
// Шапка раздела: цветная панель с названием и статус-иконками (Wi-Fi, SD, музыка)
static void drawMenuHeader(const char* title) {
  uiHeader(title, uiP.accent);
}

// ========== Games Menu ==========
void runGamesMenu() {
  if (menuStyle == MENU_DESKTOP) { runDesktop(); return; }
  // Шторка
  if (menuPanelInput(gamesIndex, GAMES_ITEMS)) return;

  // Управление (только при закрытой шторке)
  if (millis() - lastButtonPress > DEBOUNCE_DELAY && !mainStatusPanelOpen) {
    if (menuStyle == 0) menuGridInput(gamesIndex, GAMES_ITEMS);
    else if (digitalRead(PIN_BTN_RIGHT) == LOW && !gamesAnimating) {
      gamesTargetOffset = -1;
      gamesAnimating = true; lastGamesAnim = millis();
      lastButtonPress = millis();
    }
    if (menuStyle != 0 && digitalRead(PIN_BTN_LEFT) == LOW && !gamesAnimating) {
      gamesTargetOffset = 1;
      gamesAnimating = true; lastGamesAnim = millis();
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_OK) == LOW && !gamesAnimating) {
      gamesOpen(gamesIndex);
      lastButtonPress = millis();
      return;
    }
    if (digitalRead(PIN_BTN_BACK) == LOW) {
      changeState(MAIN_MENU);
      lastButtonPress = millis();
      return;
    }
    if (menuStyle != 0 && digitalRead(PIN_BTN_UP) == LOW) {
      changeState(MAIN_MENU);
      lastButtonPress = millis();
      return;
    }
  }

  // Анимация карусели
  carouselAdvance(gamesOffset, gamesTargetOffset, gamesAnimating, gamesIndex, GAMES_ITEMS, lastGamesAnim);

  // Отрисовка
  uiRefreshPalette();
  uiClear();
  drawMenuHeader("GAMES");

  carouselDraw(gamesIcons, gamesNames, GAMES_ITEMS, gamesIndex, gamesOffset, GAMES_ICON_SIZE, 0, 0);

  // Шторка поверх меню
  drawStatusPanel();

  display.display();
}

void loadSettings() {
  bootMusic = EEPROM.read(EE_BOOT_MUSIC);
  bootSpeed = EEPROM.read(EE_BOOT_SPEED);
  
  menuStyle = EEPROM.read(EE_MENU_STYLE);
  if (menuStyle >= MENU_STYLES) menuStyle = 1;
  idleUnits = EEPROM.read(EE_IDLE);
  if (idleUnits > 60) idleUnits = 3;

  if (bootSpeed < 1 || bootSpeed > 10) bootSpeed = 3;
}

void saveSettings() {
  EEPROM.write(EE_BOOT_MUSIC, bootMusic ? 1 : 0);
  EEPROM.write(EE_BOOT_SPEED, bootSpeed);
  EEPROM.commit();
}

// Настройки -> THEME: ◄/► — цвет (16 штук), ▲/▼ — оттенок (6 вариантов), OK — тёмная/светлая. Всё перекрашивается сразу.
void runThemeSettings() {
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    bool ch = false;
    if (digitalRead(PIN_BTN_RIGHT) == LOW)     { themeId = (themeId + 1) % THEME_COUNT; ch = true; }
    else if (digitalRead(PIN_BTN_LEFT) == LOW) { themeId = (themeId + THEME_COUNT - 1) % THEME_COUNT; ch = true; }
    else if (digitalRead(PIN_BTN_DOWN) == LOW) { themeShade = (themeShade + 1) % THEME_SHADES; ch = true; }
    else if (digitalRead(PIN_BTN_UP) == LOW)   { themeShade = (themeShade + THEME_SHADES - 1) % THEME_SHADES; ch = true; }
    else if (digitalRead(PIN_BTN_OK) == LOW)   { userWhite = !userWhite; ch = true; }
    if (ch) {
      if (ctOn) ctSetOn(false);              // выбор готовой темы выключает свою
      whiteTheme = userWhite;
      themeDirty = true; themeDirtyAt = millis();
      lastButtonPress = millis();
    }
  }
  if (themeDirty && millis() - themeDirtyAt > 700) { saveTheme(); themeDirty = false; }   // не пишем флеш на каждый щелчок

  uiRefreshPalette();
  uiClear();
  uiHeader("THEME", uiP.accent);

  // два ряда цветов темы (по 8), показаны в текущем оттенке
  for (int i = 0; i < THEME_COUNT; i++) {
    int cx = 52 + (i % 8) * 31, cy = UI_BODY_Y + 16 + (i / 8) * 28;
    float k = (i == THEME_GRAY) ? 0.0f : 1.0f;
    float sm = themeShadeS[themeShade % THEME_SHADES], vm = themeShadeV[themeShade % THEME_SHADES];
    float sa = (whiteTheme ? 1.00f : 0.92f) * k * sm; if (sa > 1.0f) sa = 1.0f;
    float va = (whiteTheme ? 0.92f : 1.0f) * vm;      if (va > 1.0f) va = 1.0f;
    uint16_t c = uiVivid(uiHueOf(i, themeShade), sa, va, whiteTheme);
    if (i == themeId) {
      display.fillCircle(cx, cy, 9, c);
      display.drawCircle(cx, cy, 12, uiP.fg);
      display.drawCircle(cx, cy, 13, uiP.fg);
    } else {
      display.fillCircle(cx, cy, 7, c);
    }
  }
  // название цвета, оттенок и режим
  uiText2(UI_PAD + 4, UI_BODY_Y + 68, themeNames[themeId], uiP.accent);
  uiTextC(UI_W / 2 + 40, UI_BODY_Y + 72, themeShadeNames[themeShade % THEME_SHADES], uiP.dim);
  uiText2R(UI_W - UI_PAD - 4, UI_BODY_Y + 68, userWhite ? "LIGHT" : "DARK", uiP.fg);
  // образец: 8 ступеней цвета и полоса прогресса
  for (int i = 0; i < 8; i++) display.fillRoundRect(UI_PAD + 4 + i * 38, UI_BODY_Y + 92, 34, 16, 4, uiTileColor(i));
  uiBar(UI_PAD + 4, UI_BODY_Y + 114, UI_W - 2 * UI_PAD - 8, 8, 0.65f, uiP.accent, uiP.panelHi);
  uiFooter("<>:COLOR ^v:SHADE OK:MODE");
  display.display();
}

void showRecords() {
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_UP) == LOW || digitalRead(PIN_BTN_DOWN) == LOW) {
      recordsPage = (recordsPage + 1) % 2;  // 2 страницы по 8 строк
      lastButtonPress = millis();
    }
  }
  
  uiRefreshPalette();
  uiClear();
  char title[24];
  snprintf(title, sizeof(title), "%s %d/2", trs("RECORDS"), recordsPage + 1);
  uiHeader(title, uiP.warn);
  static const char* const nm[13] = {"SNAKE", "PONG", "RACING", "DINO", "APPLE DASH", "FLAPPY", "ARKANOID", "TANKS", "TETRIS", "FREERIDE", "PACMAN", "TOWER", "MARIO"};
  const int vals[13] = {highSnake, highPong, highCar, highDino, highShooter, highFlappy, highArkanoid, highTanks, tetrisHighScore, highFreeride, highPacman, highTower, highMario};
  for (int r = 0; r < 8; r++) {
    int i = recordsPage * 8 + r;
    if (i >= 13) break;
    int y = UI_BODY_Y + 2 + r * UI_ROW_H;
    display.fillRoundRect(UI_PAD, y, UI_W - 2 * UI_PAD, UI_ROW_H - 2, 4, (r & 1) ? uiP.bg : uiP.panel);
    display.fillRoundRect(UI_PAD + 6, y + 3, 8, 8, 2, uiTileColor(i));
    uiText(UI_PAD + 22, y + 4, nm[i], uiP.fg);
    char b[12]; snprintf(b, sizeof(b), "%d", vals[i]);
    uiTextR(UI_W - UI_PAD - 8, y + 4, b, vals[i] > 0 ? uiP.warn : uiP.dim);
  }
  uiFooter("UP/DOWN:PAGE");
  display.display();
}

void runCodeViewer() {
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_OK) == LOW) {
      codeScrolling = !codeScrolling;
      lastButtonPress = millis();
    }
  }
  
  uiRefreshPalette();
  uiClear();
  uiHeader("CODE", uiP.accent);
  static const char* const codeLines[] = {
    "// SNL GAMING " SNL_FW_VERSION,
    "#include \"hardware_config.h\"",
    "#include \"st7789_display.h\"",
    "#include \"audio_engine.h\"",
    "#define SCREEN_WIDTH 320",
    "#define SCREEN_HEIGHT 170",
    "#include \"game_art.h\"",
    "#define DINO_GROUND (UI_H - 24)",
    "#define DINO_X      22",
    "#define DINO_OBS    3",
    "static DinoObs dinoObs[DINO_OBS];",
    "static bool  dinoUpPrev;",
    "static uint32_t dinoLastMs;",
    "void initDinoGame() {",
    "  for (auto &o : dinoObs) o.on = false;",
    "  gameActive = true; dinoLastMs = millis();",
    "}",
    "static void dinoSpawn() {",
    "  for (auto &o : dinoObs) {",
    "    if (o.on) continue;",
    "    return;",
    "  }",
    "}",
    "}",
    "void runDinoGame() {",
    "  if (!gameActive) return;",
    "  const uint32_t now = millis();",
    "  float dt = (now - dinoLastMs) / 1000.0f;",
    "  dinoLastMs = now;",
    "  if (dt > 0.05f) dt = 0.05f;",
    "  }",
    "  dinoUpPrev = up;",
    "  if (isJumping) {",
    "    float g = 1400;",
    "    if (!up && dinoVY > 120) g = 3200;",
    "    if (down) g = 4200;",
    "    dinoH += dinoVY * dt - g * dt * dt * 0.5f;",
    "    dinoVY -= g * dt;",
    "  }",
    "  dinoCrouch = down && !isJumping;",
    "  dinoRun += dinoSpd * dt;",
    "  dinoGap -= dinoSpd * dt;",
    "  for (auto &o : dinoObs) {",
    "    if (!o.on) continue;",
    "    o.x -= dinoSpd * dt;",
    "    if (!o.passed && o.x + w < DINO_X) {",
    "      o.passed = true; dinoScore++;",
    "      dinoSpd = min(360.0f, dinoSpd + 4.0f);",
    "    }",
    "    if (o.x < -w) { o.on = false; continue; }",
    "    bool hit;",
    "    else {",
    "    }",
    "  }",
    "  uiRefreshPalette();",
    "  uiClear();",
    "  const bool night = (dinoScore / 20) % 2;",
    "  for (int y = 0; y < DINO_GROUND; y += 4)",
    "  if (night) {",
    "  } else {",
    "    for (int i = 0; i < 3; i++) {",
    "      const int cy = 36 + (i * 17) % 34;",
    "    }",
    "  }",
    "  for (int i = 0; i < 5; i++) {",
    "    const int hh = 20 + (i * 13) % 22;",
    "  }",
    "  const int sc = (int)dinoRun % 64;",
    "  }",
    "  for (auto &o : dinoObs) {",
    "    if (!o.on) continue;",
    "    const int x = (int)o.x;",
    "  }",
    "  const int leg = (int)(dinoRun / 22) % 2;",
    "  if (dinoCrouch) {",
    "  } else {",
    "    artBlit(DINO_X, top, ART_DINO, 17, 2);",
    "  }",
    "  gameHud(\"DINO\", dinoScore, highDino);",
    "  display.display();",
    "}",
    "#ifndef _tower_game_h",
    "#define _tower_game_h",
    "inline void setDrawColor();",
    "inline void setInverseColor();",
    "#define TW_BLOCK_H    12",
    "#define TW_PITCH      14",
    "#define TW_BASE_Y     (SCREEN_HEIGHT - 20)",
    "#define TW_TOP_Y      84",
    "#define TW_KEEP       12",
    "#define TW_START_W    96",
    "#define TW_MIN_W      4",
    "#define TW_FRAME_MS   25",
    "int highTower = 0;",
    "struct TowBlock { int16_t x; int16_t w; };",
    "static bool       towerActive = false;",
    "static TowBlock   towB[TW_KEEP];",
    "static int        towN = 0;",
    "static int        towScore = 0;",
    "static float      towX = 0, towSpeed = 1;",
    "static int        towDir = 1;",
    "static int        towW = TW_START_W;",
    "static float      towTopY = TW_BASE_Y;",
    "static TowDebris  towD[4];",
    "static int        towCombo = 0;",
    "static int        towFlash = 0;",
    "static int        towDead = 0;",
    "static bool       towArmed = false;",
    "static float towSpeedFor(int score) {",
    "  float s = 2.2f + score * 0.14f;",
    "  return s > 6.8f ? 6.8f : s;",
    "}",
    "  for (int i = 0; i < 4; i++) {",
    "    if (!towD[i].on) {",
    "      return;",
    "    }",
    "  }",
    "}",
    "static void towSpawn() {",
    "  towDir = -towDir;",
    "  towSpeed = towSpeedFor(towScore);",
    "}",
    "void initTower() {",
    "  towerActive = true;",
    "  towB[0].w = TW_START_W;",
    "  towB[0].x = (SCREEN_WIDTH - TW_START_W) / 2;",
    "  towN = 1;",
    "  towW = TW_START_W;",
    "  towTopY = TW_BASE_Y;",
    "  towDir = random(2) ? 1 : -1;",
    "  towSpawn();",
    "  towArmed = false;",
    "  towLastTick = millis();",
    "  towLastCall = millis();",
    "}",
    "static void towFinish() {",
    "  towerActive = false;",
    "  int hs = highTower;",
    "  gameOver(\"TOWER\", towScore, EE_TOWER, hs);",
    "  highTower = hs;",
    "}",
    "static void towDrop() {",
    "  TowBlock top = towB[0];",
    "  int mx = (int)roundf(towX);",
    "  int movY = (int)roundf(towTopY) - TW_PITCH;",
    "  int left  = mx > top.x ? mx : top.x;",
    "  int ov = right - left;",
    "  if (ov < TW_MIN_W) {",
    "    towDead = 36;",
    "    towBeep(160, 140);",
    "    return;",
    "  }",
    "  if (perfect) {",
    "    left = top.x; ov = top.w;",
    "    towCombo++;",
    "    towFlash = 22;",
    "    if (towCombo >= 3 && ov < TW_START_W) {",
    "      left -= grow / 2; ov += grow;",
    "      if (left < 0) left = 0;",
    "    }"
  };
  const int totalLines = sizeof(codeLines) / sizeof(codeLines[0]);
  if (millis() - lastButtonPress > DEBOUNCE_DELAY / 2) {     // ручная прокрутка UP/DOWN
    if (digitalRead(PIN_BTN_UP) == LOW)        { codeLine += totalLines - 1; lastButtonPress = millis(); }
    else if (digitalRead(PIN_BTN_DOWN) == LOW) { codeLine += 1; lastButtonPress = millis(); }
  }
  codeLine %= totalLines;
  const int rows = (UI_H - UI_FTR_H - UI_BODY_Y - 2) / 9;
  for (int i = 0; i < rows; i++) {
    const int idx = (codeLine + i) % totalLines;
    const int y = UI_BODY_Y + 2 + i * 9;
    const char* t = codeLines[idx];
    const uint16_t col = (t[0] == '#') ? uiP.accent2 : ((t[0] == '/' && t[1] == '/') ? uiP.dim : uiP.fg);
    char num[6]; snprintf(num, sizeof(num), "%03d", idx + 1);
    uiText(UI_PAD, y, num, uiP.line);
    display.setTextSize(1); display.setTextColor(col); display.setCursor(UI_PAD + 24, y); display.printRaw(t);
  }
  uiFooter(codeScrolling ? "OK:PAUSE" : "OK:SCROLL");
  display.display();
}

// Общая обработка кнопок карусели. Возвращает 1 = SELECT, 2 = BACK/UP, 0 = ничего
static int carMenuInput(CarMenu& m, int count) {
  if (millis() - lastButtonPress > DEBOUNCE_DELAY && !mainStatusPanelOpen) {
    if (menuStyle == 0) menuGridInput(m.index, count);
    else if (digitalRead(PIN_BTN_RIGHT) == LOW && !m.anim) {
      m.target = -1; m.anim = true; m.last = millis();
      lastButtonPress = millis();
    }
    if (menuStyle != 0 && digitalRead(PIN_BTN_LEFT) == LOW && !m.anim) {
      m.target = 1; m.anim = true; m.last = millis();
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_OK) == LOW && !m.anim) {
      lastButtonPress = millis();
      return 1;
    }
    if (digitalRead(PIN_BTN_BACK) == LOW || (menuStyle != 0 && digitalRead(PIN_BTN_UP) == LOW)) {
      lastButtonPress = millis();
      return 2;
    }
  }
  return 0;
}


// Пользовательские шапки разделов (128x12 px), формат PROGMEM

static void drawCarMenu(CarMenu& m, const unsigned char* const* icons, const char* const* names, int count) {
  carouselAdvance(m.offset, m.target, m.anim, m.index, count, m.last);
  carouselDraw(icons, names, count, m.index, m.offset, 26, 0, 0);
  drawStatusPanel();
  display.display();
}

void runSettingsMenu() {
  if (menuStyle == MENU_DESKTOP) { runDesktop(); return; }
  if (menuPanelInput(settingsMenu.index, SETTINGS_ITEMS)) return;
  int act = carMenuInput(settingsMenu, SETTINGS_ITEMS);
  if (act == 1) {
    settingsOpen(settingsMenu.index);
    return;
  }
  if (act == 2) { changeState(MAIN_MENU); return; }

  uiRefreshPalette();
  uiClear();
  drawMenuHeader("SETTINGS");
  drawCarMenu(settingsMenu, settingsIcons, settingsNames, SETTINGS_ITEMS);
}

void runInterfaceMenu() {
  if (menuStyle == MENU_DESKTOP) { runDesktop(); return; }
  interfaceNames[3] = langRU ? "< LANGUAGE: RU >" : "< LANGUAGE: EN >";
  if (menuPanelInput(interfaceMenu.index, INTERFACE_ITEMS)) return;
  int act = carMenuInput(interfaceMenu, INTERFACE_ITEMS);
  if (act == 1) {
    interfaceOpen(interfaceMenu.index);
    return;
  }
  if (act == 2) { changeState(SETTINGS_MENU); return; }

  uiRefreshPalette();
  uiClear();
  drawMenuHeader("INTERFACE");
  drawCarMenu(interfaceMenu, interfaceIcons, interfaceNames, INTERFACE_ITEMS);
}

void runUtilsMenu() {
  if (menuStyle == MENU_DESKTOP) { runDesktop(); return; }
  if (menuPanelInput(utilsMenu.index, UTILS_ITEMS)) return;
  int act = carMenuInput(utilsMenu, UTILS_ITEMS);
  if (act == 1) {
    utilsOpen(utilsMenu.index);
    return;
  }
  if (act == 2) { changeState(MAIN_MENU); return; }

  uiRefreshPalette();
  uiClear();
  drawMenuHeader("UTILITIES");
  drawCarMenu(utilsMenu, utilsIcons, utilsNames, UTILS_ITEMS);
}

void runFunMenu() {
  if (menuStyle == MENU_DESKTOP) { runDesktop(); return; }
  if (menuPanelInput(funMenu.index, FUN_ITEMS)) return;
  int act = carMenuInput(funMenu, FUN_ITEMS);
  if (act == 1) {
    funOpen(funMenu.index);
    return;
  }
  if (act == 2) { changeState(MAIN_MENU); return; }

  uiRefreshPalette();
  uiClear();
  drawMenuHeader("ENTERTAINMENT");
  drawCarMenu(funMenu, funIcons, funNames, FUN_ITEMS);
}

// ---------- действия пунктов меню ----------
static void gamesOpen(int i) {
  switch (i) {
        case 0: initSnake(); changeState(SNAKE); break;
        case 1: initPong(); changeState(PONG); break;
        case 2: initFlappy(); changeState(FLAPPY); break;
        case 3: initDinoGame(); changeState(DINO); break;
        case 4: initTower(); changeState(TOWER); break;
        case 5: initArkanoid(); changeState(ARKANOID); break;
        case 6: initCarGame(); changeState(CAR); break;
        case 7: initShooterGame(); changeState(SHOOTER); break;
        case 8: initTetris(); changeState(TETRIS); break;
        case 9: initTanks(); changeState(TANKS); break;
        case 10: initPacman(); changeState(PACMAN); break;
        case 11: initMario(); changeState(MARIO); break;
        case 12: initFreeride(); changeState(FREERIDE); break;
        case 13: initDoom(); changeState(DOOM); break;
      }
}
static void settingsOpen(int i) {
  switch (i) {
      case 0: changeState(INTERFACE_MENU); break;
      case 1: initWifiSetup(); changeState(WIFI_SETUP); break;
      case 2: changeState(ABOUT); break;
      case 3: changeState(SHOW_RECORDS); break;
      case 4: initFwMenu(); changeState(FW_UPDATE); break;   // смена прошивки
      case 5: initPasswordMenu(); changeState(PASSWORD_MENU); break;   // пароль устройства
    }
}
static void interfaceOpen(int i) {
  switch (i) {
      case 0: initBootLogoMenu(); changeState(BOOT_LOGO_SETTINGS); break;
      case 1: changeState(BOOT_SPEED_SETTINGS); break;
      case 2: changeState(THEME_SETTINGS); break;
      case 3:                                   // язык интерфейса EN <-> RU
        langRU = !langRU;
        EEPROM.write(EE_LANG, langRU ? 1 : 0);
        EEPROM.commit();
        break;
      case 4: initBrightness(); changeState(BRIGHTNESS_SETTINGS); break;
      case 5: initStyleMenu(); changeState(STYLE_MENU); break;   // выбор вида всех меню
      case 6: initIdleSettings(); changeState(IDLE_SETTINGS); break;
      case 7: initVolumeSettings(); changeState(VOLUME_SETTINGS); break;   // громкость звуков игр и музыки
      case 9: initWallpaper(); changeState(WALLPAPER); break;
      case 8: initCustomTheme(); changeState(CUSTOM_THEME); break;   // свои цвета интерфейса
    }
}
static void utilsOpen(int i) {
  switch (i) {
      case 0: initFileManager(); changeState(FILE_MANAGER); break;
      case 1: if (!wrEnabled) wrStart(); changeState(WEB_REMOTE); break;   // запуск веб-интерфейса
      case 2: initWeather(); changeState(WEATHER_APP); break;
      case 3: initClock(); changeState(CLOCK); break;
      case 4: changeState(CMD_LINE); break;
      case 5: changeState(STOPWATCH); break;
      case 6: changeState(FLASHLIGHT); break;
      case 7: initLedApp(); changeState(LED_APP); break;   // RGB-светодиод GPIO48
      case 8: changeState(CALCULATOR); break;
      case 9: changeState(RENDER_3D); break;
      case 10: changeState(CODE_VIEWER); break;
      case 11: initUsbDisk(); changeState(USB_DISK); break;
      case 12: initNotepad(); changeState(NOTEPAD); break;
      case 13: initAlarm(); changeState(ALARM_APP); break;
    }
}
static void funOpen(int i) {
  switch (i) {
      case 0: changeState(JOYSTICK_APP); break;
      case 1: initPaint(); changeState(PAINT); break;
      case 2: changeState(RANDOM_GEN); break;
      case 3: changeState(SOUND_PAD); break;
      case 4: changeState(MP3_PLAYER); break;
      case 5: initNes(); changeState(NES_APP); break;
      case 6: initRadio(); changeState(RADIO_APP); break;
      case 7: changeState(RUBIK); break;
    }
}

#include "rubik.h"      // кубик Рубика
#include "desktop.h"

// ========== BLE JOYSTICK APP ==========
void runJoystickApp() {
  static bool bootExitHandled = false;
  bool bootExitPressed = (digitalRead(PIN_BTN_BOOT) == LOW);
  if (!bootExitPressed) bootExitHandled = false;
  if (bootExitPressed && !bootExitHandled) {
    bootExitHandled = true;
    // BOOT in the joystick app exits to the Entertainment menu.
    // changeState() performs BLE/gamepad cleanup for the leaving app.
    changeState(FUN_MENU);
    return;
  }

  const int cx = UI_W / 2, cy = UI_BODY_Y + 66, radius = 54;      // центр джойстика на экране 320x170

  bool up = digitalRead(PIN_BTN_UP) == LOW;
  bool down = digitalRead(PIN_BTN_DOWN) == LOW;
  bool left = digitalRead(PIN_BTN_LEFT) == LOW;
  bool right = digitalRead(PIN_BTN_RIGHT) == LOW;
  bool okPressed = digitalRead(PIN_BTN_OK) == LOW;
  bool backPressed = digitalRead(PIN_BTN_BACK) == LOW;

  // Выход только при одновременном нажатии OK + BACK.
  // По отдельности OK и BACK остаются обычными кнопками геймпада.
  if (okPressed && backPressed && millis() - lastButtonPress > DEBOUNCE_DELAY) {
    lastButtonPress = millis();

    if (bleGamepad.isConnected()) {
      bleGamepad.release(BUTTON_1);
      bleGamepad.release(BUTTON_2);
      bleGamepad.setHat1(HAT_CENTERED);
    }

    changeState(APPS_MENU);
    return;
  }

  // Рукоять: 8 направлений на одном расстоянии от центра (диагонали не «вылетают» в угол)
  int dx = (right ? 1 : 0) - (left ? 1 : 0), dy = (down ? 1 : 0) - (up ? 1 : 0);
  int knobX = cx + (dx && dy ? dx * 20 : dx * 28);
  int knobY = cy + (dx && dy ? dy * 20 : dy * 28);

  // Экран родной 320x170: всё рисуется 1:1 — круги круглые, рамки с ровными углами
  uiRefreshPalette();
  uiClear();
  uiHeader("JOYSTICK", uiP.accent);
#if SNL_USB_JOYSTICK
  if (bleGamepad.isConnected()) {
    uiText(UI_PAD, UI_BODY_Y + 2, "CONNECTED", uiP.ok);
    char tx[20];                                                        // отчёты ушли в компьютер / не ушли
    snprintf(tx, sizeof(tx), "TX %u/%u", (unsigned)bleGamepad.txOk, (unsigned)bleGamepad.txFail);
    uiText(UI_PAD + 70, UI_BODY_Y + 2, tx, bleGamepad.txOk ? uiP.ok : uiP.dim);
  }
  else uiText(UI_PAD, UI_BODY_Y + 2, "USB -> PC", uiP.warn);              // нет связи с компьютером: кабель в разъём USB (OTG)
#else
  if (bleErr[0])                     uiText(UI_PAD, UI_BODY_Y + 2, bleErr, uiP.bad);          // стек не поднялся (нет ОЗУ)
  else if (bleGamepad.isConnected()) {
    uiText(UI_PAD, UI_BODY_Y + 2, "CONNECTED", uiP.ok);
    char tx[16];                                                               // диагностика: отчёты ушли / не ушли (нет подписки)
    snprintf(tx, sizeof(tx), "TX %u/%u", (unsigned)bleGamepad.txOk, (unsigned)bleGamepad.txFail);
    uiText(UI_PAD + 90, UI_BODY_Y + 2, tx, bleGamepad.txOk ? uiP.ok : uiP.dim);
  }
  else {
    NimBLEAdvertising* advS = bleStackStarted ? NimBLEDevice::getAdvertising() : nullptr;
    if (advS && advS->isAdvertising()) uiText(UI_PAD, UI_BODY_Y + 2, "VISIBLE", uiP.warn);      // телефон видит «SNL GAMING»
    else if (!bleSrvUp && millis() - bleStartMs > 4000) uiText(UI_PAD, UI_BODY_Y + 2, "NO SRV", uiP.bad);   // стек не поднялся
    else if (bleSrvUp) {                                                       // сервер есть, реклама не идёт
      uiText(UI_PAD, UI_BODY_Y + 2, "ADV OFF", uiP.bad);
      char dbg[24];                                                            // диагностика: сколько неудачных стартов, свободная ОЗУ (КБ)
      snprintf(dbg, sizeof(dbg), "E%u F%u", (unsigned)bleAdvFails,
               (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024));
      uiText(UI_PAD + 70, UI_BODY_Y + 2, dbg, uiP.dim);
    }
    else                               uiText(UI_PAD, UI_BODY_Y + 2, "STARTING", uiP.dim);    // стек ещё поднимается
  }

#endif

  // Джойстик: два кольца, перекрестие, рукоять
  display.drawCircle(cx, cy, radius, uiP.line);
  display.drawCircle(cx, cy, radius - 1, uiP.line);
  display.drawCircle(cx, cy, radius - 2, uiP.line);
  display.drawCircle(cx, cy, radius - 22, uiP.panelHi);
  display.drawFastHLine(cx - radius + 6, cy, 2 * radius - 11, uiP.panelHi);
  display.drawFastVLine(cx, cy - radius + 6, 2 * radius - 11, uiP.panelHi);
  display.fillCircle(knobX, knobY, 15, (dx || dy) ? uiP.accent2 : uiP.accent);
  display.drawCircle(knobX, knobY, 15, uiP.bg);
  display.drawCircle(knobX, knobY, 8, uiP.bg);

  // Кнопки OK (слева) и BACK (справа): одинаковые прямоугольники 38x26 с прямыми углами
  const int bw = 76, bh = 48, by = cy - bh / 2;
  const int bxs[2] = {UI_PAD, UI_W - UI_PAD - bw};
  const bool prs[2] = {okPressed, backPressed};
  const char* names[2] = {"OK", "BACK"};
  for (int i = 0; i < 2; i++) {
    display.fillRect(bxs[i], by, bw, bh, prs[i] ? uiP.accent : uiP.panel);
    display.drawRect(bxs[i], by, bw, bh, prs[i] ? uiP.accent : uiP.line);
    uiText2C(bxs[i] + bw / 2, by + bh / 2 - 8, names[i], prs[i] ? uiP.bg : uiP.fg);
  }
  uiFooter("OK+BACK:EXIT  BOOT:MENU");
  display.display();
}

// ========== Random Generator ==========
void drawRandomUI() {
  uiRefreshPalette();
  uiClear();
  uiHeader("RANDOM GENERATOR", uiP.accent);
  char b[12];
  for (int i = 0; i < 2; i++) {
    bool sel = (randomEditMode == i);
    int x = UI_PAD + i * 156;
    uiCard(x, UI_BODY_Y + 4, 148, 56, sel, uiP.accent);
    uiText(x + 10, UI_BODY_Y + 12, i == 0 ? "MIN" : "MAX", sel ? uiP.accent : uiP.dim);
    snprintf(b, sizeof(b), "%d", i == 0 ? randomMin : randomMax);
    uiTextBigC(x + 74, UI_BODY_Y + 28, b, sel ? uiP.fg : uiP.dim, 3);
    display.setTextSize(1);
    if (sel) {
      display.fillTriangle(x + 128, UI_BODY_Y + 14, x + 140, UI_BODY_Y + 14, x + 134, UI_BODY_Y + 8, uiP.accent);
      display.fillTriangle(x + 128, UI_BODY_Y + 50, x + 140, UI_BODY_Y + 50, x + 134, UI_BODY_Y + 56, uiP.accent);
    }
  }
  uiCard(UI_PAD, UI_BODY_Y + 70, UI_W - 2 * UI_PAD, 54, false, uiP.accent2);
  uiText(UI_PAD + 12, UI_BODY_Y + 92, "RESULT:", uiP.dim);
  if (randomResult != 0) {
    snprintf(b, sizeof(b), "%ld", (long)randomResult);
    display.setTextSize(4);
    display.setTextColor(uiP.accent2);
    display.setCursor(UI_W - UI_PAD - 14 - (int)strlen(b) * 24, UI_BODY_Y + 84);
    display.print(b);
    display.setTextSize(1);
  }
  uiFooter("OK:GEN <:SWITCH >:TYPE UP/DN:VAL");
  display.display();
}
 
// Цифровая клавиатура 3x4: стрелки — курсор, OK — нажать, BACK — отмена.
static char   rndBuf[4];
static int8_t rndCur = 0;
static UiKey  rndK[6];
static const uint8_t rndPins[6] = {PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_OK, PIN_BTN_BACK};
static const char* const rndKeys[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "DEL", "0", "OK"};

static void rndPadShow() {
  rndPadOpen = true; rndBuf[0] = 0; rndCur = 0;
  for (int i = 0; i < 6; i++) uiKeyInit(rndK[i], rndPins[i]);
}
static void rndPadClose() {
  rndPadOpen = false; btnConsumeHeld(); lastButtonPress = millis();
}
static void rndPadApply() {
  if (rndBuf[0]) {                              // пустой ввод — оставляем старое значение
    const int v = constrain(atoi(rndBuf), 1, 999);
    if (randomEditMode == 0) { randomMin = v; if (randomMax < v) randomMax = v; }
    else                     { randomMax = v; if (randomMin > v) randomMin = v; }
    randomResult = 0;
  }
  rndPadClose();
}
static void rndPadStep() {
  auto hit = [](int i) { return uiKey(rndK[i], rndPins[i], i < 4) != UI_KEY_NONE; };
  if (hit(0)) rndCur = (rndCur + 9) % 12;
  if (hit(1)) rndCur = (rndCur + 3) % 12;
  if (hit(2)) rndCur = rndCur / 3 * 3 + (rndCur + 2) % 3;
  if (hit(3)) rndCur = rndCur / 3 * 3 + (rndCur + 1) % 3;
  if (hit(5)) { rndPadClose(); return; }
  if (hit(4)) {
    const int n = strlen(rndBuf);
    if (rndCur == 11) { rndPadApply(); return; }
    if (rndCur == 9) { if (n) rndBuf[n - 1] = 0; }
    else if (n < 3 && (n || rndCur != 10)) { rndBuf[n] = rndKeys[rndCur][0]; rndBuf[n + 1] = 0; }
  }
  uiRefreshPalette(); uiClear();
  uiHeader("RANDOM GENERATOR", uiP.accent);
  uiCard(UI_PAD, UI_BODY_Y + 4, 130, 80, true, uiP.accent);
  uiText(UI_PAD + 10, UI_BODY_Y + 14, randomEditMode == 0 ? "MIN" : "MAX", uiP.accent);
  char old[8]; snprintf(old, sizeof(old), "%d", randomEditMode == 0 ? randomMin : randomMax);
  uiTextBigC(UI_PAD + 65, UI_BODY_Y + 40, rndBuf[0] ? rndBuf : old, rndBuf[0] ? uiP.fg : uiP.dim, 4);
  for (int i = 0; i < 12; i++) {
    const int x = 150 + (i % 3) * 56, y = UI_BODY_Y + 4 + (i / 3) * 30;
    const bool sel = (i == rndCur);
    display.fillRoundRect(x, y, 52, 27, 5, sel ? uiP.accent : uiP.panel);
    uiTextC(x + 26, y + 10, rndKeys[i], sel ? uiP.bg : uiP.fg);
  }
  uiFooter("OK:PRESS  BACK:CANCEL");
  display.display();
}

void runRandomGen() {
  if (rndPadOpen) { rndPadStep(); return; }
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_UP) == LOW) {
      if (randomEditMode == 0 && randomMin < 999) randomMin++;
      if (randomEditMode == 1 && randomMax < 999) randomMax++;
      if (randomMin > randomMax && randomEditMode == 0) randomMin = randomMax;
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_DOWN) == LOW) {
      if (randomEditMode == 0 && randomMin > 1) randomMin--;
      if (randomEditMode == 1 && randomMax > 1) randomMax--;
      if (randomMin > randomMax && randomEditMode == 1) randomMax = randomMin;
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_LEFT) == LOW) {
      randomEditMode = !randomEditMode;
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_RIGHT) == LOW) {
      rndPadShow();
      lastButtonPress = millis();
      return;
    }
    if (digitalRead(PIN_BTN_OK) == LOW) {
      if (randomMin <= randomMax) {
        long range = (long)randomMax - randomMin + 1;
        long v;
        if (range <= 1) {
          v = randomMin;
        } else if (randomResult >= randomMin && randomResult <= randomMax) {
          // всегда новое число: выбираем из диапазона без предыдущего результата
          v = randomMin + (long)((esp_random() ^ micros()) % (uint32_t)(range - 1));
          if (v >= randomResult) v++;
        } else {
          v = randomMin + (long)((esp_random() ^ micros()) % (uint32_t)range);
        }
        randomResult = v;
      }
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_BACK) == LOW) {
      changeState(APPS_MENU);
      lastButtonPress = millis();
    }
  }
  
  drawRandomUI();
}

// ========== CALCULATOR ==========
#include "calc_math.h"
#include "calc_view.h"
#include "calc_input.h"
static String calcDecimal = "";      // десятичная запись под дробью

void evaluateExpression() {
  calcDecimal = "";
  if (calcExpression.length() == 0) { calcResult = "0"; return; }
  double v;
  if (!calcEval(calcExpression.c_str(), v)) { calcResult = "ERROR"; return; }
  char main[32], sub[48];
  calcFormat(v, main, sizeof(main), sub, sizeof(sub));
  calcResult = main;
  calcDecimal = sub;
}
#define CALC_X0 5       // сетка кнопок 6x4: левый край
#define CALC_Y0 74      // верх сетки
#define CALC_PX 39      // шаг по X
#define CALC_PY 21      // шаг по Y
#define CALC_BW 37
#define CALC_BH 19
void runCalculator() {
  // ========== ВЫХОД ПО BACK ==========
  if (digitalRead(PIN_BTN_BACK) == LOW && millis() - lastButtonPress > DEBOUNCE_DELAY) {
    changeState(APPS_MENU);
    lastButtonPress = millis();
    return;
  }
  
  // ========== УПРАВЛЕНИЕ КУРСОРОМ ==========
  if (millis() - lastCalcMove > 120) {
    bool moved = false;
    if (digitalRead(PIN_BTN_UP) == LOW && calcTargetY > 0) { calcTargetY--; moved = true; }
    if (digitalRead(PIN_BTN_DOWN) == LOW && calcTargetY < 3) { calcTargetY++; moved = true; }
    if (digitalRead(PIN_BTN_LEFT) == LOW && calcTargetX > 0) { calcTargetX--; moved = true; }
    if (digitalRead(PIN_BTN_RIGHT) == LOW && calcTargetX < 7) { calcTargetX++; moved = true; }
    
    if (moved) {
      lastCalcMove = millis();
      lastButtonPress = millis();
    }
  }
  
  // ========== ВВОД СИМВОЛОВ ==========
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_OK) == LOW) {
      char selected = calcButtons[calcTargetY][calcTargetX];
      const bool wasDone = calcResultDisplay;
      if (selected == '|' || (selected == '<' && (cfOn || cfEndsWithFrac(calcExpression)))) {
        if (wasDone && selected == '|') calcExpression = "";          // после «=» дробь начинает новый пример
        cfKey(calcExpression, selected);
        calcResult = ""; calcResultDisplay = false;
      } else if (!wasDone && cfOn && cfKey(calcExpression, selected)) {
        calcResult = "";
      } else if (selected == 'C') {
        cfOn = false;
        calcExpression = "";
        calcResult = "";
        calcResultDisplay = false;
      } else if (selected == '=' && calcResultDisplay && calcResult.indexOf('/') >= 0) {
        double v;                                            // ещё раз «=» — та же дробь десятичным числом
        if (calcEval(calcExpression.c_str(), v)) { calcResult = String(v, 8); calcDecimal = ""; }
      } else if (selected == '=') {
        evaluateExpression();
        calcResultDisplay = true;
      } else if (selected == '<') {
        const int len = calcExpression.length();             // «sin(» стирается целиком
        const int cut = (len >= 2 && calcExpression[len - 1] == '(' && strchr("sctlg", calcExpression[len - 2])) ? 2 : 1;
        if (len) calcExpression.remove(len - cut);
        calcResult = "";
        calcResultDisplay = false;
      } else {
        if (calcResultDisplay) {
          // после «=» знак действия продолжает счёт от результата, цифра начинает заново
          const bool op = strchr("+-*/^q%!", selected) != nullptr;
          if (op && calcResult != "ERROR") calcExpression = "(" + calcExpression + ")";
          else calcExpression = "";
          calcResultDisplay = false;
        }
        if (calcExpression.length() < 60) {
          if (selected == 'q') calcExpression += "^2";
          else if (strchr("sctlg", selected)) { calcExpression += selected; calcExpression += '('; }
          else calcExpression += selected;
        }
        calcResult = "";
      }
      lastButtonPress = millis();
    }
  }
  
  // ========== ПЛАВНАЯ АНИМАЦИЯ ==========
  // Шаг анимации привязан ко времени (16 мс = один шаг), поэтому скорость курсора не зависит от частоты кадров.
  // Когда до цели меньше полупикселя — встаём ровно на неё (раньше (int) обрезал дробь и курсор «недоезжал» на 1 px).
  {
    unsigned long nowA = millis();
    int steps = (int)((nowA - lastCalcAnim) / 16);
    if (steps > 0) {
      if (steps > 6) steps = 6;
      lastCalcAnim = nowA;
      float targetPixelX = CALC_X0 + calcTargetX * CALC_PX;
      float targetPixelY = CALC_Y0 + calcTargetY * CALC_PY;
      for (int i = 0; i < steps; i++) {
        calcSmoothX += (targetPixelX - calcSmoothX) * 0.25f;
        calcSmoothY += (targetPixelY - calcSmoothY) * 0.25f;
      }
      if (fabsf(targetPixelX - calcSmoothX) < 0.5f) calcSmoothX = targetPixelX;
      if (fabsf(targetPixelY - calcSmoothY) < 0.5f) calcSmoothY = targetPixelY;
    }
  }
  
  // ========== ОТРИСОВКА ==========
  uiRefreshPalette();
  uiClear();
  // ---- дисплей: выражение мелко (справа), результат крупно ----
  uiHeader("CALCULATOR", uiP.accent2);
  display.fillRoundRect(UI_PAD, UI_BODY_Y + 1, UI_W - 2 * UI_PAD, 45, 5, uiP.panel);
  {
    const bool done = calcResultDisplay && calcResult.length() > 0;
    const int slash = done ? calcResult.indexOf('/') : -1;
    cvN = 0;
    cvActive = cfOn ? cfStage : -1;
    cvParse(calcExpression.length() ? calcExpression.c_str() : (done ? "" : "0"));
    if (done) {                                            // ... = результат (тоже дробью)
      cvAdd("=", 1, "", 0, false);
      if (slash > 0) {
        const String r = calcResult.substring(0, slash), d = calcResult.substring(slash + 1);
        const int neg = r.startsWith("-") ? 1 : 0;
        if (neg) cvAdd("-", 1, "", 0, false);
        cvAdd(r.c_str() + neg, r.length() - neg, d.c_str(), d.length(), true);
      } else cvAdd(calcResult.c_str(), calcResult.length(), "", 0, false);
    }
    const int rx = UI_W - UI_PAD - 8;
    display.setClipRect(UI_PAD + 4, UI_BODY_Y + 2, UI_W - 2 * UI_PAD - 8, 43);   // длинное выражение уезжает влево
    cvDraw(rx, UI_BODY_Y + 4, done ? uiP.accent2 : uiP.fg, uiP.dim);
    // десятичная запись — внизу слева, только если не наезжает на выражение
    if (done && calcDecimal.length() && UI_PAD + 8 + (int)calcDecimal.length() * 6 < rx - cvWidth() - 6)
      uiText(UI_PAD + 8, UI_BODY_Y + 32, calcDecimal.c_str(), uiP.dim);
    display.clearClipRect();
  }
  // ---- кнопки 4x4 ----
  const int BTN_W = CALC_BW, BTN_H = CALC_BH;
  int cursorX = (int)lroundf(calcSmoothX), cursorY = (int)lroundf(calcSmoothY);
  for (int pass = 0; pass < 2; pass++) {
    if (pass == 0) {
      for (int y = 0; y < 4; y++)
        for (int x = 0; x < 8; x++) display.fillRoundRect(CALC_X0 + x * CALC_PX, CALC_Y0 + y * CALC_PY, BTN_W, BTN_H, 4, uiP.panel);
      display.fillRoundRect(cursorX, cursorY, BTN_W, BTN_H, 4, uiP.accent);   // курсор рисуется ПОВЕРХ кнопок — виден целиком при переезде
    } else {
      display.setClipRect(cursorX, cursorY, BTN_W, BTN_H);                    // та же надпись, но только внутри курсора — тёмным цветом
    }
    for (int y = 0; y < 4; y++) {
      for (int x = 0; x < 8; x++) {
        int bx = CALC_X0 + x * CALC_PX, by = CALC_Y0 + y * CALC_PY;
        char ch = calcButtons[y][x];
        uint16_t col = (ch == 'C') ? uiP.bad : ((ch == '=') ? uiP.ok : (((ch >= '0' && ch <= '9') || ch == '.') ? uiP.fg : uiP.accent2));
        if (pass == 1) col = uiP.bg;
        const int mx = bx + BTN_W / 2, ty = by + (BTN_H - 16) / 2 + 1;
        if (ch == 'r') {                                   // знак корня линиями
          for (int k = 0; k < 2; k++) {
            display.drawLine(mx - 9, by + 11 + k, mx - 5, by + 17 + k, col);
            display.drawLine(mx - 5, by + 17 + k, mx - 1, by + 4 + k, col);
            display.drawFastHLine(mx - 1, by + 4 + k, 11, col);
          }
        } else {
          char t[3] = {ch, 0, 0};
          if (ch == 'q') { t[0] = 'x'; t[1] = '2'; }
          if (ch == '<') { t[0] = '<'; t[1] = '-'; }
          const char* word = ch == 's' ? "sin" : ch == 'c' ? "cos" : ch == 't' ? "tan" : ch == 'l' ? "ln" :
                             ch == 'g' ? "lg" : ch == '|' ? "a/b" : ch == 'p' ? "pi" : nullptr;
          if (word) uiTextC(mx, by + 6, word, col);
          else uiText2C(mx, by + 2, t, col);
        }
      }
    }
    if (pass == 1) display.clearClipRect();
  }
  display.display();
}


// ========== FLASHLIGHT ==========
void runFlashlight() {
  display.setMonoMap(false, 0xFFFF, 0x0000);                 // без подмены белого цветом темы
  display.rawFillRect(0, 0, UI_W, UI_H, 0xFFFF);             // чистый белый на всю панель
  display.display();
}

// ========== STOPWATCH ==========
void runStopwatch() {
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_OK) == LOW) {
      if (!stopwatchRunning) {
        stopwatchStartTime = millis() - stopwatchElapsed;
        stopwatchRunning = true;
      } else {
        stopwatchElapsed = millis() - stopwatchStartTime;
        stopwatchRunning = false;
      }
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_UP) == LOW && !stopwatchRunning) {
      stopwatchElapsed = 0;
      lastButtonPress = millis();
    }
  }
  
  if (stopwatchRunning) {
    stopwatchElapsed = millis() - stopwatchStartTime;
  }
  
  unsigned long totalSec = stopwatchElapsed / 1000;
  unsigned long minutes = totalSec / 60;
  unsigned long seconds = totalSec % 60;
  unsigned long millisLeft = stopwatchElapsed % 1000;
  
  uiRefreshPalette();
  uiClear();
  uiHeader("STOPWATCH", uiP.accent);
  char timeStr[20];
  snprintf(timeStr, sizeof(timeStr), "%02lu:%02lu.%03lu", minutes, seconds, millisLeft);
  uiTextBigC(UI_W / 2, UI_BODY_Y + 24, timeStr, stopwatchRunning ? uiP.ok : uiP.fg, 4);
  uiBar(UI_PAD + 8, UI_BODY_Y + 76, UI_W - 2 * UI_PAD - 16, 8, millisLeft / 1000.0f, stopwatchRunning ? uiP.ok : uiP.dim, uiP.panelHi);     // кольцо доли секунды
  uiText2C(UI_W / 2, UI_BODY_Y + 98, stopwatchRunning ? "RUNNING" : "STOPPED", stopwatchRunning ? uiP.ok : uiP.dim);
  uiFooter("OK:START/STOP  UP:RESET");
  display.display();
}

// ========== ABOUT ==========
void runAbout() {
  if (pwAboutService()) return;      // двойное OK: индивидуальный номер
  uiRefreshPalette();
  uiClear();
  uiHeader("ABOUT", uiP.accent);
  display.setTextSize(4); display.setTextColor(uiP.accent);                       // название — крупным шрифтом, родные пиксели панели
  display.setCursor((UI_W - 9 * 24) / 2, UI_BODY_Y + 8); display.print("SNLGAMING");
  display.setTextSize(1);
  uiText2(UI_PAD + 6, UI_BODY_Y + 66, "Created: 13.04.26", uiP.fg);
  uiText2(UI_PAD + 6, UI_BODY_Y + 88, "snl firmware " SNL_FW_VERSION, uiP.fg);
  uiText2(UI_PAD + 6, UI_BODY_Y + 110, "by Sonly251", uiP.accent2);
  petDrawCat(UI_W - UI_PAD - 34, UI_BODY_Y + 122, 40, 1);                          // векторный кот
  display.display();
}


// ========== APPLE DASH (бывший Space Invaders; код — в platformer.h) ==========


// ========== TANKS GAME (код — в tanks.h) ==========
#include "game_sfx.h"
#include "tanks.h"

// ========== SNAKE GAME (поле 320x152: сетка 40x19 клеток по 8 px, шапка 16 px) ==========
#include "snake.h"

// ========== PONG (поле 320x152) ==========
void initPong() {
  paddleY=UI_H / 2 - 20; ballX=UI_W / 2; ballY=UI_H / 2; ballDX=4; ballDY=4; pongScore=0; ballSpeed=30; gameActive=true; pongLastUpdate=millis();
}

#define PONG_PAD_H 40
#define PONG_PAD_X 10
#define PONG_PAD_W 6
#define PONG_BALL  5
void runPong() {
  if (gamePaused) {
    drawPauseScreen();
    return;
  }
  if(!gameActive) return;

  if (millis() - lastButtonPress > DEBOUNCE_DELAY && digitalRead(PIN_BTN_OK) == LOW) {
    gamePaused = true; btnConsumeHeld(); lastButtonPress = millis(); return;
  }

  if(digitalRead(PIN_BTN_UP) == LOW) paddleY -= 6;
  if(digitalRead(PIN_BTN_DOWN) == LOW) paddleY += 6;
  paddleY = constrain(paddleY, GAME_TOP, SCREEN_HEIGHT - PONG_PAD_H);   // под шапкой … до низа экрана

  if(millis() - pongLastUpdate > ballSpeed){
    pongLastUpdate = millis();
    ballX += ballDX; ballY += ballDY;
    if(ballY <= GAME_TOP + PONG_BALL || ballY >= SCREEN_HEIGHT - PONG_BALL){ ballDY = -ballDY; sfxTone(300, 12); }
    if(ballX <= PONG_PAD_X + PONG_PAD_W + PONG_BALL && ballX >= PONG_PAD_X && ballY >= paddleY - PONG_BALL && ballY <= paddleY + PONG_PAD_H + PONG_BALL){ ballDX = abs(ballDX); pongScore++; if(ballSpeed > 15) ballSpeed -= 1; sfxTone(700, 20); }
    if(ballX >= SCREEN_WIDTH - PONG_BALL - 2){ ballDX = -abs(ballDX); sfxTone(500, 12); }
    if(ballX <= 0) { gameOver("PONG", pongScore, EE_PONG, highPong); return; }
  }

  uiRefreshPalette();
  uiClear();
  gameHud("PONG", pongScore, highPong);
  for(int i = GAME_TOP + 2; i < SCREEN_HEIGHT; i += 12) display.fillRect(SCREEN_WIDTH / 2 - 1, i, 3, 6, uiP.line);
  display.fillRoundRect(PONG_PAD_X, paddleY, PONG_PAD_W, PONG_PAD_H, 3, uiP.accent);
  display.fillCircle(ballX, ballY, PONG_BALL, uiP.fg);
  display.display();
}

// ========== RACING / ГОНКИ (бывший DUST CUP и CITY; код — в racer.h) ==========
#include "racer.h"

#include "dino.h"

// ========== FLAPPY BIRD ==========
#define FLAPPY_GROUND (UI_H - 26)   // верх земли
void initFlappy() {
  flappyBirdY = (GAME_TOP + FLAPPY_GROUND) / 2;
  flappyBirdVelocity = 0;
  flappyPipeX = SCREEN_WIDTH;
  flappyPipeGap = 66;
  flappyPipeTopHeight = random(GAME_TOP + 18, FLAPPY_GROUND - 66 - 16);
  flappyScore = 0;
  flappySpeed = 60;
  flappyPassed = false;
  flappyActive = true;
  lastFlappyUpdate = millis();
}

// Труба: тело + широкая «шляпка» у края прохода, со светлой полосой-бликом.
#define FLAPPY_PIPE_W 36
#define FLAPPY_CAP_H  12
#define FLAPPY_BODY_W 28
#define FLAPPY_BIRD_X 40         // левый край птицы (34x24, векторная)
static void drawFlappyPipe(int x, int topH, int gap) {
  uint16_t col = uiP.ok;
  uint16_t dark = uiMix(uiP.ok, uiP.bg, 0.45f);
  uint16_t hi = uiMix(uiP.ok, uiP.fg, 0.55f);
  int bx = x + (FLAPPY_PIPE_W - FLAPPY_BODY_W) / 2;

  // верхняя труба: тело сверху, шляпка снизу
  int topBody = topH - FLAPPY_CAP_H;
  if (topBody > 0) {
    display.fillRect(bx, GAME_TOP - 1, FLAPPY_BODY_W, topBody - (GAME_TOP - 1) > 0 ? topBody - (GAME_TOP - 1) : 0, col);
    display.fillRect(bx + 4, GAME_TOP - 1, 3, topBody - (GAME_TOP - 1) > 0 ? topBody - (GAME_TOP - 1) : 0, hi);
    display.fillRect(bx + FLAPPY_BODY_W - 3, GAME_TOP - 1, 3, topBody - (GAME_TOP - 1) > 0 ? topBody - (GAME_TOP - 1) : 0, dark);
  }
  display.fillRect(x, topH - FLAPPY_CAP_H, FLAPPY_PIPE_W, FLAPPY_CAP_H, col);
  display.drawRect(x, topH - FLAPPY_CAP_H, FLAPPY_PIPE_W, FLAPPY_CAP_H, dark);
  display.fillRect(x + 5, topH - FLAPPY_CAP_H + 2, 3, FLAPPY_CAP_H - 4, hi);

  // нижняя труба: шляпка сверху, тело ниже
  int botY = topH + gap;
  display.fillRect(x, botY, FLAPPY_PIPE_W, FLAPPY_CAP_H, col);
  display.drawRect(x, botY, FLAPPY_PIPE_W, FLAPPY_CAP_H, dark);
  display.fillRect(x + 5, botY + 2, 3, FLAPPY_CAP_H - 4, hi);
  int bodyY = botY + FLAPPY_CAP_H;
  if (bodyY < FLAPPY_GROUND) {
    display.fillRect(bx, bodyY, FLAPPY_BODY_W, FLAPPY_GROUND - bodyY, col);
    display.fillRect(bx + 4, bodyY, 3, FLAPPY_GROUND - bodyY, hi);
    display.fillRect(bx + FLAPPY_BODY_W - 3, bodyY, 3, FLAPPY_GROUND - bodyY, dark);
  }
}

// Пиксельная птица из game_art.h: три кадра крыла, наклон по скорости.
static void drawFlappyBird(int x0, int y0, float vy) {
  float ang = vy * 0.075f;
  if (ang < -0.45f) ang = -0.45f;
  if (ang > 0.8f) ang = 0.8f;
  static const uint8_t seq[4] = {0, 1, 2, 1};
  artBird(x0 + 17, y0 + 12, ang, seq[(millis() / (vy < 0 ? 60 : 120)) % 4]);
}

void runFlappy() {
  if (gamePaused) {
  drawPauseScreen();
  return;
}
  if (!flappyActive) return;
  
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_OK) == LOW || digitalRead(PIN_BTN_UP) == LOW) {
      flappyBirdVelocity = -7;
      lastButtonPress = millis();
    }
  }
  
  if (millis() - lastFlappyUpdate > flappySpeed) {
    lastFlappyUpdate = millis();
    
    flappyBirdVelocity += 1;
    flappyBirdY += flappyBirdVelocity;
    
    // потолок (под шапкой) и земля
    if (flappyBirdY - FLAPPY_BIRD_H < GAME_TOP - 1 || flappyBirdY + FLAPPY_BIRD_H > FLAPPY_GROUND - 1) {
      gameOver("FLAPPY", flappyScore, EE_FLAPPY, highFlappy);
      return;
    }
    
    flappyPipeX -= 6;
    if (flappyPipeX < -FLAPPY_PIPE_W) {
      flappyPipeX = SCREEN_WIDTH;
      flappyPipeTopHeight = random(GAME_TOP + 18, FLAPPY_GROUND - 66 - 16);
      flappyPassed = false;
    }
    
    // очко — когда труба осталась позади птицы
    if (!flappyPassed && flappyPipeX + FLAPPY_PIPE_W < FLAPPY_BIRD_X) {
      flappyPassed = true;
      flappyScore++;
      if (flappySpeed > 35) flappySpeed -= 1;
    }
    
    // столкновение: хитбокс птицы x +4..+30, y ±8
    if (flappyPipeX < FLAPPY_BIRD_X + 30 && flappyPipeX + FLAPPY_PIPE_W > FLAPPY_BIRD_X + 4) {
      if (flappyBirdY - 8 < flappyPipeTopHeight || flappyBirdY + 8 >= flappyPipeTopHeight + flappyPipeGap) {
        gameOver("FLAPPY", flappyScore, EE_FLAPPY, highFlappy);
        return;
      }
    }
  }
  
  uiRefreshPalette();
  uiClear();
  display.fillRect(0, 0, SCREEN_WIDTH, FLAPPY_GROUND, C565(56, 140, 220));       // голубое небо
  uint32_t tt = millis();
  for (int i = 0; i < 3; i++) {                                       // облака
    int cx = SCREEN_WIDTH - (int)((tt / (35 + i * 15) + i * 120) % (SCREEN_WIDTH + 80));
    display.fillRoundRect(cx, 34 + i * 28, 34 + i * 10, 9, 4, C565(226, 240, 255));
  }
  // доля пройденного такта: картинка движется плавно, хотя физика считается раз в flappySpeed мс
  float frac = (float)(millis() - lastFlappyUpdate) / flappySpeed;
  if (frac > 1.0f) frac = 1.0f;
  drawFlappyPipe(flappyPipeX - (int)(6 * frac), flappyPipeTopHeight, flappyPipeGap);

  display.fillRect(0, FLAPPY_GROUND, SCREEN_WIDTH, SCREEN_HEIGHT - FLAPPY_GROUND, uiMix(uiP.accent2, uiP.bg, 0.6f));
  display.drawFastHLine(0, FLAPPY_GROUND, SCREEN_WIDTH, uiP.ok);
  int gs = (int)((tt / 10) % 16);                                     // бегущая полоса земли
  for (int x = -gs; x < SCREEN_WIDTH; x += 16) { display.drawLine(x, FLAPPY_GROUND + 14, x + 8, FLAPPY_GROUND + 4, uiMix(uiP.accent2, uiP.bg, 0.3f)); display.drawLine(x + 1, FLAPPY_GROUND + 14, x + 9, FLAPPY_GROUND + 4, uiMix(uiP.accent2, uiP.bg, 0.3f)); }
  
  {
    const float vy = flappyBirdVelocity + frac;
    int by = flappyBirdY + (int)lroundf(vy * frac);
    if (by > FLAPPY_GROUND - FLAPPY_BIRD_H) by = FLAPPY_GROUND - FLAPPY_BIRD_H;
    drawFlappyBird(FLAPPY_BIRD_X, by - FLAPPY_BIRD_H, vy);
  }
  
  gameHud("FLAPPY", flappyScore, highFlappy);
  display.display();
}

// ========== ARKANOID ==========
// Уровни лежат на SD-карте в папке /arkanoid (файлы *.txt или *.lvl).
// Формат: до 6 строк по 12 символов. '.' или '0' — пусто, '1' — обычный кирпич,
// '2' — нужно 2 удара, '3' — 3 удара. Строки, начинающиеся с ';', — комментарии.

static void arkScanLevels() {
  arkLevelCount = 0;
  arkSdOk = fmSdMount();
  if (!arkSdOk) return;
  File dir = SD.open(SNL_SYS_DIR "/arkanoid");
  if (dir && dir.isDirectory()) {
    File f = dir.openNextFile();
    while (f && arkLevelCount < ARK_MAX_LEVELS) {
      if (!f.isDirectory()) {
        const char* nm = fmBaseName(f.name());
        size_t l = strlen(nm);
        if (nm[0] != '.' && l > 0 && l < ARK_NAME_LEN &&
            (fmEndsWithNoCase(nm, ".txt") || fmEndsWithNoCase(nm, ".lvl"))) {
          strcpy(arkLevelNames[arkLevelCount++], nm);
        }
      }
      f.close();
      f = dir.openNextFile();
    }
  }
  if (dir) dir.close();
  // сортировка по имени (level1, level2, ...)
  for (int i = 1; i < arkLevelCount; i++) {
    char tmp[ARK_NAME_LEN];
    strcpy(tmp, arkLevelNames[i]);
    int j = i - 1;
    while (j >= 0 && strcasecmp(arkLevelNames[j], tmp) > 0) {
      strcpy(arkLevelNames[j + 1], arkLevelNames[j]);
      j--;
    }
    strcpy(arkLevelNames[j + 1], tmp);
  }
  fmSdUnmount();
}

static void arkFillClassic() {
  for (int i = 0; i < ARK_ROWS; i++)
    for (int j = 0; j < ARK_COLS; j++)
      arkanoidBricks[i][j] = (i < 5) ? 1 : 0;
}

static bool arkLoadLevelFile(int idx) {
  if (idx < 0 || idx >= arkLevelCount) return false;
  if (!fmSdMount()) return false;
  char path[ARK_NAME_LEN + 32];
  snprintf(path, sizeof(path), SNL_SYS_DIR "/arkanoid/%s", arkLevelNames[idx]);
  File f = SD.open(path, "r");
  if (!f) { fmSdUnmount(); return false; }
  char buf[400];
  size_t len = f.read((uint8_t*)buf, sizeof(buf) - 1);
  buf[len] = 0;
  f.close();
  fmSdUnmount();

  for (int i = 0; i < ARK_ROWS; i++)
    for (int j = 0; j < ARK_COLS; j++) arkanoidBricks[i][j] = 0;

  bool any = false;
  int row = 0;
  char* p = buf;
  while (*p && row < ARK_ROWS) {
    char* e = strchr(p, '\n');
    if (e) *e = 0;
    size_t ll = strlen(p);
    while (ll > 0 && (p[ll - 1] == '\r' || p[ll - 1] == ' ')) p[--ll] = 0;
    if (ll > 0 && p[0] != ';') {
      for (int c = 0; c < ARK_COLS && p[c]; c++) {
        int hp = (p[c] >= '1' && p[c] <= '3') ? (p[c] - '0') : 0;
        arkanoidBricks[row][c] = hp;
        if (hp) any = true;
      }
      row++;
    }
    if (!e) break;
    p = e + 1;
  }
  return any;
}

#define ARK_PAD_W    56
#define ARK_PAD_H    6
#define ARK_PAD_Y    (UI_H - 20)
#define ARK_BRICK_W  24
#define ARK_BRICK_H  9
#define ARK_BRICK_PX 26        // шаг кирпичей по X (12 колонок: 4 + 12*26 = 316)
#define ARK_BRICK_PY 11        // шаг по Y (6 рядов)
#define ARK_BRICK_X0 4
#define ARK_BRICK_Y0 (GAME_TOP + 8)
#define ARK_BALL     5         // радиус мяча
#define ARK_STEP     3         // шаг мяча за такт, px
static void arkResetBall() {
  arkanoidPaddleX = (SCREEN_WIDTH - ARK_PAD_W) / 2;
  arkanoidBallX = SCREEN_WIDTH / 2;
  arkanoidBallY = ARK_PAD_Y - 24;
  arkanoidBallDX = ARK_STEP;
  arkanoidBallDY = -ARK_STEP;
}

// Запуск выбранного уровня: sel 0 = CLASSIC, 1.. = файлы с SD
static bool arkStart(int sel) {
  if (sel <= 0) {
    arkCurLevel = -1;
    arkFillClassic();
    arkanoidSpeed = 30;
  } else {
    if (!arkLoadLevelFile(sel - 1)) { arkMsg = "LOAD ERROR"; arkMsgUntil = millis() + 2000; return false; }
    arkCurLevel = sel - 1;
    arkanoidSpeed = max(18, 30 - arkCurLevel * 3);
  }
  arkResetBall();
  arkanoidScore = 0;
  arkanoidLives = 3;
  arkInMenu = false;
  arkanoidActive = true;
  lastArkanoidUpdate = millis();
  return true;
}

void initArkanoid() {
  arkResetBall();
  arkanoidScore = 0;
  arkanoidLives = 3;
  arkCurLevel = -1;
  arkanoidSpeed = 30;
  arkFillClassic();
  arkInMenu = true;          // сначала выбор уровня
  arkMenuSel = 0; arkMenuTop = 0;
  arkMsg = ""; arkMsgUntil = 0;
  arkanoidActive = true;
  lastArkanoidUpdate = millis();
  arkScanLevels();
}

// Фиксированные цвета рядов кирпичей: красный, оранжевый, жёлтый, зелёный, голубой, фиолетовый
static uint16_t arkRowColor(int i) {
  static const uint16_t c[6] = {C565(255, 32, 64), C565(255, 128, 0), C565(255, 232, 0), C565(0, 240, 80), C565(0, 200, 255), C565(190, 70, 255)};
  return c[i % 6];
}

// Яркий объёмный кирпич: блик сверху, тень снизу. Прочность: 2 — белая полоса, 3 — белая рамка.
static void arkDrawBrick(int x, int y, int hp, uint16_t col) {
  const uint16_t white = C565(255, 255, 255);
  display.fillRect(x, y, ARK_BRICK_W, ARK_BRICK_H, col);
  display.drawFastHLine(x, y, ARK_BRICK_W, uiMix(col, white, 0.6f));
  display.drawFastVLine(x, y, ARK_BRICK_H, uiMix(col, white, 0.35f));
  display.drawFastHLine(x, y + ARK_BRICK_H - 1, ARK_BRICK_W, uiMix(col, 0x0000, 0.4f));
  display.drawFastVLine(x + ARK_BRICK_W - 1, y, ARK_BRICK_H, uiMix(col, 0x0000, 0.3f));
  if (hp == 2) display.fillRect(x + 4, y + 3, ARK_BRICK_W - 8, 2, white);
  if (hp >= 3) display.drawRect(x + 2, y + 2, ARK_BRICK_W - 4, ARK_BRICK_H - 4, white);
}

// Мяч — глянцевый шар: тёмный контур, градиент к свету, белый блик.
static void arkDrawBall(int x, int y) {
  display.fillCircle(x, y, ARK_BALL, C565(30, 40, 90));
  display.fillCircle(x, y, ARK_BALL - 1, C565(40, 170, 255));
  display.fillCircle(x - 1, y - 1, ARK_BALL - 2, C565(150, 232, 255));
  display.fillRect(x - 2, y - 2, 2, 2, C565(255, 255, 255));
}

static void arkRunMenu() {
  int total = 1 + arkLevelCount;
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_UP) == LOW) {
      arkMenuSel = (arkMenuSel - 1 + total) % total;
      lastButtonPress = millis();
    } else if (digitalRead(PIN_BTN_DOWN) == LOW) {
      arkMenuSel = (arkMenuSel + 1) % total;
      lastButtonPress = millis();
    } else if (digitalRead(PIN_BTN_OK) == LOW) {
      lastButtonPress = millis();
      btnConsumeHeld();                        // этот OK не должен дойти до самой игры
      if (arkStart(arkMenuSel)) return;
    }
    if (arkMenuSel < arkMenuTop) arkMenuTop = arkMenuSel;
    if (arkMenuSel >= arkMenuTop + 8) arkMenuTop = arkMenuSel - 7;
  }

  themeOverlay(true);        // меню выбора уровня — в цветах темы
  uiRefreshPalette();
  uiClear();
  uiHeader("ARKANOID: LEVEL", uiP.accent);
  for (int row = 0; row < 8; row++) {
    int i = arkMenuTop + row;
    if (i >= total) break;
    int y = UI_BODY_Y + 2 + row * UI_ROW_H;
    bool sel = (i == arkMenuSel);
    if (sel) display.fillRoundRect(UI_PAD / 2, y, UI_W - UI_PAD - 8, UI_ROW_H - 1, 4, uiP.accent);
    char nm[ARK_NAME_LEN];
    if (i == 0) strcpy(nm, "CLASSIC");
    else {
      strncpy(nm, arkLevelNames[i - 1], ARK_NAME_LEN - 1);
      nm[ARK_NAME_LEN - 1] = 0;
      char* dot = strrchr(nm, '.');
      if (dot) *dot = 0;
      for (char* q = nm; *q; q++) *q = toupper((unsigned char)*q);
    }
    if (strlen(nm) > 22) nm[22] = 0;
    char num[6]; snprintf(num, sizeof(num), "%02d", i + 1);
    uiText(UI_PAD + 4, y + 4, num, sel ? uiP.bg : uiP.dim);
    uiText(UI_PAD + 30, y + 4, nm, sel ? uiP.bg : uiP.fg);
  }
  uiScrollbar(UI_W - 8, UI_BODY_Y + 2, 8 * UI_ROW_H - 2, total, arkMenuSel, uiP.accent, uiP.line);
  char msg[28];
  if (millis() < arkMsgUntil) snprintf(msg, sizeof(msg), "%s", arkMsg);
  else if (!arkSdOk) snprintf(msg, sizeof(msg), "%s", "NO SD: CLASSIC ONLY");
  else if (arkLevelCount == 0) snprintf(msg, sizeof(msg), "%s", "NO system files/arkanoid");
  else snprintf(msg, sizeof(msg), "%s%d", "LEVELS ON SD: ", arkLevelCount);
  uiFooter(msg);
  display.display();
  themeOverlay(false);       // обратно к цветам игры
}

void runArkanoid() {

  if (gamePaused) {
  drawPauseScreen();
  return;
}

  if (!arkanoidActive) return;

  if (arkInMenu) { arkRunMenu(); return; }
  
  // ракетка едет непрерывно, пока кнопка удерживается: скорость зависит от времени, а не от повторов нажатия
  {
    static float fx = 0, vel = 0;
    static int shown = -1;
    static uint32_t prev = 0;
    const uint32_t now = millis();
    float dt = (now - prev) / 1000.0f;
    prev = now;
    if (dt > 0.05f) { dt = 0.016f; vel = 0; }
    if (arkanoidPaddleX != shown) { fx = arkanoidPaddleX; vel = 0; }   // сброс мяча поставил ракетку заново
    const int dir = (digitalRead(PIN_BTN_RIGHT) == LOW ? 1 : 0) - (digitalRead(PIN_BTN_LEFT) == LOW ? 1 : 0);
    const float want = dir * 300.0f;                       // px/с
    const float step = 2400.0f * dt;                       // мягкий разгон и остановка
    if (vel < want) vel = min(want, vel + step); else vel = max(want, vel - step);
    fx += vel * dt;
    if (fx < 0) { fx = 0; vel = 0; }
    if (fx > SCREEN_WIDTH - ARK_PAD_W) { fx = SCREEN_WIDTH - ARK_PAD_W; vel = 0; }
    arkanoidPaddleX = shown = (int)lroundf(fx);
  }
  if (millis() - lastButtonPress > DEBOUNCE_DELAY && digitalRead(PIN_BTN_OK) == LOW) {
    gamePaused = true; btnConsumeHeld(); lastButtonPress = millis(); return;
  }
  
  if (millis() - lastArkanoidUpdate > arkanoidSpeed) {
    lastArkanoidUpdate = millis();
    
    // Движение по осям по отдельности: при ударе о кирпич шаг отменяется и отражается только та ось,
    // по которой ударили. Так мячик никогда не «залипает» внутри кирпича/у потолка и не проскакивает его.
    auto arkHitBrick = [&](int bx0, int by0) -> bool {
      for (int i = 0; i < ARK_ROWS; i++) {
        for (int j = 0; j < ARK_COLS; j++) {
          if (!arkanoidBricks[i][j]) continue;
          int brickX = j * ARK_BRICK_PX + ARK_BRICK_X0;
          int brickY = i * ARK_BRICK_PY + ARK_BRICK_Y0;
          if (bx0 + ARK_BALL >= brickX && bx0 - ARK_BALL <= brickX + ARK_BRICK_W && by0 + ARK_BALL >= brickY && by0 - ARK_BALL <= brickY + ARK_BRICK_H) {
            arkanoidBricks[i][j]--;
            sfxTone(900 - i * 80, 12);
            if (arkanoidBricks[i][j] == 0) arkanoidScore++;
            return true;
          }
        }
      }
      return false;
    };

    // --- шаг по X ---
    int oldX = arkanoidBallX;
    arkanoidBallX += arkanoidBallDX;
    if (arkanoidBallX <= ARK_BALL)                { arkanoidBallX = ARK_BALL;               arkanoidBallDX =  abs(arkanoidBallDX); }
    if (arkanoidBallX >= SCREEN_WIDTH - ARK_BALL) { arkanoidBallX = SCREEN_WIDTH - ARK_BALL; arkanoidBallDX = -abs(arkanoidBallDX); }
    if (arkHitBrick(arkanoidBallX, arkanoidBallY)) {
      arkanoidBallX = oldX;
      arkanoidBallDX = -arkanoidBallDX;
    }

    // --- шаг по Y ---
    int oldY = arkanoidBallY;
    arkanoidBallY += arkanoidBallDY;
    if (arkanoidBallY <= GAME_TOP + ARK_BALL) { arkanoidBallY = GAME_TOP + ARK_BALL; arkanoidBallDY = abs(arkanoidBallDY); }

    if (arkanoidBallY >= ARK_PAD_Y - ARK_BALL && arkanoidBallY <= ARK_PAD_Y + ARK_STEP && arkanoidBallDY > 0 &&
        arkanoidBallX >= arkanoidPaddleX - 4 && arkanoidBallX <= arkanoidPaddleX + ARK_PAD_W + 4) {
      arkanoidBallDY = -abs(arkanoidBallDY);
      arkanoidBallY = ARK_PAD_Y - ARK_BALL - 1;
      int hitPos = arkanoidBallX - arkanoidPaddleX;
      if (hitPos < ARK_PAD_W / 3) arkanoidBallDX = -ARK_STEP;
      else if (hitPos > ARK_PAD_W * 2 / 3) arkanoidBallDX = ARK_STEP;
      else if (arkanoidBallDX == 0) arkanoidBallDX = ARK_STEP;    // в центре ракетки направление по X сохраняется
      sfxTone(600, 15);
    }

    if (arkanoidBallY > SCREEN_HEIGHT) {
      arkanoidLives--;
      if (arkanoidLives <= 0) {
        gameOver("ARKANOID", arkanoidScore, EE_ARKANOID, highArkanoid);
        return;
      }
      arkResetBall();
      delay(500);
    } else if (arkHitBrick(arkanoidBallX, arkanoidBallY)) {
      arkanoidBallY = oldY;
      arkanoidBallDY = -arkanoidBallDY;
    }

    bool allBricksGone = true;
    for (int i = 0; i < ARK_ROWS; i++) {
      for (int j = 0; j < ARK_COLS; j++) {
        if (arkanoidBricks[i][j]) allBricksGone = false;
      }
    }
    if (allBricksGone) {
      // уровень пройден: если это уровень с SD и есть следующий — грузим его
      if (arkCurLevel >= 0 && arkCurLevel + 1 < arkLevelCount) {
        uiRefreshPalette();
        uiClear();
        uiTextBigC(UI_W / 2, UI_H / 2 - 30, "LEVEL OK!", uiP.ok, 3);
        uiTextC(UI_W / 2, UI_H / 2 + 10, "Next level...", uiP.dim);
        display.display();
        delay(1200);
        int next = arkCurLevel + 1;
        if (arkLoadLevelFile(next)) {
          arkCurLevel = next;
          arkanoidSpeed = max(18, 30 - arkCurLevel * 3);
          arkResetBall();
          lastArkanoidUpdate = millis();
          return;
        }
      }
      gameOver("ARKANOID", arkanoidScore, EE_ARKANOID, highArkanoid);
      return;
    }
  }
  
  uiRefreshPalette();
  uiClear();
  gameHud("ARKANOID", arkanoidScore, highArkanoid);
  for (int i = 0; i < ARK_ROWS; i++) {
    for (int j = 0; j < ARK_COLS; j++) {
      if (arkanoidBricks[i][j]) {
        arkDrawBrick(j * ARK_BRICK_PX + ARK_BRICK_X0, i * ARK_BRICK_PY + ARK_BRICK_Y0, arkanoidBricks[i][j], arkRowColor(i));
      }
    }
  }
  for (int l = 0; l < arkanoidLives; l++) display.fillCircle(10 + l * 14, SCREEN_HEIGHT - 8, 4, uiP.bad);   // жизни
  display.fillRoundRect(arkanoidPaddleX, ARK_PAD_Y, ARK_PAD_W, ARK_PAD_H, 3, uiP.accent);
  arkDrawBall(arkanoidBallX, arkanoidBallY);
  
  display.display();
}

//================ CMD ====================
// Раскладка CMD: слой 0 — цифры и буквы, слой 1 — символы.
// '^' переключает слой, '<' стирает символ, '@' выполняет команду.

// ---------- калькулятор: snldo calc 2+2*(3-1) ----------
static const char* cmdExprP;
static bool cmdExprErr;
static void cmdSkip() { while (*cmdExprP == ' ') cmdExprP++; }
static double cmdParseExpr();
static double cmdParseAtom() {
  cmdSkip();
  if (*cmdExprP == '(') {
    cmdExprP++;
    double v = cmdParseExpr();
    cmdSkip();
    if (*cmdExprP == ')') cmdExprP++; else cmdExprErr = true;
    return v;
  }
  if (*cmdExprP == '-') { cmdExprP++; return -cmdParseAtom(); }
  if (*cmdExprP == '+') { cmdExprP++; return cmdParseAtom(); }
  if (!((*cmdExprP >= '0' && *cmdExprP <= '9') || *cmdExprP == '.')) { cmdExprErr = true; return 0; }
  char* end;
  double v = strtod(cmdExprP, &end);
  if (end == cmdExprP) { cmdExprErr = true; return 0; }
  cmdExprP = end;
  return v;
}
static double cmdParseTerm() {
  double v = cmdParseAtom();
  for (;;) {
    if (cmdExprErr) return 0;
    cmdSkip();
    char c = *cmdExprP;
    if (c == '*') { cmdExprP++; v *= cmdParseAtom(); }
    else if (c == '/') {
      cmdExprP++;
      double d = cmdParseAtom();
      if (d == 0) { cmdExprErr = true; return 0; }
      v /= d;
    }
    else break;
  }
  return v;
}
static double cmdParseExpr() {
  double v = cmdParseTerm();
  for (;;) {
    if (cmdExprErr) return 0;
    cmdSkip();
    char c = *cmdExprP;
    if (c == '+') { cmdExprP++; v += cmdParseTerm(); }
    else if (c == '-') { cmdExprP++; v -= cmdParseTerm(); }
    else break;
  }
  return v;
}
static String cmdFmtNum(double v) {
  if (fabs(v) < 1e9 && v == (double)(long)v) return String((long)v);
  String s = String(v, 4);
  while (s.endsWith("0")) s.remove(s.length() - 1);
  if (s.endsWith(".")) s.remove(s.length() - 1);
  return s;
}

// ---------- запуск приложений: snldo open <имя> ----------
struct CmdApp { const char* name; int state; void (*init)(); };
static const CmdApp CMD_APPS[] = {
  // игры
  {"snake", SNAKE, initSnake}, {"pong", PONG, initPong}, {"racer", CAR, initCarGame}, {"car", CAR, initCarGame}, {"city", CAR, initCarGame},
  {"dino", DINO, initDinoGame}, {"appledash", SHOOTER, initShooterGame}, {"apple", SHOOTER, initShooterGame}, {"platformer", SHOOTER, initShooterGame}, {"platform", SHOOTER, initShooterGame}, {"invaders", SHOOTER, initShooterGame}, {"spaceinvaders", SHOOTER, initShooterGame}, {"shooter", SHOOTER, initShooterGame}, {"flappy", FLAPPY, initFlappy},
  {"arkanoid", ARKANOID, initArkanoid}, {"tanks", TANKS, initTanks}, {"tetris", TETRIS, initTetris},
  {"doom", DOOM, initDoom}, {"pacarcade", PACMAN, initPacman}, {"freeride", FREERIDE, initFreeride}, {"pacman", PACMAN, initPacman}, {"tower", TOWER, initTower}, {"mario", MARIO, initMario}, {"nes", NES_APP, initNes}, {"dendy", NES_APP, initNes}, {"sdgames", NES_APP, initNes},
  // приложения
  {"stopwatch", STOPWATCH, nullptr}, {"flashlight", FLASHLIGHT, nullptr}, {"led", LED_APP, initLedApp}, {"calc", CALCULATOR, nullptr},
  {"random", RANDOM_GEN, nullptr}, {"cmd", CMD_LINE, nullptr}, {"sound", SOUND_PAD, nullptr},
  {"mp3", MP3_PLAYER, nullptr}, {"radio", RADIO_APP, initRadio}, {"rubik", RUBIK, nullptr}, {"3d", RENDER_3D, nullptr}, {"clock", CLOCK, initClock}, {"alarm", ALARM_APP, initAlarm},
  {"joystick", JOYSTICK_APP, nullptr}, {"files", FILE_MANAGER, initFileManager}, {"paint", PAINT, initPaint}, {"weather", WEATHER_APP, initWeather},
  // настройки и разделы
  {"wifi", WIFI_SETUP, initWifiSetup}, {"bootlogo", BOOT_LOGO_SETTINGS, initBootLogoMenu},
  {"firmware", FW_UPDATE, initFwMenu}, {"fw", FW_UPDATE, initFwMenu},
  {"brightness", BRIGHTNESS_SETTINGS, initBrightness}, {"bootspeed", BOOT_SPEED_SETTINGS, nullptr},
  {"theme", THEME_SETTINGS, nullptr}, {"records", SHOW_RECORDS, nullptr}, {"code", CODE_VIEWER, nullptr},
  {"about", ABOUT, nullptr}, {"pet", PET_MENU, nullptr},
  {"menu", MAIN_MENU, nullptr}, {"games", GAMES_MENU, nullptr}, {"apps", UTILS_MENU, nullptr}, {"utils", UTILS_MENU, nullptr}, {"fun", FUN_MENU, nullptr}, {"interface", INTERFACE_MENU, nullptr}, {"screensaver", IDLE_SETTINGS, initIdleSettings}, {"style", STYLE_MENU, initStyleMenu},
  {"settings", SETTINGS_MENU, nullptr}
};
#define CMD_APPS_COUNT (sizeof(CMD_APPS) / sizeof(CMD_APPS[0]))

static bool cmdOpenApp(const String& name) {
  for (size_t i = 0; i < CMD_APPS_COUNT; i++) {
    if (name == CMD_APPS[i].name) {
      if (CMD_APPS[i].init) CMD_APPS[i].init();
      changeState(CMD_APPS[i].state);
      return true;
    }
  }
  return false;
}

static void goReplay(int state) {
  for (size_t i = 0; i < CMD_APPS_COUNT; i++) {
    if (CMD_APPS[i].state != state || !CMD_APPS[i].init) continue;
    CMD_APPS[i].init();
    changeState(state);
    return;
  }
}

static String cmdAppList() {
  String s = "Open:";
  for (size_t i = 0; i < CMD_APPS_COUNT; i++) {
    s += (i % 4 == 0) ? "\n" : " ";
    s += CMD_APPS[i].name;
  }
  return s;
}

static String cmdUptime() {
  unsigned long s = millis() / 1000;
  String r = "";
  if (s >= 86400) { r += String(s / 86400); r += "d "; }
  r += String((s / 3600) % 24); r += "h ";
  r += String((s / 60) % 60); r += "m ";
  r += String(s % 60); r += "s";
  return r;
}

static const char CMD_HELP[] =
  "snldo <command>\n"
  "-- info --\n"
  "info ver mem uptime\n"
  "temp cpu wifi ip mac\n"
  "time sd hi petstat\n"
  "-- settings --\n"
  "theme [custom|dark|white|green|blue|\n red|orange|purple|cyan|pink|gray]\n"
  "bright [1-10|up|down]\n"
  "style [grid|carousel|list|side]\n"
  "idle [off|5-300]\n"
  "music [on|off]\n"
  "-- screen --\n"
  "invert  flip\n"
  "screen off (key=on)\n"
  "sleep (use BOOT in menu)\n"
  "-- tools --\n"
  "calc <expr>  echo <t>\n"
  "rand [a] [b]  coin\n"
  "hex dec bin <n>\n"
  "beep [hz] [ms]\n"
  "led [off|red|test|pin N]\n"
  "-- launch --\n"
  "open <name>\n"
  "(open = list) or just\n"
  "snake, doom, paint...\n"
  "-- web --\n"
  "web   (start remote)\n"
  "web off\n"
  "-- system --\n"
  "reboot  clear";

String executeCmd(String cmd) {
  cmd.trim();

  // ========== ТРЕБУЕМ ПРЕФИКС snldo ==========
  if (!cmd.startsWith("snldo ")) {
    if (cmd == "snldo") {
      return "Error: missing command. Usage: snldo <command>";
    }
    return "Error: missing 'snldo' prefix. Example: snldo help";
  }

  cmd = cmd.substring(6);
  cmd.trim();

  // команда + аргументы
  String c = cmd, a = "";
  int sp = cmd.indexOf(' ');
  if (sp > 0) {
    c = cmd.substring(0, sp);
    a = cmd.substring(sp + 1);
    a.trim();
  }
  c.toLowerCase();
  String al = a;
  al.toLowerCase();

  // ========== СПРАВКА / ИНФОРМАЦИЯ ==========
  if (c == "help" || c == "?") {
    return String(CMD_HELP);
  }
  else if (c == "info") {
    String info = "SNLGAMING " SNL_FW_VERSION "\n";
    info += "RAM: " + String(ESP.getFreeHeap()) + " bytes\n";
    info += "Flash: " + String(ESP.getFlashChipSize() / 1024) + " KB\n";
    info += "Theme: " + String(userWhite ? "LIGHT" : "DARK") + " #" + String(themeId) + "\n";
    info += "Up: " + cmdUptime();
    return info;
  }
  else if (c == "ver") {
    String s = "SNL " SNL_FW_VERSION "\n" + String(ESP.getChipModel()) + " rev" + String(ESP.getChipRevision()) + "\n";
    s += String(ESP.getChipCores()) + " cores, " + String(ESP.getCpuFreqMHz()) + " MHz\n";
    s += "SDK " + String(ESP.getSdkVersion()) + "\n";
    s += "Build " + String(__DATE__) + " " + String(__TIME__);
    return s;
  }
  else if (c == "mem") {
    String s = "Free: " + String(ESP.getFreeHeap()) + "\n";
    s += "Min free: " + String(ESP.getMinFreeHeap()) + "\n";
    s += "Max block: " + String(ESP.getMaxAllocHeap()) + "\n";
    s += "Heap: " + String(ESP.getHeapSize());
    return s;
  }
  else if (c == "uptime") {
    return "Uptime: " + cmdUptime();
  }
  else if (c == "temp") {
    return "Chip temp: " + String(temperatureRead(), 1) + " C";
  }
  else if (c == "cpu") {
    if (a.length()) {
      int m = a.toInt();
      if (m != 80 && m != 160 && m != 240) return "Usage: cpu 80|160|240";
      setCpuFrequencyMhz(m);
    }
    return "CPU: " + String(getCpuFrequencyMhz()) + " MHz";
  }
  else if (c == "wifi") {
    String s;
    if (WiFi.status() == WL_CONNECTED) {
      s += "STA: " + WiFi.SSID() + "\n";
      s += "IP: " + WiFi.localIP().toString() + "\n";
      s += "RSSI: " + String(WiFi.RSSI()) + " dBm";
    } else {
      s += "STA: not connected";
    }
    if (WiFi.getMode() & WIFI_MODE_AP) {
      s += "\nAP: " + String(BL_AP_SSID) + "\n";
      s += "AP IP: " + WiFi.softAPIP().toString() + "\n";
      s += "Clients: " + String(WiFi.softAPgetStationNum());
    }
    return s;
  }
  else if (c == "ip") {
    String s = (WiFi.status() == WL_CONNECTED) ? ("LAN: " + WiFi.localIP().toString()) : String("LAN: not connected");
    if (WiFi.getMode() & WIFI_MODE_AP) s += "\nAP: " + WiFi.softAPIP().toString();
    return s;
  }
  else if (c == "mac") {
    return "MAC: " + WiFi.macAddress();
  }
  else if (c == "time" || c == "date") {
    struct tm t;
    if (!getLocalTime(&t, 50)) return "No time yet.\nConnect to Wi-Fi.";
    char buf[32];
    strftime(buf, sizeof(buf), "%H:%M:%S\n%d.%m.%Y", &t);
    return String(buf);
  }
  else if (c == "sd") {
    bool was = fmSdMounted;
    if (!fmSdMount()) return "SD: no card";
    uint8_t ty = SD.cardType();
    String s = "SD: ";
    s += (ty == CARD_MMC) ? "MMC" : (ty == CARD_SDHC) ? "SDHC" : "SD";
    s += "\nSize: " + String((unsigned long)(SD.cardSize() / (1024ULL * 1024ULL))) + " MB";
    if (!was) fmSdUnmount();
    return s;
  }
  else if (c == "hi") {
    String s = "Snake " + String(highSnake) + "\n";
    s += "Pong " + String(highPong) + "\n";
    s += "City " + String(highCar) + "\n";
    s += "Dino " + String(highDino) + "\n";
    s += "Apple Dash " + String(highShooter) + "\n";
    s += "Flappy " + String(highFlappy) + "\n";
    s += "Arkanoid " + String(highArkanoid) + "\n";
    s += "Tanks " + String(highTanks) + "\n";
    s += "Tetris " + String(tetrisHighScore) + "\n";
    s += "Freeride " + String(highFreeride) + "\n";
    s += "Pacman " + String(highPacman) + "\n";
    s += "Tower " + String(highTower) + "\n";
    s += "Mario " + String(highMario);
    return s;
  }
  else if (c == "petstat") {
    String s = "Level: " + String(petLevel) + "\n";
    s += "Hunger: " + String(petHunger) + "\n";
    s += "Mood: " + String(petMood) + "\n";
    s += "Score: " + String(petScore);
    return s;
  }

  // ========== НАСТРОЙКИ ==========
  else if (c == "theme") {
    static const char* const tn[THEME_COUNT] = {"green", "blue", "red", "orange", "purple", "cyan", "pink", "gray",
                                                "yellow", "lime", "mint", "sky", "indigo", "violet", "rose", "coral"};
    static const char* const sn[THEME_SHADES] = {"standard", "soft", "vivid", "deep", "warm", "cool"};
    String t = al; t.toLowerCase();
    if (t == "custom") {
      if (!ctHasData) { ctCopyPreset(); }
      ctSetOn(true);
      return "Theme: custom";
    }
    if (ctOn) ctSetOn(false);
    if (t == "dark") userWhite = false;
    else if (t == "white" || t == "light") userWhite = true;
    else {
      bool found = false;
      for (int i = 0; i < THEME_COUNT; i++) if (t == tn[i]) { themeId = i; found = true; }
      for (int i = 0; i < THEME_SHADES; i++) if (t == sn[i]) { themeShade = i; found = true; }
      if (!found) userWhite = !userWhite;
    }
    whiteTheme = userWhite && !uiGameMode;
    saveTheme();
    uiRefreshPalette();
    return "Theme: " + String(tn[themeId]) + " / " + String(sn[themeShade]) + (userWhite ? " / light" : " / dark");
  }
  else if (c == "bright") {
    if (!a.length()) return "Brightness: " + String(brightLevel) + "/10";
    int v = brightLevel;
    if (al == "up") v++;
    else if (al == "down") v--;
    else {
      v = a.toInt();
      if (v > 10) v /= 10;                       // 50 -> 5, 100 -> 10
    }
    if (v < 1 || v > 10) return "Usage: bright 1-10|up|down";
    brightLevel = v;
    applyBrightnessLevel(brightLevel);
    EEPROM.write(EE_BRIGHT, brightLevel);
    EEPROM.commit();
    return "Brightness: " + String(brightLevel) + "/10";
  }
  else if (c == "style") {
    static const char* const nm[MENU_STYLES] = {"grid", "carousel", "list", "sidebar", "desktop"};
    int v = menuStyle;
    if (al == "grid" || al == "0") v = 0;
    else if (al == "carousel" || al == "1") v = 1;
    else if (al == "list" || al == "2") v = 2;
    else if (al == "sidebar" || al == "side" || al == "3") v = 3;
    else if (al == "desktop" || al == "4") v = 4;
    else if (a.length()) return "Usage: style grid|carousel|list|sidebar|desktop";
    menuStyle = v;
    EEPROM.write(EE_MENU_STYLE, menuStyle);
    EEPROM.commit();
    return String("Menu style: ") + nm[v];
  }
  else if (c == "idle") {
    if (a.length()) {
      if (al == "off") idleUnits = 0;
      else {
        int sv = a.toInt();
        if (sv < 5 || sv > 300) return "Usage: idle off|5-300 (sec)";
        idleUnits = (sv + 2) / 5;
      }
      EEPROM.write(EE_IDLE, idleUnits);
      EEPROM.commit();
    }
    return idleUnits ? "Idle clock: " + String(idleUnits * 5) + " s" : String("Idle clock: off");
  }
  else if (c == "music") {
    return "Boot music removed";
  }

  // ========== ЭКРАН / ПИТАНИЕ ==========
  else if (c == "invert") {
    wrInverted = !wrInverted;
    display.invertDisplay(wrInverted);
    return "";
  }
  else if (c == "flip") {
    cmdFlipped = !cmdFlipped;
    display.setRotation(cmdFlipped ? 2 : 0);
    return "";
  }
  else if (c == "screen") {
    if (al == "off") {
      display.setPanelPower(false);
      cmdScreenOff = true;
      return "";
    }
    if (al == "on") {
      display.setPanelPower(true);
      cmdScreenOff = false;
      return "";
    }
    return "Usage: screen on|off";
  }
  else if (c == "sleep") {
    return "Sleep: hold BOOT in a menu";   // сон только из меню (удержание BOOT)
    display.setPanelPower(false);
    while (digitalRead(PIN_BTN_OK) == LOW) delay(10);   // дождаться отпускания SELECT, иначе сразу проснёмся
    delay(200);
    esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_WAKE, 0);   // OK (GPIO21, RTC-пин) на землю — проснуться
    rtc_gpio_pullup_en((gpio_num_t)PIN_WAKE);
    rtc_gpio_pulldown_dis((gpio_num_t)PIN_WAKE);
    esp_deep_sleep_start();
    return "";
  }
  else if (c == "reboot") {
    ESP.restart();
    return "";
  }
  else if (c == "clear") {
    cmdInput = "";
    return "";
  }

  // ========== ИНСТРУМЕНТЫ ==========
  else if (c == "calc" && a.length()) {
    cmdExprP = a.c_str();
    cmdExprErr = false;
    double v = cmdParseExpr();
    cmdSkip();
    if (cmdExprErr || *cmdExprP != 0) return "Error: bad expression";
    return a + "\n= " + cmdFmtNum(v);
  }
  else if (c == "echo") {
    return a;
  }
  else if (c == "rand") {
    long lo = 1, hi = 100, n1 = 0, n2 = 0;
    int got = sscanf(a.c_str(), "%ld %ld", &n1, &n2);
    if (got == 1) hi = n1;
    else if (got == 2) { lo = n1; hi = n2; }
    if (hi < lo) { long t = lo; lo = hi; hi = t; }
    long r = lo + (long)(esp_random() % (uint32_t)(hi - lo + 1));
    return String(r) + "  [" + String(lo) + ".." + String(hi) + "]";
  }
  else if (c == "coin") {
    return (esp_random() & 1) ? "HEADS" : "TAILS";
  }
  else if (c == "hex") {
    if (!a.length()) return "Usage: hex <number>";
    String s = String((unsigned long)strtoul(a.c_str(), nullptr, 10), HEX);
    s.toUpperCase();
    return "0x" + s;
  }
  else if (c == "dec") {
    if (!a.length()) return "Usage: dec <hex>";
    return String((unsigned long)strtoul(a.c_str(), nullptr, 16));
  }
  else if (c == "bin") {
    if (!a.length()) return "Usage: bin <number>";
    return String((unsigned long)strtoul(a.c_str(), nullptr, 10), BIN);
  }
  else if (c == "led") {
    return ledCmd(al);                                   // snldo led [on|off|rainbow|red|hue N|bri N|speed N|list]
  }
  else if (c == "beep") {
    int f = 1000, ms = 150;
    sscanf(a.c_str(), "%d %d", &f, &ms);
    if (f < 50) f = 50;
    if (f > 8000) f = 8000;
    if (ms < 10) ms = 10;
    if (ms > 2000) ms = 2000;
    sfxTone(f, ms);
    return "Beep " + String(f) + " Hz, " + String(ms) + " ms";
  }

  // ========== ВЕБ-УПРАВЛЕНИЕ ==========
  else if (c == "web") {
    if (al == "off" || al == "stop") {
      wrStop();
      return "Web remote: OFF";
    }
    wrStart();
    return wrInfoText();
  }

  // ========== ЗАПУСК ПРИЛОЖЕНИЙ ==========
  else if (c == "open" || c == "run") {
    if (!a.length()) return cmdAppList();
    if (cmdOpenApp(al)) return "";
    return "Unknown: " + a + "\nType: snldo open";
  }
  else if (cmdOpenApp(c)) {                        // snldo snake, snldo doom, snldo paint ...
    return "";
  }

  return "Unknown command. Type 'snldo help'";
}

// Разбивает cmdOutput на строки по CMD_COLS символов (перенос по пробелам)
#define CMD_COLS 50        // символов в строке вывода (320 px / 6 минус поля)
void cmdBuildLines() {
  cmdLineCount = 0;
  cmdScroll = 0;
  String cur = "";
  int len = cmdOutput.length();
  for (int i = 0; i <= len; i++) {
    char ch = (i < len) ? cmdOutput[i] : '\n';
    if (ch == '\r') continue;
    if (ch == '\n') {
      if (cmdLineCount < CMD_MAX_LINES) cmdLines[cmdLineCount++] = cur;
      cur = "";
      continue;
    }
    if (ch == ' ' && cur.length() == 0) continue;   // пробел после переноса не нужен
    cur += ch;
    if (cur.length() >= CMD_COLS) {
      char nx = (i + 1 < len) ? cmdOutput[i + 1] : '\n';
      int spPos = cur.lastIndexOf(' ');
      if (nx == '\n' || nx == ' ' || spPos <= 0) {
        if (cmdLineCount < CMD_MAX_LINES) cmdLines[cmdLineCount++] = cur;
        cur = "";
      } else {
        if (cmdLineCount < CMD_MAX_LINES) cmdLines[cmdLineCount++] = cur.substring(0, spPos);
        cur = cur.substring(spPos + 1);
      }
    }
  }
  while (cmdLineCount > 1 && cmdLines[cmdLineCount - 1].length() == 0) cmdLineCount--;
}

void runCmdResult() {
  static unsigned long lastCmdScroll = 0;

  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_BACK) == LOW) {
      changeState(CMD_LINE);   // ← возврат в командную строку
      cmdOutput = "";          // очищаем вывод
      lastButtonPress = millis();
      return;
    }
  }

  const int VISIBLE = 10;
  if (millis() - lastCmdScroll > 110) {
    if (digitalRead(PIN_BTN_UP) == LOW && cmdScroll > 0) { cmdScroll--; lastCmdScroll = millis(); }
    if (digitalRead(PIN_BTN_DOWN) == LOW && cmdScroll < cmdLineCount - VISIBLE) { cmdScroll++; lastCmdScroll = millis(); }
  }

  uiRefreshPalette();
  uiClear();
  uiHeader("COMMAND RESULT", uiP.accent);
  if (cmdLineCount > VISIBLE) {
    char pg[16];
    snprintf(pg, sizeof(pg), "%d/%d", cmdScroll + 1, cmdLineCount - VISIBLE + 1);
    const int iw = uiStatusIconsWidth();
    uiTextR(UI_W - UI_PAD - iw - (iw ? 12 : 0), (UI_HDR_H - 8) / 2 + 1, pg, uiP.dim);
  }

  // строки вывода (шрифт 5x7, до CMD_COLS символов в строке)
  for (int k = 0; k < VISIBLE; k++) {
    int idx = cmdScroll + k;
    if (idx >= cmdLineCount) break;
    uiText(UI_PAD, UI_BODY_Y + 3 + k * 13, cmdLines[idx].c_str(), (k & 1) ? uiP.dim : uiP.fg);
  }
  if (cmdLineCount > VISIBLE) uiScrollbar(UI_W - 8, UI_BODY_Y + 2, VISIBLE * 13, cmdLineCount - VISIBLE + 1, cmdScroll, uiP.accent, uiP.panelHi);
  uiFooter(cmdLineCount > VISIBLE ? "UP/DN: SCROLL   BACK" : "BACK: RETURN");
  display.display();
}

static uint8_t cmdRoleAt(int y, int x) { return sharedKbRole(y, x); }

void runCmdLine() {
  static float cmdSmoothX = 0;
  static float cmdSmoothY = 0;
  static int cmdTargetX = 0;
  static int cmdTargetY = 0;
  static unsigned long lastCmdAnim = 0;
  static unsigned long lastCmdMove = 0;

  if (!cmdActive) {
    cmdActive = true;
    cmdInput = "";
    cmdLayout = langRU ? 0 : 1; cmdCaps = true;
    cmdCursorX = 0;
    cmdCursorY = 0;
    cmdTargetX = 0;
    cmdTargetY = 0;
    cmdSmoothX = 0;
    cmdSmoothY = 0;
  }

  // Управление курсором
  if (millis() - lastCmdMove > 120) {
    bool moved = false;
    if (digitalRead(PIN_BTN_UP) == LOW) {
      if (cmdTargetY > 0) { cmdTargetY--; moved = true; }
      else if (cmdLast.length() && cmdInput != cmdLast) {      // UP в верхнем ряду — вернуть прошлую команду
        cmdInput = cmdLast;
        lastCmdMove = millis();
        lastButtonPress = millis();
      }
    }
    if (digitalRead(PIN_BTN_DOWN) == LOW && cmdTargetY < 4) { cmdTargetY++; moved = true; }
    if (digitalRead(PIN_BTN_LEFT) == LOW && sharedKbMove(cmdTargetY, cmdTargetX, -1) != cmdTargetX) { cmdTargetX = sharedKbMove(cmdTargetY, cmdTargetX, -1); moved = true; }
    if (digitalRead(PIN_BTN_RIGHT) == LOW && sharedKbMove(cmdTargetY, cmdTargetX, 1) != cmdTargetX) { cmdTargetX = sharedKbMove(cmdTargetY, cmdTargetX, 1); moved = true; }

    if (moved) {
      lastCmdMove = millis();
      lastButtonPress = millis();
      cmdCursorX = cmdTargetX;
      cmdCursorY = cmdTargetY;
    }
  }

  // Ввод символов
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_OK) == LOW) {
      char selected[3] = {0};
      cmdKeyAt(cmdCursorY, cmdCursorX, selected);
      const uint8_t role = cmdRoleAt(cmdCursorY, cmdCursorX);
      if (role == 3) {
        if (cmdInput.length() > 0) {
          cmdLast = cmdInput;
          cmdOutput = executeCmd(cmdInput);
          if (cmdOutput.length() > 0) {
            cmdBuildLines();
            changeState(CMD_RESULT);
          } else {
            cmdInput = "";
          }
        }
      } else if (role == 1) {
        if (cmdInput.length() > 0) { char b[64]; strlcpy(b, cmdInput.c_str(), sizeof(b)); sharedKbBackspace(b); cmdInput = b; }
      } else if (role == 2) {
        cmdLayout = (cmdLayout + 1) % 3;
      } else if (role == 4) {
        cmdCaps = !cmdCaps;
      } else if (cmdInput.length() + strlen(selected) < 60) {
        cmdInput += selected;
        if (cmdCaps && cmdLayout != 2) cmdCaps = false;
      }
      lastButtonPress = millis();
    }
  }

  // Плавная анимация плашки-курсора (в клетках клавиатуры)
  if (millis() - lastCmdAnim > 16) {
    lastCmdAnim = millis();
    cmdSmoothX += (cmdTargetX - cmdSmoothX) * 0.30f;
    cmdSmoothY += (cmdTargetY - cmdSmoothY) * 0.30f;
  }

  // Отрисовка
  uiRefreshPalette();
  uiKbDraw(wrEnabled ? "SNLDO CMD  WEB" : "SNLDO CMD", "> ", cmdInput.c_str(), false,
           cmdKeyAt, cmdRoleAt, cmdSmoothX, cmdSmoothY, cmdCursorX, cmdCursorY, cmdLayout == 0 ? "РУ" : (cmdLayout == 1 ? "EN" : "123"));
  display.display();
}

//================ WEB REMOTE (экран из Настроек) ====================
// SELECT — включить/выключить веб-пульт, BACK — назад в настройки (пульт при этом продолжает работать).
void runWebRemote() {
  if (millis() - lastButtonPress > DEBOUNCE_DELAY && digitalRead(PIN_BTN_OK) == LOW) {
    if (wrEnabled) wrStop(); else wrStart();
    lastButtonPress = millis();
  }

  // Экран статичный: перерисовываем 4 раза в секунду, а не на каждом проходе loop() (раньше — сотни раз в секунду)
  static unsigned long wrDrawAt = 0;
  static bool wrDrawnEn = false;
  const bool qrKey = snlQrToggle();
  if (!qrKey && millis() - wrDrawAt < 250 && wrDrawnEn == wrEnabled) return;
  wrDrawAt = millis(); wrDrawnEn = wrEnabled;

  uiRefreshPalette();
  if (snlQrOn && wrEnabled && WiFi.status() == WL_CONNECTED) {
    snlQrDraw(("http://" + WiFi.localIP().toString()).c_str());
    return;
  }
  uiClear();
  uiHeader("WEB REMOTE", uiP.accent);
  // индикатор ON/OFF после заголовка
  {
    const char* st = wrEnabled ? "ON" : "OFF";
    const int w = (int)trLen(trs(st)) * 6 + 14;
    display.fillRoundRect(uiTextW2("WEB REMOTE") + UI_PAD + 16, 4, w, 15, 6, wrEnabled ? uiP.ok : uiP.panelHi);
    uiText(uiTextW2("WEB REMOTE") + UI_PAD + 23, 7, st, wrEnabled ? uiP.bg : uiP.dim);
  }

  if (wrEnabled) {
    char b[72];
    const int y = UI_BODY_Y;
    if (WiFi.status() == WL_CONNECTED) {
      uiTextC(UI_W / 2, y + 10, langRU ? "1) Подключите телефон к Wi-Fi" : "1) Connect phone to Wi-Fi", uiP.fg);
      uiText2C(UI_W / 2, y + 24, WiFi.SSID().c_str(), uiP.accent2);
      uiTextC(UI_W / 2, y + 52, langRU ? "2) Откройте в браузере" : "2) Open in browser", uiP.fg);
      snprintf(b, sizeof(b), "http://%s", WiFi.localIP().toString().c_str());
      display.fillRoundRect(UI_PAD, y + 66, UI_W - 2 * UI_PAD, 26, 7, uiP.panel);
      display.drawRoundRect(UI_PAD, y + 66, UI_W - 2 * UI_PAD, 26, 7, uiP.accent);
      uiText2C(UI_W / 2, y + 71, b, uiP.accent2);
    } else {
      uiText2C(UI_W / 2, y + 30, langRU ? "Нет Wi-Fi" : "No Wi-Fi", uiP.bad);
      uiTextC(UI_W / 2, y + 60, langRU ? "Подключите плату к роутеру:" : "Connect the board to a router:", uiP.fg);
      uiTextC(UI_W / 2, y + 76, langRU ? "Настройки -> Wi-Fi" : "Settings -> Wi-Fi", uiP.dim);
    }
    uiTextC(UI_W / 2, y + 116, langRU ? "OK: выключить  ->: QR  BACK: назад" : "OK: turn off  ->: QR  BACK: exit", uiP.dim);
  } else {
    // экран-заглушка: иконка «монитор» и пояснение
    const int mx = UI_W / 2, my = UI_BODY_Y + 8;
    display.drawRoundRect(mx - 30, my, 60, 40, 6, uiP.dim);
    display.drawRoundRect(mx - 29, my + 1, 58, 38, 5, uiP.dim);
    display.fillRect(mx - 6, my + 40, 12, 6, uiP.dim);
    display.fillRect(mx - 16, my + 46, 32, 4, uiP.dim);
    display.fillRoundRect(mx - 24, my + 6, 48, 28, 3, uiP.panelHi);
    if (wrErr[0]) {
      uiTextC(UI_W / 2, my + 62, "WiFi start failed:", uiP.bad);
      uiTextC(UI_W / 2, my + 76, wrErr, uiP.bad);
    } else {
      uiText2C(UI_W / 2, my + 60, "Remote is stopped.", uiP.fg);
      uiTextC(UI_W / 2, my + 84, "Screen + buttons in", uiP.dim);
      uiTextC(UI_W / 2, my + 96, "your browser.", uiP.dim);
    }
  }
  display.display();
}

//============== SOUND PUD ===============
void playCoinSound() {
  // Звук монетки (восходящий)
  for (int f = 800; f <= 1600; f += 50) {
    sfxTone(f, 15);
    delay(10);
  }
  sfxNoTone();
}

void playBeepSound() {
  // Короткий писк
  sfxTone(1200, 100);
  delay(100);
  sfxNoTone();
}

void playLaserSound() {
  // Лазер (нисходящий)
  for (int f = 2000; f >= 500; f -= 80) {
    sfxTone(f, 10);
    delay(5);
  }
  sfxNoTone();
}

void playExplosionSound() {
  // Взрыв (шум + падение)
  for (int i = 0; i < 20; i++) {
    sfxTone(random(300, 800), 20);
    delay(10);
  }
  for (int f = 500; f >= 100; f -= 30) {
    sfxTone(f, 20);
    delay(15);
  }
  sfxNoTone();
}

void playPowerUpSound() {
  // Повышение уровня
  for (int f = 400; f <= 1200; f += 100) {
    sfxTone(f, 50);
    delay(50);
  }
  sfxNoTone();
}

void playErrorSound() {
  // Ошибка (гудок)
  sfxTone(200, 300);
  delay(300);
  delay(50);
  sfxTone(200, 300);
  delay(300);
  sfxNoTone();
}

void playBoingSound() {
  // Прыжок (пружина)
  for (int f = 400; f <= 1000; f += 40) {
    sfxTone(f, 10);
    delay(5);
  }
  for (int f = 1000; f >= 400; f -= 50) {
    sfxTone(f, 10);
    delay(8);
  }
  sfxNoTone();
}

void playVictorySound() {
  // Победный фанфар
  int melody[] = {523, 659, 784, 1046};
  int durations[] = {200, 200, 200, 400};
  for (int i = 0; i < 4; i++) {
    sfxTone(melody[i], durations[i]);
    delay(durations[i] + 30);
  }
  sfxNoTone();
}

void playSound(int index) {
  if (millis() - lastSoundTime < 300) return; // защита от спама
  
  switch(index) {
    case 0: playCoinSound(); break;
    case 1: playBeepSound(); break;
    case 2: playLaserSound(); break;
    case 3: playExplosionSound(); break;
    case 4: playPowerUpSound(); break;
    case 5: playErrorSound(); break;
    case 6: playBoingSound(); break;
    case 7: playVictorySound(); break;
  }
  lastSoundTime = millis();
}

void runSoundPad() {
  static float soundSmoothY = 0;
  static int soundTargetIndex = 0;
  static unsigned long lastSoundAnim = 0;
  
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_UP) == LOW) {
      if (soundSelection > 0) {
        soundSelection--;
      } else {
        soundSelection = 7;
      }
      soundTargetIndex = soundSelection;
      lastButtonPress = millis();
    }
    
    if (digitalRead(PIN_BTN_DOWN) == LOW) {
      if (soundSelection < 7) {
        soundSelection++;
      } else {
        soundSelection = 0;
      }
      soundTargetIndex = soundSelection;
      lastButtonPress = millis();
    }
    
    if (digitalRead(PIN_BTN_OK) == LOW) {
      playSound(soundSelection);
      lastButtonPress = millis();
    }
    
  }
  
  if (millis() - lastSoundAnim > 16) {
    lastSoundAnim = millis();
    float targetY = UI_BODY_Y + 2 + soundTargetIndex * UI_ROW_H;
    soundSmoothY = soundSmoothY + (targetY - soundSmoothY) * 0.35;
  }
  
  uiRefreshPalette();
  uiClear();
  uiHeader("SOUNDPAD", uiP.accent2);                              // все 8 звуков на одном экране
  int cursorY = (int)soundSmoothY;
  display.fillRoundRect(UI_PAD / 2, cursorY, UI_W - UI_PAD - 6, UI_ROW_H - 1, 5, uiTileColor(soundTargetIndex));
  for (int idx = 0; idx < 8; idx++) {
    int y = UI_BODY_Y + 2 + idx * UI_ROW_H;
    bool sel = (idx == soundTargetIndex);
    char b[24];
    snprintf(b, sizeof(b), "%d. %s", idx + 1, soundNames[idx]);
    uiText(UI_PAD + 8, y + 4, b, sel ? uiP.bg : uiP.fg);
    if (sel) uiGlyphPlay(UI_W - UI_PAD - 20, y + 3, 9, uiP.bg);
  }
  uiFooter("UP/DN:SELECT  OK:PLAY");
  display.display();
}

//============== BOOT SETTINGS SPEED ================
void runBootSpeedSettings() {
  static UiKey k[5];                                   // влево, вправо, вниз, вверх, OK
  static const int pins[5] = { PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_DOWN, PIN_BTN_UP, PIN_BTN_OK };
  static unsigned long seenAt = 0;
  if (millis() - seenAt > 500) {                       // вход на экран: берём сохранённое значение
    tempBootSpeed = bootSpeed;
    for (int i = 0; i < 5; i++) uiKeyInit(k[i], pins[i]);
  }
  seenAt = millis();

  int dir = 0;                                         // вправо/вверх — больше, влево/вниз — меньше
  for (int i = 0; i < 4; i++)
    if (uiKey(k[i], pins[i], true) != UI_KEY_NONE) dir = (i & 1) ? 1 : -1;
  if (dir) {
    tempBootSpeed = constrain(tempBootSpeed + dir, 1, 10);
    lastButtonPress = millis();
    if (tempBootSpeed != bootSpeed) { bootSpeed = tempBootSpeed; saveSettings(); }   // сохраняется сразу
  }
  if (uiKey(k[4], pins[4], false) != UI_KEY_NONE) {
    lastButtonPress = millis();
    changeState(SETTINGS_MENU);
    return;
  }

  uiRefreshPalette();
  uiClear();
  uiHeader("BOOT SPEED", uiP.accent2);
  char b[12];
  snprintf(b, sizeof(b), "%.1fs", 0.5f * tempBootSpeed);
  uiTextBigC(UI_W / 2, UI_BODY_Y + 14, b, uiP.accent2, 5);
  uiTextC(UI_W / 2, UI_BODY_Y + 62, "boot time", uiP.dim);
  for (int i = 0; i < 10; i++)                         // закрашено столько делений, сколько выбрано
    display.fillRoundRect(UI_PAD + 6 + i * 30, UI_BODY_Y + 84, 26, 18, 2, i < tempBootSpeed ? uiP.accent : uiP.panelHi);
  uiText(UI_PAD + 6, UI_BODY_Y + 108, "0.5s", uiP.dim);
  uiTextR(UI_PAD + 6 + 9 * 30 + 26, UI_BODY_Y + 108, "5.0s", uiP.dim);
  uiFooter(trL("<- ->: ИЗМЕНИТЬ   OK/BACK: ВЫХОД", "<- ->: CHANGE   OK/BACK: EXIT"));
  display.display();
}

//============== pause ==============
// Рисуется ПОВЕРХ кадра игры: затемнение сеткой пикселей + карточка с подсказками. Работает и в окне 128x64.
void drawPauseScreen() {
  display.setWorldScale(1);                   // плашка паузы — в физических пикселях
  themeOverlay(true);                         // в цветах темы, без затемнения/«размытия» картинки игры
  int W = scrW(), H = scrH();
  const bool big = (W >= 200);
  int pw = big ? 170 : 88, ph = big ? 100 : 50;
  int px = (W - pw) / 2, py = (H - ph) / 2;
  display.fillRoundRect(px, py, pw, ph, big ? 12 : 7, uiP.panel);
  display.drawRoundRect(px, py, pw, ph, big ? 12 : 7, uiP.accent);
  if (big) {
    uiGlyphPause(W / 2 - 12, py + 10, 24, uiP.accent);
    uiText2C(W / 2, py + 42, "PAUSED", uiP.fg);
    uiText2C(W / 2, py + 62, "OK:RESUME", uiP.fg);
    uiText2C(W / 2, py + 80, "BACK:EXIT", uiP.fg);
  } else {
    uiGlyphPause(W / 2 - 6, py + 5, 12, uiP.accent);
    uiTextC(W / 2, py + 21, "PAUSED", uiP.fg);
    uiTextC(W / 2, py + 31, "OK:RESUME", uiP.ok);
    uiTextC(W / 2, py + 40, "BACK:EXIT", uiP.fg);
  }
  themeOverlay(false);
}

//=================== 3d render ===================
// sin/cos углов считаются ОДИН раз за кадр (раньше — по 4 вызова double-тригонометрии на каждую вершину)
static float r3sx, r3cx, r3sy, r3cy;

static inline void projectPoint(float x, float y, float z, int &screenX, int &screenY) {
  const float scale = 32.0f, dist = 10.5f, centerX = UI_W / 2.0f, centerY = UI_BODY_Y + 64.0f;
  float y1 = y * r3cx - z * r3sx;                  // вращение по X
  float z1 = y * r3sx + z * r3cx;
  float x1 = x * r3cy + z1 * r3sy;                 // вращение по Y
  float z2 = -x * r3sy + z1 * r3cy;
  float k = (scale * dist) / (z2 + dist);          // перспектива
  screenX = (int)(centerX + x1 * k);
  screenY = (int)(centerY + y1 * k);
}

void draw3DRender(int shape, float rotX, float rotY) {
  int projected[30][2];
  int vertexCount = 0;
  const int (*edges)[2] = NULL;
  int edgeCount = 0;
  const float (*verts)[3] = NULL;
  
  // Выбор фигуры
  switch(shape) {
    case 0: // Куб
      verts = cubeVerts;
      vertexCount = 8;
      edges = cubeEdges;
      edgeCount = 12;
      break;
    case 1: // Пирамида
      verts = pyramidVerts;
      vertexCount = 5;
      edges = pyramidEdges;
      edgeCount = 8;
      break;
    case 2: // Прямоугольник
      verts = rectVerts;
      vertexCount = 8;
      edges = rectEdges;
      edgeCount = 12;
      break;
  }
  
  // Проецирование
  r3sx = sinf(rotX); r3cx = cosf(rotX); r3sy = sinf(rotY); r3cy = cosf(rotY);
  for (int i = 0; i < vertexCount; i++) {
    projectPoint(verts[i][0], verts[i][1], verts[i][2], projected[i][0], projected[i][1]);
  }
  
  // Рисование рёбер
  for (int i = 0; i < edgeCount; i++) {
    int p1 = edges[i][0];
    int p2 = edges[i][1];
    if (projected[p1][0] > 0 && projected[p1][0] < UI_W &&
        projected[p1][1] > UI_HDR_H && projected[p1][1] < UI_H - UI_FTR_H &&
        projected[p2][0] > 0 && projected[p2][0] < UI_W &&
        projected[p2][1] > UI_HDR_H && projected[p2][1] < UI_H - UI_FTR_H) {
      display.drawLine(projected[p1][0], projected[p1][1], projected[p2][0], projected[p2][1], uiMix(uiP.accent, uiP.accent2, (float)i / edgeCount));
    }
  }
}

const char* shapeNames[] = {"CUBE", "PYRAMID", "RECT"};

void runRender3D() {
  // ========== FPS ==========
  renderFrameCount++;
  if (millis() - lastRenderFPSTime >= 1000) {
    renderFPS = renderFrameCount;
    renderFrameCount = 0;
    lastRenderFPSTime = millis();
  }
  
  // ========== УПРАВЛЕНИЕ ==========
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_LEFT) == LOW) {
      renderShapeIndex = (renderShapeIndex - 1 + 3) % 3;
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_RIGHT) == LOW) {
      renderShapeIndex = (renderShapeIndex + 1) % 3;
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_UP) == LOW) {
      renderSpeed += 0.5;
      if (renderSpeed > 10.0) renderSpeed = 10.0;
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_DOWN) == LOW) {
      renderSpeed -= 0.5;
      if (renderSpeed < 0.1) renderSpeed = 0.1;
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_BACK) == LOW) {
      changeState(APPS_MENU);
      lastButtonPress = millis();
      return;
    }
  }
  
  // ========== ВРАЩЕНИЕ ==========
  // Скорость вращения НЕ зависит от FPS: шаг умножается на время кадра (1.0 = прежние ~28 мс/кадр)
  static unsigned long r3Last = 0;
  unsigned long r3Now = millis();
  float dt = r3Last ? (float)(r3Now - r3Last) / 28.0f : 1.0f;
  r3Last = r3Now;
  if (dt > 4.0f) dt = 4.0f;
  const float st = renderSpeed * dt;
  cubeAngleX += 0.02f * st;
  cubeAngleY += 0.03f * st;
  pyramidAngleX += 0.025f * st;
  pyramidAngleY -= 0.02f * st;
  rectAngleX += 0.02f * st;
  rectAngleY += 0.02f * st;
  
  // ========== ОТРИСОВКА ==========
  uiRefreshPalette();
  uiClear();
  float rx = 0, ry = 0;
  switch(renderShapeIndex) {
    case 0: rx = cubeAngleX; ry = cubeAngleY; break;
    case 1: rx = pyramidAngleX; ry = pyramidAngleY; break;
    case 2: rx = rectAngleX; ry = rectAngleY; break;
  }
  draw3DRender(renderShapeIndex, rx, ry);
  uiHeader(shapeNames[renderShapeIndex], uiP.accent);
  char b[32];
  snprintf(b, sizeof(b), "%d FPS", renderFPS);            // крупная плашка в правом верхнем углу
  {
    const int w = (int)strlen(b) * 12 + 10;
    display.fillRoundRect(UI_W - w - 4, UI_HDR_H + 4, w, 22, 5, uiP.panel);
    display.drawRoundRect(UI_W - w - 4, UI_HDR_H + 4, w, 22, 5, uiP.accent);
    uiText2(UI_W - w + 1, UI_HDR_H + 7, b, uiP.accent);
  }
  snprintf(b, sizeof(b), trs("SPD:%.1f"), renderSpeed);
  uiTextR(UI_W - UI_PAD, UI_H - UI_FTR_H - 14, b, uiP.dim);
  uiFooter("L/R:SHAPE UP/DN:SPEED");
  display.display();
}

//=============== TETRIS =================
void initTetris() {
  for (int y = 0; y < TETRIS_HEIGHT; y++) {
    for (int x = 0; x < TETRIS_WIDTH; x++) {
      tetrisField[y][x] = 0;
    }
  }
  
  tetrisPrevBest = tetrisHighScore;
  tetrisScore = 0;
  tetrisLines = 0;
  tetrisLevel = 1;
  tetrisSpeed = 1400;
  tetrisActive = true;
  tetrisPaused = false;
  tetrisLastDrop = millis();
  
  // Первая фигура
  currentShapeType = random(0, 7);
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      currentShape[y][x] = tetrisShapes[currentShapeType][y][x];
    }
  }
  
  // Следующая фигура
  nextShapeType = random(0, 7);
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      nextShape[y][x] = tetrisShapes[nextShapeType][y][x];
    }
  }
  
  currentX = 3;
  currentY = 0;
}

void newTetrisShape() {
  // Текущая = следующая
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      currentShape[y][x] = nextShape[y][x];
    }
  }
  currentShapeType = nextShapeType;
  
  // Генерируем следующую
  nextShapeType = random(0, 7);
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      nextShape[y][x] = tetrisShapes[nextShapeType][y][x];
    }
  }
  
  currentX = 3;
  currentY = 0;
}

bool tetrisCollision(int shape[4][4], int posX, int posY) {
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      if (shape[y][x] && (posX + x < 0 || posX + x >= TETRIS_WIDTH || 
          posY + y >= TETRIS_HEIGHT || (posY + y >= 0 && tetrisField[posY + y][posX + x]))) {
        return true;
      }
    }
  }
  return false;
}

void lockTetrisShape() {
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      if (currentShape[y][x]) {
        tetrisField[currentY + y][currentX + x] = currentShapeType + 1;   // номер фигуры = её цвет
      }
    }
  }
  
  int linesRemoved = 0;
  for (int y = TETRIS_HEIGHT - 1; y >= 0; y--) {
    bool full = true;
    for (int x = 0; x < TETRIS_WIDTH; x++) {
      if (!tetrisField[y][x]) {
        full = false;
        break;
      }
    }
    
    if (full) {
      for (int y2 = y; y2 > 0; y2--) {
        for (int x = 0; x < TETRIS_WIDTH; x++) {
          tetrisField[y2][x] = tetrisField[y2 - 1][x];
        }
      }
      for (int x = 0; x < TETRIS_WIDTH; x++) tetrisField[0][x] = 0;
      linesRemoved++;
      y++;
    }
  }
  
  tetrisLines += linesRemoved;
  tetrisScore += linesRemoved * 1;
  if (tetrisScore > tetrisHighScore) tetrisHighScore = tetrisScore;
  
  if (tetrisLines >= tetrisLevel * 5) {
    tetrisLevel++;
    tetrisSpeed = max(150, 1400 - (tetrisLevel - 1) * 120);   // плавно от стартовых 1400 мс
  }
  
  newTetrisShape();
  
  if (tetrisCollision(currentShape, currentX, currentY)) {
    tetrisActive = false;
    saveTetrisHighScore();
  }
}

void rotateTetrisShape() {
  int rotated[4][4] = {0};
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      rotated[x][3 - y] = currentShape[y][x];
    }
  }
  
  if (!tetrisCollision(rotated, currentX, currentY)) {
    for (int y = 0; y < 4; y++) {
      for (int x = 0; x < 4; x++) {
        currentShape[y][x] = rotated[y][x];
      }
    }
  }
}

void saveTetrisHighScore() {
  ee16Write(EE_TETRIS_HIGH, EE_TETRIS_HI, tetrisHighScore);
  EEPROM.commit();
}

void loadTetrisHighScore() {
  tetrisHighScore = ee16Read(EE_TETRIS_HIGH, EE_TETRIS_HI);
  if (EEPROM.read(EE_TETRIS_HI) == 0xFF && tetrisHighScore == 0xFF) tetrisHighScore = 0;   // чистая ячейка
}

static void tetrisCell(int px, int py, uint16_t col) {
  display.fillRect(px, py, TETRIS_CELL - 1, TETRIS_CELL - 1, col);
  display.drawFastHLine(px, py, TETRIS_CELL - 1, uiMix(col, uiP.fg, 0.55f));     // блик сверху и слева
  display.drawFastVLine(px, py, TETRIS_CELL - 1, uiMix(col, uiP.fg, 0.35f));
  display.drawFastHLine(px + 1, py + TETRIS_CELL - 2, TETRIS_CELL - 2, uiMix(col, uiP.bg, 0.4f));
}

void drawTetris() {
  gameHud("TETRIS", tetrisScore, tetrisHighScore);

  // ========== СТАКАН ==========
  const int fx = TETRIS_OFFSET_X, fy = TETRIS_OFFSET_Y;
  const int fw = TETRIS_WIDTH * TETRIS_CELL, fh = TETRIS_HEIGHT * TETRIS_CELL;
  display.fillRect(fx, fy, fw, fh, uiP.panel);
  display.drawRect(fx - 2, fy - 2, fw + 4, fh + 4, uiP.accent);
  for (int y = 0; y < TETRIS_HEIGHT; y++) {
    for (int x = 0; x < TETRIS_WIDTH; x++) {
      int cx = fx + x * TETRIS_CELL, cy = fy + y * TETRIS_CELL;
      if (tetrisField[y][x]) tetrisCell(cx, cy, uiTileColor(tetrisField[y][x] - 1));
      else display.drawPixel(cx + 2, cy + 2, uiP.line);
    }
  }

  // ========== «ПРИЗРАК»: куда упадёт фигура ==========
  int gy = currentY;
  while (!tetrisCollision(currentShape, currentX, gy + 1)) gy++;
  uint16_t pc = uiTileColor(currentShapeType);
  if (gy > currentY) {
    for (int y = 0; y < 4; y++)
      for (int x = 0; x < 4; x++)
        if (currentShape[y][x]) display.drawRect(fx + (currentX + x) * TETRIS_CELL, fy + (gy + y) * TETRIS_CELL, TETRIS_CELL - 1, TETRIS_CELL - 1, uiMix(uiP.panel, pc, 0.45f));
  }

  // ========== ТЕКУЩАЯ ФИГУРА ==========
  for (int y = 0; y < 4; y++)
    for (int x = 0; x < 4; x++)
      if (currentShape[y][x] && currentY + y >= 0)
        tetrisCell(fx + (currentX + x) * TETRIS_CELL, fy + (currentY + y) * TETRIS_CELL, pc);

  // ========== ПАНЕЛЬ СПРАВА: следующая фигура, уровень, линии ==========
  const int px = 130, py = GAME_TOP + 6;
  uiText(px, py, "NEXT:", uiP.dim);
  display.fillRoundRect(px, py + 14, 56, 44, 6, uiP.panel);
  display.drawRoundRect(px, py + 14, 56, 44, 6, uiP.line);
  uint16_t nc = uiTileColor(nextShapeType);
  int minX = 4, maxX = -1, minY = 4, maxY = -1;
  for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) if (nextShape[y][x]) {
    if (x < minX) minX = x; if (x > maxX) maxX = x; if (y < minY) minY = y; if (y > maxY) maxY = y;
  }
  int sw = (maxX - minX + 1) * TETRIS_CELL, sh = (maxY - minY + 1) * TETRIS_CELL;
  for (int y = 0; y < 4; y++)
    for (int x = 0; x < 4; x++)
      if (nextShape[y][x]) tetrisCell(px + (56 - sw) / 2 + (x - minX) * TETRIS_CELL, py + 14 + (44 - sh) / 2 + (y - minY) * TETRIS_CELL, nc);

  char b[16];
  uiText(px, py + 72, "Lv:", uiP.dim);
  snprintf(b, sizeof(b), "%d", tetrisLevel);
  uiText2(px + 26, py + 68, b, uiP.accent2);
  uiText(px, py + 96, "LN:", uiP.dim);
  snprintf(b, sizeof(b), "%d", tetrisLines);
  uiText2(px + 26, py + 92, b, uiP.ok);

  // управление — справа
  uiText(220, py, "CONTROLS", uiP.dim);
  uiText(220, py + 18, "L/R : MOVE", uiP.fg);
  uiText(220, py + 32, "UP  : ROTATE", uiP.fg);
  uiText(220, py + 46, "DN  : SOFT DROP", uiP.fg);
  uiText(220, py + 60, "OK  : HARD DROP", uiP.fg);
}

void runTetris() {
  if (!tetrisActive) {
    loadTetrisHighScore();
    initTetris();
    return;
  }
  
 if (gamePaused) {
    drawPauseScreen();
    display.display();
    return;
  }
  
  // ========== УПРАВЛЕНИЕ ==========
  if (millis() - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_LEFT) == LOW) {
      if (!tetrisCollision(currentShape, currentX - 1, currentY)) currentX--;
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_RIGHT) == LOW) {
      if (!tetrisCollision(currentShape, currentX + 1, currentY)) currentX++;
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_UP) == LOW) {
      rotateTetrisShape();
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_DOWN) == LOW) {
      if (!tetrisCollision(currentShape, currentX, currentY + 1)) {
        currentY++;
        tetrisLastDrop = millis();
      }
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_OK) == LOW) {
      while (!tetrisCollision(currentShape, currentX, currentY + 1)) currentY++;
      lockTetrisShape();
      lastButtonPress = millis();
    }
  }
  
  // ========== ПАДЕНИЕ ==========
  if (millis() - tetrisLastDrop > tetrisSpeed) {
    tetrisLastDrop = millis();
    if (!tetrisCollision(currentShape, currentX, currentY + 1)) {
      currentY++;
    } else {
      lockTetrisShape();
      if (!tetrisActive) {
        saveTetrisHighScore();
        gameOver("TETRIS", tetrisScore, EE_TETRIS_HIGH, tetrisHighScore);
        return;
      }
    }
  }
  
  // ========== ОТРИСОВКА ==========
  uiRefreshPalette();
  uiClear();
  drawTetris();
  display.display();

   if (!tetrisActive) {
    gameOver("TETRIS", tetrisScore, EE_TETRIS_HIGH, tetrisHighScore);
    return;
  
}
}

// ============================================================
// ========== ЯРКОСТЬ ДИСПЛЕЯ (SETTINGS) ======================
// ============================================================
// 10 ступеней: скважность ШИМ подсветки (BLK, GPIO14). Нижняя ступень специально не тёмная — экран остаётся читаемым.
static const uint8_t BRIGHT_DUTY[10] = { 12, 28, 46, 64, 85, 108, 136, 170, 210, 255 };

static void applyBrightnessLevel(uint8_t lvl) {
  if (lvl < 1) lvl = 1;
  if (lvl > 10) lvl = 10;
  display.setBacklight(BRIGHT_DUTY[lvl - 1]);
}

void loadBrightness() {
  uint8_t v = EEPROM.read(EE_BRIGHT);
  if (v < 1 || v > 10) v = 10;          // чистый EEPROM (0xFF) или мусор -> максимум
  brightLevel = v;
  applyBrightnessLevel(brightLevel);
}

void initBrightness() {
  tempBrightLevel = brightLevel;
}

void runBrightnessSettings() {
  if (millis() - lastButtonPress > 130) {
    if ((digitalRead(PIN_BTN_UP) == LOW || digitalRead(PIN_BTN_RIGHT) == LOW) && tempBrightLevel < 10) {
      tempBrightLevel++;
      applyBrightnessLevel(tempBrightLevel);   // живой предпросмотр
      lastButtonPress = millis();
    }
    if ((digitalRead(PIN_BTN_DOWN) == LOW || digitalRead(PIN_BTN_LEFT) == LOW) && tempBrightLevel > 1) {
      tempBrightLevel--;
      applyBrightnessLevel(tempBrightLevel);
      lastButtonPress = millis();
    }
    if (digitalRead(PIN_BTN_OK) == LOW) {
      brightLevel = tempBrightLevel;
      EEPROM.write(EE_BRIGHT, brightLevel);
      EEPROM.commit();
      changeState(SETTINGS_MENU);
      lastButtonPress = millis();
      return;
    }
  }

  uiRefreshPalette();
  uiClear();
  uiHeader("BRIGHTNESS", uiP.warn);
  char b[8];
  snprintf(b, sizeof(b), "%d%%", tempBrightLevel * 10);
  uiTextBigC(UI_W / 2, UI_BODY_Y + 16, b, uiP.warn, 5);
  uiSegments(UI_PAD + 6, UI_BODY_Y + 80, 10, tempBrightLevel, 26, 20, 30, uiP.dim, uiP.warn);
  uiFooter("UP/DOWN:CHANGE  OK:SAVE");
  display.display();
}

// ============================================================
// ========== FREERIDE ========================================
// Псевдо-3D от первого лица: физика и графика — в freeride.h.
// ============================================================
#include "freeride.h"

static FrGame frG;
static uint16_t *frFbOut = nullptr, *frFbTmp = nullptr;
static bool frActive = false, frWasPaused = false;
static unsigned long frLastMs = 0;

static uint16_t* frAlloc() {
  uint16_t* p = (uint16_t*)ps_malloc(FR_W * FR_H * 2);
  return p ? p : (uint16_t*)malloc(FR_W * FR_H * 2);
}

#include "freeride_sound.h"

void initFreeride() {
  if (!frFbOut) frFbOut = frAlloc();           // кадр 320x170 (106 КБ) — в PSRAM: внутренняя ОЗУ нужна Wi-Fi/BLE
  if (!frBg) frBg = (uint16_t*)ps_malloc(FR_BGW * FR_BGH * 2);
  if (!frFbTmp) frFbTmp = frAlloc();
  frReset(frG, esp_random());
  frG.prevOk = (digitalRead(PIN_BTN_OK) == LOW);   // нажатие из меню не даёт прыжок
  frActive = frFbOut && frFbTmp && frBg;
  frBgSeed = 0;
  frLastMs = millis();
  gamePaused = false;
  frWasPaused = false;
  frsStart();
}

static void frGameOver() {
  frsStop();
  frActive = false;
  gameActive = false;
  int score = frScoreOf(frG);
  if (score > 65534) score = 65534;                 // рекорд хранится в 2 байтах
  gameOver("FREERIDE", score, EE_FREERIDE_LO, highFreeride);
}

void runFreeride() {
  if (gamePaused) { frsStop(); frWasPaused = true; drawPauseScreen(); return; }
  if (!frActive) return;
  if (frWasPaused) display.fillScreen(0);                      // чёрные поля сверху и снизу (кадр 320x160 по центру 170)

  unsigned long now = millis();
  float dt = (now - frLastMs) / 1000.0f;
  frLastMs = now;
  dt = frClamp(dt, 0.01f, 0.06f);

  FrInput in;
  in.left  = digitalRead(PIN_BTN_LEFT)  == LOW;
  in.right = digitalRead(PIN_BTN_RIGHT) == LOW;
  in.up    = digitalRead(PIN_BTN_UP)    == LOW;
  in.down  = digitalRead(PIN_BTN_DOWN)  == LOW;
  in.ok    = digitalRead(PIN_BTN_OK)    == LOW;
  if (frWasPaused) { frWasPaused = false; frG.prevOk = true; dt = 0.03f; }

  frStep(frG, in, dt);
  frsUpdate(frG);
  frRender(frG, frFbOut, frFbTmp);
  for (int i = 0; i < FR_W * FR_H; i++) frFbOut[i] = __builtin_bswap16(frFbOut[i]);   // панель ждёт старший байт первым
  display.blitRGB565BE((const uint8_t*)frFbOut, FR_W, FR_H, 0, 0);   // рендер сразу в 320x170, 1:1
  frHud(frG);
  display.display();

  if (frG.crashed && frG.crashT > 1.4f) frGameOver();
}

// Выход из игры через паузу: рекорд не должен теряться (очки питомцу за прерванную партию не даются)
static void saveRecordOnExit() {
  switch (currentState) {
    case SNAKE:    storeRecord(EE_SNAKE, snScore, highSnake); break;
    case PONG:     storeRecord(EE_PONG, pongScore, highPong); break;
    case CAR:      storeRecord(EE_CAR, carScore, highCar); break;
    case DINO:     storeRecord(EE_DINO, dinoScore, highDino); break;
    case SHOOTER:  storeRecord(EE_SHOOTER, sScore, highShooter); break;
    case FLAPPY:   storeRecord(EE_FLAPPY, flappyScore, highFlappy); break;
    case ARKANOID: storeRecord(EE_ARKANOID, arkanoidScore, highArkanoid); break;
    case TANKS:    storeRecord(EE_TANKS, tankScore, highTanks); break;
    case TETRIS:   saveTetrisHighScore(); break;
    case FREERIDE: if (frActive) storeRecord(EE_FREERIDE_LO, frScoreOf(frG), highFreeride); break;
    case PACMAN:   storeRecord(EE_PACMAN_LO, pacScore, highPacman); break;
    case TOWER:    storeRecord(EE_TOWER, towScore, highTower); break;
    case MARIO:    storeRecord(EE_MARIO_LO, marScore, highMario); break;
    default: break;
  }
}
