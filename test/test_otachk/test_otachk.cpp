// =====================================================================
//  lib/otachk birim testleri (madde 38, 2026-12-11)
//    - ESP uygulama başlığı: magic 0xE9, segment sayısı, çip kimliği
//    - boyut sınırları, ilerleme yüzdesi, hata metinleri
// =====================================================================
#include <unity.h>
#include <string.h>
#include "otachk.h"

void setUp() {}
void tearDown() {}

static void mkHdr(uint8_t *b, uint8_t segs, uint16_t chip) {
    memset(b, 0, OTA_HDR_LEN);
    b[0] = OTA_MAGIC;
    b[1] = segs;
    b[12] = (uint8_t)(chip & 0xFF);
    b[13] = (uint8_t)(chip >> 8);
}

static void test_baslik() {
    uint8_t b[64];
    mkHdr(b, 6, OTA_CHIP_ESP32S3);
    TEST_ASSERT_EQUAL(OTA_OK, otaCheckHeader(b, sizeof(b), OTA_CHIP_ESP32S3));
    TEST_ASSERT_EQUAL(OTA_OK, otaCheckHeader(b, OTA_HDR_LEN, OTA_CHIP_ESP32S3));
    TEST_ASSERT_EQUAL(OTA_E_SHORT, otaCheckHeader(b, OTA_HDR_LEN - 1, OTA_CHIP_ESP32S3));
    TEST_ASSERT_EQUAL(OTA_E_SHORT, otaCheckHeader(nullptr, 64, OTA_CHIP_ESP32S3));
    b[0] = 0x7F;                                     // ".elf" (7F 45 4C 46)
    TEST_ASSERT_EQUAL(OTA_E_MAGIC, otaCheckHeader(b, sizeof(b), OTA_CHIP_ESP32S3));
    b[0] = 'P';                                      // ".zip"
    TEST_ASSERT_EQUAL(OTA_E_MAGIC, otaCheckHeader(b, sizeof(b), OTA_CHIP_ESP32S3));
    mkHdr(b, 0, OTA_CHIP_ESP32S3);
    TEST_ASSERT_EQUAL(OTA_E_SEGS, otaCheckHeader(b, sizeof(b), OTA_CHIP_ESP32S3));
    mkHdr(b, 17, OTA_CHIP_ESP32S3);
    TEST_ASSERT_EQUAL(OTA_E_SEGS, otaCheckHeader(b, sizeof(b), OTA_CHIP_ESP32S3));
    mkHdr(b, 16, OTA_CHIP_ESP32S3);
    TEST_ASSERT_EQUAL(OTA_OK, otaCheckHeader(b, sizeof(b), OTA_CHIP_ESP32S3));
    mkHdr(b, 5, 0x0000);                             // klasik ESP32
    TEST_ASSERT_EQUAL(OTA_E_CHIP, otaCheckHeader(b, sizeof(b), OTA_CHIP_ESP32S3));
    mkHdr(b, 5, 0x0005);                             // ESP32-C3
    TEST_ASSERT_EQUAL(OTA_E_CHIP, otaCheckHeader(b, sizeof(b), OTA_CHIP_ESP32S3));
}

static void test_boyut() {
    const size_t part = 0x640000;                    // default_16MB.csv: 6.25 MB
    TEST_ASSERT_EQUAL(OTA_OK, otaCheckSize(0, part));          // bilinmiyor
    TEST_ASSERT_EQUAL(OTA_OK, otaCheckSize(1923203, part));
    TEST_ASSERT_EQUAL(OTA_OK, otaCheckSize(part, part));
    TEST_ASSERT_EQUAL(OTA_E_BIG, otaCheckSize(part + 1, part));
    TEST_ASSERT_EQUAL(OTA_E_SMALL, otaCheckSize(1000, part));
    TEST_ASSERT_EQUAL(OTA_OK, otaCheckSize(OTA_MIN_SIZE, part));
}

static void test_yuzde_ve_metin() {
    TEST_ASSERT_EQUAL(0, otaPercent(10, 0));
    TEST_ASSERT_EQUAL(0, otaPercent(0, 100));
    TEST_ASSERT_EQUAL(50, otaPercent(50, 100));
    TEST_ASSERT_EQUAL(99, otaPercent(1999999, 2000000));
    TEST_ASSERT_EQUAL(100, otaPercent(2000000, 2000000));
    TEST_ASSERT_EQUAL(100, otaPercent(3000000, 2000000));
    TEST_ASSERT_EQUAL(33, otaPercent((size_t)0xFFFFFFFFu / 3, (size_t)0xFFFFFFFFu));   // taşma yok
    for (int e = 0; e < OTA_E_COUNT; e++) TEST_ASSERT_TRUE(strlen(otaErrText((uint8_t)e)) > 0);
    TEST_ASSERT_EQUAL_STRING("Bilinmeyen hata", otaErrText(OTA_E_COUNT));
    TEST_ASSERT_NOT_NULL(strstr(otaErrText(OTA_E_MAGIC), "0xE9"));
}

// Yeni sürüm, ekran açıldıktan sonra 60 sn çökmeden çalışınca Wi-Fi'dan
// bağımsız "sağlam" işaretlenir (modem kapalıyken eski sürüme dönmesin).
static void test_saglam_isaretleme_zamani() {
    TEST_ASSERT_FALSE(otaValidDue(0));
    TEST_ASSERT_FALSE(otaValidDue(OTA_VALID_AFTER_MS - 1));
    TEST_ASSERT_TRUE(otaValidDue(OTA_VALID_AFTER_MS));
    TEST_ASSERT_TRUE(otaValidDue(OTA_VALID_AFTER_MS + 3600000u));
    TEST_ASSERT_EQUAL_UINT32(60000u, OTA_VALID_AFTER_MS);
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_baslik);
    RUN_TEST(test_boyut);
    RUN_TEST(test_yuzde_ve_metin);
    RUN_TEST(test_saglam_isaretleme_zamani);
    return UNITY_END();
}
