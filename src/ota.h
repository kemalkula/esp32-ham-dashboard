// =====================================================================
//  ota.h — Wi-Fi ile yazılım güncelleme (README "Sonraki adımlar" 38)
//
//  Yükleme: web paneli POST /api/ota (multipart, alan "fw"). Web görevi
//  (yığını DAHİLİ RAM'de, xTaskCreatePinnedToCore) Update kütüphanesiyle
//  boştaki OTA bölümüne yazar: PSRAM yığınlı görevden flash yazılmaz.
//  Denetim: web şifresi (şifre boşken 403), kurulum portalında kapalı,
//  boyut + ESP uygulama başlığı (lib/otachk), sonda ESP-IDF doğrulaması.
//
//  Geri dönüş (rollback): Arduino-ESP32 3.3.11 ön derlemesinde
//  CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y. verifyRollbackLater() true
//  döndürülür; yeni sürüm ekran açılıp 60 sn çökmeden çalışınca otaMarkValidIfReady()
//  ile "sağlam" işaretlenir. İşaretlenmeden yeniden başlarsa önyükleyici
//  önceki sürüme döner.
//
//  Ekran: LVGL'e bu modül DOKUNMAZ; arayüz g_otaState/g_otaPct'yi okur.
// =====================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

enum OtaState : uint8_t { OTAS_IDLE = 0, OTAS_RUN, OTAS_DONE, OTAS_FAIL };

extern volatile uint8_t g_otaState;   // OtaState
extern volatile uint8_t g_otaPct;     // 0..100
extern volatile uint8_t g_otaErr;     // lib/otachk OtaErr (OTAS_FAIL'de)

// Yükleme adımları (yalnız web görevinden çağrılır). ok=false -> kalan
// parçalar yok sayılır. totalHint: istek boyu (multipart ek yükü dahil).
bool otaBegin(size_t totalHint);
bool otaWrite(const uint8_t *d, size_t n);
bool otaEnd();                         // true: yeni sürüm açılışa ayarlandı
void otaAbort(uint8_t err);
size_t otaPartSize();                  // boştaki OTA bölümü (bayt), yoksa 0
const char *otaRunningLabel();         // "app0" / "app1"
// "Sağlam" (valid) / "Doğrulama bekliyor" / "Fabrika ya da USB" metni
const char *otaRunningStateText();

// LVGL döngüsünden (dahili yığın): açılıştan 60 sn sonra bir kez "sağlam" işaretle (Wi-Fi şartı yok)
void otaMarkValidIfReady();
