// =====================================================================
//  otachk.h — Wi-Fi ile yazılım güncelleme (OTA, README "Sonraki adımlar"
//             38) için saf denetimler. Arduino'suz; test: test/test_otachk
//
//  ESP uygulama görüntüsü başlığı (esp_image_header_t, 24 bayt):
//    [0] magic 0xE9, [1] segment sayısı, [2] SPI kipi, [3] hız/boyut,
//    [4..7] giriş adresi, [8] wp_pin, [9..11] spi_pin_drv,
//    [12..13] chip_id (küçük uçlu; ESP32-S3 = 0x0009), ...
//  Bu denetim yanlış dosyayı (ör. .elf, .zip, başka çip) daha flash'a
//  yazmadan reddeder; asıl bütünlük denetimi (SHA-256/sağlama) yükleme
//  sonunda ESP-IDF'te (Update.end / esp_ota_end) yapılır.
// =====================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

#define OTA_HDR_LEN        24
#define OTA_MAGIC          0xE9
#define OTA_CHIP_ESP32S3   0x0009
#define OTA_MIN_SIZE       (64u * 1024u)     // bundan küçük uygulama olamaz

enum OtaErr : uint8_t {
    OTA_OK = 0,
    OTA_E_SHORT,      // başlık için yeterli veri yok
    OTA_E_MAGIC,      // ilk bayt 0xE9 değil (uygulama .bin değil)
    OTA_E_SEGS,       // segment sayısı 1..16 dışında
    OTA_E_CHIP,       // başka çip için derlenmiş
    OTA_E_SMALL,      // dosya çok küçük
    OTA_E_BIG,        // OTA bölümüne sığmıyor
    OTA_E_AUTH,       // yetki yok / şifre boş
    OTA_E_PORTAL,     // kurulum portalı (AP) açık
    OTA_E_WRITE,      // flash yazma / doğrulama hatası
    OTA_E_BUSY,       // başka bir güncelleme sürüyor
    OTA_E_COUNT
};

// Başlık denetimi (ilk parça). chipId: beklenen çip (OTA_CHIP_ESP32S3).
uint8_t otaCheckHeader(const uint8_t *b, size_t n, uint16_t chipId);
// Boyut: OTA_MIN_SIZE <= total <= partSize. total 0 = bilinmiyor (kabul).
uint8_t otaCheckSize(size_t total, size_t partSize);
// Kısa Türkçe metin
const char *otaErrText(uint8_t e);
// İlerleme yüzdesi 0..100 (total 0 -> 0); done > total -> 100
uint8_t otaPercent(size_t done, size_t total);

// Yeni sürüm, arayüz döngüsü bu kadar süre çökmeden döndükten sonra Wi-Fi'dan
// BAĞIMSIZ "sağlam" işaretlenir. Wi-Fi şartı olsaydı modem kapalıyken yapılan
// ilk yeniden başlatma çalışan yeni sürümü gereksizce geri alırdı.
#define OTA_VALID_AFTER_MS 60000u
bool otaValidDue(uint32_t uptimeMs);
