// test_tm_bagimsiz.cpp — test mühendisinin bağımsız kabul testleri (2026-12-06)
// Kapsam: ekran koruyucu kararı (gece yarısını aşan aralık, NTP yok, sınırlar),
// "HH:MM" ayrıştırma, üst çubuk saati, WMO -> ikon eşlemesinin tamlığı,
// ikon adları/emoji ile üretilen hava JSON'unun geçerliliği, pil eğrisi/durum.
//   & "$HOME\.platformio\penv\Scripts\pio.exe" test -e native -f test_tm_bagimsiz
#include <unity.h>
#include <string.h>
#include "dispset.h"
#include "wxparse.h"
#include "jsonw.h"
#include "battery.h"

void setUp() {}
void tearDown() {}

static int hm(int h, int m) { return h * 60 + m; }

// ---------------- Ekran koruyucu ----------------
static void test_gece_araligi_gece_yarisini_asar() {
    const int s = hm(23, 0), e = hm(7, 0);
    TEST_ASSERT_FALSE(ssInWindow(s, e, hm(22, 59)));
    TEST_ASSERT_TRUE(ssInWindow(s, e, hm(23, 0)));     // başlangıç dahil
    TEST_ASSERT_TRUE(ssInWindow(s, e, hm(23, 59)));
    TEST_ASSERT_TRUE(ssInWindow(s, e, 0));             // gece yarısı
    TEST_ASSERT_TRUE(ssInWindow(s, e, hm(6, 59)));
    TEST_ASSERT_FALSE(ssInWindow(s, e, hm(7, 0)));     // bitiş hariç
    TEST_ASSERT_FALSE(ssInWindow(s, e, hm(12, 0)));
}

static void test_gece_araligi_ayni_gun_ve_bos() {
    TEST_ASSERT_TRUE(ssInWindow(hm(1, 0), hm(5, 0), hm(1, 0)));
    TEST_ASSERT_FALSE(ssInWindow(hm(1, 0), hm(5, 0), hm(5, 0)));
    TEST_ASSERT_FALSE(ssInWindow(hm(1, 0), hm(5, 0), hm(0, 59)));
    for (int t = 0; t < 1440; t += 7) TEST_ASSERT_FALSE(ssInWindow(hm(3, 0), hm(3, 0), t));   // başlangıç == bitiş: boş
}

static void test_ntp_yokken_gece_kurali_ekrani_kapatmaz() {
    // localMin < 0: saat bilinmiyor. Saatlerce dokunulmasa da gece kuralı işlemez.
    TEST_ASSERT_FALSE(ssShouldBeOff(10UL * 3600 * 1000, 0, true, hm(23, 0), hm(7, 0), -1));
    // Süre kuralı ise saatten bağımsız çalışır
    TEST_ASSERT_TRUE(ssShouldBeOff(5UL * 60000, 5, true, hm(23, 0), hm(7, 0), -1));
}

static void test_sure_kurali_sinirlari() {
    TEST_ASSERT_FALSE(ssShouldBeOff(0xFFFFFFFFUL, 0, false, 0, 0, hm(12, 0)));   // 0 = kapalı
    TEST_ASSERT_FALSE(ssShouldBeOff(60000UL - 1, 1, false, 0, 0, hm(12, 0)));
    TEST_ASSERT_TRUE(ssShouldBeOff(60000UL, 1, false, 0, 0, hm(12, 0)));
    // 60 dk üst sınır; 255 girilse de 60 dk'ya kırpılır (taşma yok)
    TEST_ASSERT_TRUE(ssShouldBeOff(60UL * 60000, 255, false, 0, 0, hm(12, 0)));
    TEST_ASSERT_FALSE(ssShouldBeOff(60UL * 60000 - 1, 60, false, 0, 0, hm(12, 0)));
    // lv_disp_get_inactive_time ~49 gün sonra sarar; büyük değerler yine "kapalı"
    TEST_ASSERT_TRUE(ssShouldBeOff(0xFFFFFFF0UL, 1, false, 0, 0, -1));
}

static void test_gece_kurali_dokununca_bir_dakika_acik() {
    const int s = hm(23, 0), e = hm(7, 0), now = hm(2, 30);
    TEST_ASSERT_FALSE(ssShouldBeOff(0, 0, true, s, e, now));                 // dokunuldu: açık
    TEST_ASSERT_FALSE(ssShouldBeOff(SS_NIGHT_IDLE_MS - 1, 0, true, s, e, now));
    TEST_ASSERT_TRUE(ssShouldBeOff(SS_NIGHT_IDLE_MS, 0, true, s, e, now));
    // aralık bitince (07:00) ekran kendiliğinden açılır (süre kuralı kapalıyken)
    TEST_ASSERT_FALSE(ssShouldBeOff(3UL * 3600 * 1000, 0, true, s, e, hm(7, 0)));
    // gece kuralı kapalıyken aralık önemsiz
    TEST_ASSERT_FALSE(ssShouldBeOff(3UL * 3600 * 1000, 0, false, s, e, now));
}

static void test_hhmm_ayristirma() {
    TEST_ASSERT_EQUAL_INT(0, ssParseHHMM("00:00"));
    TEST_ASSERT_EQUAL_INT(1439, ssParseHHMM("23:59"));
    TEST_ASSERT_EQUAL_INT(hm(7, 0), ssParseHHMM("7:00"));    // tek haneli saat kabul
    TEST_ASSERT_EQUAL_INT(-1, ssParseHHMM("24:00"));
    TEST_ASSERT_EQUAL_INT(-1, ssParseHHMM("23:60"));
    TEST_ASSERT_EQUAL_INT(-1, ssParseHHMM("07:0"));
    TEST_ASSERT_EQUAL_INT(-1, ssParseHHMM("007:00"));
    TEST_ASSERT_EQUAL_INT(-1, ssParseHHMM("07:00 "));
    TEST_ASSERT_EQUAL_INT(-1, ssParseHHMM(" 07:00"));
    TEST_ASSERT_EQUAL_INT(-1, ssParseHHMM("07-00"));
    TEST_ASSERT_EQUAL_INT(-1, ssParseHHMM(":00"));
    TEST_ASSERT_EQUAL_INT(-1, ssParseHHMM(""));
    TEST_ASSERT_EQUAL_INT(-1, ssParseHHMM(nullptr));
    TEST_ASSERT_EQUAL_INT(-1, ssParseHHMM("07:000"));
}

// ---------------- Üst çubuk saati: tüm geçişler ----------------
static void test_ust_cubuk_saati_tum_durumlar() {
    TEST_ASSERT_EQUAL_UINT8(HDR_CLK_HIDDEN, hdrClockMode(true, CLK_BOTH));
    TEST_ASSERT_EQUAL_UINT8(HDR_CLK_LOCAL, hdrClockMode(true, CLK_UTC));
    TEST_ASSERT_EQUAL_UINT8(HDR_CLK_UTC, hdrClockMode(true, CLK_LOCAL));
    for (int v = 0; v < 256; v++) TEST_ASSERT_EQUAL_UINT8(HDR_CLK_UTC, hdrClockMode(false, (uint8_t)v));
    // bozuk NVS değeri -> iki saat -> gizli (saat çift gösterilmez)
    TEST_ASSERT_EQUAL_UINT8(HDR_CLK_HIDDEN, hdrClockMode(true, 7));
}

// ---------------- Hava ikonları ----------------
static const int kWmo[] = {0, 1, 2, 3, 45, 48, 51, 53, 55, 56, 57, 61, 63, 65, 66, 67,
                           71, 73, 75, 77, 80, 81, 82, 85, 86, 95, 96, 99};

static void test_wmo_kodlarinin_hepsi_ikonlu() {
    for (unsigned i = 0; i < sizeof(kWmo) / sizeof(kWmo[0]); i++) {
        for (int day = 0; day < 2; day++) {
            WxIcon ic = wxIconFor(kWmo[i], day != 0);
            char msg[32];
            snprintf(msg, sizeof(msg), "WMO %d gunduz=%d", kWmo[i], day);
            TEST_ASSERT_NOT_EQUAL_MESSAGE(WXI_UNKNOWN, ic, msg);
            TEST_ASSERT_LESS_THAN_MESSAGE(WXI_COUNT, ic, msg);
            TEST_ASSERT_FALSE_MESSAGE(wxIconParts(ic).unknown, msg);
        }
    }
    const int bad[] = {-1, 4, 44, 50, 60, 100, 255, 1000};
    for (int b : bad) TEST_ASSERT_EQUAL(WXI_UNKNOWN, wxIconFor(b, true));
    TEST_ASSERT_TRUE(wxIconParts(WXI_UNKNOWN).unknown);
}

static void test_gece_ikonunda_gunes_yok() {
    for (unsigned i = 0; i < sizeof(kWmo) / sizeof(kWmo[0]); i++) {
        WxIconParts n = wxIconParts(wxIconFor(kWmo[i], false));
        WxIconParts d = wxIconParts(wxIconFor(kWmo[i], true));
        TEST_ASSERT_NOT_EQUAL(WXB_SUN, n.body);
        TEST_ASSERT_NOT_EQUAL(WXB_MOON, d.body);
    }
}

static void test_ikon_adlari_benzersiz_ve_json_guvenli() {
    for (int a = 0; a < WXI_COUNT; a++) {
        const char *na = wxIconName((WxIcon)a), *ea = wxIconEmoji((WxIcon)a);
        TEST_ASSERT_NOT_NULL(na);
        TEST_ASSERT_NOT_NULL(ea);
        TEST_ASSERT_TRUE(strlen(na) > 0 && strlen(ea) > 0);
        for (const char *p = ea; *p; p++) {
            unsigned char c = (unsigned char)*p;
            TEST_ASSERT_TRUE(c >= 0x80);          // yalnız UTF-8 çok baytlı dizi
        }
        for (int b = a + 1; b < WXI_COUNT; b++) TEST_ASSERT_TRUE(strcmp(na, wxIconName((WxIcon)b)) != 0);
    }
    TEST_ASSERT_EQUAL_STRING("unknown", wxIconName((WxIcon)200));   // aralık dışı
}

// Küçük JSON doğrulayıcı (RFC 8259 sözdizimi; sayılar basitleştirilmiş)
static const char *jv(const char *p);
static const char *ws(const char *p) { while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++; return p; }
static const char *jstr(const char *p) {
    if (*p != '"') return nullptr;
    for (p++; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c < 0x20) return nullptr;
        if (c == '"') return p + 1;
        if (c == '\\') { p++; if (!*p || !strchr("\"\\/bfnrtu", *p)) return nullptr; }
    }
    return nullptr;
}
static const char *jv(const char *p) {
    p = ws(p);
    if (*p == '{') {
        p = ws(p + 1);
        if (*p == '}') return p + 1;
        for (;;) {
            p = jstr(ws(p)); if (!p) return nullptr;
            p = ws(p); if (*p != ':') return nullptr;
            p = jv(p + 1); if (!p) return nullptr;
            p = ws(p);
            if (*p == ',') { p++; continue; }
            return *p == '}' ? p + 1 : nullptr;
        }
    }
    if (*p == '[') {
        p = ws(p + 1);
        if (*p == ']') return p + 1;
        for (;;) {
            p = jv(p); if (!p) return nullptr;
            p = ws(p);
            if (*p == ',') { p++; continue; }
            return *p == ']' ? p + 1 : nullptr;
        }
    }
    if (*p == '"') return jstr(p);
    if (!strncmp(p, "true", 4)) return p + 4;
    if (!strncmp(p, "false", 5)) return p + 5;
    if (!strncmp(p, "null", 4)) return p + 4;
    const char *s = p;
    if (*p == '-') p++;
    while ((*p >= '0' && *p <= '9') || *p == '.' || *p == 'e' || *p == 'E' || *p == '+' || *p == '-') p++;
    return p > s ? p : nullptr;
}
static bool jsonValid(const char *s) { const char *e = jv(s); return e && *ws(e) == 0; }

static void test_dogrulayici_kendisi() {
    TEST_ASSERT_TRUE(jsonValid("{\"a\":[1,-2.5,true,null,\"x\\\"y\"]}"));
    TEST_ASSERT_FALSE(jsonValid("{\"a\":1,}"));
    TEST_ASSERT_FALSE(jsonValid("{\"a\":\"\x01\"}"));
    TEST_ASSERT_FALSE(jsonValid("{\"a\":1"));
}

// web.cpp hWeather'ın ikon alanlarını yazan kısmıyla aynı çağrılar; her ikon,
// gündüz/gece ve bozuk sayı (NaN) ile üretilen JSON geçerli olmalı
static void test_hava_json_ikon_alanlari_gecerli() {
    static char buf[24 * 1024];
    JsonW w;
    jwInit(w, buf, sizeof(buf));
    jwObjOpen(w);
    jwKBool(w, "valid", true);
    jwKey(w, "current");
    jwObjOpen(w);
    jwKInt(w, "code", 99);
    jwKStr(w, "text", wxCodeText(99));
    jwKBool(w, "isDay", false);
    jwKStr(w, "icon", wxIconName(wxIconFor(99, false)));
    jwKStr(w, "emoji", wxIconEmoji(wxIconFor(99, false)));
    volatile double zero = 0.0;
    jwKNum(w, "windKmh", zero / zero, 1);   // NaN -> null
    jwObjClose(w);
    jwKey(w, "hours");
    jwArrOpen(w);
    for (int code = -1; code <= 100; code++) {
        for (int day = 0; day < 2; day++) {
            jwObjOpen(w);
            jwKInt(w, "code", code);
            jwKStr(w, "text", wxCodeText(code));
            jwKBool(w, "isDay", day != 0);
            jwKStr(w, "icon", wxIconName(wxIconFor(code, day != 0)));
            jwKStr(w, "emoji", wxIconEmoji(wxIconFor(code, day != 0)));
            jwObjClose(w);
        }
    }
    jwArrClose(w);
    jwObjClose(w);
    TEST_ASSERT_FALSE(w.overflow);
    TEST_ASSERT_TRUE(jsonValid(buf));
}

// ---------------- Pil ----------------
static void test_pil_egri_uclari_ve_bolucu() {
    TEST_ASSERT_EQUAL_INT(0, batMvFromAdc(0, 2.0f));
    TEST_ASSERT_EQUAL_INT(0, batMvFromAdc(1000, 0.0f));
    TEST_ASSERT_EQUAL_INT(4200, batMvFromAdc(2100, 2.0f));
    TEST_ASSERT_EQUAL_INT(100, batPctFromMv(4300));
    TEST_ASSERT_EQUAL_INT(0, batPctFromMv(3000));
    TEST_ASSERT_EQUAL_INT(50, batPctFromMv(3840));
    int prev = -1;
    for (int mv = 3200; mv <= 4250; mv++) {   // tekdüze, 0..100
        int p = batPctFromMv(mv);
        TEST_ASSERT_TRUE(p >= prev && p >= 0 && p <= 100);
        prev = p;
    }
}

static void test_pil_histerezis_sallanmaz() {
    // 49-51 arası gürültü gösterilen değeri oynatmamalı
    int shown = batPctHyst(-1, 50);
    const int noise[] = {49, 51, 50, 52, 48, 51};
    for (int n : noise) shown = batPctHyst(shown, n);
    TEST_ASSERT_EQUAL_INT(50, shown);
    TEST_ASSERT_EQUAL_INT(47, batPctHyst(shown, 47));
    TEST_ASSERT_EQUAL_INT(0, batPctHyst(2, 0));
    TEST_ASSERT_EQUAL_INT(100, batPctHyst(98, 100));
}

static void test_pil_durumlari() {
    BatTrend t;
    batTrendReset(t);
    TEST_ASSERT_EQUAL(BAT_ST_NONE, batStatus(0, t));
    TEST_ASSERT_EQUAL(BAT_ST_ABSENT, batStatus(400, t));     // yüzen giriş
    TEST_ASSERT_EQUAL(BAT_ST_DISCHARGING, batStatus(3900, t));
    TEST_ASSERT_EQUAL(BAT_ST_LOW, batStatus(3400, t));
    TEST_ASSERT_EQUAL(BAT_ST_FULL, batStatus(4190, t));
    // pencere dolup taşınca en eski örnek düşer
    for (int i = 0; i < BAT_TREND_SAMPLES; i++) batTrendPush(t, 3800 + i * 10);
    TEST_ASSERT_EQUAL_INT((BAT_TREND_SAMPLES - 1) * 10, batTrendDelta(t));
    TEST_ASSERT_EQUAL(BAT_ST_CHARGING, batStatus(3850, t));
    batTrendPush(t, 3700);
    TEST_ASSERT_TRUE(batTrendDelta(t) < 0);
    TEST_ASSERT_EQUAL(BAT_ST_DISCHARGING, batStatus(3790, t));
}

// Yük kalkınca (ör. telsiz TX bitince) gerilimin tek seferlik toparlanması
// artık "şarj oluyor" sayılmaz: en az BAT_TREND_MIN_RISES ardışık yükseliş ve
// toplam BAT_TREND_RISE_MV gerekir (2026-12-06 düzeltmesi; önce CHARGING idi).
static void test_pil_yuk_toparlanmasi_sarj_sanilir() {
    BatTrend t;
    batTrendReset(t);
    batTrendPush(t, 3760);   // TX sırasında
    batTrendPush(t, 3785);   // TX bitti, 1 dk sonra
    TEST_ASSERT_EQUAL(BAT_ST_DISCHARGING, batStatus(3785, t));
    batTrendPush(t, 3700);   // yeniden TX, sonra büyük toparlanma (tek adım)
    batTrendPush(t, 3790);
    TEST_ASSERT_EQUAL(BAT_ST_DISCHARGING, batStatus(3790, t));
    // gerçek şarj: dakikada bir istikrarlı yükseliş
    batTrendReset(t);
    for (int i = 0; i < 4; i++) batTrendPush(t, 3800 + i * 12);   // 3 adım, 36 mV
    TEST_ASSERT_EQUAL(BAT_ST_CHARGING, batStatus(3836, t));
    // ardışık ama çok küçük yükseliş (gürültü) şarj sayılmaz
    batTrendReset(t);
    for (int i = 0; i < BAT_TREND_SAMPLES; i++) batTrendPush(t, 3800 + i * 2);
    TEST_ASSERT_EQUAL(BAT_ST_DISCHARGING, batStatus(3810, t));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_gece_araligi_gece_yarisini_asar);
    RUN_TEST(test_gece_araligi_ayni_gun_ve_bos);
    RUN_TEST(test_ntp_yokken_gece_kurali_ekrani_kapatmaz);
    RUN_TEST(test_sure_kurali_sinirlari);
    RUN_TEST(test_gece_kurali_dokununca_bir_dakika_acik);
    RUN_TEST(test_hhmm_ayristirma);
    RUN_TEST(test_ust_cubuk_saati_tum_durumlar);
    RUN_TEST(test_wmo_kodlarinin_hepsi_ikonlu);
    RUN_TEST(test_gece_ikonunda_gunes_yok);
    RUN_TEST(test_ikon_adlari_benzersiz_ve_json_guvenli);
    RUN_TEST(test_dogrulayici_kendisi);
    RUN_TEST(test_hava_json_ikon_alanlari_gecerli);
    RUN_TEST(test_pil_egri_uclari_ve_bolucu);
    RUN_TEST(test_pil_histerezis_sallanmaz);
    RUN_TEST(test_pil_durumlari);
    RUN_TEST(test_pil_yuk_toparlanmasi_sarj_sanilir);
    return UNITY_END();
}
