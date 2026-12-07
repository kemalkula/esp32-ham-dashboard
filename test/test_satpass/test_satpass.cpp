// =====================================================================
//  lib/satpass birim testleri: katalog, TLE ayrıştırma/sağlama, geçiş
//  arama (sahte yükseklik fonksiyonuyla bilinen sonuç), pusula, GEO bakış
//  açısı, hatırlatma; SGP4 (Hopperpop Sgp4, gerçek Celestrak TLE'leri,
//  test/fixtures/celestrak_tle_2026-12-06.txt) ile GEO ve ISS doğrulaması.
//  SGP4 kaynakları derlemeye eklenmezse (pio native) SGP4 testleri atlanır:
//  -DSP_WITH_SGP4 ile açılır.
// =====================================================================
#include <unity.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "satpass.h"
#include "hamcalc.h"
#ifdef SP_WITH_SGP4
#include "satlook.h"
#include <stdlib.h>
#endif

void setUp() {}
void tearDown() {}

static const char *ISS_L1 = "1 25544U 98067A   26339.90769925  .00008573  00000+0  15939-3 0  9992";
static const char *ISS_L2 = "2 25544  51.6301 170.2480 0007327  98.9691 261.2127 15.49739650598373";
static const char *T4A_L1 = "1 39522U 14007A   26339.90325959  .00000160  00000+0  00000+0 0  9993";
static const char *T4A_L2 = "2 39522   0.0591 291.5350 0004687 342.9641 167.4098  1.00268998 46690";

// KN40GX merkezi (40°58.75'K, 28°32.5'D)
static const double MY_LAT = 40.979167, MY_LON = 28.541667;

static void test_katalog() {
    TEST_ASSERT_TRUE(SAT_COUNT > 10 && SAT_COUNT <= SAT_MAX);
    // NORAD tekil, ad dolu, grup geçerli, GEO'larda boylam var
    for (int i = 0; i < SAT_COUNT; i++) {
        TEST_ASSERT_TRUE(SAT_CATALOG[i].norad > 0);
        TEST_ASSERT_TRUE(SAT_CATALOG[i].name && SAT_CATALOG[i].name[0]);
        TEST_ASSERT_TRUE(SAT_CATALOG[i].group < SG_COUNT);
        TEST_ASSERT_EQUAL(SAT_CATALOG[i].group == SG_GEO, SAT_CATALOG[i].geoLon > 0);
        for (int j = i + 1; j < SAT_COUNT; j++) TEST_ASSERT_TRUE(SAT_CATALOG[i].norad != SAT_CATALOG[j].norad);
    }
    TEST_ASSERT_EQUAL(25544, SAT_CATALOG[spIndexOfNorad(25544)].norad);
    TEST_ASSERT_EQUAL(-1, spIndexOfNorad(1));
    uint32_t on = spDefaultOnMask(), rem = spDefaultRemMask();
    int iss = spIndexOfNorad(25544), ao91 = spIndexOfNorad(43017);
    TEST_ASSERT_TRUE((on >> iss) & 1);
    TEST_ASSERT_FALSE((on >> ao91) & 1);           // durumu belirsiz: varsayılan kapalı
    TEST_ASSERT_EQUAL_HEX32(1u << iss, rem);
    // Grup + uydu biti
    TEST_ASSERT_TRUE(spSatEnabled(iss, 0x0F, on));
    TEST_ASSERT_FALSE(spSatEnabled(iss, (uint8_t)~(1 << SG_HAM) & 0x0F, on));
    TEST_ASSERT_FALSE(spSatEnabled(iss, 0x0F, on & ~(1u << iss)));
    TEST_ASSERT_FALSE(spSatEnabled(-1, 0x0F, on));
    TEST_ASSERT_FALSE(spSatEnabled(SAT_COUNT, 0x0F, 0xFFFFFFFF));
}

static void test_tle_saglama_ve_alanlar() {
    TEST_ASSERT_TRUE(tleLineChecksumOk(ISS_L1));
    TEST_ASSERT_TRUE(tleLineChecksumOk(ISS_L2));
    TEST_ASSERT_TRUE(tleLineChecksumOk(T4A_L2));
    char bad[80];
    strcpy(bad, ISS_L1);
    bad[30] = bad[30] == '9' ? '8' : '9';           // bir hane değişti
    TEST_ASSERT_FALSE(tleLineChecksumOk(bad));
    TEST_ASSERT_FALSE(tleLineChecksumOk("1 25544U"));
    TEST_ASSERT_EQUAL_UINT32(25544, tleNorad(ISS_L1));
    TEST_ASSERT_EQUAL_UINT32(39522, tleNorad(T4A_L1));
    TEST_ASSERT_EQUAL_UINT32(0, tleNorad("1 A0001U"));
    int64_t ep;
    TEST_ASSERT_TRUE(tleEpochUnix(ISS_L1, &ep));
    // 2026, gün 339.90769925 -> 5 Aralık 2026 21:47:05 UTC
    TEST_ASSERT_TRUE(ep >= 1796507220 && ep <= 1796507230);
}

static void test_tle_yanit_ayristirma() {
    char l1[70], l2[70];
    char body[300];
    snprintf(body, sizeof(body), "ISS (ZARYA)             \r\n%s\r\n%s\r\n", ISS_L1, ISS_L2);
    TEST_ASSERT_EQUAL(1, tleParseResponse(body, 25544, l1, l2));
    TEST_ASSERT_EQUAL_STRING(ISS_L1, l1);
    TEST_ASSERT_EQUAL_STRING(ISS_L2, l2);
    // Adsız iki satır da olur
    snprintf(body, sizeof(body), "%s\n%s\n", ISS_L1, ISS_L2);
    TEST_ASSERT_EQUAL(1, tleParseResponse(body, 25544, l1, l2));
    // Yanlış uydu, bozuk, yok
    TEST_ASSERT_EQUAL(-1, tleParseResponse(body, 39522, l1, l2));
    TEST_ASSERT_EQUAL(0, tleParseResponse("No GP data found", 12345, l1, l2));
    TEST_ASSERT_EQUAL(-1, tleParseResponse("<html>hata</html>", 25544, l1, l2));
    TEST_ASSERT_EQUAL(-1, tleParseResponse("", 25544, l1, l2));
    snprintf(body, sizeof(body), "ISS\r\n%s\r\n", ISS_L1);         // eksik satır
    TEST_ASSERT_EQUAL(-1, tleParseResponse(body, 25544, l1, l2));
}

// Sahte uydu: el(t) = 50 sin(2π (t - 1000)/5400) - 30 ; az = t mod 360
// Ufuk üstü: sin > 0.6 -> her 5400 sn'de bir geçiş, tepe 20°, süre
// 5400 * (π - 2 asin 0.6)/(2π) = 1913 sn.
static bool fakeLook(void *, int64_t t, double *az, double *el) {
    *el = 50.0 * sin(2 * 3.14159265358979 * (double)(t - 1000) / 5400.0) - 30.0;
    *az = fmod((double)t, 360.0);
    return true;
}

static void test_gecis_arama_bilinen() {
    SatPass p[10];
    const double a = asin(0.6) / (2 * 3.14159265358979) * 5400.0;   // ~579.4 sn
    int n = spFindPasses(fakeLook, nullptr, 0, 5400 * 3, 60, 10.0, p, 10);
    TEST_ASSERT_EQUAL(3, n);
    for (int i = 0; i < n; i++) {
        double aos = 1000 + a + 5400.0 * i, tmax = 1000 + 1350 + 5400.0 * i, los = 1000 + 2700 - a + 5400.0 * i;
        TEST_ASSERT_TRUE(fabs((double)p[i].aos - aos) <= 1.0);
        TEST_ASSERT_TRUE(fabs((double)p[i].los - los) <= 1.0);
        TEST_ASSERT_TRUE(fabs((double)p[i].tmax - tmax) <= 1.0);
        TEST_ASSERT_FLOAT_WITHIN(0.01f, 20.0f, p[i].maxEl);
        TEST_ASSERT_FLOAT_WITHIN(0.01f, (float)fmod((double)p[i].aos, 360.0), p[i].azAos);
        TEST_ASSERT_FALSE(p[i].inProgress);
    }
    // Eşik tepe açısının üstündeyse geçiş yok
    TEST_ASSERT_EQUAL(0, spFindPasses(fakeLook, nullptr, 0, 5400 * 3, 60, 25.0, p, 10));
    // maxOut sınırı
    TEST_ASSERT_EQUAL(2, spFindPasses(fakeLook, nullptr, 0, 5400 * 3, 60, 0.0, p, 2));
    // Başlangıçta ufkun üstünde: aos = t0, inProgress
    n = spFindPasses(fakeLook, nullptr, 2000, 5400 * 2, 30, 0.0, p, 10);
    TEST_ASSERT_TRUE(n >= 1);
    TEST_ASSERT_TRUE(p[0].inProgress);
    TEST_ASSERT_EQUAL(2000, (int)p[0].aos);
    TEST_ASSERT_TRUE(fabs((double)p[0].tmax - 2350) <= 1.0);
    // Geçersiz girdi
    TEST_ASSERT_EQUAL(0, spFindPasses(fakeLook, nullptr, 100, 50, 60, 0, p, 10));
    TEST_ASSERT_EQUAL(0, spFindPasses(nullptr, nullptr, 0, 100, 60, 0, p, 10));
}

static bool failLook(void *, int64_t, double *, double *) { return false; }

static void test_gecis_arama_hata() {
    SatPass p[2];
    TEST_ASSERT_EQUAL(-1, spFindPasses(failLook, nullptr, 0, 1000, 60, 0, p, 2));
}

static void test_pusula_geo_hatirlatma() {
    TEST_ASSERT_EQUAL_STRING("K", spCompass8(0));
    TEST_ASSERT_EQUAL_STRING("K", spCompass8(359));
    TEST_ASSERT_EQUAL_STRING("K", spCompass8(22.4));
    TEST_ASSERT_EQUAL_STRING("KD", spCompass8(22.5));
    TEST_ASSERT_EQUAL_STRING("D", spCompass8(90));
    TEST_ASSERT_EQUAL_STRING("GD", spCompass8(135));
    TEST_ASSERT_EQUAL_STRING("G", spCompass8(180));
    TEST_ASSERT_EQUAL_STRING("GB", spCompass8(225));
    TEST_ASSERT_EQUAL_STRING("B", spCompass8(270));
    TEST_ASSERT_EQUAL_STRING("KB", spCompass8(315));
    TEST_ASSERT_EQUAL_STRING("B", spCompass8(-90));
    // Türksat 42°D, KN40GX: el 40.65°, az 159.95° (bağımsız hesap: ECEF vektörü -> yerel
    // doğu/kuzey/yukarı, küresel Dünya R 6378.137, GEO 42164 km; aynı yöntem KN41GX için
    // eski beklenen 39.61° / 160.31°'yi verir)
    double az, el;
    spGeoLook(42.0, MY_LAT, MY_LON, &az, &el);
    TEST_ASSERT_DOUBLE_WITHIN(0.15, 40.65, el);
    TEST_ASSERT_DOUBLE_WITHIN(0.15, 159.95, az);
    // Tam güneyde (aynı boylam): az 180, el = 90 - enlem - paralaks (KN40GX: 42.63°)
    spGeoLook(MY_LON, MY_LAT, MY_LON, &az, &el);
    TEST_ASSERT_DOUBLE_WITHIN(0.01, 180.0, az);
    TEST_ASSERT_TRUE(el > 42.0 && el < 43.5);
    // Ufkun altı (çok batıda)
    spGeoLook(-80.0, MY_LAT, MY_LON, &az, &el);
    TEST_ASSERT_TRUE(el < 0);
    // Hatırlatma
    TEST_ASSERT_FALSE(spReminderDue(1000 - 301, 1000, 5));
    TEST_ASSERT_TRUE(spReminderDue(1000 - 300, 1000, 5));
    TEST_ASSERT_TRUE(spReminderDue(999, 1000, 5));
    TEST_ASSERT_FALSE(spReminderDue(1000, 1000, 5));
    TEST_ASSERT_EQUAL(0, spClampEl(-4));
    TEST_ASSERT_EQUAL(60, spClampEl(90));
    TEST_ASSERT_EQUAL(1, spClampRemMin(0));
    TEST_ASSERT_EQUAL(60, spClampRemMin(600));
}

#ifdef SP_WITH_SGP4
// 2026-12-06 00:00 UTC
static const int64_t T0 = 1796515200;

static void test_sgp4_turksat_geo() {
    void *mem = malloc(satPropSize());
    SatProp *sp = (SatProp *)mem;
    TEST_ASSERT_TRUE(satPropInit(sp, T4A_L1, T4A_L2, MY_LAT, MY_LON, 50));
    double az, el, gaz, gel;
    TEST_ASSERT_TRUE(satPropLook(sp, T0, &az, &el));
    spGeoLook(42.0, MY_LAT, MY_LON, &gaz, &gel);
    char msg[96];
    snprintf(msg, sizeof(msg), "SGP4 az %.2f el %.2f, formül az %.2f el %.2f", az, el, gaz, gel);
    TEST_MESSAGE(msg);
    // Türksat 4A 42°D ± 0.1° istasyon tutma; formül küresel Dünya -> ±0.5°
    TEST_ASSERT_DOUBLE_WITHIN(0.6, gaz, az);
    TEST_ASSERT_DOUBLE_WITHIN(0.6, gel, el);
    // GEO: 6 saat sonra da aynı yerde
    double az2, el2;
    TEST_ASSERT_TRUE(satPropLook(sp, T0 + 6 * 3600, &az2, &el2));
    TEST_ASSERT_DOUBLE_WITHIN(0.2, az, az2);
    TEST_ASSERT_DOUBLE_WITHIN(0.2, el, el2);
    free(mem);
}

static void test_sgp4_iss_gecisleri() {
    void *mem = malloc(satPropSize());
    SatProp *sp = (SatProp *)mem;
    TEST_ASSERT_TRUE(satPropInit(sp, ISS_L1, ISS_L2, MY_LAT, MY_LON, 50));
    SatPass p[16];
    int n = spFindPasses(satPropLookCb, sp, T0, T0 + 86400, 60, 0.0, p, 16);
    char msg[128];
    snprintf(msg, sizeof(msg), "ISS 24 saatte %d geçiş (>0°), ilk aos %lld tepe %.1f", n,
             (long long)(n ? p[0].aos : 0), n ? p[0].maxEl : 0.0f);
    TEST_MESSAGE(msg);
    // ISS (51.6° eğim) 41°K'den günde ~4-7 görünür geçiş
    TEST_ASSERT_TRUE(n >= 3 && n <= 8);
    for (int i = 0; i < n; i++) {
        double az, el;
        // AOS'ta ufukta, bir saniye önce altında
        TEST_ASSERT_TRUE(satPropLook(sp, p[i].aos, &az, &el));
        TEST_ASSERT_TRUE(el > 0 && el < 0.2);
        TEST_ASSERT_TRUE(satPropLook(sp, p[i].aos - 1, &az, &el));
        TEST_ASSERT_TRUE(el <= 0);
        // Süre 2-12 dk, tepe aralıkta ve en yüksek
        int64_t d = p[i].los - p[i].aos;
        TEST_ASSERT_TRUE(d > 60 && d < 12 * 60);
        TEST_ASSERT_TRUE(p[i].tmax > p[i].aos && p[i].tmax < p[i].los);
        double e1, e2;
        satPropLook(sp, p[i].tmax - 20, &az, &e1);
        satPropLook(sp, p[i].tmax + 20, &az, &e2);
        TEST_ASSERT_TRUE(p[i].maxEl >= e1 && p[i].maxEl >= e2);
        TEST_ASSERT_TRUE(p[i].maxEl < 90);
        if (i) TEST_ASSERT_TRUE(p[i].aos > p[i - 1].los);
    }
    // Eşik 20°: daha az ya da eşit geçiş, hepsi >= 20
    SatPass q[16];
    int m = spFindPasses(satPropLookCb, sp, T0, T0 + 86400, 60, 20.0, q, 16);
    TEST_ASSERT_TRUE(m <= n);
    for (int i = 0; i < m; i++) TEST_ASSERT_TRUE(q[i].maxEl >= 20.0f);
    // Başlatılmamış/başarısız yayılımda bakış false döner
    memset(sp, 0, satPropSize());
    double az, el;
    TEST_ASSERT_FALSE(satPropLook(sp, T0, &az, &el));
    TEST_ASSERT_FALSE(satPropLook(nullptr, T0, &az, &el));
    free(mem);
}
#endif

static void test_maske_goc_yeni_uydu() {
    int itu = spIndexOfNorad(35935);
    TEST_ASSERT_EQUAL_INT(SP_LEGACY_COUNT, itu);              // sona eklendi
    uint32_t eski = 0x1FBFFu;                                  // 17 bitlik eski kayıt (AO-91 kapalı)
    uint32_t yeni = spMigrateOnMask(eski, SP_LEGACY_COUNT);
    TEST_ASSERT_TRUE((yeni >> itu) & 1);                       // yeni uydu varsayılanıyla açık
    TEST_ASSERT_EQUAL_HEX32(eski, yeni & ((1u << SP_LEGACY_COUNT) - 1));   // eski bitler aynı
    // Güncel sayıyla kaydedilmiş maskede kullanıcının kapattığı yeni uydu kapalı kalır
    uint32_t kapali = yeni & ~(1u << itu);
    TEST_ASSERT_EQUAL_HEX32(kapali, spMigrateOnMask(kapali, SAT_COUNT));
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_katalog);
    RUN_TEST(test_maske_goc_yeni_uydu);
    RUN_TEST(test_tle_saglama_ve_alanlar);
    RUN_TEST(test_tle_yanit_ayristirma);
    RUN_TEST(test_gecis_arama_bilinen);
    RUN_TEST(test_gecis_arama_hata);
    RUN_TEST(test_pusula_geo_hatirlatma);
#ifdef SP_WITH_SGP4
    RUN_TEST(test_sgp4_turksat_geo);
    RUN_TEST(test_sgp4_iss_gecisleri);
#endif
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
