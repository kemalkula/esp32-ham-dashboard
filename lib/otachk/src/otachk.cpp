// =====================================================================
//  otachk.cpp — OTA saf denetimleri. Bkz. otachk.h
// =====================================================================
#include "otachk.h"

uint8_t otaCheckHeader(const uint8_t *b, size_t n, uint16_t chipId) {
    if (!b || n < OTA_HDR_LEN) return OTA_E_SHORT;
    if (b[0] != OTA_MAGIC) return OTA_E_MAGIC;
    if (b[1] < 1 || b[1] > 16) return OTA_E_SEGS;
    uint16_t chip = (uint16_t)(b[12] | (b[13] << 8));
    if (chip != chipId) return OTA_E_CHIP;
    return OTA_OK;
}

uint8_t otaCheckSize(size_t total, size_t partSize) {
    if (!total) return OTA_OK;
    if (total < OTA_MIN_SIZE) return OTA_E_SMALL;
    if (total > partSize) return OTA_E_BIG;
    return OTA_OK;
}

const char *otaErrText(uint8_t e) {
    static const char *T[OTA_E_COUNT] = {
        "Tamam",
        "Dosya çok kısa",
        "Uygulama dosyası değil (ilk bayt 0xE9 olmalı; firmware.bin seçin)",
        "Bozuk uygulama başlığı (segment sayısı)",
        "Başka bir çip için derlenmiş (ESP32-S3 gerekli)",
        "Dosya çok küçük",
        "Dosya OTA bölümüne sığmıyor",
        "Yetki yok (web şifresi gerekli)",
        "Kurulum portalı açıkken güncelleme kapalı",
        "Flash yazma ya da doğrulama hatası",
        "Başka bir güncelleme sürüyor",
    };
    return e < OTA_E_COUNT ? T[e] : "Bilinmeyen hata";
}

uint8_t otaPercent(size_t done, size_t total) {
    if (!total) return 0;
    if (done >= total) return 100;
    return (uint8_t)((unsigned long long)done * 100u / total);
}

bool otaValidDue(uint32_t uptimeMs) { return uptimeMs >= OTA_VALID_AFTER_MS; }
