// net.h — Ağ görevleri: Wi-Fi/NTP/portal, hamqsl solar verisi, DX cluster
#pragma once

// Üç FreeRTOS görevi başlatır (hepsi çekirdek 0'da; LVGL çekirdek 1'de):
//   wifiTask    : bağlantı, NTP, yeniden bağlanma, WiFiManager kurulum portalı
//   solarTask   : hamqsl.com/solarxml.php -> g_solar (SOLAR_REFRESH_MIN dakikada bir)
//   clusterTask : telnet DX cluster -> spot halkası (spotRingPush, PSRAM)
void netStart();

// "Ağları tara" (web paneli ve cihazda AYARLAR > Wi-Fi). Tarama Wi-Fi görevinde
// yapılır; çağıran görev beklemez. Bağlıyken asenkron (WiFi.scanNetworks(true));
// bağlı değilken süren bağlanma denemesi kesilir, yeni turun taraması kullanılır.
#include <stdint.h>
#include "wifilist.h"
#define WIFI_SCAN_MAX     24     // listede en çok bu kadar tekil SSID
#define WIFI_SCAN_RAW_MAX 40     // ham tarama kaydı (BSSID) sınırı
enum : uint8_t { WSCAN_IDLE = 0, WSCAN_RUNNING = 1, WSCAN_DONE = 2, WSCAN_FAILED = 3 };
// Tarama ister; zaten sürüyorsa false (yeni tarama başlatılmaz).
bool wifiScanRequest();
// Son sonucun kopyası (RSSI'ye göre sıralı, tekil SSID). state: WSCAN_*;
// ageMs: tarama bittiğinden beri geçen süre (hiç bitmediyse 0). Dönen: öğe sayısı.
int  wifiScanGet(WlScanItem *out, int maxOut, uint8_t *state, uint32_t *ageMs);
