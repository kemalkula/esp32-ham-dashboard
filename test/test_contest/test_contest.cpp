// =====================================================================
//  lib/contest birim testleri (madde 44, DX yarışma takvimi)
//  Gerçek yanıt testi: tools/data/contestclock_ornek.json varsa çalışır
//  (depoya girmez), yoksa yok sayılır.
// =====================================================================
#include <unity.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "contest.h"

void setUp() {}
void tearDown() {}

static CtTable  T1, T2;
static CtParser P;
static int32_t tr3(int64_t) { return 3 * 3600; }
static int32_t am5(int64_t) { return -5 * 3600; }

static int64_t iso(const char *s) {
    int64_t t = -1;
    TEST_ASSERT_TRUE_MESSAGE(ctParseIso(s, &t), s);
    return t;
}

static bool parse(CtTable &t, const char *js, size_t n, size_t chunk, int64_t now = 0, CtTzOff tz = nullptr) {
    ctParseInit(P, t, now, tz);
    for (size_t i = 0; i < n; i += chunk)
        if (!ctParseFeed(P, js + i, n - i < chunk ? n - i : chunk)) break;
    return ctParseFinish(P);
}
static bool parse(CtTable &t, const char *js, int64_t now = 0, CtTzOff tz = nullptr) { return parse(t, js, strlen(js), 7, now, tz); }

static const char *JS =
    "{\"query\":{\"kind\":\"range\",\"filters\":[]},\"count\":4,\"occurrences\":[\n"
    "{\"contest_id\":\"cq-ww-cw\",\"name\":\"CQ WW DX Contest, CW\",\"start\":\"2026-12-26T00:00:00Z\",\"end\":\"2026-12-28T00:00:00Z\","
    "\"start_wall\":null,\"local_rolling\":false,\"duration_hours\":48,\"modes\":[\"CW\"],\"submodes\":[],"
    "\"bands\":[\"160m\",\"80m\",\"40m\",\"20m\",\"15m\",\"10m\"],\"bands_note\":\"a \\\"b\\\" {[,:]}\",\"sponsor\":\"CQ\","
    "\"log_due\":\"2027-01-02T10:59:00Z\",\"x\":{\"name\":\"ic ice\",\"modes\":[\"SSB\"],\"y\":[1,-2.5e3,null,true]}},\n"
    "{\"contest_id\":\"a\",\"name\":\"\\u00d6VSV / \\u0130stanbul \\ud83d\\ude00 \\/ #1\",\"start\":\"2026-12-27T10:00:00Z\",\"end\":\"2026-12-27T12:00:00Z\","
    "\"modes\":[\"SSB\",\"FM\"],\"bands\":[],\"sponsor\":\"\",\"log_due\":null},"
    "{\"contest_id\":\"rol\",\"name\":\"Yerel\",\"start\":null,\"end\":null,\"start_wall\":\"2026-12-31T20:00:00\",\"end_wall\":\"2027-01-01T02:00:00\","
    "\"local_rolling\":true,\"modes\":[\"Mixed\"],\"bands\":[\"2m\",\"70cm\"],\"sponsor\":null,\"log_due\":\"\"},"
    "{\"contest_id\":\"bos\",\"name\":\"Saatsiz\",\"start\":null,\"end\":null,\"start_wall\":null,\"end_wall\":null,\"local_rolling\":true,\"modes\":[],\"bands\":[]}"
    "]}\n";

static void test_alanlar() {
    TEST_ASSERT_TRUE(parse(T1, JS));
    TEST_ASSERT_EQUAL(3, T1.n);
    TEST_ASSERT_EQUAL(4, P.seen);
    TEST_ASSERT_EQUAL(1, P.skipped);                         // saati hiç olmayan kayıt
    const CtRec &a = T1.r[0];
    TEST_ASSERT_EQUAL_STRING("cq-ww-cw", a.id);
    TEST_ASSERT_EQUAL_STRING("CQ WW DX Contest, CW", a.name);   // iç içe "name" bozmaz
    TEST_ASSERT_EQUAL_STRING("CQ", a.sponsor);
    TEST_ASSERT_TRUE(a.start == iso("2026-12-26T00:00:00Z") && a.end - a.start == 48 * 3600);
    TEST_ASSERT_TRUE(a.logDue == iso("2027-01-02T10:59:00Z"));
    TEST_ASSERT_EQUAL_HEX(CT_M_CW, a.modes);
    TEST_ASSERT_EQUAL_HEX((1 << CTB_160) | (1 << CTB_80) | (1 << CTB_40) | (1 << CTB_20) | (1 << CTB_15) | (1 << CTB_10), a.bands);
    TEST_ASSERT_TRUE(a.flags & CT_F_BIG);
    // Kaçışlar: \u, vekil çifti (fontta yok -> ?), \/ ve Türkçe harfler
    TEST_ASSERT_EQUAL_STRING("ÖVSV / İstanbul ? / #1", T1.r[1].name);
    TEST_ASSERT_EQUAL_UINT32(0, T1.r[1].bands);              // bantsız
    TEST_ASSERT_TRUE(T1.r[1].logDue == 0);
    TEST_ASSERT_FALSE(T1.r[1].flags & CT_F_BIG);
}

static void test_local_rolling() {
    TEST_ASSERT_TRUE(parse(T1, JS, 0, tr3));
    const CtRec &r = T1.r[2];
    TEST_ASSERT_EQUAL_STRING("rol", r.id);
    TEST_ASSERT_TRUE(r.flags & CT_F_ROLLING);
    TEST_ASSERT_TRUE(r.start == iso("2026-12-31T17:00:00Z"));   // 20:00 Local (UTC+3)
    char b[64];
    ctFmtRange(b, sizeof(b), r, tr3);
    TEST_ASSERT_EQUAL_STRING("Per 31.12 20:00 - Cum 01.01 02:00", b);   // yıl geçişi
}

static void test_parcali_akis_ayni_sonuc() {
    TEST_ASSERT_TRUE(parse(T1, JS, strlen(JS), strlen(JS)));
    for (size_t c = 1; c < 40; c++) {
        TEST_ASSERT_TRUE(parse(T2, JS, strlen(JS), c));
        TEST_ASSERT_EQUAL(T1.n, T2.n);
        TEST_ASSERT_EQUAL_MEMORY(T1.r, T2.r, sizeof(CtRec) * (size_t)T1.n);
    }
}

static void test_kesik_json_reddedilir() {
    const size_t n = strlen(JS) - 1;                         // sondaki \n hariç
    TEST_ASSERT_TRUE(parse(T1, JS, n, 64));
    for (size_t k = 0; k < n; k++) TEST_ASSERT_FALSE(parse(T1, JS, k, 64));
}

static void test_bozuk_json_reddedilir() {
    static const char *bad[] = {
        "", "[]", "null", "<html>403</html>", "{}", "{\"occurrences\":[]}", "{\"count\":0,\"occurrences\":[]}",
        "{\"occurrences\":[{\"contest_id\":\"a\"}]}}", "{\"occurrences\":[{\"contest_id\" \"a\"}]}",
        "{\"occurrences\":[{\"contest_id\":\"a\",}]}", "{\"occurrences\":[{\"contest_id\":tru}]}",
        "{\"occurrences\":[{\"contest_id\":\"\\x\"}]}", "{\"occurrences\":[{\"contest_id\":\"a\"]]}",
        "{\"count\":2,\"occurrences\":[{\"contest_id\":\"a\"}]}",      // sayı tutmuyor
        "{\"occurrences\":[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]}",          // çok derin
    };
    for (const char *s : bad) TEST_ASSERT_FALSE_MESSAGE(parse(T1, s), s);
    // Hiçbir kayıt kullanılamıyorsa (alan adları değişti) boş tablo eski takvimin yerine geçmesin
    TEST_ASSERT_FALSE(parse(T1, "{\"count\":1,\"occurrences\":[{\"contest_id\":\"a\"}]}"));
    // Saatsiz tek kayıt atlanır, öbürü alınır
    TEST_ASSERT_TRUE(parse(T1, "{\"count\":2,\"occurrences\":[{\"contest_id\":\"a\"},{\"contest_id\":\"b\","
                               "\"start\":\"2027-01-01T00:00:00Z\",\"end\":\"2027-01-02T00:00:00Z\"}]}"));
    TEST_ASSERT_EQUAL(1, T1.n);
    TEST_ASSERT_EQUAL(1, P.skipped);
}

static void test_bitenler_ve_tekrar_alinmaz() {
    TEST_ASSERT_TRUE(parse(T1, JS, iso("2026-12-27T12:00:00Z")));
    TEST_ASSERT_EQUAL(2, T1.n);                              // "a" tam bu anda bitti; cq-ww sürüyor
    TEST_ASSERT_EQUAL(1, P.ended);
    TEST_ASSERT_FALSE(ctAddRec(T1, T1.r[0]));
    CtRec r = T1.r[0];
    r.start += 60;
    TEST_ASSERT_TRUE(ctAddRec(T1, r));                       // aynı kimlik, başka başlangıç
    TEST_ASSERT_EQUAL(3, T1.n);
}

static void test_sinir_asilinca_kesilir() {
    static char js[CT_MAX_REC * 160];
    size_t k = (size_t)snprintf(js, sizeof(js), "{\"count\":%d,\"occurrences\":[", CT_MAX_REC + 10);
    for (int i = 0; i < CT_MAX_REC + 10; i++)
        k += (size_t)snprintf(js + k, sizeof(js) - k, "%s{\"contest_id\":\"c%d\",\"start\":\"2027-01-%02dT%02d:00:00Z\",\"end\":\"2027-02-01T00:00:00Z\"}",
                              i ? "," : "", i, 1 + i / 24, i % 24);
    snprintf(js + k, sizeof(js) - k, "]}");
    TEST_ASSERT_TRUE(parse(T1, js));
    TEST_ASSERT_EQUAL(CT_MAX_REC, T1.n);
    TEST_ASSERT_EQUAL(10, T1.dropped);
    TEST_ASSERT_EQUAL_STRING("c0", T1.r[0].name);            // ad yoksa kimlik gösterilir
}

static void test_uzun_ve_yarim_metin() {
    char js[600], lng[300];
    memset(lng, 0, sizeof(lng));
    for (int i = 0; i < 140; i++) strcat(lng, "ş");
    snprintf(js, sizeof(js), "{\"occurrences\":[{\"contest_id\":\"u\",\"name\":\"%s\",\"sponsor\":\"a\xC3\",\"start\":\"2027-01-01T00:00:00Z\",\"end\":\"2027-01-02T00:00:00Z\"}]}", lng);
    TEST_ASSERT_TRUE(parse(T1, js));
    TEST_ASSERT_EQUAL(62, strlen(T1.r[0].name));             // 31 x "ş": harf bölünmez
    TEST_ASSERT_EQUAL_STRING("a?", T1.r[0].sponsor);         // yarım UTF-8
}

static void test_glif_suzgeci() {
    static const struct { uint32_t cp; const char *out; } C[] = {
        {0xE1, "a"}, {0x151, "o"}, {0xD6, "Ö"}, {0x11F, "ğ"}, {0x130, "İ"}, {0xE9, "e"}, {0x141, "L"}, {0x17E, "z"},
        {0x2013, "-"}, {0x2019, "'"}, {0x201C, "\""}, {0x2022, "·"}, {0xB0, "°"}, {0xA0, " "}, {0x4E2D, "?"},
        {0x1F600, "?"}, {0x07, ""}, {'\n', " "}, {0x160, "S"}, {0xDF, "s"},
    };
    for (const auto &c : C) {
        char b[8];
        uint16_t n = 0;
        ctPutCp(b, sizeof(b), &n, c.cp);
        b[n] = 0;
        TEST_ASSERT_EQUAL_STRING(c.out, b);
    }
}

static void test_iso_tarih() {
    TEST_ASSERT_TRUE(iso("1970-01-01T00:00:00Z") == 0);
    TEST_ASSERT_TRUE(iso("2026-12-26T08:30:00Z") == 1798273800);
    TEST_ASSERT_TRUE(iso("2026-12-26T08:30Z") == 1798273800);
    TEST_ASSERT_TRUE(iso("2026-12-26T08:30:00.123Z") == 1798273800);
    TEST_ASSERT_TRUE(iso("2026-12-26T11:30:00+03:00") == 1798273800);
    TEST_ASSERT_TRUE(iso("2026-12-31T24:00:00Z") == iso("2027-01-01T00:00:00Z"));
    TEST_ASSERT_TRUE(iso("2028-02-29") - iso("2028-02-28") == 86400);
    static const char *bad[] = {"", "2026", "2026-13-01T00:00:00Z", "2027-02-29T00:00:00Z", "2026-12-26T25:00:00Z", "2026-12-26T08:60:00Z",
                                "2026-12-26X08:30", "2026-12-26T08:30:00Q", "2026-12-26T24:01:00Z", "0000-00-00T00:00:00Z"};
    int64_t t;
    for (const char *s : bad) TEST_ASSERT_FALSE_MESSAGE(ctParseIso(s, &t), s);
    int y, m, d, wd;
    ctCivil(ctDayNum(iso("2026-12-26T00:00:00Z"), nullptr), &y, &m, &d, &wd);
    TEST_ASSERT_TRUE(y == 2026 && m == 12 && d == 26 && wd == 6);   // Cumartesi
    // 1970-2100: gidiş dönüş ve haftanın günü sırası
    int pw = 3;
    for (int32_t g = 0; g < 47500; g++) {
        char s[24];
        ctCivil(g, &y, &m, &d, &wd);
        snprintf(s, sizeof(s), "%04d-%02d-%02d", y, m, d);
        TEST_ASSERT_TRUE(iso(s) == (int64_t)g * 86400);
        TEST_ASSERT_EQUAL((pw + 1) % 7, wd);
        pw = wd;
    }
}

static CtRec rec(const char *id, const char *s, const char *e, uint16_t modes, uint32_t bands) {
    CtRec r;
    memset(&r, 0, sizeof(r));
    snprintf(r.id, sizeof(r.id), "%s", id);
    snprintf(r.name, sizeof(r.name), "%s", id);
    r.start = iso(s);
    r.end = iso(e);
    r.modes = modes;
    r.bands = bands;
    return r;
}

static void test_filtreler() {
    ctTableClear(T1);
    const uint32_t hf = (1u << CTB_80) | (1u << CTB_20);
    ctAddRec(T1, rec("naqp-cw", "2027-01-10T18:00:00Z", "2027-01-11T06:00:00Z", CT_M_CW, hf));
    ctAddRec(T1, rec("fm2", "2027-01-05T18:00:00Z", "2027-01-05T20:00:00Z", CT_M_FM, 1u << CTB_2));
    ctAddRec(T1, rec("mix", "2027-01-06T18:00:00Z", "2027-01-06T20:00:00Z", CT_M_MIX, 0));
    ctAddRec(T1, rec("ft", "2027-01-07T18:00:00Z", "2027-01-07T20:00:00Z", CT_M_FT, hf));
    ctAddRec(T1, rec("dun", "2027-01-03T18:00:00Z", "2027-01-05T00:00:00Z", CT_M_SSB | CT_M_RTTY, hf));
    ctSort(T1);
    const int64_t now = iso("2027-01-04T12:00:00Z");
    uint16_t ix[8];
    int nb;
    CtFilter f = {CTF_ALL, CT_BAND_ALL, false, 31};
    TEST_ASSERT_EQUAL(5, ctViewBuild(T1, f, now, tr3, ix, 8, &nb));
    TEST_ASSERT_EQUAL_STRING("dun", T1.r[ix[0]].id);         // dün başlayıp süren en üstte
    TEST_ASSERT_EQUAL(0, nb);
    f.mode = CTF_CW;  TEST_ASSERT_EQUAL(2, ctViewBuild(T1, f, now, tr3, ix, 8, &nb));   // naqp + karışık
    f.mode = CTF_SSB; TEST_ASSERT_EQUAL(3, ctViewBuild(T1, f, now, tr3, ix, 8, &nb));   // dun, fm2, karışık
    f.mode = CTF_DIG; TEST_ASSERT_EQUAL(3, ctViewBuild(T1, f, now, tr3, ix, 8, &nb));   // dun (RTTY), karışık, ft
    f.mode = CTF_ALL;
    f.band = CTB_2;   TEST_ASSERT_EQUAL(1, ctViewBuild(T1, f, now, tr3, ix, 8, &nb));
    TEST_ASSERT_EQUAL(1, nb);                                // bandı bilinmeyen "mix"
    f.band = CT_BAND_ALL;
    f.big = true;     TEST_ASSERT_EQUAL(1, ctViewBuild(T1, f, now, tr3, ix, 8, &nb));
    f.big = false;
    f.days = 2;       TEST_ASSERT_EQUAL(3, ctViewBuild(T1, f, now, tr3, ix, 8, &nb));
    TEST_ASSERT_EQUAL(4, ctViewBuild(T1, (f.days = 31, f), iso("2027-01-05T00:00:00Z"), tr3, ix, 8, &nb));   // biten düşer
    TEST_ASSERT_EQUAL(2, ctViewBuild(T1, f, now, tr3, ix, 2, &nb));   // tampon sınırı
}

static void test_gun_siniri_local() {
    const CtRec r = rec("x", "2026-12-31T22:00:00Z", "2027-01-01T04:00:00Z", CT_M_CW, 0);
    const int64_t now = iso("2026-12-30T12:00:00Z");
    char b[32];
    ctFmtDay(b, sizeof(b), ctGroupDay(r, now, nullptr));
    TEST_ASSERT_EQUAL_STRING("Ara Per", b);                  // UTC: 31 Aralık
    ctFmtDay(b, sizeof(b), ctGroupDay(r, now, tr3));
    TEST_ASSERT_EQUAL_STRING("Oca Cum", b);                  // Local: 1 Ocak (01:00)
    TEST_ASSERT_EQUAL(ctDayNum(r.start, nullptr) + 1, ctDayNum(r.start, tr3));
    TEST_ASSERT_EQUAL(ctDayNum(iso("2027-01-01T03:00:00Z"), nullptr) - 1, ctDayNum(iso("2027-01-01T03:00:00Z"), am5));
    // Süren yarışma bugünün grubunda
    const int64_t n2 = iso("2027-01-01T02:00:00Z");
    TEST_ASSERT_EQUAL(ctDayNum(n2, nullptr), ctGroupDay(r, n2, nullptr));
}

static void test_metinler() {
    char b[80];
    const CtRec r = rec("x", "2026-12-26T08:30:00Z", "2026-12-26T10:59:00Z", CT_M_CW, 0);
    ctFmtRange(b, sizeof(b), r, nullptr);  TEST_ASSERT_EQUAL_STRING("Cmt 26.12 08:30 - 10:59", b);
    ctFmtWhen(b, sizeof(b), r.start, tr3); TEST_ASSERT_EQUAL_STRING("26.12 11:30", b);
    ctFmtModes(b, sizeof(b), CT_M_CW | CT_M_SSB);            TEST_ASSERT_EQUAL_STRING("CW SSB", b);
    ctFmtModes(b, sizeof(b), CT_M_DIG | CT_M_FT);            TEST_ASSERT_EQUAL_STRING("FT8/FT4", b);
    ctFmtModes(b, sizeof(b), CT_M_CW | CT_M_SSB | CT_M_MIX); TEST_ASSERT_EQUAL_STRING("Karışık", b);
    ctFmtModes(b, sizeof(b), 0);                             TEST_ASSERT_EQUAL_STRING("?", b);
    ctFmtBands(b, sizeof(b), 0);                             TEST_ASSERT_EQUAL_STRING("?", b);
    ctFmtBands(b, sizeof(b), ctBandBit("80m") | ctBandBit("40m") | ctBandBit("20m") | ctBandBit("15m") | ctBandBit("10m"));
    TEST_ASSERT_EQUAL_STRING("80 40 20 15 10 m", b);
    ctFmtBands(b, sizeof(b), ctBandBit("2m") | ctBandBit("70cm") | ctBandBit("23cm") | ctBandBit("light"));
    TEST_ASSERT_EQUAL_STRING("2 m 70 23 cm +", b);
    ctFmtBands(b, 6, 0xFFFFFF);                              TEST_ASSERT_EQUAL(5, strlen(b));   // taşmaz
    TEST_ASSERT_EQUAL(CTC_CW, ctModeClass(CT_M_CW));
    TEST_ASSERT_EQUAL(CTC_SSB, ctModeClass(CT_M_SSB | CT_M_FM));
    TEST_ASSERT_EQUAL(CTC_DIG, ctModeClass(CT_M_RTTY | CT_M_FT));
    TEST_ASSERT_EQUAL(CTC_MIXED, ctModeClass(CT_M_CW | CT_M_SSB));
    TEST_ASSERT_EQUAL(CTC_MIXED, ctModeClass(CT_M_MIX));
    TEST_ASSERT_EQUAL(CTC_NONE, ctModeClass(0));
}

static void test_durum_metni() {
    const CtRec r = rec("x", "2027-01-10T00:00:00Z", "2027-01-12T00:00:00Z", CT_M_CW, 0);
    static const struct { int64_t off; const char *txt; } C[] = {
        {-7 * 86400, "7 gün sonra"}, {-48 * 3600, "2 gün sonra"}, {-48 * 3600 + 60, "47 sa sonra"}, {-14 * 3600 - 1800, "14 sa sonra"},
        {-3600, "1 sa sonra"}, {-3540, "59 dk sonra"}, {-1, "1 dk sonra"}, {0, "SÜRÜYOR, 2 gün kaldı"}, {25 * 3600, "SÜRÜYOR, 23 sa kaldı"},
        {47 * 3600 + 1800, "SÜRÜYOR, 30 dk kaldı"}, {48 * 3600, "BİTTİ"},
    };
    char b[48];
    for (const auto &c : C) {
        ctFmtStatus(b, sizeof(b), r, r.start + c.off);
        TEST_ASSERT_EQUAL_STRING(c.txt, b);
    }
}

static void test_onbellek_paketi() {
    static uint8_t buf[CT_PACK_MAX], bad[4096];
    TEST_ASSERT_TRUE(parse(T1, JS, 0, tr3));
    T1.days = 31;
    T1.fromDay = 20000;
    T1.fetchedAt = 1798273800;
    const size_t n = ctPack(T1, buf, sizeof(buf));
    TEST_ASSERT_TRUE(n > 0 && n < sizeof(bad));
    TEST_ASSERT_EQUAL(0, ctPack(T1, buf, n - 1));            // sığmazsa 0
    TEST_ASSERT_EQUAL(n, ctPack(T1, buf, n));
    TEST_ASSERT_TRUE(ctUnpack(T2, buf, n, T1.n));
    TEST_ASSERT_EQUAL_MEMORY(T1.r, T2.r, sizeof(CtRec) * (size_t)T1.n);
    for (size_t k = 0; k < n; k++) {                         // kesik veri: taşma yok, reddedilir
        TEST_ASSERT_FALSE(ctUnpack(T2, buf, k, T1.n));
        TEST_ASSERT_EQUAL(0, T2.n);
    }
    TEST_ASSERT_FALSE(ctUnpack(T2, buf, n, T1.n - 1));
    TEST_ASSERT_FALSE(ctUnpack(T2, buf, n, CT_MAX_REC + 1));
    memset(bad, 'a', sizeof(bad));
    TEST_ASSERT_FALSE(ctUnpack(T2, bad, sizeof(bad), 5));    // sonlandırıcı yok
    TEST_ASSERT_EQUAL_HEX32(0xCBF43926, ctCrc32((const uint8_t *)"123456789", 9));
    TEST_ASSERT_EQUAL_HEX32(0xCBF43926, ctCrc32((const uint8_t *)"6789", 4, ctCrc32((const uint8_t *)"12345", 5)));

    CtCacheHdr h[2];
    memset(h, 0xFF, sizeof(h));                              // silinmiş flash
    TEST_ASSERT_EQUAL(-1, ctHdrPick(h, 100000));
    ctHdrMake(h[0], T1, 7, (uint32_t)n, 1, 2);
    TEST_ASSERT_EQUAL(0, ctHdrPick(h, 100000));
    ctHdrMake(h[1], T1, 8, (uint32_t)n, 1, 2);
    TEST_ASSERT_EQUAL(1, ctHdrPick(h, 100000));
    ((uint8_t *)&h[1])[9] ^= 1;                              // başlık bozuk: eski yuvaya dön
    TEST_ASSERT_EQUAL(0, ctHdrPick(h, 100000));
    TEST_ASSERT_EQUAL(-1, ctHdrPick(h, (uint32_t)n - 1));
}

static void test_eski_surenler_tasinir() {
    ctTableClear(T1);
    ctTableClear(T2);
    const int64_t now = iso("2027-01-20T12:00:00Z");
    T1.fromDay = ctDayNum(now, nullptr) - CT_BACK_DAYS;
    ctAddRec(T1, rec("yeni", "2027-01-21T00:00:00Z", "2027-01-22T00:00:00Z", CT_M_CW, 0));
    ctAddRec(T2, rec("ay-boyu", "2027-01-01T00:00:00Z", "2027-02-01T00:00:00Z", CT_M_CW, 0));
    ctAddRec(T2, rec("bitmis", "2027-01-01T00:00:00Z", "2027-01-03T00:00:00Z", CT_M_CW, 0));
    ctAddRec(T2, rec("iptal", "2027-01-19T00:00:00Z", "2027-01-23T00:00:00Z", CT_M_CW, 0));   // pencerede: yeni yanıt geçerli
    ctMergeOngoing(T1, T2, now);
    TEST_ASSERT_EQUAL(2, T1.n);
    TEST_ASSERT_EQUAL_STRING("ay-boyu", T1.r[0].id);
}

static void test_istek_ve_bekleme() {
    char u[128];
    TEST_ASSERT_TRUE(ctBuildUrl(u, sizeof(u), "https://x/api", iso("2026-12-26T23:00:00Z"), 31));
    TEST_ASSERT_EQUAL_STRING("https://x/api?from=2026-12-20&to=2027-01-27", u);
    TEST_ASSERT_FALSE(ctBuildUrl(u, 20, "https://x/api", 0, 31));
    TEST_ASSERT_EQUAL(5, ctBackoffMin(1, false));
    TEST_ASSERT_TRUE(ctBackoffMin(2, false) < ctBackoffMin(3, false));
    TEST_ASSERT_EQUAL(360, ctBackoffMin(99, false));
    TEST_ASSERT_EQUAL(720, ctBackoffMin(1, true));
    const int64_t t = 1798273800;
    TEST_ASSERT_TRUE(ctFetchNeeded(t, 0, 0, 31));
    TEST_ASSERT_FALSE(ctFetchNeeded(t + 86399, t, 31, 31));  // günde en çok bir
    TEST_ASSERT_TRUE(ctFetchNeeded(t + 86400, t, 31, 31));
    TEST_ASSERT_TRUE(ctFetchNeeded(t + 60, t, 31, 62));      // süre büyüdü
    TEST_ASSERT_FALSE(ctFetchNeeded(t + 60, t, 62, 31));     // küçüldü: istek yok
    TEST_ASSERT_TRUE(ctFetchNeeded(t, t + 86400, 31, 31));   // saat geri alınmış
    TEST_ASSERT_EQUAL(2, ctDaysIdx(CT_DAYS_DEF));
    TEST_ASSERT_EQUAL(1, ctRemIdx(CT_REM_DEF));
    TEST_ASSERT_EQUAL(-1, ctDaysIdx(30));
    TEST_ASSERT_EQUAL(-1, ctRemIdx(-1));
}

static void test_yildizlar() {
    static CtStars s, l;
    s.n = 0;
    TEST_ASSERT_EQUAL(1, ctStarToggle(s, "a"));
    TEST_ASSERT_EQUAL(1, ctStarToggle(s, "b"));
    TEST_ASSERT_EQUAL(0, ctStarToggle(s, "a"));
    TEST_ASSERT_EQUAL(0, ctStarFind(s, "b"));
    char id[8];
    for (int i = 0; s.n < CT_STAR_MAX; i++) { snprintf(id, sizeof(id), "c%d", i); ctStarToggle(s, id); }
    TEST_ASSERT_EQUAL(-1, ctStarToggle(s, "fazla"));
    TEST_ASSERT_EQUAL(0, ctStarToggle(s, "c3"));             // doluyken silinebilir
    TEST_ASSERT_TRUE(ctStarsLoad(l, s.s, sizeof(CtStar) * (size_t)s.n));
    TEST_ASSERT_EQUAL(s.n, l.n);
    TEST_ASSERT_FALSE(ctStarsLoad(l, s.s, sizeof(CtStar) + 1));
    TEST_ASSERT_EQUAL(0, l.n);
    CtStar bad;
    memset(&bad, 'x', sizeof(bad));                          // sonlandırıcısız kimlik
    TEST_ASSERT_FALSE(ctStarsLoad(l, &bad, sizeof(bad)));
}

static void test_hatirlatma() {
    static CtStars s;
    s.n = 0;
    ctTableClear(T1);
    // Aynı kimlik günde iki kez (haftalık mini yarışmalar)
    ctAddRec(T1, rec("cwt", "2027-01-06T13:00:00Z", "2027-01-06T14:00:00Z", CT_M_CW, 0));
    ctAddRec(T1, rec("diger", "2027-01-06T13:30:00Z", "2027-01-06T14:00:00Z", CT_M_CW, 0));
    ctAddRec(T1, rec("cwt", "2027-01-06T19:00:00Z", "2027-01-06T20:00:00Z", CT_M_CW, 0));
    const int64_t a = T1.r[0].start, b = T1.r[2].start;
    TEST_ASSERT_EQUAL(-1, ctReminderNext(T1, s, a - 60, 60));      // yıldız yok
    ctStarToggle(s, "cwt");
    TEST_ASSERT_EQUAL(-1, ctReminderNext(T1, s, a - 3601, 60));    // erken
    TEST_ASSERT_EQUAL(-1, ctReminderNext(T1, s, a - 60, 0));       // kapalı
    TEST_ASSERT_EQUAL(0, ctReminderNext(T1, s, a - 3600, 60));     // tam 1 saat önce
    TEST_ASSERT_EQUAL(-1, ctReminderNext(T1, s, a - 3000, 60));    // bir kez
    TEST_ASSERT_EQUAL(-1, ctReminderNext(T1, s, a, 60));           // başladı
    TEST_ASSERT_EQUAL(2, ctReminderNext(T1, s, b - 120, 60));      // kart geç açıldı ama başlamadı
    // 1 gün önce: iki oluşum sırayla, birbirini yeniden tetiklemez
    s.s[0].remStart = 0;
    TEST_ASSERT_EQUAL(0, ctReminderNext(T1, s, a - 7200, 1440));
    TEST_ASSERT_EQUAL(2, ctReminderNext(T1, s, a - 7200, 1440));
    TEST_ASSERT_EQUAL(-1, ctReminderNext(T1, s, a - 7200, 1440));
    char t[128];
    ctFmtReminder(t, sizeof(t), T1.r[0], a - 3600, tr3, "Local");
    TEST_ASSERT_EQUAL_STRING("Yarışma 1 sa sonra (06.01 16:00 Local): cwt", t);
}

static void test_gercek_yanit() {
    FILE *f = fopen("../../data/contestclock_ornek.json", "rb");
    if (!f) f = fopen("tools/data/contestclock_ornek.json", "rb");
    if (!f) TEST_IGNORE_MESSAGE("tools/data/contestclock_ornek.json yok");
    static char js[1 << 20];
    const size_t n = fread(js, 1, sizeof(js), f);
    fclose(f);
    const int64_t now = iso("2026-12-26T00:00:00Z");
    TEST_ASSERT_TRUE(parse(T1, js, n, 1436, now, tr3));
    TEST_ASSERT_EQUAL(85, P.seen);
    TEST_ASSERT_EQUAL(85, T1.n);
    TEST_ASSERT_EQUAL(0, P.skipped);
    int nb = 0, unk = 0;
    for (int i = 0; i < T1.n; i++) { nb += !T1.r[i].bands; unk += (T1.r[i].modes & CT_M_OTHER) || !T1.r[i].modes || (T1.r[i].bands >> CTB_OTHER); }
    TEST_ASSERT_EQUAL(6, nb);
    TEST_ASSERT_EQUAL(0, unk);                               // tanınmayan mod/bant adı yok
    TEST_ASSERT_TRUE(parse(T2, js, n, 1, now, tr3));
    TEST_ASSERT_EQUAL_MEMORY(T1.r, T2.r, sizeof(CtRec) * (size_t)T1.n);
    TEST_ASSERT_FALSE(parse(T2, js, n - 2, 512, now, tr3));
    TEST_ASSERT_FALSE(parse(T2, js, n / 2, 512, now, tr3));
    static uint8_t buf[CT_PACK_MAX];
    const size_t k = ctPack(T1, buf, sizeof(buf));
    char m[80];
    snprintf(m, sizeof(m), "85 kayit: onbellek %u B, tablo %u B", (unsigned)k, (unsigned)sizeof(CtTable));
    TEST_MESSAGE(m);
    TEST_ASSERT_TRUE(ctUnpack(T2, buf, k, T1.n));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_alanlar);
    RUN_TEST(test_local_rolling);
    RUN_TEST(test_parcali_akis_ayni_sonuc);
    RUN_TEST(test_kesik_json_reddedilir);
    RUN_TEST(test_bozuk_json_reddedilir);
    RUN_TEST(test_bitenler_ve_tekrar_alinmaz);
    RUN_TEST(test_sinir_asilinca_kesilir);
    RUN_TEST(test_uzun_ve_yarim_metin);
    RUN_TEST(test_glif_suzgeci);
    RUN_TEST(test_iso_tarih);
    RUN_TEST(test_filtreler);
    RUN_TEST(test_gun_siniri_local);
    RUN_TEST(test_metinler);
    RUN_TEST(test_durum_metni);
    RUN_TEST(test_onbellek_paketi);
    RUN_TEST(test_eski_surenler_tasinir);
    RUN_TEST(test_istek_ve_bekleme);
    RUN_TEST(test_yildizlar);
    RUN_TEST(test_hatirlatma);
    RUN_TEST(test_gercek_yanit);
    return UNITY_END();
}
