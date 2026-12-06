// =====================================================================
//  Bağımsız doğrulama testleri (test-muhendisi): ekran + web + portal'ın
//  ortak kullandığı doğrulayıcılar ve ekran tercihleri. Saf C++, LVGL'siz.
//    pio test -e native -f test_dogrulama_tm
//  "KARAKTERİZASYON" işaretli testler bugünkü davranışı sabitler; davranış
//  bilinçli olarak değişirse testi de güncelleyin.
// =====================================================================
#include <unity.h>
#include <string.h>
#include "trkb.h"
#include "dispset.h"
#include "hamcalc.h"

void setUp() {}
void tearDown() {}

// ---- Çağrı işareti / cluster girişi ----
static void test_cagri_gecerli_ornekler() {
    TEST_ASSERT_TRUE(callValid("TA1KE"));
    TEST_ASSERT_TRUE(callValid("TA1KE/P"));
    TEST_ASSERT_TRUE(callValid("TA1KE/M"));
    TEST_ASSERT_TRUE(callValid("TA1KE/QRP"));
    TEST_ASSERT_TRUE(callValid("DL/TA1KE"));
    TEST_ASSERT_TRUE(callValid("TA1KE-2"));            // cluster girişi SSID'li
    TEST_ASSERT_TRUE(callValid("K1A"));                // en kısa (3)
    TEST_ASSERT_TRUE(callValid("ABCDEFGHIJKLMNO"));    // en uzun (15)
}

static void test_cagri_gecersiz_ornekler() {
    TEST_ASSERT_FALSE(callValid(nullptr));
    TEST_ASSERT_FALSE(callValid(""));
    TEST_ASSERT_FALSE(callValid("K1"));                // 2 karakter
    TEST_ASSERT_FALSE(callValid("ABCDEFGHIJKLMNOP"));  // 16 karakter
    TEST_ASSERT_FALSE(callValid("ta1ke"));             // küçük harf: çağıran büyütmeli
    TEST_ASSERT_FALSE(callValid("TA1 KE"));            // boşluk
    TEST_ASSERT_FALSE(callValid("TA1KE\n"));
    TEST_ASSERT_FALSE(callValid("TA1KE.P"));
    TEST_ASSERT_FALSE(callValid("TA1\xC4\x9E" "E"));   // Ğ
    TEST_ASSERT_FALSE(callValid("TA1\xC4\xB0" "E"));   // İ (Türkçe büyütmede i -> İ)
    TEST_ASSERT_FALSE(callValid("\xC3\x87" "A1KE"));   // Ç
}

// KARAKTERİZASYON: harf/rakam içermeyen dizgiler de geçiyor (zayıf kural)
static void test_cagri_yalniz_isaret_KARAKTERIZASYON() {
    TEST_ASSERT_TRUE(callValid("///"));
    TEST_ASSERT_TRUE(callValid("---"));
    TEST_ASSERT_TRUE(callValid("/TA"));
}

// Türkçe büyütme + doğrulama zinciri: "ta1ke" ekranda/web'de büyütülürse geçer,
// ama içinde 'i' varsa Türkçe büyütme 'İ' üretir ve reddedilir.
static void test_turkce_buyutme_ve_cagri() {
    char b[32];
    trCaseUtf8("ta1ke/p", b, sizeof(b), true);
    TEST_ASSERT_EQUAL_STRING("TA1KE/P", b);
    TEST_ASSERT_TRUE(callValid(b));
    trCaseUtf8("ti1abc", b, sizeof(b), true);
    TEST_ASSERT_EQUAL_STRING("T\xC4\xB0" "1ABC", b);
    TEST_ASSERT_FALSE(callValid(b));
}

// ---- Cluster sunucusu ----
static void test_host() {
    TEST_ASSERT_TRUE(hostValid("dxc.ve7cc.net"));
    TEST_ASSERT_TRUE(hostValid("192.168.1.10"));
    TEST_ASSERT_TRUE(hostValid("abc"));
    char h63[64];
    memset(h63, 'a', 63); h63[63] = 0;
    TEST_ASSERT_TRUE(hostValid(h63));
    char h64[65];
    memset(h64, 'a', 64); h64[64] = 0;
    TEST_ASSERT_FALSE(hostValid(h64));
    TEST_ASSERT_FALSE(hostValid(nullptr));
    TEST_ASSERT_FALSE(hostValid("ab"));
    TEST_ASSERT_FALSE(hostValid(".abc.net"));
    TEST_ASSERT_FALSE(hostValid("-abc.net"));
    TEST_ASSERT_FALSE(hostValid("dx c.net"));
    TEST_ASSERT_FALSE(hostValid("dxc.net:7300"));      // port ayrı alanda
    TEST_ASSERT_FALSE(hostValid("\xC4\x9F" "dx.net")); // ğ
}

// KARAKTERİZASYON: sondaki nokta/tire ve ardışık nokta kabul ediliyor
static void test_host_gevsek_KARAKTERIZASYON() {
    TEST_ASSERT_TRUE(hostValid("abc."));
    TEST_ASSERT_TRUE(hostValid("a..b"));
    TEST_ASSERT_TRUE(hostValid("abc-"));
}

// ---- Lokatör ----
static void test_lokator() {
    TEST_ASSERT_TRUE(locValid("KN41"));
    TEST_ASSERT_TRUE(locValid("KN41GX"));
    TEST_ASSERT_TRUE(locValid("kn41gx"));              // küçük harf kabul (çağıran büyütür)
    TEST_ASSERT_TRUE(locValid("AA00AA"));
    TEST_ASSERT_TRUE(locValid("RR99XX"));
    TEST_ASSERT_FALSE(locValid("KN4"));
    TEST_ASSERT_FALSE(locValid("KN41G"));
    TEST_ASSERT_FALSE(locValid("KN41GXX"));
    TEST_ASSERT_FALSE(locValid("KN41GXAA"));           // 8 karakterlik lokatör desteklenmiyor
    TEST_ASSERT_FALSE(locValid("SN41"));               // alan harfi A-R
    TEST_ASSERT_FALSE(locValid("KN41YA"));             // alt kare A-X
    TEST_ASSERT_FALSE(locValid("KNA1"));
    TEST_ASSERT_FALSE(locValid(nullptr));
}

// ---- ASCII şifre ----
static void test_ascii_sifre() {
    TEST_ASSERT_TRUE(asciiPrintable("abc 123!~"));
    TEST_ASSERT_TRUE(asciiPrintable(""));
    TEST_ASSERT_FALSE(asciiPrintable("\xC5\x9Fifre"));  // şifre
    TEST_ASSERT_FALSE(asciiPrintable("a\tb"));
    TEST_ASSERT_FALSE(asciiPrintable("a\x7F"));
    TEST_ASSERT_FALSE(asciiPrintable(nullptr));
}

// ---- Türkçe büyük/küçük harf: kırpma çok baytlı karakteri bölmemeli ----
static void test_trcase_kirpma() {
    char b[3];
    size_t n = trCaseUtf8("\xC4\x9F" "a", b, sizeof(b), true);   // "ğa" -> "Ğ" sığar, 'A' sığmaz
    TEST_ASSERT_EQUAL_UINT32(2, (uint32_t)n);
    TEST_ASSERT_EQUAL_STRING("\xC4\x9E", b);
    char c[2];
    n = trCaseUtf8("\xC4\x9F", c, sizeof(c), true);              // 1 bayt yer: hiç yazılmaz
    TEST_ASSERT_EQUAL_UINT32(0, (uint32_t)n);
    TEST_ASSERT_EQUAL_STRING("", c);
    char d[16];
    trCaseUtf8("\xFF" "ab\xC4", d, sizeof(d), true);              // bozuk baytlar korunur, taşma yok
    TEST_ASSERT_EQUAL_STRING("\xFF" "AB\xC4", d);
    trCaseUtf8("ISPARTA ILIK", d, sizeof(d), false);
    TEST_ASSERT_EQUAL_STRING("\xC4\xB1sparta \xC4\xB1l\xC4\xB1k", d);   // I -> ı (Türkçe kural)
}

// ---- Parlaklık örtüsü ----
static void test_parlaklik_sinirlari() {
    TEST_ASSERT_EQUAL_UINT8(DIM_MIN_PCT, dimClampPct(-5));
    TEST_ASSERT_EQUAL_UINT8(DIM_MIN_PCT, dimClampPct(0));      // web: bright=abc -> toInt 0
    TEST_ASSERT_EQUAL_UINT8(DIM_MIN_PCT, dimClampPct(29));
    TEST_ASSERT_EQUAL_UINT8(30, dimClampPct(30));
    TEST_ASSERT_EQUAL_UINT8(100, dimClampPct(100));
    TEST_ASSERT_EQUAL_UINT8(100, dimClampPct(101));
    TEST_ASSERT_EQUAL_UINT8(100, dimClampPct(255));            // NVS bozuk bayt
    TEST_ASSERT_EQUAL_UINT8(0, dimOverlayOpa(100));            // %100: örtü gizli
    TEST_ASSERT_EQUAL_UINT8(179, dimOverlayOpa(30));           // %70 siyah
    TEST_ASSERT_EQUAL_UINT8(179, dimOverlayOpa(0));            // alt sınır kırpılır
    int prev = 256;
    for (int p = DIM_MIN_PCT; p <= DIM_MAX_PCT; p++) {         // tekdüze azalan
        int o = dimOverlayOpa(p);
        TEST_ASSERT_TRUE(o <= prev);
        prev = o;
    }
}

// ---- SAAT görünümü ----
static void test_saat_gorunumu_gecisleri() {
    TEST_ASSERT_EQUAL_UINT8(CLK_BOTH, clkViewSanitize(0));
    TEST_ASSERT_EQUAL_UINT8(CLK_UTC, clkViewSanitize(1));
    TEST_ASSERT_EQUAL_UINT8(CLK_LOCAL, clkViewSanitize(2));
    TEST_ASSERT_EQUAL_UINT8(CLK_BOTH, clkViewSanitize(3));
    TEST_ASSERT_EQUAL_UINT8(CLK_BOTH, clkViewSanitize(255));   // eski/bozuk NVS
    TEST_ASSERT_EQUAL_UINT8(CLK_BOTH, clkViewSanitize(-1));
    TEST_ASSERT_EQUAL_UINT8(CLK_UTC, clkViewOnTap(CLK_BOTH, CLK_UTC));
    TEST_ASSERT_EQUAL_UINT8(CLK_LOCAL, clkViewOnTap(CLK_BOTH, CLK_LOCAL));
    TEST_ASSERT_EQUAL_UINT8(CLK_BOTH, clkViewOnTap(CLK_UTC, CLK_BOTH));
    TEST_ASSERT_EQUAL_UINT8(CLK_BOTH, clkViewOnTap(CLK_LOCAL, CLK_UTC));
    TEST_ASSERT_EQUAL_UINT8(CLK_BOTH, clkViewOnTap(CLK_BOTH, CLK_BOTH));
    TEST_ASSERT_EQUAL_UINT8(CLK_BOTH, clkViewOnTap(CLK_BOTH, 9));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_cagri_gecerli_ornekler);
    RUN_TEST(test_cagri_gecersiz_ornekler);
    RUN_TEST(test_cagri_yalniz_isaret_KARAKTERIZASYON);
    RUN_TEST(test_turkce_buyutme_ve_cagri);
    RUN_TEST(test_host);
    RUN_TEST(test_host_gevsek_KARAKTERIZASYON);
    RUN_TEST(test_lokator);
    RUN_TEST(test_ascii_sifre);
    RUN_TEST(test_trcase_kirpma);
    RUN_TEST(test_parlaklik_sinirlari);
    RUN_TEST(test_saat_gorunumu_gecisleri);
    return UNITY_END();
}
