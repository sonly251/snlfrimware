#ifndef _snl_sd_shared_h
#define _snl_sd_shared_h
// ============================================================================
//  sd_shared.h — SD-карта на общей SPI-шине с дисплеем (SCK=GPIO12, MOSI=GPIO11, MISO=GPIO39, CS=GPIO40).
//  Шину поднимает snlSharedSpiBegin() (st7789_display.h); здесь только монтирование карты.
//  Карта монтируется один раз и остаётся смонтированной, пока её использует плеер или другое приложение.
// ============================================================================

#include <FS.h>
#include <SD.h>
#include <SPI.h>
#include "hardware_config.h"
#include "st7789_display.h"

// Все служебные файлы на карте лежат в одной папке
#define SNL_SYS_DIR "/system files"

static bool snlSdMounted = false;
static bool snlSdLocked = false;     // карта отдана компьютеру (режим флешки)
static uint32_t snlSdHz = 0;          // частота, на которой реально смонтирована карта

// Определяется в mp3_player.h: true, пока плеер держит файл на карте открытым.
static bool mp3NeedsSd();

// Переносит файлы со старых мест (корень карты) в SNL_SYS_DIR. Ничего не перезаписывает и не удаляет:
// если на новом месте уже что-то есть, старое остаётся как было.
static void snlSdMigrate() {
  if (!SD.exists(SNL_SYS_DIR)) SD.mkdir(SNL_SYS_DIR);
  static const char* const dirs[] = { "mario", "pacman", "doom", "doomsav", "desktop", "recycle", "arkanoid" };
  char from[48], to[64];
  for (const char* d : dirs) {
    snprintf(from, sizeof(from), "/%s", d);
    snprintf(to, sizeof(to), SNL_SYS_DIR "/%s", d);
    if (SD.exists(from) && !SD.exists(to)) SD.rename(from, to);
    if (!SD.exists(to)) SD.mkdir(to);
  }
  static const char* const files[][2] = {
    { "/meow.wav",  SNL_SYS_DIR "/meow.wav" },       { "/radio.txt", SNL_SYS_DIR "/radio.txt" },
    { "/doom.wad",  SNL_SYS_DIR "/doom/doom.wad" },  { "/doom1.wad", SNL_SYS_DIR "/doom/doom1.wad" },
  };
  for (const auto& f : files) if (SD.exists(f[0]) && !SD.exists(f[1])) SD.rename(f[0], f[1]);
}

static bool snlSdMount() {
  if (snlSdLocked) return false;
  if (snlSdMounted) return true;
  snlSharedSpiBegin();
  const uint32_t freqs[2] = { SD_SPI_HZ, SD_SPI_HZ_SLOW };   // на длинных проводах пробуем помедленнее
  for (int i = 0; i < 2; i++) {
    if (SD.begin(PIN_SD_CS, SPI, freqs[i]) && SD.cardType() != CARD_NONE) {
      snlSdMounted = true;
      snlSdHz = freqs[i];
      snlSdMigrate();
      return true;
    }
    SD.end();
  }
  return false;
}

// Размонтирует карту, если она больше никому не нужна. SPI-шину НЕ закрываем — на ней сидит дисплей.
static void snlSdUnmount(bool force = false) {
  if (snlSdLocked || !snlSdMounted) return;
  if (!force && mp3NeedsSd()) return;
  SD.end();
  digitalWrite(PIN_SD_CS, HIGH);
  snlSdMounted = false;
}

#endif
