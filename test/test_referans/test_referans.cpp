// =====================================================================
//  Bağımsız referanslarla karşılaştırma (test-muhendisi, 2026-12-05)
//
//  Gün doğumu/batımı beklenenleri NOAA'dan FARKLI bir algoritmayla
//  (USNO "Almanac for Computers" 1990, Python ile) hesaplandı; tolerans
//  ±3 dk. Büyük daire beklenenleri ayrı bir küresel trigonometri
//  hesabından (R = 6371 km). Önek konumları cty.dat varlık merkezidir
//  (ör. W1 -> ABD merkezi), bu yüzden aralıklar geniş tutuldu.
// =====================================================================
#include <unity.h>
#include <string.h>
#include <math.h>
#include "hamcalc.h"
#include "ctydb.h"
#include "spotgeo.h"

void setUp() {}
void tearDown() {}

static double s_lat, s_lon;   // KN41GX

static void near(double want, double got, double tol, const char *what) {
    char m[96];
    snprintf(m, sizeof(m), "%s: beklenen %.1f, bulunan %.1f", what, want, got);
    TEST_ASSERT_TRUE_MESSAGE(fabs(want - got) <= tol, m);
}

// KN41GX -> Tokyo / Boston / Sidney (bağımsız hesap: 8904.6 km 50.3°,
// 7667.8 km 308.7°, 15000.7 km 99.3°)
static void test_buyuk_daire_referans() {
    near(8904.6, gcDistanceKm(s_lat, s_lon, 35.68, 139.69), 5, "JA km");
    near(50.3, gcBearingDeg(s_lat, s_lon, 35.68, 139.69), 0.5, "JA yon");
    near(7667.8, gcDistanceKm(s_lat, s_lon, 42.36, -71.06), 5, "W1 km");
    near(308.7, gcBearingDeg(s_lat, s_lon, 42.36, -71.06), 0.5, "W1 yon");
    near(15000.7, gcDistanceKm(s_lat, s_lon, -33.87, 151.21), 5, "VK km");
    near(99.3, gcBearingDeg(s_lat, s_lon, -33.87, 151.21), 0.5, "VK yon");
}

static Spot mkSpot(const char *dx, const char *cmt) {
    Spot s;
    memset(&s, 0, sizeof(s));
    s.freqKHz = 14025.0f;
    strncpy(s.dx, dx, sizeof(s.dx) - 1);
    strncpy(s.comment, cmt, sizeof(s.comment) - 1);
    return s;
}

// Önekten (cty.dat) konum: yönler makul çeyrekte mi
static void test_onekten_yon_mesafe() {
    SpotGeo g;
    spotGeoOf(mkSpot("JA1ABC", "CW"), s_lat, s_lon, g);
    TEST_ASSERT_TRUE(g.ok);
    TEST_ASSERT_TRUE_MESSAGE(g.bearing > 40 && g.bearing < 65, "JA yon");
    TEST_ASSERT_TRUE_MESSAGE(g.km > 8000 && g.km < 9800, "JA km");

    spotGeoOf(mkSpot("W1AW", "CW"), s_lat, s_lon, g);           // ABD merkezi
    TEST_ASSERT_TRUE(g.ok);
    TEST_ASSERT_TRUE_MESSAGE(g.bearing > 300 && g.bearing < 335, "W1 yon");
    TEST_ASSERT_TRUE_MESSAGE(g.km > 7500 && g.km < 10500, "W1 km");

    spotGeoOf(mkSpot("VK2ABC", "SSB"), s_lat, s_lon, g);          // Avustralya merkezi
    TEST_ASSERT_TRUE(g.ok);
    TEST_ASSERT_TRUE_MESSAGE(g.bearing > 85 && g.bearing < 115, "VK yon");
    TEST_ASSERT_TRUE_MESSAGE(g.km > 12500 && g.km < 16000, "VK km");

    spotGeoOf(mkSpot("TA2ABC", "CW"), s_lat, s_lon, g);           // Türkiye (Asya) yakın
    TEST_ASSERT_TRUE(g.ok);
    TEST_ASSERT_TRUE_MESSAGE(g.km < 1200, "TA km");
}

static void sunNear(SunTimes s, int rh, int rm, int sh, int sm, const char *what) {
    char m[64];
    TEST_ASSERT_EQUAL_MESSAGE(SUN_OK, s.status, what);
    snprintf(m, sizeof(m), "%s dogus", what);
    near(rh * 60 + rm, s.riseMin, 3, m);
    snprintf(m, sizeof(m), "%s batis", what);
    near(sh * 60 + sm, s.setMin, 3, m);
}

// USNO algoritmasıyla bağımsız (UTC)
static void test_gunes_usno_referans() {
    sunNear(sunTimesUtc(2026, 12, 5, s_lat, s_lon), 5, 18, 14, 35, "KN41GX 12-05");
    sunNear(sunTimesUtc(2026, 12, 5, s_lat, s_lon, SUN_ZENITH_CIVIL), 4, 46, 15, 6, "KN41GX 12-05 sivil");
    sunNear(sunTimesUtc(2026, 12, 21, s_lat, s_lon), 5, 30, 14, 37, "KN41GX 12-21");
    sunNear(sunTimesUtc(2026, 6, 21, s_lat, s_lon), 2, 30, 17, 45, "KN41GX 06-21");
    sunNear(sunTimesUtc(2026, 3, 20, s_lat, s_lon), 4, 10, 16, 18, "KN41GX 03-20");
    sunNear(sunTimesUtc(2026, 12, 5, 41.01, 28.98), 5, 13, 14, 36, "Istanbul 12-05");
    sunNear(sunTimesUtc(2026, 3, 20, 41.01, 28.98), 4, 8, 16, 16, "Istanbul 03-20");
}

// Yerel saat (UTC+3) biçimi: İstanbul 2026-12-05 doğuş 08:13, batış 17:36
static void test_yerel_saat_bicimi_istanbul() {
    SunTimes s = sunTimesUtc(2026, 12, 5, 41.01, 28.98);
    char r[8], t[8];
    fmtHHMM(s.riseMin, 180, r, sizeof(r));
    fmtHHMM(s.setMin, 180, t, sizeof(t));
    TEST_ASSERT_EQUAL_STRING_LEN("08:1", r, 4);
    TEST_ASSERT_EQUAL_STRING_LEN("17:3", t, 4);
}

static int runAll() {
    locToLatLon("KN41GX", s_lat, s_lon);
    UNITY_BEGIN();
    RUN_TEST(test_buyuk_daire_referans);
    RUN_TEST(test_onekten_yon_mesafe);
    RUN_TEST(test_gunes_usno_referans);
    RUN_TEST(test_yerel_saat_bicimi_istanbul);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
