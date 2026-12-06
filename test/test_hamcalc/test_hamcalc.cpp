// =====================================================================
//  lib/hamcalc birim testleri (Unity): lokatör, büyük daire, güneş
//  Referans gün doğumu/batımı değerleri: bağımsız "sunrise equation"
//  (Wikipedia) hesabı ve bilinen değerler (Londra 21 Haz 03:43/20:21 UTC,
//  İstanbul 21 Haz 02:31/17:39 UTC). Tolerans ±2 dk.
// =====================================================================
#include <unity.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "hamcalc.h"

void setUp() {}
void tearDown() {}

static void assertMin(double gotMin, int hh, int mm, int tol) {
    double want = hh * 60 + mm;
    char msg[64];
    snprintf(msg, sizeof(msg), "beklenen %02d:%02d, bulunan %.1f dk", hh, mm, gotMin);
    TEST_ASSERT_TRUE_MESSAGE(fabs(gotMin - want) <= tol, msg);
}

static void test_lokator_gecerlilik() {
    TEST_ASSERT_TRUE(locValid("KN41"));
    TEST_ASSERT_TRUE(locValid("KN41GX"));
    TEST_ASSERT_TRUE(locValid("kn41gx"));
    TEST_ASSERT_TRUE(locValid("AA00AA"));
    TEST_ASSERT_TRUE(locValid("RR99XX"));
    TEST_ASSERT_FALSE(locValid("KN4"));
    TEST_ASSERT_FALSE(locValid("KN41G"));
    TEST_ASSERT_FALSE(locValid("KN41GY"));   // alt kare A-X
    TEST_ASSERT_FALSE(locValid("SN41"));     // alan A-R
    TEST_ASSERT_FALSE(locValid("KZ41"));
    TEST_ASSERT_FALSE(locValid("KNA1"));
    TEST_ASSERT_FALSE(locValid("KN41GX1"));
    TEST_ASSERT_FALSE(locValid(""));
    TEST_ASSERT_FALSE(locValid(nullptr));
}

static void test_lokator_merkez() {
    double lat, lon;
    TEST_ASSERT_TRUE(locToLatLon("KN41", lat, lon));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 41.5, lat);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 29.0, lon);
    TEST_ASSERT_TRUE(locToLatLon("KN41GX", lat, lon));     // İstanbul kuzeyi (Karadeniz kıyısı)
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 41.0 + 23.5 / 24.0, lat);  // 41.979
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 28.0 + 6.5 / 12.0, lon);   // 28.542
    TEST_ASSERT_TRUE(locToLatLon("JO31", lat, lon));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 51.5, lat);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 7.0, lon);
    TEST_ASSERT_TRUE(locToLatLon("FN20", lat, lon));       // ABD doğu kıyısı, batı boylam
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 40.5, lat);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -75.0, lon);
    TEST_ASSERT_FALSE(locToLatLon("XX99", lat, lon));
    char loc[8];
    latLonToLoc(41.01, 28.98, loc);                        // İstanbul
    TEST_ASSERT_EQUAL_STRING("KN41LA", loc);
    latLonToLoc(41.0 + 23.5 / 24.0, 28.0 + 6.5 / 12.0, loc);
    TEST_ASSERT_EQUAL_STRING("KN41GX", loc);
}

static void test_buyuk_daire() {
    TEST_ASSERT_DOUBLE_WITHIN(0.1, 10007.5, gcDistanceKm(0, 0, 0, 90));
    TEST_ASSERT_DOUBLE_WITHIN(0.01, 90.0, gcBearingDeg(0, 0, 0, 90));
    TEST_ASSERT_DOUBLE_WITHIN(0.1, 1111.95, gcDistanceKm(0, 0, 10, 0));
    TEST_ASSERT_DOUBLE_WITHIN(0.01, 0.0, gcBearingDeg(0, 0, 10, 0));
    TEST_ASSERT_DOUBLE_WITHIN(0.01, 270.0, gcBearingDeg(0, 0, 0, -10));
    TEST_ASSERT_DOUBLE_WITHIN(0.01, 180.0, gcBearingDeg(10, 0, 0, 0));
    // Londra -> Paris ~343.5 km, ~148°
    TEST_ASSERT_DOUBLE_WITHIN(2.0, 343.5, gcDistanceKm(51.5074, -0.1278, 48.8566, 2.3522));
    TEST_ASSERT_DOUBLE_WITHIN(1.0, 148.1, gcBearingDeg(51.5074, -0.1278, 48.8566, 2.3522));
    // Antipod
    TEST_ASSERT_DOUBLE_WITHIN(1.0, 20015.1, gcDistanceKm(10, 20, -10, -160));
    // KN41GX -> JA (Tokyo 35.68N 139.69E): kuzeydoğu, ~8900 km
    double lat, lon;
    locToLatLon("KN41GX", lat, lon);
    double d = gcDistanceKm(lat, lon, 35.68, 139.69), b = gcBearingDeg(lat, lon, 35.68, 139.69);
    TEST_ASSERT_TRUE(d > 8700 && d < 9100);
    TEST_ASSERT_TRUE(b > 40 && b < 60);
    // KN41GX -> W (New York): kuzeybatı
    b = gcBearingDeg(lat, lon, 40.71, -74.01);
    TEST_ASSERT_TRUE(b > 300 && b < 330);
}

static void test_yon_mesafe_bicimi() {
    char b[24];
    fmtBearingDist(37.4, 2149.6, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("37\xC2\xB0 2150km", b);
    fmtBearingDist(359.7, 12.2, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("0\xC2\xB0 12km", b);
}

static void test_gun_dogumu_batimi() {
    // İstanbul 41.01N 28.98E, 2026-06-21: 02:31 / 17:39 UTC
    SunTimes s = sunTimesUtc(2026, 6, 21, 41.01, 28.98);
    TEST_ASSERT_EQUAL(SUN_OK, s.status);
    assertMin(s.riseMin, 2, 31, 2);
    assertMin(s.setMin, 17, 39, 2);
    // İstanbul 2026-12-21: 05:25 / 14:38 UTC (yerel 08:25 / 17:38)
    s = sunTimesUtc(2026, 12, 21, 41.01, 28.98);
    assertMin(s.riseMin, 5, 25, 2);
    assertMin(s.setMin, 14, 38, 2);
    // KN41GX 2026-12-05: 05:18 / 14:34 UTC
    double lat, lon;
    locToLatLon("KN41GX", lat, lon);
    s = sunTimesUtc(2026, 12, 5, lat, lon);
    assertMin(s.riseMin, 5, 18, 2);
    assertMin(s.setMin, 14, 34, 2);
    // Sivil alacakaranlık KN41GX 2026-12-05: 04:46 / 15:06 UTC
    s = sunTimesUtc(2026, 12, 5, lat, lon, SUN_ZENITH_CIVIL);
    assertMin(s.riseMin, 4, 46, 2);
    assertMin(s.setMin, 15, 6, 2);
    // Londra 2026-06-21: 03:43 / 20:21 UTC (batı boylamı)
    s = sunTimesUtc(2026, 6, 21, 51.5, -0.13);
    assertMin(s.riseMin, 3, 43, 2);
    assertMin(s.setMin, 20, 21, 2);
    // Ekvator, ekinoks: 06:04 / 18:10 UTC
    s = sunTimesUtc(2026, 3, 20, 0, 0);
    assertMin(s.riseMin, 6, 4, 2);
    assertMin(s.setMin, 18, 10, 2);
}

static void test_kutup_gunduzu_gecesi() {
    TEST_ASSERT_EQUAL(SUN_ALWAYS_DOWN, sunTimesUtc(2026, 12, 21, 78.2, 15.6).status);   // Svalbard
    TEST_ASSERT_EQUAL(SUN_ALWAYS_UP, sunTimesUtc(2026, 6, 21, 78.2, 15.6).status);
}

static void test_gunes_yuksekligi_ve_gray_line() {
    double lat, lon;
    locToLatLon("KN41GX", lat, lon);
    // 2026-12-05 10:00 UTC (öğle civarı): yükseklik ~25° (90-42-22.4)
    struct tm t = {};
    // 2026-12-05 00:00 UTC epoch: 1796428800
    time_t day = (time_t)1796428800;
    double e = sunElevationDeg(day + 10 * 3600, lat, lon);
    TEST_ASSERT_TRUE(e > 22 && e < 28);
    TEST_ASSERT_EQUAL(GL_DAY, grayLineOf(e));
    // Gün doğumu anında (~05:18 UTC) yükseklik ~ -0.8°: gray line
    SunTimes s = sunTimesUtc(2026, 12, 5, lat, lon);
    e = sunElevationDeg(day + (time_t)(s.riseMin * 60), lat, lon);
    TEST_ASSERT_DOUBLE_WITHIN(0.5, -0.833, e);
    TEST_ASSERT_EQUAL(GL_GRAY, grayLineOf(e));
    // Gece yarısı
    e = sunElevationDeg(day + 22 * 3600, lat, lon);
    TEST_ASSERT_TRUE(e < -30);
    TEST_ASSERT_EQUAL(GL_NIGHT, grayLineOf(e));
    TEST_ASSERT_EQUAL(GL_GRAY, grayLineOf(6.0));
    TEST_ASSERT_EQUAL(GL_GRAY, grayLineOf(-6.0));
    TEST_ASSERT_EQUAL(GL_DAY, grayLineOf(6.1));
    TEST_ASSERT_EQUAL(GL_NIGHT, grayLineOf(-6.1));
    (void)t;
}

static void test_saat_bicimi() {
    char b[8];
    fmtHHMM(5 * 60 + 18.4, 0, b, sizeof(b));    TEST_ASSERT_EQUAL_STRING("05:18", b);
    fmtHHMM(5 * 60 + 18.4, 180, b, sizeof(b));  TEST_ASSERT_EQUAL_STRING("08:18", b);
    fmtHHMM(22 * 60 + 30, 180, b, sizeof(b));   TEST_ASSERT_EQUAL_STRING("01:30", b);   // ertesi gün
    fmtHHMM(-30, 0, b, sizeof(b));              TEST_ASSERT_EQUAL_STRING("23:30", b);   // önceki gün
    fmtHHMM(59.6, 0, b, sizeof(b));             TEST_ASSERT_EQUAL_STRING("01:00", b);
}

static void test_metinde_lokator() {
    char loc[8];
    TEST_ASSERT_TRUE(findLocatorInText("JO31<ES>KN41GX", loc));
    TEST_ASSERT_EQUAL_STRING("KN41GX", loc);                 // sonuncu: DX
    TEST_ASSERT_TRUE(findLocatorInText("cq dx km72", loc));
    TEST_ASSERT_EQUAL_STRING("KM72", loc);
    TEST_ASSERT_TRUE(findLocatorInText("FT8 -12dB JN45oo", loc));
    TEST_ASSERT_EQUAL_STRING("JN45OO", loc);
    TEST_ASSERT_FALSE(findLocatorInText("FT8 RR73 tnx", loc));   // RR73 sayılmaz
    TEST_ASSERT_FALSE(findLocatorInText("CW 599 TNX QSL", loc));
    TEST_ASSERT_FALSE(findLocatorInText("TA1KE JA1ABC", loc));   // çağrı işaretleri değil
    TEST_ASSERT_FALSE(findLocatorInText("KN41GX1", loc));        // 7 karakter: değil
    TEST_ASSERT_FALSE(findLocatorInText("", loc));
    TEST_ASSERT_FALSE(findLocatorInText(nullptr, loc));
    TEST_ASSERT_TRUE(findLocatorInText("KN41,JO31", loc));
    TEST_ASSERT_EQUAL_STRING("JO31", loc);
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_lokator_gecerlilik);
    RUN_TEST(test_lokator_merkez);
    RUN_TEST(test_buyuk_daire);
    RUN_TEST(test_yon_mesafe_bicimi);
    RUN_TEST(test_gun_dogumu_batimi);
    RUN_TEST(test_kutup_gunduzu_gecesi);
    RUN_TEST(test_gunes_yuksekligi_ve_gray_line);
    RUN_TEST(test_saat_bicimi);
    RUN_TEST(test_metinde_lokator);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
