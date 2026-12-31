// =====================================================================
//  lib/wifilist birim testleri (Unity): kayıtlı ağ listesi ve bağlanma sırası
// =====================================================================
#include <unity.h>
#include <string.h>
#include <stdio.h>
#include <stddef.h>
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
    TEST_ASSERT_EQUAL(10, WL_MAX);                       // 2026-12-07: 5 -> 10
    char n[8];
    for (int i = 0; i < WL_MAX; i++) {                   // A1..A10
        snprintf(n, sizeof(n), "A%d", i + 1);
        TEST_ASSERT_TRUE(wlAddOrUpdate(l, n, "12345678") >= 0);
        TEST_ASSERT_EQUAL(i + 1, l.count);               // 10'a kadar hiçbiri çıkmaz
    }
    TEST_ASSERT_EQUAL(WL_MAX, l.count);
    TEST_ASSERT_TRUE(wlFind(l, "A1") >= 0);
    wlAddOrUpdate(l, "A1", "87654321");          // A1 yenilendi: artık en eski A2
    int idx = wlAddOrUpdate(l, "A11", "12345678");
    TEST_ASSERT_TRUE(idx >= 0);
    TEST_ASSERT_EQUAL(WL_MAX, l.count);
    TEST_ASSERT_EQUAL(-1, wlFind(l, "A2"));
    TEST_ASSERT_TRUE(wlFind(l, "A1") >= 0);
    TEST_ASSERT_TRUE(wlFind(l, "A11") >= 0);
    TEST_ASSERT_TRUE(wlFind(l, "A10") >= 0);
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
    l.count = 99;                // bozuk NVS (WL_MAX üstü)
    l.nextSeq = 0;
    l.e[1].ssid[0] = 0;          // boş kayıt
    TEST_ASSERT_TRUE(wlSanitize(l));
    TEST_ASSERT_EQUAL(1, l.count);
    TEST_ASSERT_EQUAL_STRING("A", l.e[0].ssid);
    TEST_ASSERT_TRUE(l.nextSeq > l.e[0].seq);
    TEST_ASSERT_FALSE(wlSanitize(l));
}


// 2026-12-07: NVS geçişi. Eski 5'lik blob (WlListV1) yeni 10'luk listeye birebir taşınır;
// yanlış boyut reddedilir; bozuk alanlar düzeltilir. Bellek düzeni eski WlList ile aynı olmalı.
static void test_v1_gecis() {
    // Eski yapı = eski WlList (aynı alan sırası): ilk iki alanın ofsetleri yeni yapıyla aynı
    TEST_ASSERT_EQUAL(offsetof(WlList, e), offsetof(WlListV1, e));
    TEST_ASSERT_EQUAL(offsetof(WlList, nextSeq), offsetof(WlListV1, nextSeq));
    TEST_ASSERT_EQUAL(sizeof(WlListV1) + 5 * sizeof(WlEntry), sizeof(WlList));
    WlListV1 v;
    memset(&v, 0, sizeof(v));
    const char *ad[] = {"Ev", "Is", "Telefon", "Kamp", "Kafe"};
    for (int i = 0; i < 5; i++) {
        strcpy(v.e[i].ssid, ad[i]);
        snprintf(v.e[i].pass, sizeof(v.e[i].pass), "sifre-%d-xyz", i);
        v.e[i].seq = 10 + i;
    }
    v.e[2].pass[0] = 0;                                   // açık ağ
    v.count = 5;
    v.nextSeq = 15;
    WlList l;
    TEST_ASSERT_TRUE(wlFromV1(&v, sizeof(v), l));
    TEST_ASSERT_EQUAL(5, l.count);
    TEST_ASSERT_EQUAL(15, (int)l.nextSeq);
    for (int i = 0; i < 5; i++) {
        TEST_ASSERT_EQUAL_STRING(v.e[i].ssid, l.e[i].ssid);
        TEST_ASSERT_EQUAL_STRING(v.e[i].pass, l.e[i].pass);
        TEST_ASSERT_EQUAL(v.e[i].seq, l.e[i].seq);
    }
    for (int i = 5; i < WL_MAX; i++) TEST_ASSERT_EQUAL(0, l.e[i].ssid[0]);
    // Taşınan listeye 5 ağ daha eklenir, hiçbiri eskileri çıkarmaz; 11. en eskiyi (Ev) çıkarır
    char n[8];
    for (int i = 0; i < 5; i++) { snprintf(n, sizeof(n), "Y%d", i); wlAddOrUpdate(l, n, "12345678"); }
    TEST_ASSERT_EQUAL(10, l.count);
    TEST_ASSERT_TRUE(wlFind(l, "Ev") >= 0);
    wlAddOrUpdate(l, "Y5", "12345678");
    TEST_ASSERT_EQUAL(-1, wlFind(l, "Ev"));
    TEST_ASSERT_TRUE(wlFind(l, "Is") >= 0);
    // Yanlış boyut (yeni biçim ya da bozuk kayıt) / null: reddedilir, liste boş
    TEST_ASSERT_FALSE(wlFromV1(&v, sizeof(v) - 1, l));
    TEST_ASSERT_EQUAL(0, l.count);
    TEST_ASSERT_FALSE(wlFromV1(&l, sizeof(WlList), l));
    TEST_ASSERT_FALSE(wlFromV1(nullptr, sizeof(v), l));
    // Bozuk eski kayıt: count taşkın, sonlandırıcısız SSID, boş kayıt, eski nextSeq
    v.count = 200;
    memset(v.e[1].ssid, 'Q', sizeof(v.e[1].ssid));
    v.e[3].ssid[0] = 0;
    v.nextSeq = 3;
    TEST_ASSERT_TRUE(wlFromV1(&v, sizeof(v), l));
    TEST_ASSERT_EQUAL(4, l.count);                       // 5'e kırpıldı, boş kayıt atıldı
    TEST_ASSERT_EQUAL(WL_SSID_MAX, (int)strlen(l.e[1].ssid));
    TEST_ASSERT_TRUE(l.nextSeq > 14);
}

// 10 kayıtlı ağ + config ağı: en güçlü sinyal önce, görülmeyenler yeniden eskiye, hepsi aday
static void test_plan_on_ag() {
    WlList l;
    wlInit(l);
    char n[8];
    for (int i = 0; i < WL_MAX; i++) { snprintf(n, sizeof(n), "N%d", i); wlAddOrUpdate(l, n, "12345678"); }
    // N9 en güçlü, N0 ikinci; N3 iki BSSID (en iyisi sayılır); diğerleri görülmedi
    WlScan sc[] = {{"N0", -60}, {"N3", -85}, {"N9", -45}, {"N3", -70}, {"Yabanci", -30}};
    WlCand c[WL_MAX + 1];
    size_t k = wlPlan(l, "CFG", "cfgsifre1", sc, 5, c, WL_MAX + 1);
    TEST_ASSERT_EQUAL(WL_MAX + 1, (int)k);
    TEST_ASSERT_EQUAL_STRING("N9", c[0].ssid);
    TEST_ASSERT_EQUAL_STRING("N0", c[1].ssid);
    TEST_ASSERT_EQUAL_STRING("N3", c[2].ssid);
    TEST_ASSERT_EQUAL(-70, c[2].rssi);
    TEST_ASSERT_EQUAL_STRING("N8", c[3].ssid);           // görülmeyenler: yeniden eskiye
    TEST_ASSERT_EQUAL_STRING("N1", c[9].ssid);
    TEST_ASSERT_EQUAL_STRING("CFG", c[10].ssid);         // config görülmedi: en sonda
    TEST_ASSERT_TRUE(c[10].fromConfig);
}

// Ekran başlığı metni WL_MAX ile tutarlı
static void test_wl_max_metni() {
    char b[8];
    snprintf(b, sizeof(b), "%d", WL_MAX);
    TEST_ASSERT_EQUAL_STRING(b, WL_MAX_STR);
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

// Ekranda gösterilen ad: fontta olmayan karakter ve bozuk UTF-8 -> '?'
static void test_gosterilen_ad() {
    char o[WL_SSID_MAX + 1];
    wlDisplayName("Ev Modemi-5G", o, sizeof(o));
    TEST_ASSERT_EQUAL_STRING("Ev Modemi-5G", o);
    wlDisplayName("ÇĞİÖŞÜçğıöşü", o, sizeof(o));                  // 24 bayt, hepsi fontta
    TEST_ASSERT_EQUAL_STRING("ÇĞİÖŞÜçğıöşü", o);
    wlDisplayName("a\xF0\x9F\x98\x80" "b\xE2\x82\xAC\xC3\xA9", o, sizeof(o));   // emoji, euro, é
    TEST_ASSERT_EQUAL_STRING("a?b??", o);
    wlDisplayName("x\xFF\xC3", o, sizeof(o));                    // bozuk bayt, yarım dizi
    TEST_ASSERT_EQUAL_STRING("x??", o);
    wlDisplayName("\xE2\x82" "A", o, sizeof(o));                 // kesik 3 baytlık dizi, sonra harf
    TEST_ASSERT_EQUAL_STRING("??A", o);
    wlDisplayName("a\tb\x7F", o, sizeof(o));                     // denetim karakterleri
    TEST_ASSERT_EQUAL_STRING("a?b?", o);
    char k[4];
    wlDisplayName("abç", k, sizeof(k));                          // sığmayan harf yarım yazılmaz
    TEST_ASSERT_EQUAL_STRING("ab", k);
    wlDisplayName(nullptr, o, sizeof(o));
    TEST_ASSERT_EQUAL_STRING("", o);
    wlDisplayName("abc", o, 0);                                  // yazmaz, çökmez
}

static void test_liste_dolu_uyarisi() {
    WlList l;
    wlInit(l);
    char s[8];
    for (int i = 0; i < WL_MAX; i++) {
        snprintf(s, sizeof(s), "Ag%d", i);
        TEST_ASSERT_FALSE(wlWouldEvict(l, s));
        wlAddOrUpdate(l, s, "sifre1234");
    }
    TEST_ASSERT_TRUE(wlWouldEvict(l, "Yeni"));
    TEST_ASSERT_FALSE(wlWouldEvict(l, "Ag3"));                   // kayıtlı ağın şifresi güncellenebilir
    wlRemove(l, 0);
    TEST_ASSERT_FALSE(wlWouldEvict(l, "Yeni"));
}

// Özgün baytlar (emoji) kayıtta ve taramada değişmez
static void test_ozgun_ssid_korunur() {
    const char *ad = "Ev\xF0\x9F\x8F\xA0";
    WlScanRaw r[] = {{ad, -40, false}};
    WlScanItem o[1];
    TEST_ASSERT_EQUAL(1, (int)wlScanMerge(r, 1, o, 1));
    TEST_ASSERT_EQUAL_STRING(ad, o[0].ssid);
    WlList l;
    wlInit(l);
    TEST_ASSERT_EQUAL(0, wlAddOrUpdate(l, o[0].ssid, "sifre1234"));
    TEST_ASSERT_EQUAL_STRING(ad, l.e[0].ssid);
}

static void test_sinyal_duzeyi() {
    TEST_ASSERT_EQUAL(3, wlSignalLevel(-60));
    TEST_ASSERT_EQUAL(2, wlSignalLevel(-61));
    TEST_ASSERT_EQUAL(2, wlSignalLevel(-75));
    TEST_ASSERT_EQUAL(1, wlSignalLevel(-76));
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_tarama_tekillestirme);
    RUN_TEST(test_gosterilen_ad);
    RUN_TEST(test_liste_dolu_uyarisi);
    RUN_TEST(test_ozgun_ssid_korunur);
    RUN_TEST(test_sinyal_duzeyi);
    RUN_TEST(test_ekle_guncelle_sil);
    RUN_TEST(test_dolunca_en_eski_cikar);
    RUN_TEST(test_gecerlilik);
    RUN_TEST(test_plan_rssi_sirasi);
    RUN_TEST(test_plan_gorulmeyenler_yeniden_eskiye);
    RUN_TEST(test_plan_config_kayitliyla_ayni);
    RUN_TEST(test_sanitize);
    RUN_TEST(test_v1_gecis);
    RUN_TEST(test_plan_on_ag);
    RUN_TEST(test_wl_max_metni);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
