#pragma once
// Расчёт сна будильника. Без Arduino, чтобы проверять на компьютере.
#include <stdint.h>
#include <time.h>

// Сколько секунд спать, если до звонка осталось rem. 0 — больше не спать, досчитать с выключенным экраном.
// Часы в deep sleep идут от внутреннего RC-генератора и уплывают, поэтому долгий сон идёт с запасом:
// за 10 минут (или раньше) просыпаемся, сверяемся по NTP и спим дальше уже с точным временем.
static inline uint32_t alarmSleepSeconds(long rem) {
  if (rem <= 45) return 0;
  if (rem <= 12 * 60) {                       // последний отрезок: проснуться чуть раньше
    long early = rem / 20 > 20 ? rem / 20 : 20;
    return (uint32_t)(rem - early);
  }
  long margin = rem / 20 > 600 ? rem / 20 : 600;   // 5 %, но не меньше 10 минут
  return (uint32_t)(rem - margin);
}

// Ближайшее будущее время h:m по местному поясу (переход на летнее время учитывает mktime).
static inline time_t alarmNextTime(time_t now, int h, int m) {
  struct tm t;
  localtime_r(&now, &t);
  t.tm_hour = h; t.tm_min = m; t.tm_sec = 0; t.tm_isdst = -1;
  struct tm d = t;
  time_t at = mktime(&d);
  if (at <= now + 5) {
    d = t; d.tm_mday += 1; d.tm_isdst = -1;
    at = mktime(&d);
  }
  return at;
}
