// =====================================================================
//  lib/ctydb birim testleri (Unity): cty.dat öneki -> ülke, konum
// =====================================================================
#include <unity.h>
#include <string.h>
#include "ctydb.h"
#include "spotgeo.h"
#include "hamcalc.h"

void setUp() {}
void tearDown() {}

static void assertCty(const char *call, const char *pfx) {
    CtyResult r;
    TEST_ASSERT_TRUE_MESSAGE(ctyLookup(call, r), call);
    TEST_ASSERT_NOT_NULL(r.ent);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(pfx, r.ent->pfx, call);
}

static void test_tablo_sirali_ve_tutarli() {
    TEST_ASSERT_TRUE(CTY_ENTITY_COUNT > 300);
    TEST_ASSERT_TRUE(CTY_PREFIX_COUNT > 1000);
    for (uint16_t i = 1; i < CTY_PREFIX_COUNT; i++)
        TEST_ASSERT_TRUE_MESSAGE(strcmp(CTY_PREFIXES[i - 1].p, CTY_PREFIXES[i].p) < 0, CTY_PREFIXES[i].p);
    for (uint16_t i = 0; i < CTY_PREFIX_COUNT; i++) {
        TEST_ASSERT_TRUE(CTY_PREFIXES[i].ent < CTY_ENTITY_COUNT);
        TEST_ASSERT_TRUE(strlen(CTY_PREFIXES[i].p) <= CTY_PREFIX_MAXLEN);
    }
    for (uint16_t i = 0; i < CTY_ENTITY_COUNT; i++) {
        TEST_ASSERT_TRUE(CTY_ENTITIES[i].lat100 >= -9000 && CTY_ENTITIES[i].lat100 <= 9000);
        TEST_ASSERT_TRUE(CTY_ENTITIES[i].lon100 >= -18000 && CTY_ENTITIES[i].lon100 <= 18000);
    }
}

static void test_bilinen_onekler() {
    assertCty("TA2ABC", "TA");          // Asya Türkiyesi
    assertCty("TA1KE", "TA1");          // Avrupa Türkiyesi (WAE, *TA1)
    assertCty("DL1ABC", "DL");
    assertCty("dk5xx", "DL");           // küçük harf
    assertCty("K1ABC", "K");
    assertCty("W6XYZ", "K");
    assertCty("JA1ABC", "JA");
    assertCty("VK2ABC", "VK");
    assertCty("G4ABC", "G");
    assertCty("M0ABC", "G");
    assertCty("KH6ABC", "KH6");         // Hawaii: K'den uzun önek kazanır
    assertCty("KL7ABC", "KL");          // Alaska
    assertCty("UA9ABC", "UA9");         // Asya Rusyası
    assertCty("UA3ABC", "UA");          // Avrupa Rusyası
    assertCty("EA8ABC", "EA8");         // Kanarya
}

static void test_konum_dogu_pozitif() {
    CtyResult r;
    TEST_ASSERT_TRUE(ctyLookup("TA1KE", r));
    TEST_ASSERT_DOUBLE_WITHIN(0.5, 41.0, r.lat);     // İstanbul
    TEST_ASSERT_DOUBLE_WITHIN(0.5, 29.0, r.lon);     // DOĞU +
    TEST_ASSERT_TRUE(ctyLookup("K1ABC", r));
    TEST_ASSERT_TRUE(r.lon < -60);                   // ABD batı boylamı negatif
    TEST_ASSERT_TRUE(ctyLookup("VK2ABC", r));
    TEST_ASSERT_TRUE(r.lat < 0 && r.lon > 100);
}

static void test_egik_cizgili_cagrilar() {
    char b[16];
    ctyNormalizeCall("TA1KE/P", b, sizeof(b));     TEST_ASSERT_EQUAL_STRING("TA1KE", b);
    ctyNormalizeCall("ea8/dl1abc", b, sizeof(b));  TEST_ASSERT_EQUAL_STRING("EA8", b);
    ctyNormalizeCall("DL1ABC/EA8", b, sizeof(b));  TEST_ASSERT_EQUAL_STRING("EA8", b);
    ctyNormalizeCall("W1ABC/4", b, sizeof(b));     TEST_ASSERT_EQUAL_STRING("W1ABC", b);
    ctyNormalizeCall("DL1ABC/MM", b, sizeof(b));   TEST_ASSERT_EQUAL_STRING("DL1ABC", b);
    ctyNormalizeCall("OH/DL1ABC/P", b, sizeof(b)); TEST_ASSERT_EQUAL_STRING("OH", b);
    ctyNormalizeCall("", b, sizeof(b));            TEST_ASSERT_EQUAL_STRING("", b);
    assertCty("EA8/DL1ABC", "EA8");
    assertCty("DL1ABC/P", "DL");
    assertCty("JW/LA1ABC", "JW");                  // Svalbard
}

static void test_bulunamayan() {
    CtyResult r;
    TEST_ASSERT_FALSE(ctyLookup("", r));
    TEST_ASSERT_FALSE(ctyLookup(nullptr, r));
    TEST_ASSERT_FALSE(ctyLookup("/P", r));
    TEST_ASSERT_NULL(r.ent);
}

// ---- lib/spotgeo: yorumdaki lokatör önekten önceliklidir ----
static Spot mkSpot(const char *dx, const char *cmt) {
    Spot s;
    memset(&s, 0, sizeof(s));
    s.freqKHz = 14025.0f;
    strncpy(s.dx, dx, sizeof(s.dx) - 1);
    strncpy(s.comment, cmt, sizeof(s.comment) - 1);
    return s;
}

static void test_spot_konumu_onek_ve_lokator() {
    double myLat, myLon;
    locToLatLon("KN41GX", myLat, myLon);
    SpotGeo g;
    // Yalnız önek: JA -> Japonya, kuzeydoğu
    spotGeoOf(mkSpot("JA1ABC", "CW 599"), myLat, myLon, g);
    TEST_ASSERT_TRUE(g.ok);
    TEST_ASSERT_FALSE(g.fromLocator);
    TEST_ASSERT_EQUAL_STRING("JA", g.ctyPfx);
    TEST_ASSERT_TRUE(g.bearing > 30 && g.bearing < 70);
    TEST_ASSERT_TRUE(g.km > 8000 && g.km < 9500);
    // Yorumda lokatör: JA çağrısı ama PM95 (Tokyo) yerine QM07 verilmiş -> lokatör kullanılır
    spotGeoOf(mkSpot("JA1ABC", "FT8 QM07"), myLat, myLon, g);
    TEST_ASSERT_TRUE(g.fromLocator);
    TEST_ASSERT_EQUAL_STRING("QM07", g.loc);
    TEST_ASSERT_EQUAL_STRING("JA", g.ctyPfx);        // ülke adı yine önekten
    double la, lo;
    locToLatLon("QM07", la, lo);
    TEST_ASSERT_DOUBLE_WITHIN(0.01, gcDistanceKm(myLat, myLon, la, lo), g.km);
    // Bilinmeyen önek ama lokatör var -> yine konum bulunur
    spotGeoOf(mkSpot("Q0ZZZ", "JO31"), myLat, myLon, g);
    TEST_ASSERT_TRUE(g.ok);
    TEST_ASSERT_TRUE(g.fromLocator);
    TEST_ASSERT_EQUAL_STRING("", g.ctyPfx);
    // Hiçbiri yok
    spotGeoOf(mkSpot("Q0ZZZ", "tnx"), myLat, myLon, g);
    TEST_ASSERT_FALSE(g.ok);
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_tablo_sirali_ve_tutarli);
    RUN_TEST(test_bilinen_onekler);
    RUN_TEST(test_konum_dogu_pozitif);
    RUN_TEST(test_egik_cizgili_cagrilar);
    RUN_TEST(test_bulunamayan);
    RUN_TEST(test_spot_konumu_onek_ve_lokator);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
