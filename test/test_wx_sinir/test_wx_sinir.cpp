// =====================================================================
//  lib/wxparse sınır testleri (test-muhendisi, bağımsız doğrulama)
//  - eksik/null alanlar, saatlik dizide "şimdi" bulunamazsa davranış,
//  - pusula NaN/sonsuz, rüzgar yönü 360 -> 0,
//  - kesilmiş yanıtın her öneki TAM BOYUTLU tamponda (taşma ASan ile görülür)
//  Çalıştırma: pio test -e native -f test_wx_sinir
// =====================================================================
#include <unity.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "wxparse.h"
#include "../test_weather/fixture_openmeteo.h"

void setUp() {}
void tearDown() {}

// current.weather_code null: başlıkta "en az sıcaklık + kod" şartı -> false
// (eski veri korunur, ekranda hata). Davranış belgelenir.
static void test_current_kod_null_ise_gecersiz() {
    WxData d;
    TEST_ASSERT_FALSE(wxParseOpenMeteo("{\"current\":{\"temperature_2m\":5.0,\"weather_code\":null}}", d));
    TEST_ASSERT_FALSE(d.valid);
}

// İsteğe bağlı current alanları null -> "yok" değerleri, ayrıştırma geçerli
static void test_current_istege_bagli_null() {
    const char *j = "{\"current\":{\"time\":\"2026-12-05T10:00\",\"temperature_2m\":-1.5,"
                    "\"relative_humidity_2m\":null,\"apparent_temperature\":null,\"is_day\":null,"
                    "\"weather_code\":0,\"pressure_msl\":null,\"wind_speed_10m\":null,"
                    "\"wind_direction_10m\":null}}";
    WxData d;
    TEST_ASSERT_TRUE(wxParseOpenMeteo(j, d));
    TEST_ASSERT_EQUAL(-1, d.humidity);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -1.5f, d.feels);
    TEST_ASSERT_TRUE(d.isDay);                 // bilinmiyorsa gündüz
    TEST_ASSERT_TRUE(d.pressure < 0);
    TEST_ASSERT_TRUE(d.windKmh < 0);
    TEST_ASSERT_EQUAL(-1, d.windDir);
    TEST_ASSERT_EQUAL_STRING("-", wxCompass8(d.windDir));
    TEST_ASSERT_EQUAL(0, d.nHours);
    TEST_ASSERT_FALSE(d.dailyValid);
}

static void test_ruzgar_yonu_360_sifir_olur() {
    WxData d;
    TEST_ASSERT_TRUE(wxParseOpenMeteo(
        "{\"current\":{\"temperature_2m\":1,\"weather_code\":1,\"wind_direction_10m\":360}}", d));
    TEST_ASSERT_EQUAL(0, d.windDir);
    TEST_ASSERT_EQUAL_STRING("K", wxCompass8(d.windDir));
}

static void test_pusula_nan_sonsuz() {
    TEST_ASSERT_EQUAL_STRING("-", wxCompass8(NAN));
    TEST_ASSERT_EQUAL_STRING("-", wxCompass8(INFINITY));
    TEST_ASSERT_EQUAL_STRING("-", wxCompass8(-INFINITY));
    TEST_ASSERT_EQUAL_STRING("B", wxCompass8(1e9));     // fmod: 1e9 % 360 = 280 -> B
}

// Saatlik +3. saatte sıcaklık null: sonraki saatler geçerli olsa da liste orada
// biter (nHours 0). Davranış belgelenir (düşük önem: ekranda "--").
static void test_saatlik_null_sonrakileri_keser() {
    const char *j =
        "{\"current\":{\"time\":\"2026-12-05T09:45\",\"temperature_2m\":5,\"weather_code\":3},"
        "\"hourly\":{\"time\":[\"2026-12-05T09:00\",\"2026-12-05T10:00\",\"2026-12-05T11:00\","
        "\"2026-12-05T12:00\",\"2026-12-05T13:00\",\"2026-12-05T14:00\",\"2026-12-05T15:00\"],"
        "\"temperature_2m\":[5,5,5,null,5,5,6]}}";
    WxData d;
    TEST_ASSERT_TRUE(wxParseOpenMeteo(j, d));
    TEST_ASSERT_EQUAL(0, d.nHours);
}

// Şimdiki saat dizide yoksa i0 = 0 kabul edilir (sessizce dizinin başı)
static void test_simdiki_saat_dizide_yoksa_bastan() {
    const char *j =
        "{\"current\":{\"time\":\"2026-12-05T20:15\",\"temperature_2m\":5,\"weather_code\":3},"
        "\"hourly\":{\"time\":[\"2026-12-05T09:00\",\"2026-12-05T10:00\",\"2026-12-05T11:00\","
        "\"2026-12-05T12:00\"],\"temperature_2m\":[1,2,3,4]}}";
    WxData d;
    TEST_ASSERT_TRUE(wxParseOpenMeteo(j, d));
    TEST_ASSERT_EQUAL(1, d.nHours);
    TEST_ASSERT_EQUAL_STRING("12:00", d.hours[0].hhmm);   // 20:00 değil, 09:00+3
}

// Kısa / bozuk saat metni okunmaz, taşma yok
static void test_saat_metni_kisa() {
    const char *j =
        "{\"current\":{\"time\":\"2026-12-05T09:45\",\"temperature_2m\":5,\"weather_code\":3},"
        "\"hourly\":{\"time\":[\"2026-12-05T09:00\",\"a\",\"b\",\"12\"],\"temperature_2m\":[1,2,3,4]}}";
    WxData d;
    TEST_ASSERT_TRUE(wxParseOpenMeteo(j, d));
    TEST_ASSERT_EQUAL(0, d.nHours);
}

// Çok uzun current.time: o.time[17]'ye kesilir, taşma yok
static void test_uzun_time_kesilir() {
    char j[600];
    char longT[300];
    memset(longT, 'X', sizeof(longT) - 1);
    longT[sizeof(longT) - 1] = 0;
    snprintf(j, sizeof(j), "{\"current\":{\"time\":\"%s\",\"temperature_2m\":1,\"weather_code\":0}}", longT);
    WxData d;
    TEST_ASSERT_TRUE(wxParseOpenMeteo(j, d));
    TEST_ASSERT_EQUAL(16, (int)strlen(d.time));
}

// Her önek, TAM BOYUTLU ayrı yığın bloğunda (sonrasında bayt yok): ASan /
// bellek denetleyicisiyle derlenince dışarı okuma yakalanır
static void test_kesik_onekler_tam_boyutlu_tampon() {
    size_t n = strlen(FIXTURE_OPENMETEO);
    WxData d;
    for (size_t k = 0; k <= n; k++) {
        char *b = (char *)malloc(k + 1);
        TEST_ASSERT_NOT_NULL(b);
        memcpy(b, FIXTURE_OPENMETEO, k);
        b[k] = 0;
        if (wxParseOpenMeteo(b, d)) TEST_ASSERT_TRUE(d.nHours >= 0 && d.nHours <= WX_HOURS);
        char r[16];
        wxParseError(b, r, sizeof(r));
        free(b);
    }
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_current_kod_null_ise_gecersiz);
    RUN_TEST(test_current_istege_bagli_null);
    RUN_TEST(test_ruzgar_yonu_360_sifir_olur);
    RUN_TEST(test_pusula_nan_sonsuz);
    RUN_TEST(test_saatlik_null_sonrakileri_keser);
    RUN_TEST(test_simdiki_saat_dizide_yoksa_bastan);
    RUN_TEST(test_saat_metni_kisa);
    RUN_TEST(test_uzun_time_kesilir);
    RUN_TEST(test_kesik_onekler_tam_boyutlu_tampon);
    return UNITY_END();
}
