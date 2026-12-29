#ifndef _snl_radio_h
#define _snl_radio_h
// ============================================================================
//  radio.h — интернет-радио (Развлечения -> РАДИО).
//
//  Как устроено:
//    сетевая задача (ядро 0)  ->  кольцевой буфер 128 КБ в PSRAM  ->  radioPump()  ->  Helix MP3  ->  аудио-движок  ->  I2S
//  Сетевая задача сама подключается (HTTP и HTTPS, редиректы 301/302/307/308, плейлисты .pls/.m3u), читает поток, вырезает
//  ICY-метаданные (название песни) и кладёт чистый MP3 в буфер. Плеер забирает данные из буфера и декодирует их тем же
//  декодером и тем же аудио-движком, что и MP3-плеер с SD (mp3_player.h): громкость, эквалайзер и иконка «музыка» в шапке
//  работают одинаково. Радио играет и вне своего экрана; запуск MP3 с SD или другой станции останавливает предыдущий источник.
//
//  Поддерживается только MP3 (audio/mpeg). AAC/AAC+/OGG/HLS (.m3u8) декодер не умеет: для таких потоков экран покажет причину.
//
//  Свои станции: файл /radio.txt на SD-карте, по одной в строке:  Название|http://адрес-потока
//  (строки с # — комментарии). Они появятся на вкладке «МОИ» при следующем входе в приложение (или по OK на пустой вкладке).
//  Встроенный список — в RADIO_DEFS ниже: адреса взяты из открытых каталогов (Icecast/Xiph и плейлисты радио), поэтому
//  отдельные станции могут сменить адрес — в этом случае просто замените строку.
// ============================================================================

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_wifi.h>
#include <EEPROM.h>
#include <strings.h>
#include <new>
#include "ui_kit.h"
#include "mp3_player.h"

#define EE_RADIO_TAB   53        // последняя вкладка (0xFF = не записано)
#define EE_RADIO_ST    54        // последняя станция: позиция в вкладке (0xFF = не записано)

#define RADIO_MAX        40
#define RADIO_NAME_LEN   30
#define RADIO_URL_LEN    150
#define RADIO_BUF_BYTES  (128 * 1024)     // кольцо: степень двойки (при нехватке PSRAM берётся меньше)
#define RADIO_PREBUF     (32 * 1024)      // сколько накопить перед стартом
#define RADIO_REBUF      (16 * 1024)      // и после опустошения буфера
#define RADIO_TASK_STACK (14 * 1024)
#define RADIO_SD_LIST    SNL_SYS_DIR "/radio.txt"

enum : uint8_t { RS_IDLE = 0, RS_CONNECT, RS_BUFFER, RS_PLAY, RS_ERROR };

struct RadioStn { char name[RADIO_NAME_LEN]; char url[RADIO_URL_LEN]; uint8_t tab; };
struct RadioDef { const char* name; const char* url; uint8_t tab; };

// Вкладки: 0 — песни (встроенные), 1 — свои (из /radio.txt)
static const RadioDef RADIO_DEFS[] = {
  {"Европа Плюс",            "http://ep128.hostingradio.ru:8030/ep128", 0},
  {"Ретро FM",               "http://emgspb.hostingradio.ru/retrofmspb128.mp3", 0},
  {"Наше радио",             "http://nashe1.hostingradio.ru/nashe-256", 0},
};
#define RADIO_DEF_COUNT ((int)(sizeof(RADIO_DEFS) / sizeof(RADIO_DEFS[0])))

// ---------------------------------------------------------------- состояние потока
static volatile uint8_t  radioState = RS_IDLE;
static char     radioErr[28];
static char     radioName[RADIO_NAME_LEN];
static char     radioTitle[80];                    // ICY StreamTitle (UTF-8)
static volatile uint16_t radioBr = 0;              // kbps из icy-br
static char     radioUrl[RADIO_URL_LEN + 10];      // что читает сетевая задача
static char     radioUrlNext[RADIO_URL_LEN + 10];  // что просит UI (переносится в radioUrl при запуске задачи)
static volatile bool radioStopReq = false;
static volatile bool radioTaskRunning = false;
static volatile int  radioWant = -1;
static volatile bool radioHold = true;             // true — pump не трогает буфер (идёт смена станции)
static volatile bool radioBuffering = true;
static bool     radioStarted = false;
static bool     radioErrHandled = true;
static uint32_t radioT0 = 0;
static uint32_t radioPauseT = 0;
static volatile uint32_t radioDecT0 = 0;           // когда декодер получил первые данные
static wifi_ps_type_t radioOldPs = WIFI_PS_MIN_MODEM;
static bool     radioPsSaved = false;

static uint8_t*  radioRb = nullptr;
static uint32_t  radioRbSize = 0;
static volatile uint32_t radioRbWr = 0, radioRbRd = 0;

// ICY-разбор (только сетевая задача)
static uint32_t icyInt = 0, icyLeft = 0;
static uint8_t  icyState = 0;
static uint16_t icyMetaLen = 0, icyMetaGot = 0;
static char     icyMeta[260];

// ---------------------------------------------------------------- станции
static RadioStn* radioSt = nullptr;
static int       radioN = 0, radioBuiltinN = 0;
static uint8_t   radioTabLst[2][RADIO_MAX];
static uint8_t   radioTabN[2];
static int       radioCur = -1;                    // индекс играющей/выбранной станции в radioSt

static inline bool radioOn() { return radioState == RS_CONNECT || radioState == RS_BUFFER || radioState == RS_PLAY; }

static void radioSetErr(const char* s) { snprintf(radioErr, sizeof(radioErr), "%s", s); }
static void radioSetState(uint8_t st) { if (!radioStopReq) radioState = st; }

static bool radioAllocBuf() {
  if (radioRb) return true;
  uint32_t sizes[3] = { RADIO_BUF_BYTES, RADIO_BUF_BYTES / 2, 32 * 1024 };
  for (int i = 0; i < 3 && !radioRb; i++) {
    radioRb = (uint8_t*)heap_caps_malloc(sizes[i], MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!radioRb && i == 2) radioRb = (uint8_t*)malloc(sizes[i]);
    if (radioRb) radioRbSize = sizes[i];
  }
  return radioRb != nullptr;
}

// ---------------------------------------------------------------- кольцевой буфер
// Кладёт байты в кольцо; при заполнении ждёт (TCP сам притормозит сервер). false — запрошена остановка.
static bool radioRbPush(const uint8_t* p, size_t n) {
  const uint32_t mask = radioRbSize - 1;
  while (n) {
    if (radioStopReq) return false;
    uint32_t wr = radioRbWr;
    uint32_t used = wr - radioRbRd;
    uint32_t freeB = radioRbSize - used;
    if (freeB == 0) { delay(6); continue; }
    size_t k = n < freeB ? n : freeB;
    uint32_t pos = wr & mask;
    size_t first = radioRbSize - pos; if (first > k) first = k;
    memcpy(radioRb + pos, p, first);
    if (k > first) memcpy(radioRb, p + first, k - first);
    __sync_synchronize();
    radioRbWr = wr + (uint32_t)k;
    p += k; n -= k;
  }
  return true;
}

// ---------------------------------------------------------------- ICY-метаданные
static void radioParseMeta(const char* m, size_t len) {
  const char* key = "StreamTitle='";
  const char* p = nullptr;
  for (size_t i = 0; i + 13 <= len; i++) if (memcmp(m + i, key, 13) == 0) { p = m + i + 13; break; }
  if (!p) return;
  const char* end = m + len;
  const char* q = p;
  const char* stop = nullptr;
  while (q < end) {                                           // конец: «';» (одиночная кавычка внутри названия допустима)
    if (*q == '\'' && (q + 1 >= end || q[1] == ';')) { stop = q; break; }
    q++;
  }
  if (!stop) stop = end;
  size_t n = (size_t)(stop - p);
  if (n > 120) n = 120;
  char tmp[84];
  mp3DecodeText((const uint8_t*)p, n, 0, tmp, sizeof(tmp));
  snprintf(radioTitle, sizeof(radioTitle), "%s", tmp);
}

// Пропускает поток через ICY-разборщик: аудио — в кольцо, метаданные — в radioTitle.
static bool radioFeed(const uint8_t* p, size_t n) {
  while (n) {
    if (!icyInt) return radioRbPush(p, n);
    if (icyState == 0) {
      size_t k = n < icyLeft ? n : icyLeft;
      if (k && !radioRbPush(p, k)) return false;
      p += k; n -= k; icyLeft -= (uint32_t)k;
      if (icyLeft == 0) icyState = 1;
    } else if (icyState == 1) {
      icyMetaLen = (uint16_t)(*p) * 16; p++; n--;
      icyMetaGot = 0;
      if (icyMetaLen == 0) { icyState = 0; icyLeft = icyInt; } else icyState = 2;
    } else {
      size_t k = (size_t)(icyMetaLen - icyMetaGot); if (k > n) k = n;
      for (size_t i = 0; i < k; i++) if ((size_t)icyMetaGot + i < sizeof(icyMeta) - 1) icyMeta[icyMetaGot + i] = (char)p[i];
      icyMetaGot += (uint16_t)k; p += k; n -= k;
      if (icyMetaGot >= icyMetaLen) {
        size_t cl = icyMetaLen < sizeof(icyMeta) - 1 ? icyMetaLen : sizeof(icyMeta) - 1;
        icyMeta[cl] = 0;
        radioParseMeta(icyMeta, cl);
        icyState = 0; icyLeft = icyInt;
      }
    }
  }
  return true;
}

// ---------------------------------------------------------------- HTTP
struct RadioConn {
  WiFiClient* c = nullptr;
  WiFiClientSecure* s = nullptr;
  bool open(bool tls, const char* host, const IPAddress& ip, uint16_t port) {
    if (tls) {
      s = new (std::nothrow) WiFiClientSecure();
      if (!s) return false;
      s->setInsecure();                    // без проверки сертификата (часы могут быть не синхронизированы)
      s->setHandshakeTimeout(12);
      s->setTimeout(8);
      c = s;
      return s->connect(host, port) != 0;
    }
    c = new (std::nothrow) WiFiClient();
    if (!c) return false;
    c->setTimeout(8);
    return c->connect(ip, port, 8000) != 0;
  }
  void close() {
    if (s) { s->stop(); delete s; s = nullptr; c = nullptr; }
    else if (c) { c->stop(); delete c; c = nullptr; }
  }
  ~RadioConn() { close(); }
};

static bool radioHas(const char* s, const char* sub) {
  size_t n = strlen(sub);
  for (; *s; s++) if (strncasecmp(s, sub, n) == 0) return true;
  return false;
}

static bool radioParseUrl(const char* u, bool& tls, char* host, size_t hn, uint16_t& port, char* path, size_t pn) {
  tls = false;
  if (!strncasecmp(u, "https://", 8)) { tls = true; u += 8; }
  else if (!strncasecmp(u, "http://", 7)) u += 7;
  else return false;
  port = tls ? 443 : 80;
  size_t i = 0;
  while (*u && *u != '/' && *u != ':' && *u != '?' && i + 1 < hn) host[i++] = *u++;
  host[i] = 0;
  if (!i) return false;
  if (*u == ':') { port = (uint16_t)atoi(u + 1); while (*u && *u != '/' && *u != '?') u++; }
  if (*u == '/') snprintf(path, pn, "%s", u);
  else if (*u == '?') snprintf(path, pn, "/%s", u);
  else snprintf(path, pn, "/");
  return port != 0;
}

static void radioJoinUrl(char* out, size_t cap, bool tls, const char* host, uint16_t port, const char* loc) {
  if (!strncasecmp(loc, "http://", 7) || !strncasecmp(loc, "https://", 8)) { snprintf(out, cap, "%s", loc); return; }
  bool defPort = (tls && port == 443) || (!tls && port == 80);
  char hp[80];
  if (defPort) snprintf(hp, sizeof(hp), "%s", host); else snprintf(hp, sizeof(hp), "%s:%u", host, (unsigned)port);
  snprintf(out, cap, "%s://%s%s%s", tls ? "https" : "http", hp, loc[0] == '/' ? "" : "/", loc);
}

// -1 — таймаут/обрыв, -2 — остановка, иначе длина строки (0 — пустая строка)
static int radioReadLine(WiFiClient* c, char* out, size_t cap, uint32_t tmoMs) {
  size_t n = 0;
  uint32_t t0 = millis();
  while (millis() - t0 < tmoMs) {
    if (radioStopReq) return -2;
    if (c->available() <= 0) { if (!c->connected()) break; delay(4); continue; }
    int ch = c->read();
    if (ch < 0) continue;
    t0 = millis();
    if (ch == '\r') continue;
    if (ch == '\n') { out[n] = 0; return (int)n; }
    if (n + 1 < cap) out[n++] = (char)ch;
  }
  out[n] = 0;
  return radioStopReq ? -2 : -1;
}

// Читает небольшой плейлист (.pls/.m3u) и достаёт из него первый адрес потока. false — адреса нет / это HLS.
static bool radioPlaylistUrl(WiFiClient* c, char* out, size_t cap, bool& isHls) {
  char body[768];
  size_t n = 0;
  uint32_t t0 = millis();
  isHls = false;
  while (n < sizeof(body) - 1 && millis() - t0 < 3000 && !radioStopReq) {
    int av = c->available();
    if (av <= 0) { if (!c->connected()) break; delay(5); continue; }
    size_t room = sizeof(body) - 1 - n;
    int k = c->read((uint8_t*)body + n, (size_t)av < room ? (size_t)av : room);
    if (k > 0) n += (size_t)k;
  }
  body[n] = 0;
  if (strstr(body, "#EXT-X-")) { isHls = true; return false; }
  const char* p = strstr(body, "http://");
  const char* q = strstr(body, "https://");
  if (!p || (q && q < p)) p = q;
  if (!p) return false;
  size_t i = 0;
  while (p[i] && p[i] != '\r' && p[i] != '\n' && i + 1 < cap) { out[i] = p[i]; i++; }
  out[i] = 0;
  return i > 8;
}

// Одна сессия: подключение (с редиректами) -> заголовки -> поток.
// Возврат: 0 — оборвалось, можно переподключиться; 1 — ошибка, повторять бессмысленно; 2 — остановка. healthy — поток шёл заметное время.
static int radioStreamOnce(const char* url0, bool& healthy) {
  healthy = false;
  char url[RADIO_URL_LEN + 10];
  snprintf(url, sizeof(url), "%s", url0);

  for (int hop = 0; hop < 6; hop++) {
    bool tls; uint16_t port;
    char host[64], path[RADIO_URL_LEN + 10];
    if (!radioParseUrl(url, tls, host, sizeof(host), port, path, sizeof(path))) { radioSetErr("BAD URL"); return 1; }
    if (WiFi.status() != WL_CONNECTED) { radioSetErr("NO WI-FI"); return 1; }
    if (radioStopReq) return 2;

    IPAddress ip;
    if (!WiFi.hostByName(host, ip)) { radioSetErr("DNS ERROR"); return 0; }
    if (radioStopReq) return 2;

    RadioConn conn;
    if (!conn.open(tls, host, ip, port)) {
      if (radioStopReq) return 2;
      if (tls) snprintf(radioErr, sizeof(radioErr), "TLS ERR %uK", (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024));
      else radioSetErr("CONNECT FAILED");
      return 0;
    }
    WiFiClient* c = conn.c;
    {
      char hp[80];
      bool defPort = (tls && port == 443) || (!tls && port == 80);
      if (defPort) snprintf(hp, sizeof(hp), "%s", host); else snprintf(hp, sizeof(hp), "%s:%u", host, (unsigned)port);
      c->printf("GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: SNLGaming/1.0\r\nAccept: */*\r\nIcy-MetaData: 1\r\nConnection: close\r\n\r\n", path, hp);
    }

    char line[220];
    int rl = radioReadLine(c, line, sizeof(line), 9000);
    if (rl == -2) return 2;
    if (rl <= 0) { radioSetErr("NO ANSWER"); return 0; }
    int status = 0;
    { const char* sp = strchr(line, ' '); status = sp ? atoi(sp + 1) : 0; }

    int metaint = 0, br = 0;
    char ctype[48] = "", loc[RADIO_URL_LEN + 10] = "";
    for (int i = 0; i < 48; i++) {
      rl = radioReadLine(c, line, sizeof(line), 9000);
      if (rl == -2) return 2;
      if (rl < 0) { radioSetErr("NO ANSWER"); return 0; }
      if (rl == 0) break;                                     // пустая строка — конец заголовков
      const char* v;
      if (!strncasecmp(line, "icy-metaint:", 12)) metaint = atoi(line + 12);
      else if (!strncasecmp(line, "icy-br:", 7)) br = atoi(line + 7);
      else if (!strncasecmp(line, "content-type:", 13)) { v = line + 13; while (*v == ' ') v++; snprintf(ctype, sizeof(ctype), "%s", v); }
      else if (!strncasecmp(line, "location:", 9)) { v = line + 9; while (*v == ' ') v++; snprintf(loc, sizeof(loc), "%s", v); }
    }

    if ((status == 301 || status == 302 || status == 303 || status == 307 || status == 308) && loc[0]) {
      radioJoinUrl(url, sizeof(url), tls, host, port, loc);   // следующий круг hop
      continue;
    }
    if (status != 200) {
      snprintf(radioErr, sizeof(radioErr), "HTTP %d", status);
      return status >= 500 || status == 0 ? 0 : 1;
    }

    if (radioHas(ctype, "mpegurl") || radioHas(ctype, "scpls") || radioHas(ctype, "x-pls")) {
      bool hls;
      char next[RADIO_URL_LEN + 10];
      if (radioPlaylistUrl(c, next, sizeof(next), hls)) { snprintf(url, sizeof(url), "%s", next); continue; }
      radioSetErr(hls ? "HLS UNSUPPORTED" : "BAD PLAYLIST");
      return 1;
    }
    if (radioHas(ctype, "aac") || radioHas(ctype, "mp4") || radioHas(ctype, "ogg") || radioHas(ctype, "opus") || radioHas(ctype, "flac")) {
      radioSetErr("FORMAT: NOT MP3");
      return 1;
    }
    if (radioHas(ctype, "text/") || radioHas(ctype, "json")) { radioSetErr("NOT A STREAM"); return 1; }

    // ---- поток пошёл ----
    radioBr = (uint16_t)(br > 0 && br < 1000 ? br : 0);
    icyInt = (metaint > 0 && metaint <= 65535 * 4) ? (uint32_t)metaint : 0;
    icyLeft = icyInt; icyState = 0; icyMetaLen = icyMetaGot = 0;
    radioSetState(RS_BUFFER);

    uint8_t buf[1024];
    uint32_t lastData = millis(), total = 0;
    while (!radioStopReq) {
      int av = c->available();
      if (av <= 0) {
        if (!c->connected()) { radioSetErr("STREAM LOST"); healthy = total > 48 * 1024; return 0; }
        if (millis() - lastData > 10000) { radioSetErr("STREAM TIMEOUT"); healthy = total > 48 * 1024; return 0; }
        delay(5);
        continue;
      }
      int n = c->read(buf, (size_t)av < sizeof(buf) ? (size_t)av : sizeof(buf));
      if (n <= 0) { delay(2); continue; }
      lastData = millis();
      total += (uint32_t)n;
      if (total > 48 * 1024) healthy = true;
      if (!radioFeed(buf, (size_t)n)) return 2;
    }
    return 2;
  }
  radioSetErr("TOO MANY REDIRECTS");
  return 1;
}

// Задача создаётся один раз и потом лишь «паркуется»: стек 14 КБ требует цельного куска внутренней ОЗУ, а после
// Joystick (BLE + выкл/вкл Wi-Fi) такой кусок уже не находился — радио писало «MEM». Теперь стек не отдаётся.
static TaskHandle_t radioTaskH = nullptr;
static void radioNetTask(void*) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);                  // ждём команды на новый поток
    int attempts = 0;
    for (;;) {
      if (radioStopReq) break;
      radioSetState(RS_CONNECT);
      bool healthy = false;
      int r = radioStreamOnce(radioUrl, healthy);
      if (r == 2 || radioStopReq) break;
      if (healthy) attempts = 0;
      if (r == 1 || ++attempts > 3) { radioErrHandled = false; radioState = RS_ERROR; break; }
      radioSetState(RS_CONNECT);                              // переподключение; накопленный буфер дослушивается
      for (int i = 0; i < 20 && !radioStopReq; i++) delay(100);
    }
    radioTaskRunning = false;
  }
}

// Создаёт (один раз) парковую задачу радио. Вызывается из setup(), пока внутренняя ОЗУ целая.
static bool radioPrewarm() {
  if (radioTaskH) return true;
  return xTaskCreatePinnedToCore(radioNetTask, "radio", RADIO_TASK_STACK, nullptr, 3, &radioTaskH, 0) == pdPASS;
}

// ---------------------------------------------------------------- декодирование (из аудио-задачи, под мьютексом)
static bool radioPump() {
  if (!radioActive || radioHold || !mp3DecOn || !radioRb) return true;     // никогда не сообщаем «конец файла»
  uint32_t rd = radioRbRd, wr = radioRbWr;
  uint32_t fill = wr - rd;
  if (radioBuffering) {
    uint32_t need = radioStarted ? RADIO_REBUF : RADIO_PREBUF;
    if (need > radioRbSize / 2) need = radioRbSize / 2;
    if (fill < need) return true;
    radioBuffering = false;
    if (!radioStarted) radioDecT0 = millis();
    radioStarted = true;
  }
  if (fill == 0) { radioBuffering = true; return true; }
  size_t take = fill < MP3_SLICE ? fill : MP3_SLICE;
  uint32_t pos = rd & (radioRbSize - 1);
  size_t first = radioRbSize - pos;
  if (take > first) take = first;                                          // только непрерывный кусок
  size_t off = 0;
  while (off < take) {
    size_t w = mp3dec.write(radioRb + pos + off, take - off);
    if (w == 0) break;
    off += w;
  }
  __sync_synchronize();
  radioRbRd = rd + (uint32_t)take;
  return true;
}

// ---------------------------------------------------------------- управление
static void radioPsRestore() {
  if (radioPsSaved) { esp_wifi_set_ps(radioOldPs); radioPsSaved = false; }
}

// Останавливает сетевую часть (без блокировок аудио-мьютекса). Звук глушит вызывающий: mp3Open()/mp3Stop() сами берут мьютекс.
static void radioStopNet() {
  radioStopReq = true;
  radioWant = -1;
  radioHold = true;
  radioActive = false;
  radioState = RS_IDLE;
  radioTitle[0] = 0;
  radioPsRestore();
}

static void radioStop() {
  radioStopNet();
  if (audioMusicLock(600)) { audioMusicHalt(); mp3CloseLocked(); audioMusicUnlock(); }
  audioMFinished = false;
}

static bool radioStart(int idx) {
  if (idx < 0 || idx >= radioN || !radioSt) return false;
  if (!radioAllocBuf()) return false;
  mp3Stop();                                    // MP3 с SD (или прошлая станция) — стоп
  mp3Cur = -1;
  radioStopReq = true;                          // прошлая сетевая задача (если ещё жива) завершится сама
  radioHold = true;
  radioCur = idx;
  snprintf(radioName, sizeof(radioName), "%s", radioSt[idx].name);
  snprintf(radioUrlNext, sizeof(radioUrlNext), "%s", radioSt[idx].url);
  radioTitle[0] = 0; radioErr[0] = 0; radioBr = 0;
  radioState = RS_CONNECT;

  bool ok = false;
  if (audioMusicLock(800)) {
    audioMusicHalt();
    mp3CloseLocked();
    mp3InfoSet = false; mp3BitRate = 0;
    mp3DecOn = mp3dec.begin();
    if (mp3DecOn) {
      audioMusicSetPump(radioPump);
      radioActive = true;
      audioMusicBegin();
      ok = true;
    }
    audioMusicUnlock();
  }
  if (!ok) { radioActive = false; radioState = RS_IDLE; return false; }
  if (!radioPsSaved) { esp_wifi_get_ps(&radioOldPs); radioPsSaved = true; }
  esp_wifi_set_ps(WIFI_PS_NONE);                // без modem-sleep поток не «рвётся»
  radioT0 = millis();
  radioPauseT = 0;
  radioWant = idx;
  return true;
}

// Вызывается из loop() всегда (радио играет и вне своего экрана).
static void radioService() {
  if (radioWant >= 0 && !radioTaskRunning) {
    if (!radioActive) { radioWant = -1; }
    else {
      snprintf(radioUrl, sizeof(radioUrl), "%s", radioUrlNext);
      radioRbWr = radioRbRd = 0;
      radioStopReq = false;
      radioBuffering = true; radioStarted = false;
      radioErrHandled = true;
      radioHold = false;
      radioWant = -1;
      radioT0 = millis();
      radioState = RS_CONNECT;
      radioTaskRunning = true;
      bool taskOk = true;
      if (!radioTaskH) taskOk = radioPrewarm();
      if (taskOk) xTaskNotifyGive(radioTaskH);
      if (!taskOk) {
        radioTaskH = nullptr;
        radioTaskRunning = false;
        snprintf(radioErr, sizeof(radioErr), "MEM %u/%u P%u",
                 (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024),
                 (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024),
                 (unsigned)(ESP.getPsramSize() / 1048576));
        radioErrHandled = false;
        radioState = RS_ERROR;
      }
    }
  }

  // ошибка: глушим звук и освобождаем декодер (текст ошибки остаётся на экране)
  if (radioState == RS_ERROR && !radioErrHandled) {
    radioErrHandled = true;
    radioHold = true;
    radioActive = false;
    radioPsRestore();
    if (audioMusicLock(300)) { audioMusicHalt(); mp3CloseLocked(); audioMusicUnlock(); }
    return;
  }
  if (!radioActive) return;

  if (radioState == RS_BUFFER && !radioBuffering && mp3InfoSet) radioState = RS_PLAY;
  if ((radioState == RS_BUFFER || radioState == RS_PLAY) && radioStarted && !mp3InfoSet && millis() - radioDecT0 > 6000) {
    radioStopReq = true; radioSetErr("NOT MP3 DATA"); radioErrHandled = false; radioState = RS_ERROR;   // поток идёт, но MP3-кадров нет
    return;
  }

  // пауза (кнопка в шторке) дольше 30 с: живое радио не «замораживаем» — отключаемся
  if (audioMusicState() == AM_PAUSED) {
    if (!radioPauseT) radioPauseT = millis();
    else if (millis() - radioPauseT > 30000) { radioPauseT = 0; radioStop(); }
  } else radioPauseT = 0;
}

// ---------------------------------------------------------------- список станций (встроенные + /radio.txt)
static void radioBuildTabs() {
  for (int t = 0; t < 2; t++) radioTabN[t] = 0;
  for (int i = 0; i < radioN; i++) {
    uint8_t t = radioSt[i].tab; if (t > 1) t = 1;
    radioTabLst[t][radioTabN[t]++] = (uint8_t)i;
  }
}

static void radioAddLine(char* line) {
  while (*line == ' ' || *line == '\t') line++;
  if (!*line || *line == '#') return;
  char* url = strchr(line, '|');
  char* name = line;
  if (url) { *url++ = 0; }
  else if (!strncasecmp(line, "http", 4)) { url = line; name = nullptr; }
  else return;
  while (*url == ' ' || *url == '\t') url++;
  size_t ul = strlen(url);
  while (ul && (url[ul - 1] == ' ' || url[ul - 1] == '\t')) url[--ul] = 0;
  if (strncasecmp(url, "http://", 7) && strncasecmp(url, "https://", 8)) return;
  if (ul >= RADIO_URL_LEN) return;
  if (radioN >= RADIO_MAX) return;
  RadioStn& s = radioSt[radioN];
  if (name) {
    size_t nl = strlen(name);
    while (nl && (name[nl - 1] == ' ' || name[nl - 1] == '\t')) name[--nl] = 0;
    while (*name == ' ' || *name == '\t') name++;
    nl = strlen(name);
    if (nl >= RADIO_NAME_LEN) { nl = RADIO_NAME_LEN - 1; while (nl > 0 && ((uint8_t)name[nl] & 0xC0) == 0x80) nl--; }   // не режем UTF-8 посередине
    memcpy(s.name, name, nl); s.name[nl] = 0;
  } else s.name[0] = 0;
  if (!s.name[0]) {                                              // имя не задано — берём хост
    const char* h = strstr(url, "://"); h = h ? h + 3 : url;
    size_t i = 0; while (h[i] && h[i] != '/' && h[i] != ':' && i + 1 < RADIO_NAME_LEN) { s.name[i] = h[i]; i++; }
    s.name[i] = 0;
  }
  memcpy(s.url, url, ul + 1);
  s.tab = 1;
  radioN++;
}

static void radioLoadSd() {
  radioN = radioBuiltinN;                                          // прошлые «МОИ» выбрасываем
  if (!radioSt) return;
  bool wasMounted = snlSdMounted;
  if (snlSdMount()) {
    if (audioMusicLock(500)) {                                     // SD может читать аудио-задача (MP3): ходим по шине по очереди
      File f = SD.open(RADIO_SD_LIST, FILE_READ);
      if (f) {
        char line[RADIO_NAME_LEN + RADIO_URL_LEN + 16];
        size_t n = 0;
        bool first = true;
        while (f.available()) {
          int ch = f.read();
          if (ch < 0) break;
          if (ch == '\r') continue;
          if (ch == '\n') {
            line[n] = 0;
            char* l = line;
            if (first && n >= 3 && (uint8_t)l[0] == 0xEF && (uint8_t)l[1] == 0xBB && (uint8_t)l[2] == 0xBF) l += 3;   // BOM
            first = false;
            radioAddLine(l);
            n = 0;
            continue;
          }
          if (n + 1 < sizeof(line)) line[n++] = (char)ch;
        }
        if (n) { line[n] = 0; radioAddLine(line); }
        f.close();
      }
      audioMusicUnlock();
    }
    if (!wasMounted) snlSdUnmount();
  }
  radioBuildTabs();
}

static bool radioLoadBuiltin() {
  if (radioSt) return true;
  radioSt = (RadioStn*)heap_caps_malloc(sizeof(RadioStn) * RADIO_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!radioSt) radioSt = (RadioStn*)malloc(sizeof(RadioStn) * RADIO_MAX);
  if (!radioSt) return false;
  radioN = 0;
  for (int i = 0; i < RADIO_DEF_COUNT && radioN < RADIO_MAX; i++) {
    RadioStn& s = radioSt[radioN++];
    snprintf(s.name, sizeof(s.name), "%s", RADIO_DEFS[i].name);
    snprintf(s.url, sizeof(s.url), "%s", RADIO_DEFS[i].url);
    s.tab = RADIO_DEFS[i].tab;
  }
  radioBuiltinN = radioN;
  return true;
}

// ---------------------------------------------------------------- экран
static bool     radioUiInit = false;
static uint8_t  radioView = 1;                // 0 — плеер, 1 — список
static uint8_t  radioTab = 0;
static int      radioSel = 0;                 // позиция в списке вкладки
static float    radioEq[8];
static UiKey    rdkL, rdkR, rdkU, rdkD, rdkOk, rdkBk;
static uint32_t radioFlashL = 0, radioFlashR = 0, radioFlashOk = 0, radioSwitchT = 0;
static char     radioToastTxt[24];
static uint32_t radioToastUntil = 0;

static void radioToast(const char* t) {
  strncpy(radioToastTxt, t, sizeof(radioToastTxt) - 1);
  radioToastTxt[sizeof(radioToastTxt) - 1] = 0;
  radioToastUntil = millis() + 1300;
}
static void radioDrawToast() {
  if ((int32_t)(millis() - radioToastUntil) >= 0) return;
  int w = uiTextW(radioToastTxt) + 24;
  int x = (UI_W - w) / 2, y = UI_H / 2 - 12;
  display.fillRoundRect(x, y, w, 24, 8, uiP.accent);
  uiTextC(UI_W / 2, y + 8, radioToastTxt, uiP.bg);
}

static const char* radioTabName(int t) { return t == 0 ? "SONGS" : "MY"; }

static int radioSelIdx() {                    // индекс выбранной в списке станции в radioSt (-1 если вкладка пуста)
  if (radioTabN[radioTab] == 0) return -1;
  if (radioSel >= radioTabN[radioTab]) radioSel = radioTabN[radioTab] - 1;
  if (radioSel < 0) radioSel = 0;
  return radioTabLst[radioTab][radioSel];
}

static void radioSaveLast() {
  EEPROM.write(EE_RADIO_TAB, radioTab);
  EEPROM.write(EE_RADIO_ST, (uint8_t)radioSel);
  EEPROM.commit();
}

static bool radioPlaySelected() {
  int idx = radioSelIdx();
  if (idx < 0) return false;
  if (WiFi.status() != WL_CONNECTED) { radioToast("NO WI-FI"); return false; }
  if (!radioStart(idx)) { radioToast("RADIO ERROR"); return false; }
  radioSaveLast();
  radioSwitchT = millis();
  return true;
}

static void radioStep(int dir) {
  uint8_t n = radioTabN[radioTab];
  if (!n) return;
  radioSel = (radioSel + n + dir) % n;
  radioPlaySelected();
}

static void radioChangeVolume(int d) {
  audioSetMusicVolume(audioGetMusicVolume() + d);
  mp3SaveDue = millis() + 1500;
}

static void radioStatusText(const char*& txt, uint16_t& col) {
  if (audioMusicState() == AM_PAUSED && radioActive) { txt = "PAUSED"; col = uiP.dim; return; }
  switch (radioState) {
    case RS_CONNECT: txt = "CONNECTING..."; col = uiP.warn; break;
    case RS_BUFFER:  txt = "BUFFERING...";  col = uiP.warn; break;
    case RS_PLAY:
      if (radioBuffering) { txt = "BUFFERING..."; col = uiP.warn; }
      else { txt = "ON AIR"; col = uiP.ok; }
      break;
    case RS_ERROR:   txt = radioErr; col = uiP.bad; break;
    default:         txt = "STOPPED"; col = uiP.dim; break;
  }
}

static void radioDrawEq(int x, int base, int maxH, bool playing) {
  for (int b = 0; b < 8; b++) {
    float target = 0;
    if (playing) {
      float v = (float)audioBands[b] / 9000.0f;
      if (v > 1) v = 1;
      target = sqrtf(v) * (0.55f + 0.45f * ((b & 1) ? 1.0f : 0.8f));
    }
    radioEq[b] = uiApproach(radioEq[b], target, target > radioEq[b] ? 0.55f : 0.18f);
    int h = (int)(radioEq[b] * maxH + 0.5f);
    if (h < 2) h = 2;
    display.fillRect(x + b * 14, base - h, 11, h, uiP.accent);
    if (h > maxH * 2 / 3) display.fillRect(x + b * 14, base - h, 11, 3, uiP.accent2);
  }
}

static void radioDrawPlayer() {
  uiRefreshPalette();
  uiClear();
  uiHeader("RADIO", uiP.accent);
  uint32_t now = millis();
  bool live = (radioState == RS_PLAY && !radioBuffering && audioMusicState() == AM_PLAYING);

  // слева — большой эквалайзер в рамке
  display.fillRoundRect(8, UI_BODY_Y + 4, 118, 118, 8, uiP.panel);
  display.drawRoundRect(8, UI_BODY_Y + 4, 118, 118, 8, uiP.line);
  radioDrawEq(14, UI_BODY_Y + 114, 100, live);

  const int rx = 138, rw = UI_W - rx - UI_PAD;
  if (radioCur < 0) {
    uiText2(rx, UI_BODY_Y + 6, "NO STATION", uiP.fg);
    uiText(rx, UI_BODY_Y + 30, "BACK: OPEN LIST", uiP.dim);
  } else {
    uiMarquee(rx, UI_BODY_Y + 6, rw, radioName, uiP.fg, now - radioSwitchT);
    if (live && radioTitle[0]) uiMarquee(rx, UI_BODY_Y + 22, rw, radioTitle, uiP.accent2, now);
    else uiText(rx, UI_BODY_Y + 22, radioTabName(radioSt && radioCur < radioN ? (radioSt[radioCur].tab > 1 ? 1 : radioSt[radioCur].tab) : 0), uiP.dim);
  }

  // заполнение буфера
  float frac = 0;
  if (radioRb && radioRbSize) frac = (float)(radioRbWr - radioRbRd) / (float)radioRbSize;
  uiBar(rx, UI_BODY_Y + 42, rw, 7, radioOn() ? frac : 0, uiP.accent, uiP.panelHi);

  const char* st; uint16_t sc;
  radioStatusText(st, sc);
  uiText(rx, UI_BODY_Y + 54, st, sc);
  if (radioOn()) {
    uint32_t kb = radioBr ? radioBr : (mp3BitRate / 1000);
    if (kb) { char b[12]; snprintf(b, sizeof(b), "%u kbps", (unsigned)kb); uiTextR(rx + rw, UI_BODY_Y + 54, b, uiP.dim); }
  }

  // кнопки: предыдущая / старт-стоп / следующая
  int cx = rx + rw / 2, cy = UI_BODY_Y + 86;
  mp3DrawGlyphBtn(0, cx - 56, cy - 7, 14, now - radioFlashL < 160);
  mp3DrawGlyphBtn(1, cx + 42, cy - 7, 14, now - radioFlashR < 160);
  bool okFlash = now - radioFlashOk < 160;
  display.fillCircle(cx, cy, 20, okFlash ? uiP.accent2 : uiP.accent);
  if (radioOn()) uiGlyphStop(cx - 7, cy - 7, 14, uiP.bg);
  else uiGlyphPlay(cx - 4, cy - 8, 16, uiP.bg);

  // громкость
  int vol = audioGetMusicVolume();
  uiGlyphSpeaker(rx, UI_BODY_Y + 116, uiP.fg, vol == 0 ? 0 : (vol < 8 ? 1 : (vol < 18 ? 2 : 3)));
  uiBar(rx + 24, UI_BODY_Y + 119, rw - 56, 7, (float)vol / AUDIO_VOL_MAX, uiP.accent, uiP.panelHi);
  char vb[6]; snprintf(vb, sizeof(vb), "%d", vol);
  uiTextR(rx + rw, UI_BODY_Y + 117, vb, uiP.dim);

  uiFooter(((now / 2600) & 1) ? "<>:STATION  UP/DN:VOLUME" : "OK:PLAY/STOP BACK:LIST");
  radioDrawToast();
  display.display();
}

static void radioDrawList() {
  uiRefreshPalette();
  uiClear();
  uiHeader("RADIO", uiP.accent2);

  // вкладки-«чипы»
  int x = UI_PAD;
  for (int t = 0; t < 2; t++) {
    const char* nm = radioTabName(t);
    int w = uiTextW(nm) + 16;
    bool sel = (t == radioTab);
    display.fillRoundRect(x, UI_BODY_Y + 2, w, 16, 6, sel ? uiP.accent : uiP.panel);
    uiText(x + 8, UI_BODY_Y + 6, nm, sel ? uiP.bg : uiP.dim);
    x += w + 6;
  }

  const uint8_t n = radioTabN[radioTab];
  const int rowH = UI_ROW_H, rows = 7, y0 = UI_BODY_Y + 22;
  if (n == 0) {
    if (radioTab == 1) {
      uiText2C(UI_W / 2, UI_BODY_Y + 50, "ADD TO SD: /radio.txt", uiP.fg);
      uiTextC(UI_W / 2, UI_BODY_Y + 76, "NAME|http://URL", uiP.dim);
      uiFooter("OK: RELOAD  <>:TAB  BACK");
    } else {
      uiText2C(UI_W / 2, UI_BODY_Y + 60, "NO STATIONS", uiP.dim);
      uiFooter("<>:TAB  BACK:EXIT");
    }
    radioDrawToast();
    display.display();
    return;
  }
  if (radioSel >= n) radioSel = n - 1;
  int first = radioSel - 3;
  if (first > (int)n - rows) first = (int)n - rows;
  if (first < 0) first = 0;
  for (int k = 0; k < rows && first + k < n; k++) {
    int pos = first + k;
    int idx = radioTabLst[radioTab][pos];
    int y = y0 + k * rowH;
    bool sel = (pos == radioSel);
    bool cur = (idx == radioCur && radioOn());
    if (sel) display.fillRoundRect(UI_PAD / 2, y, UI_W - UI_PAD - 8, rowH - 1, 4, uiP.accent);
    uint16_t col = sel ? uiP.bg : (cur ? uiP.accent2 : uiP.fg);
    const int tw = UI_W - 2 * UI_PAD - 50;
    if (sel && uiTextW(radioSt[idx].name) > tw) uiMarquee(UI_PAD + 6, y + 4, tw, radioSt[idx].name, col, millis());
    else uiText(UI_PAD + 6, y + 4, radioSt[idx].name, col);
    if (cur) {                                                      // отметка «сейчас играет»
      bool pl = (radioState == RS_PLAY && !radioBuffering);
      int bx = UI_W - 38;
      for (int b = 0; b < 3; b++) {
        int h = pl ? 3 + (int)((sinf(millis() / 120.0f + b * 1.7f) + 1.0f) * 4.0f) : 4;
        display.fillRect(bx + b * 6, y + 13 - h, 4, h, sel ? uiP.bg : uiP.accent2);
      }
    }
  }
  uiScrollbar(UI_W - 8, y0, rows * rowH - 1, n, radioSel, uiP.accent2, uiP.panelHi);
  uiFooter(WiFi.status() == WL_CONNECTED ? "OK:PLAY <>:TAB BACK:EXIT" : "NO WI-FI: SEE SETTINGS");
  radioDrawToast();
  display.display();
}

void initRadio() {
  radioUiInit = false;
}

void runRadio() {
  if (mp3SaveDue && (int32_t)(millis() - mp3SaveDue) >= 0) { mp3SaveDue = 0; mp3SaveSettings(); }
  if (!radioUiInit) {
    radioUiInit = true;
    if (!radioLoadBuiltin()) { uiRefreshPalette(); uiClear(); uiHeader("RADIO", uiP.accent); uiMessage("NO MEMORY", "BACK: EXIT", uiP.bad); display.display(); }
    else radioLoadSd();
    uiKeyInit(rdkL, PIN_BTN_LEFT); uiKeyInit(rdkR, PIN_BTN_RIGHT); uiKeyInit(rdkU, PIN_BTN_UP);
    uiKeyInit(rdkD, PIN_BTN_DOWN); uiKeyInit(rdkOk, PIN_BTN_OK);   uiKeyInit(rdkBk, PIN_BTN_BACK);
    for (int i = 0; i < 8; i++) radioEq[i] = 0;
    radioSwitchT = millis() - 400;
    if (radioSt && radioCur >= 0 && radioCur < radioN && (radioOn() || radioState == RS_ERROR)) {   // радио уже играет — показываем плеер
      uint8_t t = radioSt[radioCur].tab > 1 ? 1 : radioSt[radioCur].tab;
      radioTab = t; radioSel = 0;
      for (int k = 0; k < radioTabN[t]; k++) if (radioTabLst[t][k] == radioCur) radioSel = k;
      radioView = 0;
    } else {
      uint8_t t = EEPROM.read(EE_RADIO_TAB), s = EEPROM.read(EE_RADIO_ST);
      radioTab = (t <= 1) ? t : 0;
      radioSel = (s != 0xFF) ? s : 0;
      radioView = 1;
    }
    lastButtonPress = millis();
  }
  if (!radioSt) {
    uint8_t eB = uiKey(rdkBk, PIN_BTN_BACK, false);
    if (eB == UI_KEY_PRESS) { radioUiInit = false; changeState(FUN_MENU); lastButtonPress = millis(); }
    return;
  }

  uint8_t eL = uiKey(rdkL, PIN_BTN_LEFT, false);
  uint8_t eR = uiKey(rdkR, PIN_BTN_RIGHT, false);
  uint8_t eU = uiKey(rdkU, PIN_BTN_UP, true, 300, 70);
  uint8_t eD = uiKey(rdkD, PIN_BTN_DOWN, true, 300, 70);
  uint8_t eO = uiKey(rdkOk, PIN_BTN_OK, false);
  uint8_t eB = uiKey(rdkBk, PIN_BTN_BACK, false);

  if (radioView == 0) {
    if (eL == UI_KEY_PRESS) { radioFlashL = millis(); radioStep(-1); }
    if (eR == UI_KEY_PRESS) { radioFlashR = millis(); radioStep(+1); }
    if (eU) radioChangeVolume(+1);
    if (eD) radioChangeVolume(-1);
    if (eO == UI_KEY_PRESS) {
      radioFlashOk = millis();
      if (radioOn()) radioStop();
      else if (radioCur >= 0) {
        if (WiFi.status() != WL_CONNECTED) radioToast("NO WI-FI");
        else if (!radioStart(radioCur)) radioToast("RADIO ERROR");
        else radioSwitchT = millis();
      } else radioPlaySelected();
    }
    if (eB == UI_KEY_PRESS) {
      radioView = 1;
      if (radioSt && radioCur >= 0 && radioCur < radioN) {          // курсор — на играющую станцию
        uint8_t t = radioSt[radioCur].tab > 1 ? 1 : radioSt[radioCur].tab;
        radioTab = t;
        for (int k = 0; k < radioTabN[t]; k++) if (radioTabLst[t][k] == radioCur) radioSel = k;
      }
    }
    radioDrawPlayer();
  } else {
    uint8_t n = radioTabN[radioTab];
    if (eU && n) radioSel = (radioSel + n - 1) % n;
    if (eD && n) radioSel = (radioSel + 1) % n;
    if (eL == UI_KEY_PRESS) { radioTab = (uint8_t)(radioTab ^ 1); radioSel = 0; }
    if (eR == UI_KEY_PRESS) { radioTab = (uint8_t)(radioTab ^ 1); radioSel = 0; }
    if (eO == UI_KEY_PRESS) {
      if (n == 0) { if (radioTab == 1) { radioLoadSd(); radioToast("LIST RELOADED"); } }
      else if (radioPlaySelected()) radioView = 0;
    }
    if (eB == UI_KEY_PRESS) {
      radioUiInit = false;
      if (mp3SaveDue) { mp3SaveDue = 0; mp3SaveSettings(); }
      changeState(FUN_MENU);
      lastButtonPress = millis();
      return;
    }
    radioDrawList();
  }
}

#endif
