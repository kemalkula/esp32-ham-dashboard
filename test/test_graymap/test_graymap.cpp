// =====================================================================
//  lib/graymap birim testleri: kara/deniz maskesi, terminatör, renk,
//  çizim zamanı. Güneş yüksekliği lib/hamcalc (ayrı NOAA kodu) ile
//  karşılaştırılır.
// =====================================================================
#include <unity.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "graymap.h"
#include "hamcalc.h"

void setUp() {}
void tearDown() {}

// 2026-12-06 12:00:00 UTC
static const time_t T_NOON = 1796558400;
// 2026-06-21 12:00:00 UTC (gündönümü)
static const time_t T_SOLSTICE = 1782043200;

static void test_maske_satirlari_tam() {
    uint8_t bits[GM_W / 8];
    int land = 0;
    for (int y = 0; y < GM_H; y++) {
        TEST_ASSERT_TRUE_MESSAGE(gmDecodeRow(y, bits), "satır tam çözülmeli (GM_W piksel)");
        for (int x = 0; x < GM_W; x++) land += gmBit(bits, x);
    }
    // 78°K..57°G arasında karanın payı ~%31 (gen_landmask.py çıktısı)
    double pct = 100.0 * land / (GM_W * GM_H);
    TEST_ASSERT_TRUE(pct > 25 && pct < 37);
    // Harita dışı satır: deniz, false
    TEST_ASSERT_FALSE(gmDecodeRow(-1, bits));
    TEST_ASSERT_FALSE(gmDecodeRow(GM_H, bits));
    for (int i = 0; i < GM_W / 8; i++) TEST_ASSERT_EQUAL_UINT8(0, bits[i]);
}

static void test_maske_bilinen_noktalar() {
    // Kara
    TEST_ASSERT_TRUE(gmIsLand(41.68, 26.56));    // Edirne
    // İstasyon: KN40GX karesinin merkezi (40.98K 28.54D, Büyükçekmece). Gerçekte koy
    // ağzında, kıyıya ~1 km (1:10m); 1:110m maskenin ~0,56°'lik pikselinde Trakya karası.
    TEST_ASSERT_TRUE(gmIsLand(40.98, 28.54));
    // Eski (yanlış) lokatör KN41GX'in merkezi (41.98K 28.54D) Karadeniz'de: bilinen deniz noktası
    TEST_ASSERT_FALSE(gmIsLand(41.98, 28.54));
    TEST_ASSERT_TRUE(gmIsLand(39.93, 32.85));    // Ankara
    TEST_ASSERT_TRUE(gmIsLand(23.0, 10.0));      // Sahra
    TEST_ASSERT_TRUE(gmIsLand(-25.0, 134.0));    // Avustralya
    TEST_ASSERT_TRUE(gmIsLand(40.0, -100.0));    // ABD
    TEST_ASSERT_TRUE(gmIsLand(-10.0, -55.0));    // Brezilya
    TEST_ASSERT_TRUE(gmIsLand(60.0, 100.0));     // Sibirya
    // Deniz
    TEST_ASSERT_FALSE(gmIsLand(43.0, 34.0));     // Karadeniz
    TEST_ASSERT_FALSE(gmIsLand(30.0, -40.0));    // Atlantik
    TEST_ASSERT_FALSE(gmIsLand(34.0, 18.0));     // Akdeniz (İyon)
    TEST_ASSERT_FALSE(gmIsLand(0.0, -150.0));    // Pasifik
    TEST_ASSERT_FALSE(gmIsLand(-20.0, 75.0));    // Hint Okyanusu
    TEST_ASSERT_FALSE(gmIsLand(85.0, 0.0));      // harita dışı (kırpılan kutup)
}

static void test_koordinat_donusumu() {
    TEST_ASSERT_EQUAL(0, gmLatToY(GM_LAT_TOP - 0.01));
    TEST_ASSERT_EQUAL(GM_H - 1, gmLatToY(GM_LAT_TOP - GM_LAT_SPAN + 0.01));
    TEST_ASSERT_EQUAL(-1, gmLatToY(80.0));
    TEST_ASSERT_EQUAL(-1, gmLatToY(-60.0));
    TEST_ASSERT_EQUAL(0, gmLonToX(-180.0));
    TEST_ASSERT_EQUAL(GM_W / 2, gmLonToX(0.0));
    TEST_ASSERT_EQUAL(gmLonToX(-170.0), gmLonToX(190.0));   // sarma
    for (int x = 0; x < GM_W; x += 37) TEST_ASSERT_EQUAL(x, gmLonToX(gmXToLon(x)));
    for (int y = 0; y < GM_H; y += 23) TEST_ASSERT_EQUAL(y, gmLatToY(gmYToLat(y)));
    // Oran korunur (eşdikdörtgen): px/° iki eksende aynı
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, GM_W / 360.0, GM_H / GM_LAT_SPAN);
}

static void test_subsolar_ve_hamcalc_uyumu() {
    GmSun s;
    gmSunAt(T_SOLSTICE, s);
    TEST_ASSERT_DOUBLE_WITHIN(0.1, 23.44, s.decDeg);          // Haziran gündönümü
    TEST_ASSERT_DOUBLE_WITHIN(1.0, 0.0, s.subLonDeg);          // 12:00 UTC ~ Greenwich (EoT ~ -1.7 dk)
    gmSunAt(T_NOON, s);
    TEST_ASSERT_DOUBLE_WITHIN(0.3, -22.5, s.decDeg);           // 6 Aralık
    // Zaman denklemi 6 Aralık'ta ~ +9 dk -> subsolar ~2.3° batı... (güneş erken)
    TEST_ASSERT_TRUE(s.eotMin > 7 && s.eotMin < 11);
    TEST_ASSERT_DOUBLE_WITHIN(0.6, -s.eotMin / 4.0, s.subLonDeg);
    // Subsolar noktada yükseklik ~90° (hamcalc ile bağımsız)
    TEST_ASSERT_DOUBLE_WITHIN(0.3, 90.0, sunElevationDeg(T_NOON, s.decDeg, s.subLonDeg));
    // Rastgele noktalarda sin(el) hamcalc ile aynı (kırılmasız)
    srand(7);
    for (int i = 0; i < 200; i++) {
        double lat = -57 + 135.0 * rand() / RAND_MAX, lon = -180 + 360.0 * rand() / RAND_MAX;
        time_t t = T_NOON + (time_t)(rand() % 86400) * 3;
        GmSun q;
        gmSunAt(t, q);
        double e = sunElevationDeg(t, lat, lon);
        TEST_ASSERT_DOUBLE_WITHIN(0.01, sin(e * 3.14159265358979 / 180.0), gmSinElev(q, lat, lon));
    }
}

static void test_renkler() {
    uint32_t daySea = gmColor888(false, false, 0.5), ngtSea = gmColor888(false, false, -0.5);
    uint32_t dayLand = gmColor888(true, false, 0.5), ngtLand = gmColor888(true, false, -0.5);
    TEST_ASSERT_TRUE(daySea != ngtSea && dayLand != ngtLand && daySea != dayLand);
    // Gündüz gece'den parlak
    TEST_ASSERT_TRUE(((daySea & 0xFF) + ((daySea >> 8) & 0xFF)) > ((ngtSea & 0xFF) + ((ngtSea >> 8) & 0xFF)));
    // Ufuk (0°) gündüz, -6° altı gece
    TEST_ASSERT_EQUAL_HEX32(daySea, gmColor888(false, false, 0.0));
    TEST_ASSERT_EQUAL_HEX32(ngtSea, gmColor888(false, false, -0.11));
    // Gray line (-3°): ikisinden farklı ve kehribar tonlu (kırmızı > her iki uç)
    uint32_t g = gmColor888(false, false, sin(-3 * 3.14159265358979 / 180.0));
    TEST_ASSERT_TRUE(g != daySea && g != ngtSea);
    TEST_ASSERT_TRUE(((g >> 16) & 0xFF) > ((daySea >> 16) & 0xFF));
    // Kıyı karadan açık
    TEST_ASSERT_TRUE(gmColor888(true, true, 0.5) != dayLand);
    // RGB565 paketleme
    TEST_ASSERT_EQUAL_HEX16(0xF800, gmTo565(0xFF0000));
    TEST_ASSERT_EQUAL_HEX16(0x07E0, gmTo565(0x00FF00));
    TEST_ASSERT_EQUAL_HEX16(0x001F, gmTo565(0x0000FF));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, gmTo565(0xFFFFFF));
}

static void test_cizim_terminator_ve_parcali() {
    static GmCtx c;
    gmPrepare(c, T_NOON);
    static uint16_t full[GM_W * GM_H], part[GM_W * GM_H];
    gmRenderRows(c, 0, GM_H, full);
    // 20'şer satır parça parça çizim aynı sonucu verir
    for (int y = 0; y < GM_H; y += 20) gmRenderRows(c, y, y + 20, part + (size_t)y * GM_W);
    TEST_ASSERT_EQUAL_MEMORY(full, part, sizeof(full));
    // 12:00 UTC Aralık: Afrika gündüz, Pasifik (180°) gece; subsolar piksel gündüz
    int ys = gmLatToY(c.sun.decDeg), xs = gmLonToX(c.sun.subLonDeg);
    uint16_t px = full[ys * GM_W + xs];
    TEST_ASSERT_TRUE(px == gmTo565(gmColor888(false, false, 1)) || px == gmTo565(gmColor888(true, false, 1)) ||
                     px == gmTo565(gmColor888(true, true, 1)));
    int yk = gmLatToY(39.93), xk = gmLonToX(32.85);       // Ankara 15:00 TA: gündüz kara
    uint16_t k = full[yk * GM_W + xk];
    TEST_ASSERT_TRUE(k == gmTo565(gmColor888(true, false, 1)) || k == gmTo565(gmColor888(true, true, 1)));
    int yp = gmLatToY(0), xp = gmLonToX(-170);              // Pasifik gece yarısına yakın
    TEST_ASSERT_EQUAL_HEX16(gmTo565(gmColor888(false, false, -1)), full[yp * GM_W + xp]);
    // Her satırda gündüz->gece geçişi var ve gray line pikseli bulunur (ekvator)
    int gray = 0;
    for (int x = 0; x < GM_W; x++) {
        uint16_t v = full[yp * GM_W + x];
        bool known = v == gmTo565(gmColor888(false, false, 1)) || v == gmTo565(gmColor888(false, false, -1)) ||
                     v == gmTo565(gmColor888(true, false, 1)) || v == gmTo565(gmColor888(true, false, -1)) ||
                     v == gmTo565(gmColor888(true, true, 1)) || v == gmTo565(gmColor888(true, true, -1));
        if (!known) gray++;
    }
    // Ekvatorda gray line (0..-6°) iki yanda ~6° boylam = ~11 px her biri
    TEST_ASSERT_TRUE(gray >= 12 && gray <= 40);
}

static void test_cizim_zamani() {
    TEST_ASSERT_TRUE(gmDue(1000, 0, false, 5));              // hiç çizilmedi: hemen
    TEST_ASSERT_FALSE(gmDue(299999, 0, true, 5));
    TEST_ASSERT_TRUE(gmDue(300000, 0, true, 5));             // 5 dk
    TEST_ASSERT_TRUE(gmDue(60000, 0, true, 0));               // 0 -> 1 dk'ya sınırlanır
    TEST_ASSERT_FALSE(gmDue(59999, 0, true, 0));
    TEST_ASSERT_TRUE(gmDue(5, 0xFFFFFFF0u, true, 0) == false);   // millis taşması
    TEST_ASSERT_TRUE(gmDue(60000 - 16, 0xFFFFFFF0u, true, 1));
    TEST_ASSERT_EQUAL(1, gmClampMin(-5));
    TEST_ASSERT_EQUAL(30, gmClampMin(99));
    TEST_ASSERT_EQUAL(GM_DEFAULT_MIN, gmClampMin(GM_DEFAULT_MIN));
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_maske_satirlari_tam);
    RUN_TEST(test_maske_bilinen_noktalar);
    RUN_TEST(test_koordinat_donusumu);
    RUN_TEST(test_subsolar_ve_hamcalc_uyumu);
    RUN_TEST(test_renkler);
    RUN_TEST(test_cizim_terminator_ve_parcali);
    RUN_TEST(test_cizim_zamani);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
