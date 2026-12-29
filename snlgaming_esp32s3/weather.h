#ifndef _weather_h
#define _weather_h

#include <WiFi.h>

// 1 — при редиректе http->https делать запрос по TLS (WiFiClientSecure).
// Если линкер ругается на IRAM (iram0_0_seg overflowed) — поставь 0.
#define WX_USE_TLS 1
#if WX_USE_TLS
#include <WiFiClientSecure.h>
#endif
#include <time.h>
#include <math.h>

// объявления из основного скетча / netapps.h
void changeState(int state);

// app icon 26x26
const unsigned char iconWeather[] PROGMEM = {
 0x1f, 0xff, 0xfe, 0x00, 0x20, 0x00, 0x01, 0x00, 0x40, 0x00, 0x00, 0x80, 0x80, 0x00, 0x80, 0x40,
 0x80, 0x00, 0x80, 0x40, 0x80, 0x08, 0x04, 0x40, 0x80, 0x04, 0x08, 0x40, 0x80, 0x01, 0xe0, 0x40,
 0x80, 0x03, 0xf0, 0x40, 0x80, 0x01, 0xf0, 0x40, 0x80, 0x0c, 0x7b, 0x40, 0x80, 0x3f, 0x30, 0x40,
 0x80, 0x7f, 0x90, 0x40, 0x80, 0xff, 0xc0, 0x40, 0x81, 0xff, 0xe0, 0x40, 0x87, 0xff, 0xf8, 0x40,
 0x87, 0xff, 0xf8, 0x40, 0x8f, 0xff, 0xfc, 0x40, 0x8f, 0xff, 0xfc, 0x40, 0x87, 0xff, 0xf8, 0x40,
 0x87, 0xff, 0xf8, 0x40, 0x81, 0xff, 0xe0, 0x40, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x80,
 0x20, 0x00, 0x01, 0x00, 0x1f, 0xff, 0xfe, 0x00
};


// ============================================================
//  ПОГОДА (Open-Meteo, ключ не нужен) — экран 160x80, цвета выбранной темы
//  * город берётся тот же, что выбран в часах (clockCityIndex)
//  * запрос идёт в фоновой задаче FreeRTOS — интерфейс не подвисает
//  * LEFT/RIGHT — страница «сейчас» / «3 дня», UP — город, OK — обновить, BACK — выход
//  * источники: 1) Open-Meteo (HTTPS), 2) wttr.in (обычный HTTP). Если «NO DATA» — на экране написана
//    причина по каждому источнику (DNS / TCP / TLS код / HTTP код / PARSE / TMO).
// ============================================================

// координаты городов (в том же порядке, что CLOCK_CITY_NAMES)
static const float WX_LAT[CLOCK_CITY_COUNT] = { 55.03f, 55.75f, 51.51f, 40.71f, 35.68f, 25.20f, 39.90f, 34.05f };
static const float WX_LON[CLOCK_CITY_COUNT] = { 82.92f, 37.62f, -0.13f, -74.01f, 139.69f, 55.27f, 116.41f, -118.24f };

enum { WI_SUN, WI_MOON, WI_PART_D, WI_PART_N, WI_CLOUDS, WI_FOG, WI_DRIZZLE, WI_RAIN, WI_HEAVY, WI_SNOW, WI_HSNOW, WI_STORM };
enum { WS_IDLE, WS_LOADING, WS_OK, WS_ERR };

struct WeatherData {
  bool valid;
  int  city;
  int  temp, feels, hum, code, isDay, wind;
  int  dCode[3], dMax[3], dMin[3];
};

static WeatherData wxData = {false, -1, 0, 0, 0, 0, 1, 0, {0,0,0}, {0,0,0}, {0,0,0}};
static WeatherData wxNew;                      // результат фоновой задачи (в wxData копируется из основного потока)
static volatile bool wxNewReady = false;
static bool wxCityMenu = false;                // выбор города кнопкой ВВЕРХ
static int  wxMenuIdx = 0;
static volatile int  wxStatus = WS_IDLE;
static volatile bool wxBusy = false;
static unsigned long wxFetchedAt = 0;
static unsigned long wxErrAt = 0;
static int   wxReqCity = 0;
static int   wxPage = 0;            // 0 — сейчас, 1 — 3 дня
static float wxPageOff = 0;         // плавный сдвиг страниц (пиксели)
static unsigned long wxLastFrame = 0;
static unsigned long wxLoadUntil = 0;    // минимум до этого момента показываем «LOADING» (быстрая ошибка иначе незаметна)
static volatile bool wxNoTls = false;   // стек задачи меньше 16 КБ (мало внутренней ОЗУ) — TLS не запускаем, только обычный HTTP
static unsigned wxTries = 0;             // счётчик попыток — видно, что повтор по OK сработал

#define WX_REFRESH_MS  (15UL * 60UL * 1000UL)
#define WX_RETRY_MS    (30UL * 1000UL)
#define WX_PAGE_W      UI_W              // ширина страницы = ширина экрана

// WMO weather code -> вид иконки
static int wxKind(int code, bool day) {
  switch (code) {
    case 0: case 1: return day ? WI_SUN : WI_MOON;
    case 2: return day ? WI_PART_D : WI_PART_N;
    case 3: return WI_CLOUDS;
    case 45: case 48: return WI_FOG;
    case 51: case 53: case 55: case 56: case 57: return WI_DRIZZLE;
    case 61: case 63: case 66: case 67: case 80: case 81: return WI_RAIN;
    case 65: case 82: return WI_HEAVY;
    case 71: case 73: case 77: case 85: return WI_SNOW;
    case 75: case 86: return WI_HSNOW;
    case 95: case 96: case 99: return WI_STORM;
  }
  return day ? WI_PART_D : WI_PART_N;
}

static const char* wxDesc(int code) {
  bool r = langRU;
  switch (code) {
    case 0: return r ? "ЯСНО" : "CLEAR";
    case 1: return r ? "ПОЧТИ ЯСНО" : "MOSTLY CLEAR";
    case 2: return r ? "ПЕРЕМ.ОБЛАЧНО" : "PARTLY CLOUDY";
    case 3: return r ? "ОБЛАЧНО" : "CLOUDY";
    case 45: case 48: return r ? "ТУМАН" : "FOG";
    case 51: case 53: case 55: case 56: case 57: return r ? "МОРОСЬ" : "DRIZZLE";
    case 61: case 63: case 80: case 81: return r ? "ДОЖДЬ" : "RAIN";
    case 65: case 82: return r ? "ЛИВЕНЬ" : "HEAVY RAIN";
    case 66: case 67: return r ? "ЛЕДЯНОЙ ДОЖДЬ" : "ICE RAIN";
    case 71: case 73: case 77: case 85: return r ? "СНЕГ" : "SNOW";
    case 75: case 86: return r ? "СНЕГОПАД" : "HEAVY SNOW";
    case 95: case 96: case 99: return r ? "ГРОЗА" : "THUNDERSTORM";
  }
  return r ? "ОБЛАЧНО" : "CLOUDY";
}

// ---------- разбор JSON (без библиотек) ----------
static bool wxNum(const char* from, const char* key, float &v) {
  const char* p = strstr(from, key);
  if (!p) return false;
  p += strlen(key);
  while (*p == ' ') p++;
  v = atof(p);
  return true;
}

static bool wxArr(const char* from, const char* key, float* arr, int n) {
  const char* p = strstr(from, key);   // key заканчивается на '['
  if (!p) return false;
  p += strlen(key);
  for (int i = 0; i < n; i++) {
    while (*p == ' ') p++;
    arr[i] = atof(p);
    while (*p && *p != ',' && *p != ']') p++;
    if (*p == ',') p++;
  }
  return true;
}

static bool wxParse(const String& body, WeatherData &d) {
  const char* js = body.c_str();
  const char* cur = strstr(js, "\"current\":{");
  const char* dly = strstr(js, "\"daily\":{");
  if (!cur || !dly) return false;

  float t, f, h, c, w, day;
  if (!wxNum(cur, "\"temperature_2m\":", t)) return false;
  if (!wxNum(cur, "\"apparent_temperature\":", f)) f = t;
  if (!wxNum(cur, "\"relative_humidity_2m\":", h)) h = 0;
  if (!wxNum(cur, "\"weather_code\":", c)) c = 0;
  if (!wxNum(cur, "\"wind_speed_10m\":", w)) w = 0;
  if (!wxNum(cur, "\"is_day\":", day)) day = 1;

  float dc[3] = {0,0,0}, dx[3] = {0,0,0}, dn[3] = {0,0,0};
  wxArr(dly, "\"weather_code\":[", dc, 3);
  wxArr(dly, "\"temperature_2m_max\":[", dx, 3);
  wxArr(dly, "\"temperature_2m_min\":[", dn, 3);

  d.temp  = (int)lroundf(t);
  d.feels = (int)lroundf(f);
  d.hum   = (int)lroundf(h);
  d.code  = (int)lroundf(c);
  d.wind  = (int)lroundf(w);
  d.isDay = day > 0.5f ? 1 : 0;
  for (int i = 0; i < 3; i++) {
    d.dCode[i] = (int)lroundf(dc[i]);
    d.dMax[i]  = (int)lroundf(dx[i]);
    d.dMin[i]  = (int)lroundf(dn[i]);
  }
  d.valid = true;
  return true;
}

// коды WorldWeatherOnline (wttr.in) -> коды WMO (их понимают wxKind / wxDesc)
static int wxWwoToWmo(int c) {
  switch (c) {
    case 113: return 0;
    case 116: return 2;
    case 119: case 122: return 3;
    case 143: case 248: case 260: return 45;
    case 176: case 263: case 266: case 293: case 296: return 51;
    case 179: case 227: case 323: case 326: return 71;
    case 182: case 185: case 281: case 284: return 56;
    case 200: case 386: case 389: case 392: case 395: return 95;
    case 230: case 335: case 338: case 371: case 368: return 75;
    case 299: case 302: case 353: return 61;
    case 305: case 308: case 356: return 65;
    case 311: case 314: return 66;
    case 317: case 320: return 67;
    case 329: case 332: return 73;
    case 350: case 374: case 377: return 77;
    case 359: return 82;
    case 362: case 365: return 85;
  }
  return 3;
}

// число после ключа; пропускает пробелы и кавычки ("temp_C": "-3")
static bool wxNumQ(const char* from, const char* key, float &v) {
  const char* p = strstr(from, key);
  if (!p) return false;
  p += strlen(key);
  while (*p == ' ' || *p == '"') p++;
  v = atof(p);
  return true;
}

static bool wxParseWttr(const String& body, WeatherData &d) {
  const char* js  = body.c_str();
  const char* cur = strstr(js, "\"current_condition\"");
  const char* wk  = strstr(js, "\"weather\":");
  if (!cur || !wk) return false;

  float t, f, h = 0, c = 0, w = 0;
  if (!wxNumQ(cur, "\"temp_C\":", t)) return false;
  if (!wxNumQ(cur, "\"FeelsLikeC\":", f)) f = t;
  wxNumQ(cur, "\"humidity\":", h);
  wxNumQ(cur, "\"weatherCode\":", c);
  wxNumQ(cur, "\"windspeedKmph\":", w);

  d.temp  = (int)lroundf(t);
  d.feels = (int)lroundf(f);
  d.hum   = (int)lroundf(h);
  d.code  = wxWwoToWmo((int)lroundf(c));
  d.wind  = (int)lroundf(w / 3.6f);          // км/ч -> м/с
  struct tm ti;
  d.isDay = 1;
  if (getLocalTime(&ti, 0) && ti.tm_year > 120) d.isDay = (ti.tm_hour >= 6 && ti.tm_hour < 21) ? 1 : 0;

  // В JSON дня сначала идёт массив "hourly", и только за ним "maxtempC"/"mintempC": полдень (1200) этого же дня
  // лежит МЕЖДУ концом предыдущего дня и своим "maxtempC".
  const char* segStart = wk;
  int days = 0;
  for (int i = 0; i < 3; i++) {
    const char* mx = strstr(segStart, "\"maxtempC\":");
    if (!mx) break;
    float a = 0, b = 0, cd = c;
    wxNumQ(mx, "\"maxtempC\":", a);
    wxNumQ(mx, "\"mintempC\":", b);
    const char* noon = strstr(segStart, "\"1200\"");
    if (noon && noon < mx) {
      const char* cw = strstr(noon, "\"weatherCode\":");
      if (cw && cw < mx) wxNumQ(cw, "\"weatherCode\":", cd);
    }
    d.dMax[i]  = (int)lroundf(a);
    d.dMin[i]  = (int)lroundf(b);
    d.dCode[i] = wxWwoToWmo((int)lroundf(cd));
    segStart = mx + 1;
    days++;
  }
  if (days < 1) return false;
  for (int i = days; i < 3; i++) { d.dMax[i] = d.dMax[days-1]; d.dMin[i] = d.dMin[days-1]; d.dCode[i] = d.dCode[days-1]; }
  d.valid = true;
  return true;
}

// ---------- сеть ----------
static char wxErr[2][28] = {"", ""};      // причина ошибки по источникам: [0] Open-Meteo, [1] wttr.in

static size_t wxInternalK() { return heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024; }

// Тело ответа с chunked-кодированием -> обычное тело (сервер может прислать chunked даже на HTTP/1.0-подобный запрос).
static void wxUnchunk(String& s) {
  String out;
  out.reserve(s.length());
  const char* p = s.c_str();
  const char* end = p + s.length();
  while (p < end) {
    char* e = nullptr;
    long n = strtol(p, &e, 16);
    if (e == p) break;
    while (e < end && *e != '\n') e++;       // расширения чанка и CR
    if (e < end) e++;
    if (n <= 0) break;
    if (e + n > end) n = (long)(end - e);    // обрыв — берём, что пришло
    out.concat(e, (unsigned)n);
    p = e + n;
    if (p < end && *p == '\r') p++;
    if (p < end && *p == '\n') p++;
  }
  s = std::move(out);
}

// Запрос по уже подключённому клиенту. Возвращает HTTP-статус (200 = ок), 0 — нет ответа, -1 — не HTTP.
// При статусе 3xx кладёт адрес перехода в loc.
static int wxTalk(Client &c, const char* host, const char* path, const char* ua, String &body, size_t cap,
                  uint32_t totalMs, char* loc, size_t locN) {
  if (loc) loc[0] = 0;
  c.print(String("GET ") + path + " HTTP/1.1\r\nHost: " + host + "\r\nUser-Agent: " + ua +
          "\r\nAccept: application/json\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n");

  String raw;
  raw.reserve(cap > 6000 ? 24000 : 3000);
  const uint32_t t0 = millis();
  uint32_t tLast = t0;
  uint8_t buf[512];
  while (millis() - t0 < totalMs) {
    int n = c.available();
    if (n > 0) {
      int r = c.read(buf, (size_t)(n > (int)sizeof(buf) ? (int)sizeof(buf) : n));
      if (r > 0) {
        raw.concat((const char*)buf, (unsigned)r);
        tLast = millis();
        if (raw.length() > cap + 1500) break;
      }
    } else {
      if (!c.connected()) break;
      if (millis() - tLast > 8000) break;     // сервер замолчал
      delay(10);
    }
  }
  c.stop();

  if (raw.length() == 0) return 0;
  if (!raw.startsWith("HTTP/1.")) return -1;
  int sp = raw.indexOf(' ');
  int status = (sp > 0) ? raw.substring(sp + 1, sp + 4).toInt() : -1;
  int hEnd = raw.indexOf("\r\n\r\n");
  if (hEnd < 0) return -1;

  String head = raw.substring(0, hEnd);
  String headLow = head;
  headLow.toLowerCase();
  if (loc && status / 100 == 3) {
    int li = headLow.indexOf("\nlocation:");
    if (li >= 0) {
      int a = li + 10;
      while (a < (int)head.length() && head[a] == ' ') a++;
      int b = head.indexOf('\r', a);
      if (b < 0) b = head.length();
      String l = head.substring(a, b);
      snprintf(loc, locN, "%s", l.c_str());
    }
  }
  if (status != 200) return status;

  bool chunked = headLow.indexOf("transfer-encoding: chunked") >= 0;
  raw.remove(0, hEnd + 4);
  if (chunked) wxUnchunk(raw);
  body = std::move(raw);
  return 200;
}

// Одно соединение + запрос. err — короткая причина для экрана.
static int wxFetchOnce(const char* host, bool tls, const char* path, const char* ua, String &body, size_t cap,
                       uint32_t totalMs, char* err, size_t en, char* loc, size_t locN) {
  err[0] = 0;
  IPAddress ip;
  if (!WiFi.hostByName(host, ip)) { snprintf(err, en, "DNS FAIL"); return -2; }

  int st = 0;
  if (tls) {
#if WX_USE_TLS
    // Две попытки: при нехватке памяти / нестабильном Wi-Fi вторая часто проходит.
    for (int attempt = 0; attempt < 2; attempt++) {
      WiFiClientSecure sc;
      sc.setInsecure();                 // без проверки сертификата (часы могут быть не синхронизированы)
      sc.setHandshakeTimeout(15);
      sc.setTimeout(10);
      if (sc.connect(host, 443)) {
        st = wxTalk(sc, host, path, ua, body, cap, totalMs, loc, locN);
        break;
      }
      char eb[80] = "";
      int tlsErr = sc.lastError(eb, sizeof(eb));
      sc.stop();
      {                                  // различаем: не открывается сам TCP или не получился TLS
        WiFiClient t;
        if (!t.connect(ip, 443, 5000)) { snprintf(err, en, "TCP BLOCKED"); return -2; }
        t.stop();
      }
      snprintf(err, en, "TLS %d M%uK", tlsErr, (unsigned)wxInternalK());
      delay(600);
    }
    if (st == 200) return 200;
    if (st == 0 && !err[0]) snprintf(err, en, "NO ANSWER");
#else
    snprintf(err, en, "TLS OFF");
    return -2;
#endif
  } else {
    WiFiClient c;
    c.setTimeout(8);
    if (!c.connect(ip, 80, 8000)) { snprintf(err, en, "TCP %s", ip.toString().c_str()); return -2; }
    st = wxTalk(c, host, path, ua, body, cap, totalMs, loc, locN);
  }

  if (st == 200) return 200;
  if (st == 0)       snprintf(err, en, "NO ANSWER");
  else if (st == -1) snprintf(err, en, "BAD REPLY");
  else if (st > 0)   snprintf(err, en, "HTTP %d", st);
  return st;
}

// GET с переходами 301/302/307/308 (не больше трёх).
static bool wxGet(const char* host0, bool tls0, const char* path0, const char* ua, String &body, size_t cap,
                  uint32_t totalMs, char* err, size_t en) {
  char host[48];
  snprintf(host, sizeof(host), "%s", host0);
  bool tls = tls0;
  String path = path0;
  for (int hop = 0; hop < 3; hop++) {
    char loc[200];
    int st = wxFetchOnce(host, tls, path.c_str(), ua, body, cap, totalMs, err, en, loc, sizeof(loc));
    if (st == 200) return true;
    if ((st == 301 || st == 302 || st == 307 || st == 308) && loc[0]) {
      const char* rest = nullptr;
      if (!strncmp(loc, "https://", 8) && wxNoTls) { snprintf(err, en, "NO TLS MEM"); return false; }
      if (!strncmp(loc, "https://", 8))     { tls = true;  rest = loc + 8; }
      else if (!strncmp(loc, "http://", 7)) { tls = false; rest = loc + 7; }
      if (rest) {
        const char* sl = strchr(rest, '/');
        size_t hl = sl ? (size_t)(sl - rest) : strlen(rest);
        if (hl == 0 || hl >= sizeof(host)) break;
        memcpy(host, rest, hl);
        host[hl] = 0;
        path = sl ? sl : "/";
      } else {
        path = loc;                         // относительный адрес
      }
      continue;
    }
    return false;
  }
  if (!err[0]) snprintf(err, en, "REDIRECT LOOP");
  return false;
}

static bool wxGetOpenMeteo(int city, String &body, char* err, size_t en) {
  char path[300];
  snprintf(path, sizeof(path),
    "/v1/forecast?latitude=%.2f&longitude=%.2f"
    "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,wind_speed_10m,is_day"
    "&daily=weather_code,temperature_2m_max,temperature_2m_min"
    "&forecast_days=3&timezone=auto&wind_speed_unit=ms",
    WX_LAT[city], WX_LON[city]);
  if (wxNoTls) {                        // маленький стек: TLS не потянет — сразу обычный HTTP
    return wxGet("api.open-meteo.com", false, path, "esp32", body, 4000, 12000, err, en);
  }
  if (wxGet("api.open-meteo.com", true, path, "esp32", body, 4000, 15000, err, en)) return true;
  // TLS не поднялся (мало памяти / провайдер) — пробуем обычный HTTP: если сервер отдаёт без редиректа, этого хватит
  if (!strncmp(err, "TLS", 3)) {
    char err2[28];
    if (wxGet("api.open-meteo.com", false, path, "esp32", body, 4000, 12000, err2, sizeof(err2))) return true;
  }
  return false;
}

// wttr.in: обычный http, порт 80, без ключа и без TLS. Отвечает медленно — ждём до 25 с.
static bool wxGetWttr(int city, String &body, char* err, size_t en) {
  char path[64];
  snprintf(path, sizeof(path), "/%.2f,%.2f?format=j1", WX_LAT[city], WX_LON[city]);
  return wxGet("wttr.in", false, path, "curl/8.0", body, 48000, 25000, err, en);
}

static int wxSrcPref = 0;     // 0 — Open-Meteo, 1 — wttr.in (запоминаем, какой источник сработал)

static void wxDoFetch() {
  const int city = wxReqCity;
  WeatherData nd;
  bool ok = false;
  char errs[2][28] = {"", ""};

  for (int k = 0; k < 2 && !ok; k++) {
    int src = ((wxNoTls ? 1 : wxSrcPref) + k) & 1;   // сначала тот источник, что работал в прошлый раз (без TLS — wttr.in: он по http)
    String body;
    memset(&nd, 0, sizeof(nd));
    nd.city = city;
    char e[28] = "";
    bool got = (src == 0) ? wxGetOpenMeteo(city, body, e, sizeof(e)) : wxGetWttr(city, body, e, sizeof(e));
    ok = got && ((src == 0) ? wxParse(body, nd) : wxParseWttr(body, nd));
    if (got && !ok) snprintf(e, sizeof(e), "PARSE FAIL %uB", (unsigned)body.length());
    if (ok) wxSrcPref = src;
    else snprintf(errs[src], sizeof(errs[src]), "%s", e);
  }
  snprintf(wxErr[0], sizeof(wxErr[0]), "%s", errs[0]);
  snprintf(wxErr[1], sizeof(wxErr[1]), "%s", errs[1]);

  if (ok) {
    wxNew = nd;
    wxNewReady = true;
    wxStatus = WS_OK;
  } else {
    wxErrAt = millis();
    wxStatus = WS_ERR;
  }
  wxBusy = false;
}

static int wxCurrentCity() {
  return (clockCityIndex >= 0 && clockCityIndex < CLOCK_CITY_COUNT) ? clockCityIndex : 0;
}

static void wxTask(void*) {
  wxDoFetch();
  vTaskDelete(NULL);
}

// Запрос идёт в фоновой задаче, чтобы анимация загрузки не замирала.
// Стек задачи — всегда во ВНУТРЕННЕЙ ОЗУ, а её после Wi-Fi/аудио/кадра остаётся мало и она фрагментирована
// (на экране было «TASK FAIL M9K» — самый большой свободный блок 9 КБ, а просили 16). Поэтому пробуем по убыванию:
// 16 КБ (TLS потянет) -> 12 -> 8 -> 6 КБ. Если стек меньше 16 КБ, TLS не используем: ходим по обычному HTTP.
// Без привязки к ядру: на ядре 0 работает аудио-задача с высоким приоритетом, и пока играет MP3,
// привязанный к нему запрос «голодал» и ловил таймаут.
static void wxStartFetch() {
  if (wxBusy) return;
  wxReqCity = wxCurrentCity();
  wxBusy = true;
  wxTries++;
  wxLoadUntil = millis() + 1200;
  if (!wxData.valid || wxData.city != wxReqCity) wxStatus = WS_LOADING;

  static const uint32_t STACKS[] = {16384, 12288, 8192, 6144};
  bool started = false;
  for (size_t i = 0; i < sizeof(STACKS) / sizeof(STACKS[0]) && !started; i++) {
    wxNoTls = STACKS[i] < 16384;
    started = xTaskCreatePinnedToCore(wxTask, "weather", STACKS[i], nullptr, 1, nullptr, tskNO_AFFINITY) == pdPASS;
  }
  if (!started) {
    wxBusy = false;
    wxErrAt = millis();
    wxStatus = WS_ERR;
    snprintf(wxErr[0], sizeof(wxErr[0]), "TASK FAIL M%uK", (unsigned)wxInternalK());
    wxErr[1][0] = 0;
  }
}

void initWeather() {
  wxPage = 0;
  wxPageOff = 0;
  wxCityMenu = false;
  // сменили город в часах — старые данные больше не подходят
  if (wxData.valid && wxData.city != wxCurrentCity()) wxData.valid = false;
  // при каждом входе даём шанс обновиться сразу, а не ждать таймер повтора после старой ошибки
  if (!wxBusy) { wxStatus = WS_IDLE; wxErrAt = 0; }
}

// ---------- рисование (320x170, палитра темы uiP); страница «Сейчас» и отдельная страница «3 дня» ----------
static const int8_t WX_DROP_X[10] = {8, 22, 13, 26, 10, 18, 5, 29, 15, 24};

// иконка (клетка 32x24, K — множитель размера: 1 — прогноз, 2 — «сейчас») + анимированные «эффекты» ниже/вокруг неё.
// Основа рисуется векторно сразу в пикселях панели: круги, скруглённые прямоугольники, без растровых картинок.
// mini — компактный вариант для прогноза (осадки падают недалеко). Все координаты эффектов — в клетках 32x24, умножаются на K.
#define WX_SKY_DAY    C565(66, 134, 214)
#define WX_SKY_NIGHT  C565(30, 40, 90)
static uint16_t wxSky = 0;                  // цвет неба под рисуемой иконкой (им вырезается полумесяц)
static void wxSkyBox(int x, int y, int w, int h, bool day) {
  wxSky = day ? WX_SKY_DAY : WX_SKY_NIGHT;
  display.fillRoundRect(x, y, w, h, 8, wxSky);
}
static void wxCloud(int x, int y, int K, int ox, int oy, float sc, uint16_t col) {   // облако в клетке 32x24 со смещением (ox, oy)
  auto c = [&](int cx, int cy, int r) { display.fillCircle(x + (int)((ox + cx * sc) * K), y + (int)((oy + cy * sc) * K), (int)(r * sc * K + 0.5f), col); };
  c(9, 15, 6); c(17, 11, 8); c(24, 15, 6);
  display.fillRoundRect(x + (int)((ox + 8 * sc) * K), y + (int)((oy + 14 * sc) * K), (int)(18 * sc * K), (int)(7 * sc * K), (int)(3 * sc * K), col);
}
static void wxDrawBase(int kind, int x, int y, int K) {
  const uint16_t cut = wxSky;
  const uint16_t cloud = C565(246, 249, 255), grey = C565(198, 208, 228), sun = C565(255, 212, 50), moon = C565(255, 240, 180);
  const uint16_t back = C565(170, 192, 230);
  switch (kind) {
    case WI_SUN:    display.fillCircle(x + 16 * K, y + 12 * K, 7 * K, sun); break;
    case WI_MOON:   display.fillCircle(x + 15 * K, y + 12 * K, 9 * K, moon); display.fillCircle(x + 20 * K, y + 9 * K, 8 * K, cut); break;
    case WI_PART_D: display.fillCircle(x + 22 * K, y + 8 * K, 6 * K, sun); wxCloud(x, y, K, 0, 3, 0.9f, cut); wxCloud(x, y, K, -1, 4, 0.9f, cloud); break;
    case WI_PART_N: display.fillCircle(x + 22 * K, y + 8 * K, 6 * K, moon); display.fillCircle(x + 25 * K, y + 6 * K, 5 * K, cut); wxCloud(x, y, K, 0, 3, 0.9f, cut); wxCloud(x, y, K, -1, 4, 0.9f, cloud); break;
    case WI_CLOUDS: wxCloud(x, y, K, 5, -4, 0.7f, back); wxCloud(x, y, K, 0, 2, 0.95f, cloud); break;
    default:        wxCloud(x, y, K, 0, -3, 0.95f, (kind == WI_SNOW || kind == WI_HSNOW) ? cloud : grey); break;
  }
}
static void wxDrawIcon(int kind, int x, int y, uint32_t t, bool mini, int K = 1) {
  const uint16_t fx = (kind == WI_SUN) ? C565(255, 212, 50)                 // лучи
                    : (kind == WI_STORM) ? C565(255, 232, 80)               // молния и капли грозы
                    : (kind == WI_DRIZZLE || kind == WI_RAIN || kind == WI_HEAVY) ? C565(150, 222, 255)
                    : C565(246, 249, 255);              // не 0xFFFF: чистый белый тема перекрашивает
  const int fall = mini ? 6 : (K > 1 ? 9 : 14);   // глубина падения осадков
  auto dot = [&](int lx, int ly) { display.fillRect(x + lx * K, y + ly * K, K, K, fx); };
  auto lin = [&](int a, int b, int c, int d) {
    display.drawLine(x + a * K, y + b * K, x + c * K, y + d * K, fx);
    if (K > 1) display.drawLine(x + a * K + 1, y + b * K, x + c * K + 1, y + d * K, fx);
  };

  // облака слегка «дышат»
  int bob = 0;
  if (kind != WI_SUN && kind != WI_MOON) bob = ((t / 900) & 1) ? K : 0;
  wxDrawBase(kind, x, y + bob, K);

  switch (kind) {
    case WI_SUN: {
      float a0 = t * 0.0007f;
      for (int i = 0; i < 8; i++) {
        float a = a0 + i * (PI / 4.0f);
        float r1 = 9.5f, r2 = (i & 1) ? 11.5f : 12.5f;
        int cx = 16, cy = 12;
        lin(cx + (int)roundf(cosf(a) * r1), cy + (int)roundf(sinf(a) * r1),
            cx + (int)roundf(cosf(a) * r2), cy + (int)roundf(sinf(a) * r2));
      }
      break;
    }
    case WI_MOON: {
      static const int8_t sx[4] = {4, 27, 26, 5};
      static const int8_t sy[4] = {4, 6, 19, 19};
      for (int i = 0; i < 4; i++) {
        if (((t / 350) + i * 3) % 5 == 0) continue;   // мерцание
        int px = sx[i], py = sy[i];
        dot(px, py);
        if (i == 1 || i == 3) { dot(px - 1, py); dot(px + 1, py); dot(px, py - 1); dot(px, py + 1); }
      }
      break;
    }
    case WI_FOG: {
      for (int r = 0; r < (mini ? 2 : 3); r++) {
        int yy = 23 + r * 3;
        int shift = (int)((t / 140) % 10);
        if (r & 1) shift = 9 - shift;
        for (int xx = 2 - 10 + shift; xx < 30; xx += 10) {
          int a = xx < 2 ? 2 : xx;
          int b = xx + 6; if (b > 30) b = 30;
          if (b > a) display.fillRect(x + a * K, y + yy * K, (b - a) * K, K, fx);
        }
      }
      break;
    }
    case WI_DRIZZLE: case WI_RAIN: case WI_HEAVY: case WI_STORM: {
      int n = (kind == WI_DRIZZLE) ? 4 : (kind == WI_RAIN) ? 6 : (kind == WI_HEAVY) ? 10 : 5;
      uint32_t spd = (kind == WI_HEAVY || kind == WI_STORM) ? 38 : 55;
      for (int i = 0; i < n; i++) {
        int dx = WX_DROP_X[i];
        int dy = 24 + (int)(((t / spd) + i * 5) % fall);
        if (kind == WI_DRIZZLE) dot(dx, dy);
        else lin(dx, dy, dx - 1, dy + 2);
      }
      if (kind == WI_STORM) {
        int ph = (int)((t / 110) % 14);
        if (ph < 3 || (ph >= 5 && ph < 7)) {
          int bx = 17, by = 21;
          int ln = mini ? 3 : 7;             // у мини-иконки молния короче
          for (int k = 0; k < 2; k++) {
            lin(bx + k, by,      bx - ln / 2 + k, by + ln);
            lin(bx - ln / 2 + k, by + ln, bx - 1 + k, by + ln);
            if (!mini) lin(bx - 1 + k, by + ln, bx - 5 + k, by + 15);
          }
        }
      }
      break;
    }
    case WI_SNOW: case WI_HSNOW: {
      int n = (kind == WI_SNOW) ? 6 : 10;
      for (int i = 0; i < n; i++) {
        int fy = 24 + (int)(((t / 95) + i * 4) % (fall + 1));
        int fx0 = WX_DROP_X[i] + (int)roundf(sinf(t / 420.0f + i) * 2.0f);
        if (i % 3 == 0 && !mini) {
          dot(fx0, fy); dot(fx0 - 1, fy); dot(fx0 + 1, fy); dot(fx0, fy - 1); dot(fx0, fy + 1);
        } else {
          dot(fx0, fy);
        }
      }
      break;
    }
  }
}

// число + кружок градуса + C. size — размер шрифта числа; единица «C» на размер меньше
static void wxPrintTemp(int v, int size, int x, int y, uint16_t col, uint16_t unitCol) {
  display.setTextSize(size);
  display.setTextColor(col);
  display.setCursor(x, y);
  display.print(v);
  int cx = display.getCursorX();
  int usz = size > 1 ? size - 1 : 1;
  display.drawCircle(cx + 1 + size, y + size, size > 1 ? 2 : 1, unitCol);
  display.setTextSize(usz);
  display.setTextColor(unitCol);
  display.setCursor(cx + 3 + size * 2, y + (size - usz) * 7);
  display.print("C");
  display.setTextSize(1);
}

// градус — кружком: в шрифте нет символа «°»
static void wxDegree(int x, int y, int size, uint16_t col) { display.drawCircle(x + 1 + size, y + size, size > 1 ? 2 : 1, col); }

// маленькая рамка «подпись / значение / единица»
static void wxCell(int x, int y, const char* label, int v, const char* unit, bool degree) {
  uiCard(x, y, 60, 50, false, uiP.line);
  uiTextC(x + 30, y + 5, label, uiP.dim);
  char b[8];
  snprintf(b, sizeof(b), "%d", v);
  const int w = uiTextW2(b) + (degree ? 7 : 0);
  uiText2(x + 30 - w / 2, y + 18, b, uiP.fg);
  if (degree) wxDegree(x + 30 - w / 2 + uiTextW2(b), y + 18, 2, uiP.fg);
  uiTextC(x + 30, y + 37, unit, uiP.accent);
}

// страница 1 «Сейчас»: картинка слева, весь текст — в рамках справа
static void wxDrawNow(int xo, uint32_t t) {
  const WeatherData &d = wxData;
  const bool day = d.isDay != 0;
  const int top = UI_BODY_Y + 4;

  wxSkyBox(xo + 6, top, 112, 122, day);
  wxDrawIcon(wxKind(d.code, day), xo + 30, top + 22, t, false, 2);

  const int rx = xo + 124;
  uiCard(rx, top, 190, 68, false, uiP.line);
  char num[8];
  snprintf(num, sizeof(num), "%d", d.temp);
  const int tw = (int)strlen(num) * 30 + 30;                 // цифры (размер 5) + градус и C
  wxPrintTemp(d.temp, 5, rx + 95 - tw / 2, top + 5, uiP.fg, uiP.accent);
  uiText2C(rx + 95, top + 48, wxDesc(d.code), uiP.accent2);  // самое длинное описание — 13 знаков, помещается

  const int cy = top + 72;
  wxCell(rx,       cy, langRU ? "ОЩУЩ."  : "FEELS", d.feels, "C", true);
  wxCell(rx + 65,  cy, langRU ? "ВЛАЖН." : "HUMID", d.hum,   "%", false);
  wxCell(rx + 130, cy, langRU ? "ВЕТЕР"  : "WIND",  d.wind,  langRU ? "м/с" : "m/s", false);
}

// страница 2 «3 дня»: три карточки 100x122
static void wxDrawForecast(int xo, uint32_t t) {
  static const char* const DAYS_EN[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  static const char* const DAYS_RU[7] = {"ВС", "ПН", "ВТ", "СР", "ЧТ", "ПТ", "СБ"};

  struct tm ti;
  const bool haveTime = getLocalTime(&ti, 0) && ti.tm_year > 120;
  const int y0 = UI_BODY_Y + 4;

  for (int i = 0; i < 3; i++) {
    const int x0 = xo + 6 + i * 104;
    uiCard(x0, y0, 100, 122, i == 0, uiP.accent);

    const char* lbl;
    if (i == 0)        lbl = langRU ? "СЕГОДНЯ" : "TODAY";
    else if (i == 1)   lbl = langRU ? "ЗАВТРА" : "TOMORROW";
    else if (haveTime) lbl = langRU ? DAYS_RU[(ti.tm_wday + i) % 7] : DAYS_EN[(ti.tm_wday + i) % 7];
    else               lbl = "D3";
    uiTextC(x0 + 50, y0 + 6, lbl, i == 0 ? uiP.accent : uiP.dim);

    wxSkyBox(x0 + 6, y0 + 17, 88, 66, true);
    wxDrawIcon(wxKind(wxData.dCode[i], true), x0 + 18, y0 + 19, t, true, 2);
    uiTextC(x0 + 50, y0 + 88, wxDesc(wxData.dCode[i]), uiP.fg);

    // днём / ночью: максимум слева, минимум справа
    char b[8];
    snprintf(b, sizeof(b), "%d", wxData.dMax[i]);
    uiText2(x0 + 7, y0 + 102, b, uiP.fg);
    wxDegree(x0 + 7 + uiTextW2(b), y0 + 102, 2, uiP.fg);
    snprintf(b, sizeof(b), "%d", wxData.dMin[i]);
    const int mx = x0 + 93 - 7 - uiTextW2(b);
    uiText2(mx, y0 + 102, b, uiP.accent2);
    wxDegree(mx + uiTextW2(b), y0 + 102, 2, uiP.accent2);
  }
}

static void wxDrawSpinner(int cx, int cy, uint32_t t) {
  int head = (int)((t / 90) % 8);
  for (int i = 0; i < 8; i++) {
    float a = i * (PI / 4.0f) - PI / 2.0f;
    int px = cx + (int)roundf(cosf(a) * 20.0f);
    int py = cy + (int)roundf(sinf(a) * 20.0f);
    int age = (head - i + 8) % 8;
    if (age == 0)      display.fillCircle(px, py, 4, uiP.accent);
    else if (age < 4)  display.fillCircle(px, py, 3, uiP.accent2);
    else               display.fillCircle(px, py, 1, uiP.dim);
  }
}

// шапка: город слева, локальное время, статус-иконки справа (общие для всех экранов)
static void wxDrawHeader(uint32_t t) {
  uiHeader(CLOCK_CITY_NAMES[wxCurrentCity()], uiP.accent);

  // локальное время выбранного города (последнее удачное значение запоминаем — не пропадает на кадр)
  static char tb[8] = "";
  struct tm ti;
  if (getLocalTime(&ti, 0) && ti.tm_year > 120) snprintf(tb, sizeof(tb), "%02d:%02d", ti.tm_hour, ti.tm_min);
  const int iw = uiStatusIconsWidth();
  const int tx = UI_W - UI_PAD - iw - (iw ? 12 : 0) - 30;
  if (tb[0]) uiText(tx, (UI_HDR_H - 8) / 2 + 1, tb, uiP.dim);

  // мигающая точка — идёт обновление данных
  if (wxBusy && wxData.valid && ((t / 300) & 1)) display.fillCircle(tx - 8, UI_HDR_H / 2, 2, uiP.accent2);
}

// подвал: подсказка по центру
static void wxDrawFooter(const char* hint, bool dots) {
  (void)dots;
  const int fy = UI_H - UI_FTR_H;
  display.fillRect(0, fy, UI_W, UI_FTR_H, uiP.panel);
  display.drawFastHLine(0, fy, UI_W, uiP.line);
  uiTextC(UI_W / 2, fy + (UI_FTR_H - 8) / 2 + 1, hint, uiP.dim);
}

// выбор города (кнопка ВВЕРХ): тот же список и то же сохранение, что и в часах
static void wxRunCityMenu(uint32_t t) {
  if (t - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_UP) == LOW) {
      wxMenuIdx = (wxMenuIdx - 1 + CLOCK_CITY_COUNT) % CLOCK_CITY_COUNT;
      lastButtonPress = t;
    } else if (digitalRead(PIN_BTN_DOWN) == LOW) {
      wxMenuIdx = (wxMenuIdx + 1) % CLOCK_CITY_COUNT;
      lastButtonPress = t;
    } else if (digitalRead(PIN_BTN_OK) == LOW) {
      if (wxMenuIdx != clockCityIndex) {
        saveClockCity(wxMenuIdx);            // сохраняет город и применяет часовой пояс
        wxPage = 0;
        wxPageOff = 0;
        wxErrAt = 0;
        wxStatus = WS_IDLE;
      }
      wxCityMenu = false;
      lastButtonPress = t;
    } else if (digitalRead(PIN_BTN_BACK) == LOW) {
      wxCityMenu = false;
      lastButtonPress = t;
    }
  }

  if (t - wxLastFrame < 40) return;
  wxLastFrame = t;

  uiRefreshPalette();
  uiClear();

  const int rows = 8;
  int first = wxMenuIdx - 3;
  if (first > CLOCK_CITY_COUNT - rows) first = CLOCK_CITY_COUNT - rows;
  if (first < 0) first = 0;
  for (int row = 0; row < rows; row++) {
    const int idx = first + row;
    if (idx >= CLOCK_CITY_COUNT) break;
    const int y = UI_BODY_Y + 2 + row * UI_ROW_H;
    const bool sel = (idx == wxMenuIdx);
    if (sel) {
      display.fillRoundRect(UI_PAD / 2, y, UI_W - UI_PAD - 8, UI_ROW_H - 1, 4, uiP.panelHi);
      display.fillRect(UI_PAD / 2, y + 3, 3, UI_ROW_H - 7, uiP.accent);
    }
    uiText(UI_PAD + 6, y + 4, CLOCK_CITY_NAMES[idx], sel ? uiP.fg : uiP.dim);
    if (idx == wxCurrentCity()) display.fillCircle(UI_W - 30, y + 7, 3, uiP.accent2);   // отметка текущего города
  }
  uiScrollbar(UI_W - 8, UI_BODY_Y + 2, rows * UI_ROW_H - 2, CLOCK_CITY_COUNT, wxMenuIdx, uiP.accent, uiP.panelHi);
  uiHeader("SELECT CITY", uiP.accent);
  uiFooter("OK:SET  BACK:CANCEL");
  display.display();
}

void runWeather() {
  uint32_t t = millis();

  if (wxCityMenu) { wxRunCityMenu(t); return; }

  // результат фоновой загрузки забираем здесь, в основном потоке (без гонки с отрисовкой)
  bool busy = wxBusy;
  if (!busy && wxNewReady) {
    wxData = wxNew;
    wxFetchedAt = millis();
    wxNewReady = false;
  }

  // ---- управление ----
  if (t - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_LEFT) == LOW && wxData.valid) {
      if (wxPage > 0) { wxPage--; lastButtonPress = t; }
    } else if (digitalRead(PIN_BTN_RIGHT) == LOW && wxData.valid) {
      if (wxPage < 1) { wxPage++; lastButtonPress = t; }
    } else if (digitalRead(PIN_BTN_UP) == LOW) {
      wxCityMenu = true;
      wxMenuIdx = wxCurrentCity();
      lastButtonPress = t;
      return;
    } else if (digitalRead(PIN_BTN_OK) == LOW) {
      if (WiFi.status() == WL_CONNECTED && !busy) wxStartFetch();
      lastButtonPress = t;
    } else if (digitalRead(PIN_BTN_BACK) == LOW) {
      changeState(APPS_MENU);
      lastButtonPress = t;
      return;
    }
  }

  // ---- автообновление ----
  const bool online = (WiFi.status() == WL_CONNECTED);
  if (online && !wxBusy) {
    int city = wxCurrentCity();
    bool needFetch = false;
    bool retryOk = (wxStatus != WS_ERR || t - wxErrAt > WX_RETRY_MS);   // после ошибки — не чаще раза в 30 с
    if (!wxData.valid || wxData.city != city) {
      needFetch = retryOk;
    } else if (t - wxFetchedAt > WX_REFRESH_MS) {
      needFetch = retryOk;
    }
    if (needFetch) wxStartFetch();
  }

  // ~25 кадров/с
  if (t - wxLastFrame < 40) return;
  wxLastFrame = t;

  // плавное листание страниц
  float target = -(float)WX_PAGE_W * wxPage;
  wxPageOff += (target - wxPageOff) * 0.38f;
  if (fabsf(target - wxPageOff) < 0.6f) wxPageOff = target;

  uiRefreshPalette();
  uiClear();

  // БАГФИКС: при листании страница «3 дня» частично уходит за правый край экрана. У Adafruit_GFX по умолчанию
  // включён перенос текста — символы за краем переезжали в x=0 следующей строки («мусор» у левого края).
  // На время отрисовки погоды перенос выключаем (внизу функции возвращаем, как было).
  display.setTextWrap(false);

  const bool haveData = wxData.valid && wxData.city == wxCurrentCity();

  if (haveData) {
    const int xo = (int)roundf(wxPageOff);
    if (xo > -UI_W) wxDrawNow(xo, t);
    if (xo < 0)     wxDrawForecast(xo + UI_W, t);
    wxDrawHeader(t);
    wxDrawFooter(wxPage == 0 ? "UP:CITY  OK:SYNC  >:3 DAYS" : "UP:CITY  OK:SYNC  <:NOW", false);
    for (int i = 0; i < 2; i++)                            // точки страниц
      display.fillCircle(UI_W - 20 + i * 9, UI_H - UI_FTR_H / 2, 2, i == wxPage ? uiP.accent : uiP.line);
  } else {
    wxDrawHeader(t);
    if (!online) {
      uiMessage("WiFi: OFFLINE", "CONNECT WiFi", uiP.warn);
      wxDrawFooter("BACK: EXIT", false);
    } else if (wxStatus == WS_ERR && !wxBusy && millis() >= wxLoadUntil) {
      char ln[48];
      uiText2C(UI_W / 2, UI_BODY_Y + 14, "NO DATA", uiP.warn);
      snprintf(ln, sizeof(ln), "OM: %s", wxErr[0][0] ? wxErr[0] : "-");
      uiTextC(UI_W / 2, UI_BODY_Y + 46, ln, uiP.dim);
      snprintf(ln, sizeof(ln), "WT: %s", wxErr[1][0] ? wxErr[1] : "-");
      uiTextC(UI_W / 2, UI_BODY_Y + 62, ln, uiP.dim);
      snprintf(ln, sizeof(ln), "%s #%u", langRU ? "ОК: ПОВТОР" : "OK: RETRY", wxTries);
      uiTextC(UI_W / 2, UI_BODY_Y + 86, ln, uiP.fg);
      wxDrawFooter("BACK: EXIT", false);
    } else {
      wxDrawSpinner(UI_W / 2, UI_BODY_Y + 50, t);
      uiTextC(UI_W / 2, UI_BODY_Y + 92, "LOADING...", uiP.dim);
      wxDrawFooter("BACK: EXIT", false);
    }
  }
  display.display();
  display.setTextWrap(true);
}

#endif
