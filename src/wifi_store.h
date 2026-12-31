// =====================================================================
//  wifi_store.h — Kayıtlı Wi-Fi ağları: NVS ("wifinet" isim alanı) + RAM kopya
//
//  Liste mantığı lib/wifilist'te (saf, test edilir). Burada yalnız kalıcılık,
//  kilit ve son tarama RSSI'leri var. UI, web ve Wi-Fi görevi kullanır.
// =====================================================================
#pragma once
#include "wifilist.h"

extern volatile uint32_t g_wifiListVersion;   // liste veya RSSI değişince artar

void wifiStoreInit();                         // NVS -> RAM (setup'ta, Wi-Fi'den önce)
void wifiStoreGet(WlList &out);               // kilitli kopya (şifreler dahil)
int  wifiStoreCount();                        // kayıtlı ağ sayısı (kopyasız)
// Ekle/güncelle + NVS'e yaz. Geçersizse false.
bool wifiStoreAdd(const char *ssid, const char *pass);
bool wifiStoreHas(const char *ssid);          // kayıtlı mı (şifre kopyalanmaz)
bool wifiStoreFullFor(const char *ssid);      // liste dolu ve bu ağ listede yok: eklenirse eski kayıt silinir
bool wifiStoreRemove(int idx);
bool wifiStoreRemoveSsid(const char *ssid);
// İlk açılış: ESP-IDF'nin kendi NVS'indeki eski STA kaydını (portal/önceki
// sürüm) bir kez listeye taşır. Wi-Fi STA modu başlatıldıktan sonra çağrılır.
void wifiStoreMigrateIdf();
// Son tarama: kayıtlı ağların RSSI'si (RAM; görülmeyen WL_RSSI_NONE)
void wifiStoreSetScan(const WlScan *scan, size_t n);
int  wifiStoreRssiOf(const char *ssid);
