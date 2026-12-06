// =====================================================================
//  web.h — Web paneli (port 80, http://<IP>/ ve http://telsiz-panosu.local/)
//
//  Arduino-ESP32'nin kendi WebServer'ı ayrı bir FreeRTOS görevinde (çekirdek 0)
//  çalışır. LVGL'e DOKUNMAZ: veriyi mutex'lerle kopyalayarak okur, ayar
//  değiştirince settingsApply() ile sürüm sayacını artırır; arayüz kendini
//  LVGL görevinde tazeler. Portal (WiFiManager, o da port 80) açılmadan önce
//  g_webStopRequest ile durdurulur, portal kapanınca yeniden başlar.
// =====================================================================
#pragma once
void webStart();
