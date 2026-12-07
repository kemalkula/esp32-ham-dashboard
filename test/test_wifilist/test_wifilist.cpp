// =====================================================================
//  lib/wifilist birim testleri (Unity): kayıtlı ağ listesi ve bağlanma sırası
// =====================================================================
#include <unity.h>
#include <string.h>
#include "wifilist.h"

void setUp() {}
void tearDown() {}

static void test_ekle_guncelle_sil() {
    WlList l;
    wlInit(l);
    TEST_ASSERT_EQUAL(0, l.count);
    TEST_ASSERT_EQUAL(0, wlAddOrUpdate(l, "EvModem", "sifre1234"));
    TEST_ASSERT_EQUAL(1, wlAddOrUpdate(l, "Telefon", "hotspot99"));
    TEST_ASSERT_EQUAL(2, l.count);
    uint32_t s0 = l.e[0].seq;
    // Aynı SSID: güncellenir, sayı artmaz, en yeni olur
    TEST_ASSERT_EQUAL(0, wlAddOrUpdate(l, "EvModem", "yenisifre1"));
    TEST_ASSERT_EQUAL(2, l.count);
    TEST_ASSERT_EQUAL_STRING("yenisifre1", l.e[0].pass);
    TEST_ASSERT_TRUE(l.e[0].seq > s0);
    TEST_ASSERT_TRUE(l.e[0].seq > l.e[1].seq);
    TEST_ASSERT_TRUE(wlRemove(l, 0));
    TEST_ASSERT_EQUAL(1, l.count);
    TEST_ASSERT_EQUAL_STRING("Telefon", l.e[0].ssid);
    TEST_ASSERT_FALSE(wlRemove(l, 1));
    TEST_ASSERT_FALSE(wlRemove(l, -1));
    TEST_ASSERT_EQUAL(-1, wlFind(l, "EvModem"));
}

static void test_dolunca_en_eski_cikar() {
    WlList l;
    wlInit(l);
    const char *n[] = {"A1", "A2", "A3", "A4", "A5"};
    for (int i = 0; i < 5; i++) wlAddOrUpdate(l, n[i], "12345678");
    TEST_ASSERT_EQUAL(WL_MAX, l.count);
    wlAddOrUpdate(l, "A1", "87654321");          // A1 yenilendi: artık en eski A2
    int idx = wlAddOrUpdate(l, "A6", "12345678");
    TEST_ASSERT_TRUE(idx >= 0);
    TEST_ASSERT_EQUAL(WL_MAX, l.count);
    TEST_ASSERT_EQUAL(-1, wlFind(l, "A2"));
    TEST_ASSERT_TRUE(wlFind(l, "A1") >= 0);
    TEST_ASSERT_TRUE(wlFind(l, "A6") >= 0);
}

static void test_gecerlilik() {
    TEST_ASSERT_TRUE(wlValid("Ag", ""));                 // açık ağ
    TEST_ASSERT_TRUE(wlValid("Ag", "12345678"));
    TEST_ASSERT_FALSE(wlValid("Ag", "1234567"));         // WPA2 en az 8
    TEST_ASSERT_FALSE(wlValid("", "12345678"));
    TEST_ASSERT_FALSE(wlValid(nullptr, "12345678"));
    TEST_ASSERT_FALSE(wlValid("123456789012345678901234567890123", "12345678"));   // 33 bayt
    char hex[65];
    memset(hex, 'a', 64); hex[64] = 0;
    TEST_ASSERT_TRUE(wlValid("Ag", hex));
    hex[10] = 'z';
    TEST_ASSERT_FALSE(wlValid("Ag", hex));
    WlList l;
    wlInit(l);
    TEST_ASSERT_EQUAL(-1, wlAddOrUpdate(l, "Ag", "kisa"));
    TEST_ASSERT_EQUAL(0, l.count);
}

static void test_plan_rssi_sirasi() {
    WlList l;
    wlInit(l);
    wlAddOrUpdate(l, "EvAgi_2G", "ornek-sifre1");
    wlAddOrUpdate(l, "Telefon", "hotspot99");
    wlAddOrUpdate(l, "Kamp", "kampsifre");
    WlScan sc[] = {{"Komsu", -40}, {"Telefon", -70}, {"EvAgi_2G", -55},
                   {"EvAgi_2G", -80}, {"Kamp", -90}};
    WlCand c[8];
    size_t n = wlPlan(l, "WIFI_ADINIZ", "WIFI_SIFRENIZ", sc, 5, c, 8);
    // config ağı + 3 kayıtlı = 4 aday; Komsu kayıtlı değil
    TEST_ASSERT_EQUAL(4, n);
    TEST_ASSERT_EQUAL_STRING("EvAgi_2G", c[0].ssid);   // -55 (en iyi BSSID)
    TEST_ASSERT_EQUAL(-55, c[0].rssi);
    TEST_ASSERT_EQUAL_STRING("ornek-sifre1", c[0].pass);
    TEST_ASSERT_EQUAL_STRING("Telefon", c[1].ssid);
    TEST_ASSERT_EQUAL_STRING("Kamp", c[2].ssid);
    TEST_ASSERT_EQUAL_STRING("WIFI_ADINIZ", c[3].ssid);         // görülmedi: en sonda
    TEST_ASSERT_EQUAL(WL_RSSI_NONE, c[3].rssi);
    TEST_ASSERT_TRUE(c[3].fromConfig);
}

static void test_plan_gorulmeyenler_yeniden_eskiye() {
    WlList l;
    wlInit(l);
    wlAddOrUpdate(l, "Eski", "12345678");
    wlAddOrUpdate(l, "Yeni", "12345678");
    WlCand c[8];
    size_t n = wlPlan(l, nullptr, nullptr, nullptr, 0, c, 8);    // tarama başarısız
    TEST_ASSERT_EQUAL(2, n);
    TEST_ASSERT_EQUAL_STRING("Yeni", c[0].ssid);
    TEST_ASSERT_EQUAL_STRING("Eski", c[1].ssid);
    // Gizli ağ: biri görüldü, biri görülmedi -> görülen önce
    WlScan sc[] = {{"Eski", -85}};
    n = wlPlan(l, "", "", sc, 1, c, 8);
    TEST_ASSERT_EQUAL(2, n);
    TEST_ASSERT_EQUAL_STRING("Eski", c[0].ssid);
    TEST_ASSERT_EQUAL_STRING("Yeni", c[1].ssid);
}

static void test_plan_config_kayitliyla_ayni() {
    WlList l;
    wlInit(l);
    wlAddOrUpdate(l, "EvModem", "kayitlisifre");
    WlCand c[8];
    WlScan sc[] = {{"EvModem", -60}};
    size_t n = wlPlan(l, "EvModem", "configsifre", sc, 1, c, 8);
    TEST_ASSERT_EQUAL(1, n);                              // tekrar yok
    TEST_ASSERT_EQUAL_STRING("kayitlisifre", c[0].pass);  // kullanıcının girdiği kazanır
    TEST_ASSERT_FALSE(c[0].fromConfig);
    // Liste boş, yalnız config
    wlInit(l);
    n = wlPlan(l, "EvModem", "configsifre", sc, 1, c, 8);
    TEST_ASSERT_EQUAL(1, n);
    TEST_ASSERT_TRUE(c[0].fromConfig);
    // Hiç aday yok -> 0 (portal kararı çağıranda)
    n = wlPlan(l, "", "", sc, 1, c, 8);
    TEST_ASSERT_EQUAL(0, n);
    // maxOut sınırı
    wlAddOrUpdate(l, "B", "12345678");
    wlAddOrUpdate(l, "C", "12345678");
    n = wlPlan(l, nullptr, nullptr, nullptr, 0, c, 1);
    TEST_ASSERT_EQUAL(1, n);
}

static void test_sanitize() {
    WlList l;
    wlInit(l);
    wlAddOrUpdate(l, "A", "12345678");
    wlAddOrUpdate(l, "B", "12345678");
    l.count = 9;                 // bozuk NVS
    l.nextSeq = 0;
    l.e[1].ssid[0] = 0;          // boş kayıt
    TEST_ASSERT_TRUE(wlSanitize(l));
    TEST_ASSERT_EQUAL(1, l.count);
    TEST_ASSERT_EQUAL_STRING("A", l.e[0].ssid);
    TEST_ASSERT_TRUE(l.nextSeq > l.e[0].seq);
    TEST_ASSERT_FALSE(wlSanitize(l));
}

// Web paneli tarama listesi: tekilleştirme, en güçlü RSSI, açık/şifreli, sıra
static void test_tarama_tekillestirme() {
    const char *uzun = "123456789012345678901234567890123";   // 33 bayt: atlanır
    WlScanRaw r[] = {
        {"Ev", -70, false}, {"Kafe", -50, true}, {"", -30, false},      // gizli: atlanır
        {"Ev", -48, false}, {nullptr, -20, true}, {uzun, -10, true},
        {"Misafir", -60, false}, {"Misafir", -80, true},                // bir BSSID açık
        {"Zayif", -95, false}, {"Ev", -90, false},
    };
    WlScanItem o[8];
    size_t n = wlScanMerge(r, sizeof(r) / sizeof(r[0]), o, 8);
    TEST_ASSERT_EQUAL(4, (int)n);
    TEST_ASSERT_EQUAL_STRING("Ev", o[0].ssid);
    TEST_ASSERT_EQUAL(-48, o[0].rssi);
    TEST_ASSERT_FALSE(o[0].open);
    TEST_ASSERT_EQUAL_STRING("Kafe", o[1].ssid);
    TEST_ASSERT_TRUE(o[1].open);
    TEST_ASSERT_EQUAL_STRING("Misafir", o[2].ssid);
    TEST_ASSERT_EQUAL(-60, o[2].rssi);
    TEST_ASSERT_TRUE(o[2].open);
    TEST_ASSERT_EQUAL_STRING("Zayif", o[3].ssid);
    // Sınır: maxOut 2 -> en güçlü iki ağ (girdi sırasından bağımsız)
    n = wlScanMerge(r, sizeof(r) / sizeof(r[0]), o, 2);
    TEST_ASSERT_EQUAL(2, (int)n);
    TEST_ASSERT_EQUAL_STRING("Ev", o[0].ssid);
    TEST_ASSERT_EQUAL_STRING("Kafe", o[1].ssid);
    // Eşit RSSI: SSID alfabetik; aralık dışı RSSI kırpılır
    WlScanRaw e[] = {{"B", -60, false}, {"A", -60, false}, {"C", 5, false}, {"D", -200, false}};
    n = wlScanMerge(e, 4, o, 8);
    TEST_ASSERT_EQUAL(4, (int)n);
    TEST_ASSERT_EQUAL_STRING("C", o[0].ssid);
    TEST_ASSERT_EQUAL(0, o[0].rssi);
    TEST_ASSERT_EQUAL_STRING("A", o[1].ssid);
    TEST_ASSERT_EQUAL_STRING("B", o[2].ssid);
    TEST_ASSERT_EQUAL(-127, o[3].rssi);
    // Boş girdi / geçersiz çıktı
    TEST_ASSERT_EQUAL(0, (int)wlScanMerge(r, 0, o, 8));
    TEST_ASSERT_EQUAL(0, (int)wlScanMerge(nullptr, 3, o, 8));
    TEST_ASSERT_EQUAL(0, (int)wlScanMerge(r, 3, o, 0));
    // 32 bayt SSID sınırda kabul
    WlScanRaw t[] = {{"12345678901234567890123456789012", -40, false}};
    TEST_ASSERT_EQUAL(1, (int)wlScanMerge(t, 1, o, 8));
    TEST_ASSERT_EQUAL(32, (int)strlen(o[0].ssid));
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_tarama_tekillestirme);
    RUN_TEST(test_ekle_guncelle_sil);
    RUN_TEST(test_dolunca_en_eski_cikar);
    RUN_TEST(test_gecerlilik);
    RUN_TEST(test_plan_rssi_sirasi);
    RUN_TEST(test_plan_gorulmeyenler_yeniden_eskiye);
    RUN_TEST(test_plan_config_kayitliyla_ayni);
    RUN_TEST(test_sanitize);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
