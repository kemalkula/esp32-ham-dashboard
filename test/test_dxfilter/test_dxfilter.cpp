// =====================================================================
//  lib/dxfilter birim testleri (Unity): mod sınıflama, çağrı/bant/mod filtresi
// =====================================================================
#include <unity.h>
#include <string.h>
#include "dxfilter.h"

void setUp() {}
void tearDown() {}

static Spot mk(float f, const char *dx, const char *cmt) {
    Spot s;
    memset(&s, 0, sizeof(s));
    s.freqKHz = f;
    strncpy(s.dx, dx, sizeof(s.dx) - 1);
    strncpy(s.comment, cmt, sizeof(s.comment) - 1);
    strcpy(s.timeZ, "1234");
    return s;
}

static void test_mod_yorumdan() {
    TEST_ASSERT_EQUAL(DXM_FT8, dxModeOf(14200.0f, "FT8 -12dB"));      // yorum frekanstan önce
    TEST_ASSERT_EQUAL(DXM_FT8, dxModeOf(7100.0f, "ft8 tnx"));
    TEST_ASSERT_EQUAL(DXM_DIG, dxModeOf(14080.0f, "RTTY contest"));
    TEST_ASSERT_EQUAL(DXM_DIG, dxModeOf(14074.0f, "FT4 here"));       // FT4 dijital, FT8 değil
    TEST_ASSERT_EQUAL(DXM_CW, dxModeOf(14200.0f, "CW 599"));
    TEST_ASSERT_EQUAL(DXM_SSB, dxModeOf(14025.0f, "USB pse"));
    TEST_ASSERT_EQUAL(DXM_SSB, dxModeOf(7150.0f, "LSB"));
    // Tam kelime: "CWOPS" CW sayılmaz, "SSBX" SSB sayılmaz
    TEST_ASSERT_EQUAL(DXM_SSB, dxModeOf(14200.0f, "CWOPS member"));    // segment SSB
    TEST_ASSERT_EQUAL(DXM_CW, dxModeOf(14025.0f, "SSBX"));             // segment CW
}

static void test_mod_frekanstan() {
    TEST_ASSERT_EQUAL(DXM_FT8, dxModeOf(14074.0f, ""));
    TEST_ASSERT_EQUAL(DXM_FT8, dxModeOf(14076.5f, "-15"));            // dial + 2.5 kHz
    TEST_ASSERT_EQUAL(DXM_FT8, dxModeOf(14071.0f, ""));               // -3 kHz sınırı
    TEST_ASSERT_EQUAL(DXM_DIG, dxModeOf(14077.5f, ""));               // ±3 dışı, segment DIG
    TEST_ASSERT_EQUAL(DXM_FT8, dxModeOf(7074.0f, ""));                // R1'de SSB segmenti ama FT8
    TEST_ASSERT_EQUAL(DXM_FT8, dxModeOf(50313.0f, ""));
    TEST_ASSERT_EQUAL(DXM_CW, dxModeOf(14025.0f, "599"));
    TEST_ASSERT_EQUAL(DXM_SSB, dxModeOf(14200.0f, "up 5"));
    TEST_ASSERT_EQUAL(DXM_DIG, dxModeOf(3580.0f, ""));
    TEST_ASSERT_EQUAL(DXM_ALL, dxModeOf(14100.0f, ""));               // beacon: belirsiz
    TEST_ASSERT_EQUAL(DXM_ALL, dxModeOf(9999.0f, ""));                // bant dışı
}

static void test_mod_filtre_eslesme() {
    TEST_ASSERT_TRUE(dxModeMatches(DXM_ALL, DXM_ALL));
    TEST_ASSERT_TRUE(dxModeMatches(DXM_ALL, DXM_CW));
    TEST_ASSERT_TRUE(dxModeMatches(DXM_DIG, DXM_FT8));                // DİJİTAL FT8'i kapsar
    TEST_ASSERT_TRUE(dxModeMatches(DXM_DIG, DXM_DIG));
    TEST_ASSERT_FALSE(dxModeMatches(DXM_FT8, DXM_DIG));
    TEST_ASSERT_FALSE(dxModeMatches(DXM_CW, DXM_ALL));                // belirsiz spot CW'de yok
    TEST_ASSERT_FALSE(dxModeMatches(DXM_SSB, DXM_CW));
}

static void test_mod_kodlari() {
    TEST_ASSERT_EQUAL(DXM_DIG, dxModeFromCode("DIG"));
    TEST_ASSERT_EQUAL(DXM_FT8, dxModeFromCode("ft8"));
    TEST_ASSERT_EQUAL(DXM_ALL, dxModeFromCode("xyz"));
    TEST_ASSERT_EQUAL(DXM_ALL, dxModeFromCode(nullptr));
    TEST_ASSERT_EQUAL(DXM_CW, dxModeFromCode("CW"));
    TEST_ASSERT_EQUAL_STRING("DİJİTAL", dxModeLabel(DXM_DIG));
    TEST_ASSERT_EQUAL_STRING("HEPSİ", dxModeLabel(DXM_ALL));
    for (int i = 0; i < DXM_COUNT; i++)
        TEST_ASSERT_EQUAL(i, dxModeFromCode(dxModeCode((DxMode)i)));
}

static void test_cagri_alt_dize() {
    TEST_ASSERT_TRUE(dxCallMatches("TA1KE", ""));
    TEST_ASSERT_TRUE(dxCallMatches("TA1KE", nullptr));
    TEST_ASSERT_TRUE(dxCallMatches("TA1KE", "ta1"));
    TEST_ASSERT_TRUE(dxCallMatches("EA8/DL1ABC", "dl1"));
    TEST_ASSERT_TRUE(dxCallMatches("JA1ABC", "ABC"));
    TEST_ASSERT_FALSE(dxCallMatches("JA1ABC", "ABD"));
    TEST_ASSERT_FALSE(dxCallMatches("JA1", "JA1ABC"));
}

static void test_birlesik_filtre_ve() {
    DxFilter f;
    dxFilterInit(f);
    Spot cw20 = mk(14025.0f, "JA1ABC", "599");
    Spot ft820 = mk(14075.0f, "VK2XYZ", "");
    Spot ssb40 = mk(7150.0f, "JA2DEF", "");
    TEST_ASSERT_TRUE(dxSpotPasses(cw20, f));
    TEST_ASSERT_TRUE(dxSpotPasses(ssb40, f));
    strcpy(f.band, "20");
    TEST_ASSERT_TRUE(dxSpotPasses(cw20, f));
    TEST_ASSERT_FALSE(dxSpotPasses(ssb40, f));
    strcpy(f.call, "ja");
    TEST_ASSERT_TRUE(dxSpotPasses(cw20, f));
    TEST_ASSERT_FALSE(dxSpotPasses(ft820, f));
    f.mode = DXM_SSB;
    TEST_ASSERT_FALSE(dxSpotPasses(cw20, f));        // bant+çağrı uyar, mod uymaz
    strcpy(f.band, "40");
    TEST_ASSERT_TRUE(dxSpotPasses(ssb40, f));
    dxFilterInit(f);
    f.mode = DXM_DIG;
    TEST_ASSERT_TRUE(dxSpotPasses(ft820, f));
    f.mode = DXM_FT8;
    TEST_ASSERT_TRUE(dxSpotPasses(ft820, f));
    TEST_ASSERT_FALSE(dxSpotPasses(cw20, f));
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_mod_yorumdan);
    RUN_TEST(test_mod_frekanstan);
    RUN_TEST(test_mod_filtre_eslesme);
    RUN_TEST(test_mod_kodlari);
    RUN_TEST(test_cagri_alt_dize);
    RUN_TEST(test_birlesik_filtre_ve);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
