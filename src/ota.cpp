// =====================================================================
//  ota.cpp — Wi-Fi ile yazılım güncelleme. Bkz. ota.h
// =====================================================================
#include "ota.h"
#include "otachk.h"
#include "app_state.h"
#include <Arduino.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

volatile uint8_t g_otaState = OTAS_IDLE;
volatile uint8_t g_otaPct = 0;
volatile uint8_t g_otaErr = OTA_OK;

static uint8_t s_hdr[OTA_HDR_LEN];
static size_t  s_hdrN = 0, s_written = 0, s_total = 0;
static bool    s_begun = false;

// Arduino-ESP32: true -> açılışta otomatik "sağlam" işaretleme YAPILMAZ;
// otaMarkValidIfReady() ekran açıldıktan 60 sn sonra (Wi-Fi'dan bağımsız) işaretler.
extern "C" bool verifyRollbackLater() { return true; }

size_t otaPartSize() {
    const esp_partition_t *p = esp_ota_get_next_update_partition(nullptr);
    return p ? p->size : 0;
}

const char *otaRunningLabel() {
    const esp_partition_t *p = esp_ota_get_running_partition();
    return p ? p->label : "?";
}

const char *otaRunningStateText() {
    const esp_partition_t *p = esp_ota_get_running_partition();
    esp_ota_img_states_t st;
    if (!p || esp_ota_get_state_partition(p, &st) != ESP_OK) return "USB ile yüklenmiş (OTA durumu yok)";
    switch (st) {
    case ESP_OTA_IMG_VALID:          return "Sağlam (doğrulandı)";
    case ESP_OTA_IMG_PENDING_VERIFY: return "Doğrulama bekliyor (yeniden başlarsa önceki sürüme döner)";
    case ESP_OTA_IMG_NEW:            return "Yeni";
    case ESP_OTA_IMG_UNDEFINED:      return "Tanımsız (USB ile yüklenmiş)";
    default:                         return "Geçersiz";
    }
}

void otaAbort(uint8_t err) {
    if (s_begun) Update.abort();
    s_begun = false;
    s_hdrN = 0;
    g_otaErr = err;
    g_otaState = OTAS_FAIL;
    Serial.printf("[OTA] HATA: %s\n", otaErrText(err));
}

bool otaBegin(size_t totalHint) {
    if (g_otaState == OTAS_RUN) return false;
    s_hdrN = s_written = 0;
    s_total = totalHint;
    s_begun = false;
    g_otaErr = OTA_OK;
    g_otaPct = 0;
    size_t part = otaPartSize();
    if (!part) { g_otaState = OTAS_RUN; otaAbort(OTA_E_WRITE); return false; }
    // İstek boyu (multipart ek yükü ~ birkaç yüz bayt) bölümden büyükse baştan ret
    if (totalHint > part + 4096) { g_otaState = OTAS_RUN; otaAbort(OTA_E_BIG); return false; }
    g_otaState = OTAS_RUN;
    Serial.printf("[OTA] basladi: istek %u B, bolum %u B\n", (unsigned)totalHint, (unsigned)part);
    return true;
}

static bool writeRaw(const uint8_t *d, size_t n) {
    if (Update.write((uint8_t *)d, n) != n) {
        Serial.printf("[OTA] Update.write: %s\n", Update.errorString());
        otaAbort(OTA_E_WRITE);
        return false;
    }
    s_written += n;
    g_otaPct = otaPercent(s_written, s_total);
    return true;
}

bool otaWrite(const uint8_t *d, size_t n) {
    if (g_otaState != OTAS_RUN) return false;
    if (!s_begun) {
        // Başlığın ilk 24 baytı toplanmadan flash'a hiçbir şey yazılmaz
        size_t k = OTA_HDR_LEN - s_hdrN;
        if (k > n) k = n;
        memcpy(s_hdr + s_hdrN, d, k);
        s_hdrN += k;
        d += k;
        n -= k;
        if (s_hdrN < OTA_HDR_LEN) return true;
        uint8_t e = otaCheckHeader(s_hdr, s_hdrN, OTA_CHIP_ESP32S3);
        if (e != OTA_OK) { otaAbort(e); return false; }
        if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
            Serial.printf("[OTA] Update.begin: %s\n", Update.errorString());
            otaAbort(OTA_E_WRITE);
            return false;
        }
        s_begun = true;
        if (!writeRaw(s_hdr, s_hdrN)) return false;
    }
    if (!n) return true;
    if (s_written + n > otaPartSize()) { otaAbort(OTA_E_BIG); return false; }
    return writeRaw(d, n);
}

bool otaEnd() {
    if (g_otaState != OTAS_RUN) return false;
    if (!s_begun) { otaAbort(s_hdrN < OTA_HDR_LEN ? OTA_E_SHORT : OTA_E_MAGIC); return false; }
    uint8_t e = otaCheckSize(s_written, otaPartSize());
    if (e != OTA_OK) { otaAbort(e); return false; }
    // end(true): yazılan boyut kabul; ESP-IDF görüntüyü doğrular (sağlama/SHA)
    // ve açılış bölümünü değiştirir
    if (!Update.end(true)) {
        Serial.printf("[OTA] Update.end: %s\n", Update.errorString());
        s_begun = false;
        otaAbort(OTA_E_WRITE);
        return false;
    }
    s_begun = false;
    g_otaPct = 100;
    g_otaState = OTAS_DONE;
    Serial.printf("[OTA] tamam: %u B yazildi, yeniden baslatilacak\n", (unsigned)s_written);
    return true;
}

// LVGL görevinden (loop(), dahili yığın): esp_ota_mark_* flash'a yazar.
// Ekran açık ve arayüz OTA_VALID_AFTER_MS çökmeden döndü -> Wi-Fi'dan bağımsız
// sağlam (modem kapalıyken bir yeniden başlatma sağlam sürümü geri almasın).
void otaMarkValidIfReady() {
    static bool done = false;
    if (done || !otaValidDue(millis())) return;
    done = true;
    const esp_partition_t *p = esp_ota_get_running_partition();
    esp_ota_img_states_t st;
    if (p && esp_ota_get_state_partition(p, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
        esp_err_t r = esp_ota_mark_app_valid_cancel_rollback();
        Serial.printf("[OTA] Yeni surum (%s) saglam isaretlendi: %s\n", p->label, r == ESP_OK ? "tamam" : "HATA");
    }
}
