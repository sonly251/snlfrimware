#ifndef _wifi_ap_h
#define _wifi_ap_h

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "esp_heap_caps.h"
#include "esp_wifi.h"

// ============================================================
// Общий менеджер точки доступа SNL_AP_SSID / SNL_AP_PASS (веб-пульт / Paint / загрузка файлов).
//
//  * Точка уже раздаётся — НЕ перезапускаем (клиенты остаются на связи).
//  * Соединение STA с роутером не трогаем; точка гаснет, когда её отпустили ВСЕ пользователи.
//  * Если роутера нет — поднимаем ЧИСТЫЙ режим AP (без STA): экономит ОЗУ и убирает фоновый
//    поиск роутера по каналам, из-за которого телефон не мог достучаться до точки.
//  * Перед запуском проверяем свободную внутреннюю память: вместо перезагрузки (abort в драйвере Wi-Fi)
//    на экране появляется "NO MEM xxK".
//  * Мощность передатчика ограничена (SNL_AP_TXPOWER): пик тока при старте Wi-Fi на слабом питании
//    давал brownout-перезагрузку.
//  * Мини-DNS (любое имя -> 192.168.4.1) + captive-portal: проверки доступности сети (Android generate_204,
//    iOS hotspot-detect, Windows ncsi) получают редирект на страницу точки — телефон открывает её через Wi-Fi,
//    а не через мобильный интернет (из-за этого раньше страница «не открывалась»).
// ============================================================

#define WAP_WEBREMOTE 1
#define WAP_PAINT     2
#define WAP_FILES     4

#ifndef SNL_AP_CHANNEL
#define SNL_AP_CHANNEL      1                    // 1 / 6 / 11 — самые совместимые каналы
#endif
#ifndef SNL_AP_TXPOWER
#define SNL_AP_TXPOWER      WIFI_POWER_15dBm     // если всё ещё перезагружается на слабом питании — WIFI_POWER_8_5dBm
#endif
#define SNL_AP_MAX_CLIENTS  4
#define SNL_AP_MIN_FREE_OFF (56u * 1024u)        // внутренней ОЗУ нужно, если Wi-Fi ещё не поднят
#define SNL_AP_MIN_FREE_ON  (20u * 1024u)        // ... если драйвер Wi-Fi уже работает (идёт STA)

static uint8_t   wifiApUsers = 0;
static char      wifiApErr[24] = "";             // причина последнего отказа (для экрана)
static DNSServer wifiDns;
static bool      wifiDnsUp = false;

// веб-пульт (webremote.h подключается позже) приостанавливается, пока Paint / проводник занимают порт 80
static void wrHttpPause();
static void wrHttpResume();



// Занять сеть для веб-сервиса. Своя точка доступа не поднимается: всё работает через Wi-Fi роутера.
// Возвращает true, если плата подключена; иначе в wifiApErr — причина.
static bool wifiApAcquire(uint8_t who) {
  wifiApErr[0] = 0;
  if (WiFi.status() != WL_CONNECTED) {
    strncpy(wifiApErr, "NO WI-FI", sizeof(wifiApErr) - 1);
    startSavedWifi();                                    // пробуем подключиться к сохранённой сети
    return false;
  }
  wifiApUsers |= who;
  WiFi.setSleep(false);                                  // без modem-sleep пакеты не теряются
  return true;
}

// Отпустить точку. Гасится только если больше никто ею не пользуется; соединение STA остаётся нетронутым.
static void wifiApRelease(uint8_t who) {
  wifiApUsers &= (uint8_t)~who;
  if (wifiApUsers) return;                               // например, Paint закрыли, а веб-пульт ещё работает
  if (wifiDnsUp) { wifiDns.stop(); wifiDnsUp = false; }
  if (!(WiFi.getMode() & WIFI_MODE_AP)) return;

  WiFi.softAPdisconnect(true);                           // только AP: режим AP_STA -> STA, роутер не отключается
  if (isWifiDisabledByUser()) {
    WiFi.mode(WIFI_OFF);                                 // пользователь выключил Wi-Fi — возвращаем как было
    return;
  }
  WiFi.setAutoReconnect(true);
  if (WiFi.getMode() == WIFI_OFF || WiFi.status() != WL_CONNECTED) startSavedWifi();   // подключаем сохранённую сеть, только если не подключены
}

// Вызывается из loop(): обслуживает мини-DNS.
static void wifiApService() {
  if (!wifiDnsUp) return;
  static uint32_t t = 0;
  uint32_t now = millis();
  if (now - t < 4) return;                               // 250 раз в секунду достаточно
  t = now;
  wifiDns.processNextRequest();
}

// Проверки «есть ли интернет» у телефонов/ПК (Android generate_204, iOS hotspot-detect, Windows ncsi и т.д.).
// Подключается как onNotFound() у каждого HTTP-сервера на порту 80.
// Раньше точка отвечала «204 / Success», но у Android 10+ HTTPS-проверка всё равно не проходит, сеть считалась
// «ограниченной», и браузер уходил на мобильный интернет — страница не открывалась («нет связи»).
// Теперь любая проверка получает РЕДИРЕКТ на http://192.168.4.1/ — это штатный captive-portal: Android показывает
// «Войти в сеть Wi-Fi» и открывает страницу через Wi-Fi, iOS/macOS/Windows открывают окно со страницей сами.
static void wifiCaptiveReply(WebServer& s) {
  const String u = s.uri();
  if (u == "/favicon.ico") { s.send(204); return; }
  String loc = "http://";
  loc += WiFi.localIP().toString();
  loc += "/";
  s.sendHeader("Location", loc, true);
  s.sendHeader("Cache-Control", "no-store");
  s.send(302, "text/plain", "");
}

#endif
