// =====================================================================
//  lib/wxparse birim testleri (Unity): Open-Meteo JSON ayrıştırma,
//  WMO -> Türkçe metin, derece -> pusula, istek adresi
//  Fixture: gerçek yanıt (test/fixtures/openmeteo_2026-12-05.json)
// =====================================================================
#include <unity.h>
#include <string.h>
#include "wxparse.h"
#include "hamcalc.h"
#include "fixture_openmeteo.h"

void setUp() {}
void tearDown() {}

static void test_gercek_yanit_current() {
    WxData d;
    TEST_ASSERT_TRUE(wxParseOpenMeteo(FIXTURE_OPENMETEO, d));
    TEST_ASSERT_TRUE(d.valid);
    TEST_ASSERT_EQUAL_STRING("2026-12-05T09:45", d.time);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.1f, d.temp);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -2.3f, d.feels);
    TEST_ASSERT_EQUAL(81, d.humidity);
    TEST_ASSERT_EQUAL(3, d.code);
    TEST_ASSERT_TRUE(d.isDay);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 38.6f, d.windKmh);
    TEST_ASSERT_EQUAL(3, d.windDir);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 1029.5f, d.pressure);
    // "current_units" bloğu "current" sanılmamalı (ondaki değerler metin)
    TEST_ASSERT_EQUAL_STRING("Kapalı", wxCodeText(d.code));
    TEST_ASSERT_EQUAL_STRING("K", wxCompass8(d.windDir));
}

static void test_gercek_yanit_gunluk_ve_saatlik() {
    WxData d;
    TEST_ASSERT_TRUE(wxParseOpenMeteo(FIXTURE_OPENMETEO, d));
    TEST_ASSERT_TRUE(d.dailyValid);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 4.7f, d.tMin);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 6.9f, d.tMax);
    TEST_ASSERT_EQUAL(68, d.popMax);
    TEST_ASSERT_EQUAL(4, d.nHours);
    // saatlik dizi 09:00'dan başlıyor (forecast_hours=13): +3, +6, +9, +12
    TEST_ASSERT_EQUAL_STRING("12:00", d.hours[0].hhmm);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 4.8f, d.hours[0].temp);
    TEST_ASSERT_EQUAL(3, d.hours[0].code);
    TEST_ASSERT_EQUAL(0, d.hours[0].pop);
    TEST_ASSERT_EQUAL_STRING("15:00", d.hours[1].hhmm);
    TEST_ASSERT_EQUAL(8, d.hours[1].pop);
    TEST_ASSERT_EQUAL_STRING("18:00", d.hours[2].hhmm);
    TEST_ASSERT_EQUAL(23, d.hours[2].pop);
    TEST_ASSERT_EQUAL_STRING("21:00", d.hours[3].hhmm);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.7f, d.hours[3].temp);
    TEST_ASSERT_EQUAL(80, d.hours[3].code);
    TEST_ASSERT_EQUAL(58, d.hours[3].pop);
    TEST_ASSERT_EQUAL_STRING("Hafif sağanak", wxCodeText(d.hours[3].code));
}

// forecast_hours yoksayılırsa: dizi 00:00'dan başlar, o anki saat bulunmalı
static void test_saatlik_dizi_gece_yarisindan() {
    const char *j =
        "{ \"current\" : { \"time\" : \"2026-07-01T02:30\", \"temperature_2m\" : 21.5, \"weather_code\" : 0 },\n"
        "  \"hourly\": {\"time\":[\"2026-07-01T00:00\",\"2026-07-01T01:00\",\"2026-07-01T02:00\",\"2026-07-01T03:00\","
        "\"2026-07-01T04:00\",\"2026-07-01T05:00\",\"2026-07-01T06:00\",\"2026-07-01T07:00\",\"2026-07-01T08:00\"],"
        "\"temperature_2m\":[20,19.5,19,18.5,18,17.5,17,18,20],"
        "\"weather_code\":[0,0,0,1,1,2,2,null,3],"
        "\"precipitation_probability\":[0,0,0,0,0,0,5,10,null]} }";
    WxData d;
    TEST_ASSERT_TRUE(wxParseOpenMeteo(j, d));
    TEST_ASSERT_FALSE(d.dailyValid);            // daily yok
    TEST_ASSERT_EQUAL(-1, d.popMax);
    TEST_ASSERT_EQUAL(-1, d.humidity);          // eksik alanlar "yok"
    TEST_ASSERT_EQUAL(-1, d.windDir);
    TEST_ASSERT_TRUE(d.windKmh < 0);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 21.5f, d.feels);   // hissedilen yoksa sıcaklık
    // i0 = 2 (02:00): 05:00 ve 08:00; 11:00 dizide yok -> 2 sütun
    TEST_ASSERT_EQUAL(2, d.nHours);
    TEST_ASSERT_EQUAL_STRING("05:00", d.hours[0].hhmm);
    TEST_ASSERT_EQUAL(2, d.hours[0].code);
    TEST_ASSERT_EQUAL_STRING("08:00", d.hours[1].hhmm);
    TEST_ASSERT_EQUAL(3, d.hours[1].code);
    TEST_ASSERT_EQUAL(-1, d.hours[1].pop);      // null
}

static void test_hata_ve_bozuk_girdi() {
    const char *e = "{\"error\":true,\"reason\":\"Latitude must be in range of -90 to 90\\u00b0. Given: 100.0.\"}";
    WxData d;
    TEST_ASSERT_FALSE(wxParseOpenMeteo(e, d));
    TEST_ASSERT_FALSE(d.valid);
    char r[32];
    TEST_ASSERT_TRUE(wxParseError(e, r, sizeof(r)));
    TEST_ASSERT_EQUAL_STRING_LEN("Latitude must be in range", r, 25);
    TEST_ASSERT_TRUE(strlen(r) < sizeof(r));
    TEST_ASSERT_FALSE(wxParseError(FIXTURE_OPENMETEO, r, sizeof(r)));

    TEST_ASSERT_FALSE(wxParseOpenMeteo(nullptr, d));
    TEST_ASSERT_FALSE(wxParseOpenMeteo("", d));
    TEST_ASSERT_FALSE(wxParseOpenMeteo("<html>502 Bad Gateway</html>", d));
    TEST_ASSERT_FALSE(wxParseOpenMeteo("{\"current\":{\"temperature_2m\":null,\"weather_code\":3}}", d));
    TEST_ASSERT_FALSE(wxParseOpenMeteo("{\"current\":{\"temperature_2m\":\"5\",\"weather_code\":3}}", d));
    // Yarıda kesilmiş yanıtın her öneki: çökme ya da taşma yok
    size_t n = strlen(FIXTURE_OPENMETEO);
    static char buf[4096];
    TEST_ASSERT_TRUE(n < sizeof(buf));
    int okCount = 0;
    for (size_t k = 0; k < n; k++) {
        memcpy(buf, FIXTURE_OPENMETEO, k);
        buf[k] = 0;
        if (wxParseOpenMeteo(buf, d)) {
            okCount++;
            TEST_ASSERT_TRUE(d.nHours >= 0 && d.nHours <= WX_HOURS);
        }
    }
    TEST_ASSERT_TRUE(okCount >= 0);
}

static void test_anahtar_dizede_ve_ic_icede() {
    // "temperature_2m" bir dize içinde ve iç nesnede geçiyor; yalnız üst seviye sayılır
    const char *j = "{\"note\":\"\\\"current\\\":{\\\"temperature_2m\\\":99}\","
                    "\"x\":{\"current\":{\"temperature_2m\":88,\"weather_code\":1}},"
                    "\"current\":{\"meta\":{\"temperature_2m\":77},\"temperature_2m\":-3.4,\"weather_code\":71}}";
    WxData d;
    TEST_ASSERT_TRUE(wxParseOpenMeteo(j, d));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -3.4f, d.temp);
    TEST_ASSERT_EQUAL(71, d.code);
    TEST_ASSERT_EQUAL(0, d.nHours);
}

static void test_wmo_metin_ve_sinif() {
    TEST_ASSERT_EQUAL_STRING("Açık", wxCodeText(0));
    TEST_ASSERT_EQUAL_STRING("Parçalı bulutlu", wxCodeText(2));
    TEST_ASSERT_EQUAL_STRING("Kapalı", wxCodeText(3));
    TEST_ASSERT_EQUAL_STRING("Sis", wxCodeText(45));
    TEST_ASSERT_EQUAL_STRING("Çisenti", wxCodeText(53));
    TEST_ASSERT_EQUAL_STRING("Yağmur", wxCodeText(63));
    TEST_ASSERT_EQUAL_STRING("Sağanak", wxCodeText(81));
    TEST_ASSERT_EQUAL_STRING("Kar", wxCodeText(73));
    TEST_ASSERT_EQUAL_STRING("Gök gürültülü", wxCodeText(95));
    TEST_ASSERT_EQUAL_STRING("Gök gürültülü, dolu", wxCodeText(99));
    TEST_ASSERT_EQUAL_STRING("Bilinmiyor", wxCodeText(42));
    TEST_ASSERT_EQUAL_STRING("Bilinmiyor", wxCodeText(-1));
    // Tüm bilinen kodlar "Bilinmiyor" dışında bir metin ve sınıf alır
    static const int codes[] = {0, 1, 2, 3, 45, 48, 51, 53, 55, 56, 57, 61, 63, 65, 66, 67,
                                71, 73, 75, 77, 80, 81, 82, 85, 86, 95, 96, 99};
    for (size_t i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) {
        TEST_ASSERT_TRUE(strcmp(wxCodeText(codes[i]), "Bilinmiyor") != 0);
        TEST_ASSERT_TRUE(wxCodeClass(codes[i]) != WXC_UNKNOWN);
        TEST_ASSERT_TRUE(strlen(wxCodeText(codes[i])) <= 24);   // ekranda ~210 px
    }
    TEST_ASSERT_EQUAL(WXC_CLEAR, wxCodeClass(0));
    TEST_ASSERT_EQUAL(WXC_PARTLY, wxCodeClass(1));
    TEST_ASSERT_EQUAL(WXC_CLOUDY, wxCodeClass(3));
    TEST_ASSERT_EQUAL(WXC_FOG, wxCodeClass(48));
    TEST_ASSERT_EQUAL(WXC_DRIZZLE, wxCodeClass(55));
    TEST_ASSERT_EQUAL(WXC_RAIN, wxCodeClass(82));
    TEST_ASSERT_EQUAL(WXC_SNOW, wxCodeClass(86));
    TEST_ASSERT_EQUAL(WXC_STORM, wxCodeClass(95));
    TEST_ASSERT_EQUAL(WXC_UNKNOWN, wxCodeClass(4));
    TEST_ASSERT_TRUE(wxClassColor(WXC_CLEAR) != wxClassColor(WXC_RAIN));
}

static void test_pusula() {
    TEST_ASSERT_EQUAL_STRING("K", wxCompass8(0));
    TEST_ASSERT_EQUAL_STRING("K", wxCompass8(22.4));
    TEST_ASSERT_EQUAL_STRING("KD", wxCompass8(22.5));
    TEST_ASSERT_EQUAL_STRING("KD", wxCompass8(45));
    TEST_ASSERT_EQUAL_STRING("D", wxCompass8(90));
    TEST_ASSERT_EQUAL_STRING("GD", wxCompass8(135));
    TEST_ASSERT_EQUAL_STRING("G", wxCompass8(180));
    TEST_ASSERT_EQUAL_STRING("GB", wxCompass8(225));
    TEST_ASSERT_EQUAL_STRING("B", wxCompass8(270));
    TEST_ASSERT_EQUAL_STRING("KB", wxCompass8(315));
    TEST_ASSERT_EQUAL_STRING("KB", wxCompass8(337.4));
    TEST_ASSERT_EQUAL_STRING("K", wxCompass8(337.5));
    TEST_ASSERT_EQUAL_STRING("K", wxCompass8(359.9));
    TEST_ASSERT_EQUAL_STRING("K", wxCompass8(360));
    TEST_ASSERT_EQUAL_STRING("KD", wxCompass8(765));
    TEST_ASSERT_EQUAL_STRING("-", wxCompass8(-1));
}

static void test_yuvarlama() {
    TEST_ASSERT_EQUAL(5, wxRoundTemp(5.1f));
    TEST_ASSERT_EQUAL(-2, wxRoundTemp(-2.3f));
    TEST_ASSERT_EQUAL(-3, wxRoundTemp(-2.5f));
    TEST_ASSERT_EQUAL(3, wxRoundTemp(2.5f));
    TEST_ASSERT_EQUAL(0, wxRoundTemp(-0.4f));
}

static void test_istek_adresi() {
    double lat, lon;
    TEST_ASSERT_TRUE(locToLatLon("KN41GX", lat, lon));
    char u[600];
    size_t n = wxBuildUrl(u, sizeof(u), "https://api.open-meteo.com/v1/forecast", lat, lon);
    TEST_ASSERT_TRUE(n > 0 && n == strlen(u));
    TEST_ASSERT_NOT_NULL(strstr(u, "https://api.open-meteo.com/v1/forecast?latitude=41.98&longitude=28.54&"));
    TEST_ASSERT_NOT_NULL(strstr(u, "timezone=Europe%2FIstanbul"));
    TEST_ASSERT_NOT_NULL(strstr(u, "forecast_hours=13"));
    TEST_ASSERT_NOT_NULL(strstr(u, "weather_code"));
    TEST_ASSERT_NOT_NULL(strstr(u, "precipitation_probability_max"));
    TEST_ASSERT_NULL(strchr(u, ' '));
    // güney/batı yarıküre
    wxBuildUrl(u, sizeof(u), "http://x/f", -33.856, -151.2149);
    TEST_ASSERT_NOT_NULL(strstr(u, "latitude=-33.86&longitude=-151.21"));
    // küçük tampon: boş
    char s[40];
    TEST_ASSERT_EQUAL(0, (int)wxBuildUrl(s, sizeof(s), "https://api.open-meteo.com/v1/forecast", lat, lon));
    TEST_ASSERT_EQUAL_STRING("", s);
}

// ---- İkon eşlemesi (madde 12) ----
static void test_ikon_eslemesi() {
    TEST_ASSERT_EQUAL(WXI_CLEAR_DAY,   wxIconFor(0, true));
    TEST_ASSERT_EQUAL(WXI_CLEAR_NIGHT, wxIconFor(0, false));
    TEST_ASSERT_EQUAL(WXI_FEW_DAY,     wxIconFor(1, true));
    TEST_ASSERT_EQUAL(WXI_PARTLY_NIGHT,wxIconFor(2, false));
    TEST_ASSERT_EQUAL(WXI_OVERCAST,    wxIconFor(3, false));      // gece/gündüz aynı
    TEST_ASSERT_EQUAL(WXI_FOG,         wxIconFor(48, true));
    TEST_ASSERT_EQUAL(WXI_DRIZZLE,     wxIconFor(53, true));
    TEST_ASSERT_EQUAL(WXI_SLEET,       wxIconFor(57, true));
    TEST_ASSERT_EQUAL(WXI_SLEET,       wxIconFor(66, false));
    TEST_ASSERT_EQUAL(WXI_RAIN,        wxIconFor(65, true));
    TEST_ASSERT_EQUAL(WXI_SHOWERS_DAY, wxIconFor(80, true));
    TEST_ASSERT_EQUAL(WXI_SHOWERS_NIGHT, wxIconFor(82, false));
    TEST_ASSERT_EQUAL(WXI_SNOW,        wxIconFor(77, true));
    TEST_ASSERT_EQUAL(WXI_SNOW_SHOWERS_NIGHT, wxIconFor(86, false));
    TEST_ASSERT_EQUAL(WXI_THUNDER,     wxIconFor(95, true));
    TEST_ASSERT_EQUAL(WXI_HAIL,        wxIconFor(99, false));
    // bilinmeyen kodlar -> "?"
    const int bad[] = {-1, 4, 44, 50, 58, 60, 68, 70, 78, 79, 83, 84, 87, 94, 97, 98, 100, 1000};
    for (int c : bad) TEST_ASSERT_EQUAL_MESSAGE(WXI_UNKNOWN, wxIconFor(c, true), "bilinmeyen kod");
    // Open-Meteo'nun belgelediği her WMO kodunun ikonu, metni ve sınıfı var;
    // ikonu olan her kod da bu listede (wxCodeClass aralıkla baktığı için ters yön yok)
    const int wmo[] = {0, 1, 2, 3, 45, 48, 51, 53, 55, 56, 57, 61, 63, 65, 66, 67,
                       71, 73, 75, 77, 80, 81, 82, 85, 86, 95, 96, 99};
    for (int c : wmo) {
        TEST_ASSERT_TRUE_MESSAGE(wxIconFor(c, true) != WXI_UNKNOWN && wxIconFor(c, false) != WXI_UNKNOWN, "wmo ikon");
        TEST_ASSERT_TRUE_MESSAGE(wxCodeClass(c) != WXC_UNKNOWN, "wmo sinif");
        TEST_ASSERT_TRUE_MESSAGE(strcmp(wxCodeText(c), "Bilinmiyor") != 0, "wmo metin");
    }
    int known = 0;
    for (int c = -5; c < 120; c++) known += wxIconFor(c, true) != WXI_UNKNOWN;
    TEST_ASSERT_EQUAL((int)(sizeof(wmo) / sizeof(wmo[0])), known);
}

static void test_ikon_parcalari_ve_adlar() {
    for (int i = 0; i < WXI_COUNT; i++) {
        WxIcon ic = (WxIcon)i;
        WxIconParts p = wxIconParts(ic);
        // en az bir parça çizilir
        TEST_ASSERT_TRUE(p.unknown || p.body != WXB_NONE || p.cloud != WXCL_NONE);
        // yağış ve şimşek bulutsuz olmaz
        if (p.precip != WXP_NONE || p.bolt || p.fog) TEST_ASSERT_TRUE(p.cloud != WXCL_NONE);
        TEST_ASSERT_TRUE(strlen(wxIconName(ic)) > 0);
        TEST_ASSERT_TRUE(strlen(wxIconEmoji(ic)) >= 3);           // UTF-8 çok baytlı
        for (const char *c = wxIconName(ic); *c; c++)             // JSON'da kaçış gerekmez
            TEST_ASSERT_TRUE((*c >= 'a' && *c <= 'z') || *c == '-');
        for (int j = 0; j < i; j++)                               // adlar benzersiz
            TEST_ASSERT_TRUE(strcmp(wxIconName(ic), wxIconName((WxIcon)j)) != 0);
    }
    TEST_ASSERT_EQUAL(WXB_SUN,  wxIconParts(wxIconFor(81, true)).body);
    TEST_ASSERT_EQUAL(WXB_MOON, wxIconParts(wxIconFor(81, false)).body);
    TEST_ASSERT_EQUAL(WXB_NONE, wxIconParts(wxIconFor(63, false)).body);
    TEST_ASSERT_EQUAL(WXP_HAIL, wxIconParts(WXI_HAIL).precip);
    TEST_ASSERT_TRUE(wxIconParts(WXI_HAIL).bolt);
    TEST_ASSERT_TRUE(wxIconParts(WXI_UNKNOWN).unknown);
    TEST_ASSERT_EQUAL_STRING("unknown", wxIconName((WxIcon)200));  // aralık dışı
    TEST_ASSERT_EQUAL_STRING("clear-night", wxIconName(WXI_CLEAR_NIGHT));
}

static void test_saatlik_is_day() {
    const char *js =
        "{\"current\":{\"time\":\"2026-12-05T16:00\",\"temperature_2m\":5,\"weather_code\":0,\"is_day\":1},"
        "\"hourly\":{\"time\":[\"2026-12-05T16:00\",\"2026-12-05T17:00\",\"2026-12-05T18:00\",\"2026-12-05T19:00\","
        "\"2026-12-05T20:00\",\"2026-12-05T21:00\",\"2026-12-05T22:00\"],"
        "\"temperature_2m\":[5,4,4,3,3,2,2],\"weather_code\":[0,0,0,0,0,0,80],"
        "\"is_day\":[1,1,1,0,0,0,0]}}";
    WxData d;
    TEST_ASSERT_TRUE(wxParseOpenMeteo(js, d));
    TEST_ASSERT_TRUE(d.isDay);
    TEST_ASSERT_EQUAL(2, d.nHours);                 // 19:00 ve 22:00
    TEST_ASSERT_EQUAL_STRING("19:00", d.hours[0].hhmm);
    TEST_ASSERT_FALSE(d.hours[0].isDay);
    TEST_ASSERT_EQUAL(WXI_SHOWERS_NIGHT, wxIconFor(d.hours[1].code, d.hours[1].isDay));
    // is_day dizisi yoksa (gerçek eski yanıt) gündüz sayılır
    WxData f;
    TEST_ASSERT_TRUE(wxParseOpenMeteo(FIXTURE_OPENMETEO, f));
    for (int i = 0; i < f.nHours; i++) TEST_ASSERT_TRUE(f.hours[i].isDay);
    // istek adresi saatlik is_day'i ister
    char u[600];
    wxBuildUrl(u, sizeof(u), "https://api.open-meteo.com/v1/forecast", 41.98, 28.54);
    TEST_ASSERT_NOT_NULL(strstr(u, "precipitation_probability,is_day&daily"));
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_gercek_yanit_current);
    RUN_TEST(test_gercek_yanit_gunluk_ve_saatlik);
    RUN_TEST(test_saatlik_dizi_gece_yarisindan);
    RUN_TEST(test_hata_ve_bozuk_girdi);
    RUN_TEST(test_anahtar_dizede_ve_ic_icede);
    RUN_TEST(test_wmo_metin_ve_sinif);
    RUN_TEST(test_pusula);
    RUN_TEST(test_yuvarlama);
    RUN_TEST(test_istek_adresi);
    RUN_TEST(test_ikon_eslemesi);
    RUN_TEST(test_ikon_parcalari_ve_adlar);
    RUN_TEST(test_saatlik_is_day);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
