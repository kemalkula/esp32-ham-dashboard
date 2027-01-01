// =====================================================================
//  lib/trkb + lib/dispset birim testleri (Unity):
//   - Türkçe Q klavye haritaları (yapı, i/İ ı/I eşlemesi)
//   - Türkçe büyük/küçük harf dönüşümü (UTF-8)
//   - çağrı işareti / sunucu / ASCII doğrulaması (Türkçe harf reddi)
//   - yazılım parlaklığı ve SAAT görünümü kararları
// =====================================================================
#include <unity.h>
#include <string.h>
#include "trkb.h"
#include "dispset.h"

void setUp() {}
void tearDown() {}

// ---- Klavye haritası ----
static void test_harita_yapisi() {
    TEST_ASSERT_EQUAL_INT(TRKB_BTN_COUNT, trkbBtnCount(trkbMapLower));
    TEST_ASSERT_EQUAL_INT(TRKB_BTN_COUNT, trkbBtnCount(trkbMapUpper));
    TEST_ASSERT_EQUAL_INT(4, trkbRowCount(trkbMapLower));
    TEST_ASSERT_EQUAL_INT(4, trkbRowCount(trkbMapUpper));
    TEST_ASSERT_EQUAL_STRING("", trkbMapLower[TRKB_MAP_LEN - 1]);   // sonlandırıcı yerinde
    TEST_ASSERT_EQUAL_STRING("", trkbMapUpper[TRKB_MAP_LEN - 1]);
    // Satır ayraçları iki haritada aynı yerde (ctrl haritası ikisinde de aynı)
    for (int i = 0; i < TRKB_MAP_LEN; i++)
        TEST_ASSERT_EQUAL_INT(strcmp(trkbMapLower[i], "\n") == 0, strcmp(trkbMapUpper[i], "\n") == 0);
}

static void test_harita_mod_tuslari() {
    // LVGL lv_keyboard_def_event_cb: "ABC" büyük harfe, "abc" küçük harfe, "1#" sembole geçirir
    TEST_ASSERT_EQUAL_STRING("1#", trkbMapLower[0]);
    TEST_ASSERT_EQUAL_STRING("1#", trkbMapUpper[0]);
    bool lowHasABC = false, upHasabc = false;
    for (int i = 0; trkbMapLower[i][0]; i++) if (!strcmp(trkbMapLower[i], "ABC")) lowHasABC = true;
    for (int i = 0; trkbMapUpper[i][0]; i++) if (!strcmp(trkbMapUpper[i], "abc")) upHasabc = true;
    TEST_ASSERT_TRUE(lowHasABC);
    TEST_ASSERT_TRUE(upHasabc);
    TEST_ASSERT_TRUE(trkbIsCtrlKey(TRKB_SYM_OK));
    TEST_ASSERT_FALSE(trkbIsCtrlKey("a"));
    TEST_ASSERT_FALSE(trkbIsCtrlKey(" "));
}

static void test_harita_buyuk_kucuk_eslesir() {
    // Her harf tuşunun büyük harf haritasındaki karşılığı Türkçe kurala uymalı
    int letters = 0;
    for (int i = 0; i < TRKB_MAP_LEN - 1; i++) {
        const char *lo = trkbMapLower[i], *up = trkbMapUpper[i];
        if (!strcmp(lo, "\n") || trkbIsCtrlKey(lo)) continue;
        char b[8];
        trCaseUtf8(lo, b, sizeof(b), true);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(up, b, lo);
        trCaseUtf8(up, b, sizeof(b), false);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(lo, b, up);
        letters++;
    }
    TEST_ASSERT_TRUE(letters >= 29 + 4);   // 29 harf + _ - . , @ boşluk vb.
}

static void test_harita_turkce_harfler_var() {
    static const char *const lo[] = {"ç", "ğ", "ı", "i", "ö", "ş", "ü"};
    static const char *const up[] = {"Ç", "Ğ", "I", "İ", "Ö", "Ş", "Ü"};
    for (int k = 0; k < 7; k++) {
        int a = -1, b = -1;
        for (int i = 0; trkbMapLower[i][0]; i++) if (!strcmp(trkbMapLower[i], lo[k])) a = i;
        for (int i = 0; trkbMapUpper[i][0]; i++) if (!strcmp(trkbMapUpper[i], up[k])) b = i;
        TEST_ASSERT_TRUE_MESSAGE(a >= 0, lo[k]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(a, b, up[k]);          // aynı tuşta
    }
    // Türkçe Q: ı birinci satırda (u ile o arasında), i ikinci satırda (ş'den sonra)
    TEST_ASSERT_EQUAL_STRING("ı", trkbMapLower[8]);
    TEST_ASSERT_EQUAL_STRING("I", trkbMapUpper[8]);
    TEST_ASSERT_EQUAL_STRING("i", trkbMapLower[26]);
    TEST_ASSERT_EQUAL_STRING("İ", trkbMapUpper[26]);
}

// ---- Büyük/küçük harf ----
static void test_kod_noktasi() {
    TEST_ASSERT_EQUAL_UINT32(0x130, trUpperCp('i'));
    TEST_ASSERT_EQUAL_UINT32('I', trUpperCp(0x131));
    TEST_ASSERT_EQUAL_UINT32('i', trLowerCp(0x130));
    TEST_ASSERT_EQUAL_UINT32(0x131, trLowerCp('I'));
    TEST_ASSERT_EQUAL_UINT32('A', trUpperCp('a'));
    TEST_ASSERT_EQUAL_UINT32('z', trLowerCp('Z'));
    TEST_ASSERT_EQUAL_UINT32('5', trUpperCp('5'));
    TEST_ASSERT_EQUAL_UINT32(0x11E, trUpperCp(0x11F));
    TEST_ASSERT_EQUAL_UINT32(0xFC, trLowerCp(0xDC));
}

static void test_utf8_donusum() {
    char b[64];
    trCaseUtf8("ığdır işçi şoför", b, sizeof(b), true);
    TEST_ASSERT_EQUAL_STRING("IĞDIR İŞÇİ ŞOFÖR", b);
    trCaseUtf8("IĞDIR İŞÇİ ŞOFÖR", b, sizeof(b), false);
    TEST_ASSERT_EQUAL_STRING("ığdır işçi şoför", b);
    trCaseUtf8("ta1abc/p", b, sizeof(b), true);
    TEST_ASSERT_EQUAL_STRING("TA1ABC/P", b);
    // Sığmayan karakter bölünmez: "aİ" büyük = "Aİ" (1 + 2 bayt); 3 baytlık tampon -> "A"
    char s[3];
    TEST_ASSERT_EQUAL_UINT32(1, trCaseUtf8("ai", s, sizeof(s), true));
    TEST_ASSERT_EQUAL_STRING("A", s);
    // Bozuk bayt olduğu gibi
    trCaseUtf8("a\xFF" "b", b, sizeof(b), true);
    TEST_ASSERT_EQUAL_STRING("A\xFF" "B", b);
    TEST_ASSERT_EQUAL_UINT32(0, trCaseUtf8(nullptr, b, sizeof(b), true));
    TEST_ASSERT_EQUAL_STRING("", b);
}

// ---- Doğrulama: Türkçe harf çağrı/lokatör/sunucuya giremez ----
static void test_cagri_dogrulama() {
    TEST_ASSERT_TRUE(callValid("TA1ABC"));
    TEST_ASSERT_TRUE(callValid("TA1ABC/P"));
    TEST_ASSERT_TRUE(callValid("YM1KTC-2"));
    TEST_ASSERT_FALSE(callValid("TA"));                   // < 3
    TEST_ASSERT_FALSE(callValid("TA1ABCDEFGHIJKLM"));     // 16
    TEST_ASSERT_FALSE(callValid("ta1abc"));               // büyük harfe çevrilmemiş
    TEST_ASSERT_FALSE(callValid("TA1ÇAĞ"));               // Türkçe harf
    TEST_ASSERT_FALSE(callValid("TA1İ"));
    TEST_ASSERT_FALSE(callValid("TA1 AB"));
    TEST_ASSERT_FALSE(callValid(nullptr));
    // Ekran akışı: toupper bayt bayt Türkçe harfi değiştirmez -> yine reddedilir
    char b[16];
    trCaseUtf8("ta1ığ", b, sizeof(b), true);
    TEST_ASSERT_FALSE(callValid(b));
}

static void test_sunucu_ascii() {
    TEST_ASSERT_TRUE(hostValid("dxc.ve7cc.net"));
    TEST_ASSERT_TRUE(hostValid("192.168.1.10"));
    TEST_ASSERT_FALSE(hostValid("dx.şirket.com"));
    TEST_ASSERT_FALSE(hostValid("dx cluster"));
    TEST_ASSERT_FALSE(hostValid(".abc"));
    TEST_ASSERT_FALSE(hostValid("ab"));
    TEST_ASSERT_TRUE(asciiPrintable("Abc 123!~"));
    TEST_ASSERT_TRUE(asciiPrintable(""));
    TEST_ASSERT_FALSE(asciiPrintable("şifre"));
    TEST_ASSERT_FALSE(asciiPrintable("a\tb"));
}

static void test_kabul_listeleri_ascii() {
    TEST_ASSERT_TRUE(asciiPrintable(TRKB_ACCEPT_CALL));
    TEST_ASSERT_TRUE(asciiPrintable(TRKB_ACCEPT_LOC));
    TEST_ASSERT_TRUE(asciiPrintable(TRKB_ACCEPT_HOST));
    TEST_ASSERT_NULL(strchr(TRKB_ACCEPT_LOC, '/'));
}

// ---- Parlaklık / SAAT görünümü ----
static void test_parlaklik() {
    TEST_ASSERT_EQUAL_UINT8(DIM_MIN_PCT, dimClampPct(0));
    TEST_ASSERT_EQUAL_UINT8(DIM_MIN_PCT, dimClampPct(-5));
    TEST_ASSERT_EQUAL_UINT8(100, dimClampPct(250));
    TEST_ASSERT_EQUAL_UINT8(55, dimClampPct(55));
    TEST_ASSERT_EQUAL_UINT8(0, dimOverlayOpa(100));
    TEST_ASSERT_EQUAL_UINT8(179, dimOverlayOpa(30));      // %70 siyah
    TEST_ASSERT_EQUAL_UINT8(179, dimOverlayOpa(0));       // alt sınır: okunabilir kalır
    TEST_ASSERT_EQUAL_UINT8(128, dimOverlayOpa(50));
    for (int p = DIM_MIN_PCT; p < DIM_MAX_PCT; p++)       // tekdüze azalan
        TEST_ASSERT_TRUE(dimOverlayOpa(p) >= dimOverlayOpa(p + 1));
}

static void test_saat_gorunumu() {
    TEST_ASSERT_EQUAL_UINT8(CLK_BOTH, clkViewSanitize(7));
    TEST_ASSERT_EQUAL_UINT8(CLK_BOTH, clkViewSanitize(-1));
    TEST_ASSERT_EQUAL_UINT8(CLK_LOCAL, clkViewSanitize(2));
    TEST_ASSERT_EQUAL_UINT8(CLK_UTC, clkViewOnTap(CLK_BOTH, CLK_UTC));
    TEST_ASSERT_EQUAL_UINT8(CLK_LOCAL, clkViewOnTap(CLK_BOTH, CLK_LOCAL));
    TEST_ASSERT_EQUAL_UINT8(CLK_BOTH, clkViewOnTap(CLK_UTC, CLK_UTC));
    TEST_ASSERT_EQUAL_UINT8(CLK_BOTH, clkViewOnTap(CLK_LOCAL, CLK_BOTH));
    TEST_ASSERT_EQUAL_UINT8(CLK_UTC, clkViewOnTap(9, CLK_UTC));    // bozuk değer iki saat sayılır
}

// Üst çubuk saati (madde 13)
static void test_ust_cubuk_saati() {
    TEST_ASSERT_EQUAL_UINT8(HDR_CLK_HIDDEN, hdrClockMode(true, CLK_BOTH));
    TEST_ASSERT_EQUAL_UINT8(HDR_CLK_LOCAL,  hdrClockMode(true, CLK_UTC));
    TEST_ASSERT_EQUAL_UINT8(HDR_CLK_UTC,    hdrClockMode(true, CLK_LOCAL));
    TEST_ASSERT_EQUAL_UINT8(HDR_CLK_HIDDEN, hdrClockMode(true, 77));     // bozuk = iki saat
    for (uint8_t v = 0; v < 3; v++)                                      // diğer sekmeler hep UTC
        TEST_ASSERT_EQUAL_UINT8(HDR_CLK_UTC, hdrClockMode(false, v));
}

// Ekran koruyucu (madde 11)
static void test_ekran_koruyucu_sinirlar() {
    TEST_ASSERT_EQUAL_UINT8(0, ssClampMin(-3));
    TEST_ASSERT_EQUAL_UINT8(15, ssClampMin(15));
    TEST_ASSERT_EQUAL_UINT8(SS_MAX_MIN, ssClampMin(500));
    TEST_ASSERT_EQUAL_UINT16(0, ssClampMinOfDay(-1));
    TEST_ASSERT_EQUAL_UINT16(1439, ssClampMinOfDay(1440));
    TEST_ASSERT_EQUAL(23 * 60, ssParseHHMM("23:00"));
    TEST_ASSERT_EQUAL(7 * 60 + 5, ssParseHHMM("7:05"));
    TEST_ASSERT_EQUAL(0, ssParseHHMM("00:00"));
    TEST_ASSERT_EQUAL(1439, ssParseHHMM("23:59"));
    const char *bad[] = {"", "24:00", "12:60", "12", "12:5", "12:345", "ab:cd", "123:00", "12:00x", " 1:00", "-1:00"};
    for (const char *b : bad) TEST_ASSERT_EQUAL_MESSAGE(-1, ssParseHHMM(b), b);
    TEST_ASSERT_EQUAL(-1, ssParseHHMM(nullptr));
}

static void test_ekran_koruyucu_aralik() {
    // gece yarısını geçen aralık 23:00-07:00
    TEST_ASSERT_TRUE(ssInWindow(1380, 420, 1380));     // 23:00 dahil
    TEST_ASSERT_TRUE(ssInWindow(1380, 420, 0));
    TEST_ASSERT_TRUE(ssInWindow(1380, 420, 419));
    TEST_ASSERT_FALSE(ssInWindow(1380, 420, 420));     // 07:00 hariç
    TEST_ASSERT_FALSE(ssInWindow(1380, 420, 720));
    // aynı gün içi 01:00-05:00
    TEST_ASSERT_TRUE(ssInWindow(60, 300, 60));
    TEST_ASSERT_FALSE(ssInWindow(60, 300, 300));
    TEST_ASSERT_FALSE(ssInWindow(60, 300, 1400));
    // boş aralık ve bilinmeyen saat
    TEST_ASSERT_FALSE(ssInWindow(600, 600, 600));
    TEST_ASSERT_FALSE(ssInWindow(1380, 420, -1));
}

static void test_ekran_koruyucu_karar() {
    const uint32_t MIN = 60000;
    // ikisi de kapalı: asla
    TEST_ASSERT_FALSE(ssShouldBeOff(10 * 3600 * 1000UL, 0, false, 1380, 420, 0));
    // süre kuralı
    TEST_ASSERT_FALSE(ssShouldBeOff(5 * MIN - 1, 5, false, 0, 0, -1));
    TEST_ASSERT_TRUE(ssShouldBeOff(5 * MIN, 5, false, 0, 0, -1));
    TEST_ASSERT_TRUE(ssShouldBeOff(61 * MIN, 200, false, 0, 0, -1));   // 200 -> 60 dk
    // gece kuralı: aralıkta 1 dk dokunulmazsa
    TEST_ASSERT_FALSE(ssShouldBeOff(SS_NIGHT_IDLE_MS - 1, 0, true, 1380, 420, 120));
    TEST_ASSERT_TRUE(ssShouldBeOff(SS_NIGHT_IDLE_MS, 0, true, 1380, 420, 120));
    TEST_ASSERT_FALSE(ssShouldBeOff(10 * MIN, 0, true, 1380, 420, 720));   // gündüz
    TEST_ASSERT_FALSE(ssShouldBeOff(10 * MIN, 0, true, 1380, 420, -1));    // saat yok
    TEST_ASSERT_FALSE(ssShouldBeOff(10 * MIN, 0, false, 1380, 420, 120));  // gece kapalı
    // ikisi birlikte: gündüz süre kuralı işler
    TEST_ASSERT_TRUE(ssShouldBeOff(30 * MIN, 30, true, 1380, 420, 720));
}

// Web /api/clockview: art arda tıklamada NVS'e her seferinde yazılmaz
static void test_gecikmeli_kayit() {
    DeferSave d;
    dsInit(d, CLK_BOTH);
    TEST_ASSERT_FALSE(dsChange(d, CLK_BOTH, 100));               // aynı değer: hiçbir şey
    TEST_ASSERT_FALSE(dsDue(d, 100000, 3000));
    TEST_ASSERT_TRUE(dsChange(d, CLK_UTC, 1000));
    TEST_ASSERT_FALSE(dsDue(d, 3999, 3000));                     // 3 sn dolmadı
    TEST_ASSERT_TRUE(dsChange(d, CLK_LOCAL, 2000));               // yeni tıklama süreyi uzatır
    TEST_ASSERT_FALSE(dsDue(d, 4999, 3000));
    TEST_ASSERT_TRUE(dsDue(d, 5000, 3000));                       // bir kez yaz
    TEST_ASSERT_EQUAL_UINT8(CLK_LOCAL, d.saved);
    TEST_ASSERT_FALSE(dsDue(d, 9000, 3000));                      // ikinci kez yok
    // Kayıtlıya geri dönüş: yazma yok
    TEST_ASSERT_TRUE(dsChange(d, CLK_BOTH, 10000));
    TEST_ASSERT_TRUE(dsChange(d, CLK_LOCAL, 10500));
    TEST_ASSERT_FALSE(dsDue(d, 20000, 3000));
    // 100 hızlı tıklama: en çok bir yazma
    int writes = 0;
    for (uint32_t t = 0; t < 100; t++) { dsChange(d, (uint8_t)(t % 3), 30000 + t * 100); writes += dsDue(d, 30000 + t * 100, 3000); }
    for (uint32_t t = 0; t < 100; t++) writes += dsDue(d, 40000 + t * 1000, 3000);
    TEST_ASSERT_EQUAL(1, writes);
    // millis taşması
    dsInit(d, CLK_BOTH);
    dsChange(d, CLK_UTC, 0xFFFFF000u);
    TEST_ASSERT_FALSE(dsDue(d, 0x00000100u, 8000));
    TEST_ASSERT_TRUE(dsDue(d, 0x00001000u, 8000));
    // Başka yol yazdı: bekleyen iptal
    dsChange(d, CLK_LOCAL, 1);
    dsSaved(d, CLK_LOCAL);
    TEST_ASSERT_FALSE(dsDue(d, 100000, 3000));
}

// Madde 46: AYARLAR yazıları yalnız sekme açıkken ve kaydırma yokken
static void test_sekme_tazeleme() {
    RefreshGate g;
    TEST_ASSERT_FALSE(rgDue(g, false, false, 5000, 1000));       // sekme kapalı
    TEST_ASSERT_TRUE(rgDue(g, true, false, 5250, 1000));         // açılınca hemen
    TEST_ASSERT_FALSE(rgDue(g, true, false, 6249, 1000));
    TEST_ASSERT_TRUE(rgDue(g, true, false, 6250, 1000));
    TEST_ASSERT_FALSE(rgDue(g, true, true, 9000, 1000));         // kaydırma sürüyor
    TEST_ASSERT_TRUE(rgDue(g, true, false, 9010, 1000));         // biter bitmez
    TEST_ASSERT_FALSE(rgDue(g, true, false, 9260, 1000));
    TEST_ASSERT_FALSE(rgDue(g, false, false, 9300, 1000));       // kapat-aç: yine hemen
    TEST_ASSERT_TRUE(rgDue(g, true, false, 9301, 1000));
    RefreshGate w;                                               // millis() başa sarar
    TEST_ASSERT_TRUE(rgDue(w, true, false, 0xFFFFFF00u, 1000));
    TEST_ASSERT_FALSE(rgDue(w, true, false, 0x00000010u, 1000));
    TEST_ASSERT_TRUE(rgDue(w, true, false, 0x00000400u, 1000));
}

static void test_kaydirma_ertelemesi() {
    ScrollHold h;
    TEST_ASSERT_FALSE(shActive(h, 1000, true));                  // hiç kaydırılmadı
    shMark(h, 1000);
    TEST_ASSERT_TRUE(shActive(h, 1000, false));                  // aynı ms
    TEST_ASSERT_TRUE(shActive(h, 1149, false));
    TEST_ASSERT_FALSE(shActive(h, 1150, false));                 // bitti
    TEST_ASSERT_FALSE(shActive(h, 1150, true));
    shMark(h, 2000);
    TEST_ASSERT_TRUE(shActive(h, 2000 + SH_HELD_MAX_MS - 1, true));   // parmak basılı, sayfa duruyor
    TEST_ASSERT_FALSE(shActive(h, 2000 + SH_HELD_MAX_MS, true));      // takılı dokunma işleri sonsuza dek erteleyemez
    TEST_ASSERT_FALSE(shActive(h, 2001 + SH_HELD_MAX_MS, true));
    shMark(h, 9000);                                             // yeniden kaydırınca yine ertelenir
    TEST_ASSERT_TRUE(shActive(h, 9001, true));
    shMark(h, 0xFFFFFFF0u);                                      // millis() başa sarar
    TEST_ASSERT_TRUE(shActive(h, 0x00000010u, false));
}

// Madde 46c: klavye açılınca AYARLAR bölümü ne kadar yukarı kayar
static void test_klavye_kaydirmasi() {
    TEST_ASSERT_EQUAL(0, setKbShift(50, 44, 140));               // ilk satır zaten görünür
    TEST_ASSERT_EQUAL(0, setKbShift(96, 44, 140));               // tam sığıyor
    TEST_ASSERT_EQUAL(67, setKbShift(97, 44, 140));              // 1 px taşıyor: başlığıyla en üste
    for (int top = 0; top <= 366 - 44; top++) {                  // bölümün her yerinde kutu görünür kalır
        const int y = top - setKbShift(top, 44, 140);
        TEST_ASSERT_TRUE(y >= 0 && y + 44 <= 140);
    }
    TEST_ASSERT_EQUAL(0, setKbShift(20, 44, 40));                // çok az yer: aşağı itmez
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_harita_yapisi);
    RUN_TEST(test_harita_mod_tuslari);
    RUN_TEST(test_harita_buyuk_kucuk_eslesir);
    RUN_TEST(test_harita_turkce_harfler_var);
    RUN_TEST(test_kod_noktasi);
    RUN_TEST(test_utf8_donusum);
    RUN_TEST(test_cagri_dogrulama);
    RUN_TEST(test_sunucu_ascii);
    RUN_TEST(test_kabul_listeleri_ascii);
    RUN_TEST(test_parlaklik);
    RUN_TEST(test_saat_gorunumu);
    RUN_TEST(test_ust_cubuk_saati);
    RUN_TEST(test_ekran_koruyucu_sinirlar);
    RUN_TEST(test_ekran_koruyucu_aralik);
    RUN_TEST(test_ekran_koruyucu_karar);
    RUN_TEST(test_gecikmeli_kayit);
    RUN_TEST(test_sekme_tazeleme);
    RUN_TEST(test_kaydirma_ertelemesi);
    RUN_TEST(test_klavye_kaydirmasi);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
