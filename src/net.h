// net.h — Ağ görevleri: Wi-Fi/NTP/portal, hamqsl solar verisi, DX cluster
#pragma once

// Üç FreeRTOS görevi başlatır (hepsi çekirdek 0'da; LVGL çekirdek 1'de):
//   wifiTask    : bağlantı, NTP, yeniden bağlanma, WiFiManager kurulum portalı
//   solarTask   : hamqsl.com/solarxml.php -> g_solar (SOLAR_REFRESH_MIN dakikada bir)
//   clusterTask : telnet DX cluster -> spot halkası (spotRingPush, PSRAM)
void netStart();
