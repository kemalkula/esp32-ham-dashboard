// =====================================================================
//  Bant planı birim testleri (Unity) — lib/bandplan
//
//  Bilgisayarda : pio test -e native -f test_bandplan   (gcc/g++ PATH'te olmalı)
//  Sadece derle : pio test -e waveshare-s3-lcd43 --without-uploading --without-testing
// =====================================================================
#include <unity.h>
#include <string.h>
#include <stdio.h>
#include "bandplan.h"

void setUp() {}
void tearDown() {}

// ---------------------------------------------------------------------
//  Tablo tutarlılığı
// ---------------------------------------------------------------------
static void test_tablo_segmentler_bant_icinde_sirali_ve_cakismasiz() {
    TEST_ASSERT_TRUE(bpBandCount() > 0);
    size_t used = 0;
    for (size_t b = 0; b < bpBandCount(); b++) {
        const BpBand *bd = bpBandAt(b);
        TEST_ASSERT_NOT_NULL(bd);
        TEST_ASSERT_TRUE_MESSAGE(bd->segCount > 0, bd->name);
        TEST_ASSERT_TRUE_MESSAGE(bd->loHz < bd->hiHz, bd->name);
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(used, bd->firstSeg, bd->name);   // bitişik indeksler
        used += bd->segCount;
        uint32_t prev = bd->loHz;
        for (uint16_t k = 0; k < bd->segCount; k++) {
            const BpSegment *s = bpSegmentAt(bd->firstSeg + k);
            TEST_ASSERT_NOT_NULL(s);
            TEST_ASSERT_TRUE_MESSAGE(s->loHz >= prev, bd->name);           // sıralı, çakışmasız
            TEST_ASSERT_TRUE_MESSAGE(s->hiHz >= s->loHz, bd->name);
            TEST_ASSERT_TRUE_MESSAGE(s->hiHz <= bd->hiHz, bd->name);
            TEST_ASSERT_TRUE_MESSAGE(strlen(s->tag) >= 2 && strlen(s->tag) <= 3, s->usage);
            TEST_ASSERT_TRUE(strlen(s->usage) > 0);
            prev = s->hiHz;
        }
        // İlk segment bant başında, son segment bant sonunda biter
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(bd->loHz, bpSegmentAt(bd->firstSeg)->loHz, bd->name);
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(bd->hiHz, bpSegmentAt(bd->firstSeg + bd->segCount - 1)->hiHz, bd->name);
    }
    TEST_ASSERT_EQUAL_UINT32(bpSegmentCount(), used);
}

// Metinler UTF-8 Türkçe: geçerli UTF-8 olmalı ve yalnız fontta bulunan
// karakterleri içermeli (ASCII 0x20-0x7E + ° ± · + ÇçĞğİıÖöŞşÜü).
static bool cpInFont(uint32_t cp) {
    if (cp >= 0x20 && cp <= 0x7E) return true;
    static const uint32_t extra[] = {0xB0, 0xB1, 0xB7, 0xC7, 0xD6, 0xDC, 0xE7, 0xF6, 0xFC,
                                     0x11E, 0x11F, 0x130, 0x131, 0x15E, 0x15F};
    for (uint32_t e : extra) if (cp == e) return true;
    return false;
}
static bool utf8AllInFont(const char *str) {
    const unsigned char *p = (const unsigned char *)str;
    while (*p) {
        uint32_t cp; int n;
        if (*p < 0x80) { cp = *p; n = 1; }
        else if ((*p & 0xE0) == 0xC0) { cp = *p & 0x1F; n = 2; }
        else if ((*p & 0xF0) == 0xE0) { cp = *p & 0x0F; n = 3; }
        else return false;
        for (int k = 1; k < n; k++) {
            if ((p[k] & 0xC0) != 0x80) return false;
            cp = (cp << 6) | (p[k] & 0x3F);
        }
        if (!cpInFont(cp)) return false;
        p += n;
    }
    return true;
}

static void test_tablo_metinleri_utf8_ve_fontta() {
    for (size_t i = 0; i < bpSegmentCount(); i++) {
        const BpSegment *s = bpSegmentAt(i);
        TEST_ASSERT_TRUE_MESSAGE(utf8AllInFont(s->usage), s->usage);
    }
    char b[200];
    for (size_t i = 0; i < bpTickerCount(); i++) {
        bpTickerLine(i, b, sizeof(b));
        TEST_ASSERT_TRUE_MESSAGE(utf8AllInFont(b), b);
    }
    TEST_ASSERT_TRUE(utf8AllInFont("Kısmi"));
    TEST_ASSERT_FALSE(utf8AllInFont("\xE2\x82\xAC"));   // € fontta yok
}

// Türkçe metinler gerçekten Türkçe karakterli (ASCII'ye geri dönülmedi)
static void test_turkce_metinler() {
    TEST_ASSERT_EQUAL_STRING("Kısmi", bpTrLabel(1843000, 2000000));
    const BpSegment *s = bpFind(3505.0);
    TEST_ASSERT_NOT_NULL(s);
    TEST_ASSERT_EQUAL_STRING("CW, kıtalararası öncelik", s->usage);
}

// Kısa tamponda çok baytlı karakter ortadan kesilmez
static void test_serit_utf8_kesme_guvenli() {
    char full[200];
    bpTickerLine(5, full, sizeof(full));   // "80m   3.500-3.510  CW, kıtalararası öncelik"
    for (size_t n = 2; n < strlen(full) + 2; n++) {
        char b[200];
        memset(b, 'X', sizeof(b));
        bpTickerLine(5, b, n);
        TEST_ASSERT_TRUE(strlen(b) < n);
        TEST_ASSERT_TRUE_MESSAGE(utf8AllInFont(b), b);              // yarım karakter yok
        TEST_ASSERT_EQUAL_INT(0, strncmp(b, full, strlen(b)));      // önek
        size_t want = strlen(full) < n - 1 ? strlen(full) : n - 1;
        TEST_ASSERT_TRUE(strlen(b) + 3 >= want);                    // en çok yarım karakter feda
    }
    char t[8] = "ab\xC4";                 // yarım 'ı'
    bpUtf8Trim(t);
    TEST_ASSERT_EQUAL_STRING("ab", t);
    char u[8] = "a\xC4\xB1";             // tam 'ı'
    bpUtf8Trim(u);
    TEST_ASSERT_EQUAL_STRING("a\xC4\xB1", u);
    char v[8] = "a\xE2\x82";             // yarım 3 baytlı
    bpUtf8Trim(v);
    TEST_ASSERT_EQUAL_STRING("a", v);
}

static void test_sekme_bantlari_istenen_sirada() {
    static const char *want[] = {"160", "80", "60", "40", "30", "20", "17", "15", "12", "10", "6", "2m", "70cm"};
    size_t k = 0;
    for (size_t b = 0; b < bpBandCount(); b++) {
        const BpBand *bd = bpBandAt(b);
        if (!bd->tabVisible) continue;
        TEST_ASSERT_TRUE(k < sizeof(want) / sizeof(want[0]));
        TEST_ASSERT_EQUAL_STRING(want[k], bd->btn);
        k++;
    }
    TEST_ASSERT_EQUAL_UINT32(sizeof(want) / sizeof(want[0]), k);
}

// ---------------------------------------------------------------------
//  Frekans -> segment (IARU R1 HF 2020 / VHF-UHF 2020 değerleri)
// ---------------------------------------------------------------------
static void assertSeg(double kHz, const char *band, const char *tag, uint32_t bw) {
    const BpBand *bd = nullptr;
    const BpSegment *s = bpFind(kHz, &bd);
    TEST_ASSERT_NOT_NULL_MESSAGE(bd, band);
    TEST_ASSERT_EQUAL_STRING(band, bd->name);
    TEST_ASSERT_NOT_NULL_MESSAGE(s, band);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(tag, s->tag, band);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(bw, s->bwHz, band);
}

static void test_hf_cw_segmentleri() {
    assertSeg(1820.0,  "160m", "CW", 200);
    assertSeg(3525.0,  "80m",  "CW", 200);
    assertSeg(7025.0,  "40m",  "CW", 200);
    assertSeg(10116.0, "30m",  "CW", 200);
    assertSeg(14025.0, "20m",  "CW", 200);
    assertSeg(18080.0, "17m",  "CW", 200);
    assertSeg(21025.0, "15m",  "CW", 200);
    assertSeg(24900.0, "12m",  "CW", 200);
    assertSeg(28025.0, "10m",  "CW", 200);
}

static void test_hf_dar_bant_ve_ft8() {
    assertSeg(3573.0,  "80m", "DIG", 200);    // 3570-3580 (200 Hz, 2017 Landshut)
    assertSeg(10136.0, "30m", "DIG", 500);
    assertSeg(14074.0, "20m", "DIG", 500);
    assertSeg(18100.0, "17m", "DIG", 500);
    assertSeg(21074.0, "15m", "DIG", 500);
    assertSeg(24915.0, "12m", "DIG", 500);    // 24915-24925
    assertSeg(28074.0, "10m", "DIG", 500);
    assertSeg(7045.0,  "40m", "DIG", 500);
    // FT8 7074 R1 planında SSB yarışma tercihli 7060-7100 içinde kalır
    assertSeg(7074.0,  "40m", "SSB", 2700);
}

static void test_hf_ses_ve_beacon() {
    assertSeg(14200.0, "20m", "SSB", 2700);
    assertSeg(3700.0,  "80m", "SSB", 2700);
    assertSeg(14100.0, "20m", "BCN", 0);      // IBP 14099-14101
    assertSeg(18110.0, "17m", "BCN", 0);
    assertSeg(21150.0, "15m", "BCN", 0);
    assertSeg(24930.0, "12m", "BCN", 0);
    assertSeg(28200.0, "10m", "BCN", 0);
    assertSeg(5357.0,  "60m", "ALL", 2700);
    assertSeg(5366.2,  "60m", "DIG", 20);
}

static void test_segment_sinirlari() {
    assertSeg(14070.0, "20m", "DIG", 500);    // [lo, hi): 14070 sonraki segmentte
    assertSeg(14069.9, "20m", "CW", 200);
    assertSeg(14350.0, "20m", "SSB", 2700);   // bandın son segmenti üst sınırı kapsar
    assertSeg(14000.0, "20m", "CW", 200);
    TEST_ASSERT_NULL(bpFind(14350.1));
    TEST_ASSERT_NULL(bpFind(13999.9));
}

static void test_10m_fm_kanallari_tek_frekans() {
    assertSeg(29600.0, "10m", "FM",  6000);
    assertSeg(29610.0, "10m", "FM",  6000);
    assertSeg(29550.0, "10m", "RPT", 6000);
    assertSeg(29650.0, "10m", "RPT", 6000);
    assertSeg(29400.0, "10m", "SAT", 0);
    const BpBand *bd = nullptr;
    TEST_ASSERT_NULL(bpFind(29605.0, &bd));   // iki kanal arası boşluk
    TEST_ASSERT_NOT_NULL(bd);
    TEST_ASSERT_EQUAL_STRING("10m", bd->name);
}

static void test_vhf_uhf() {
    assertSeg(50090.0,  "6m",   "BCN", 500);
    assertSeg(50150.0,  "6m",   "SSB", 2700);
    assertSeg(50313.0,  "6m",   "DIG", 2700);
    assertSeg(70200.0,  "4m",   "SSB", 2700);
    assertSeg(144050.0, "2m",   "CW",  500);
    assertSeg(144174.0, "2m",   "SSB", 2700);
    assertSeg(144300.0, "2m",   "SSB", 2700);
    assertSeg(144450.0, "2m",   "BCN", 500);
    assertSeg(144800.0, "2m",   "DIG", 12000);   // APRS
    assertSeg(145000.0, "2m",   "RPT", 12000);
    assertSeg(145500.0, "2m",   "FM",  12000);
    assertSeg(145650.0, "2m",   "RPT", 12000);
    assertSeg(145900.0, "2m",   "SAT", 12000);
    assertSeg(432050.0, "70cm", "CW",  500);
    assertSeg(432200.0, "70cm", "SSB", 2700);
    assertSeg(433500.0, "70cm", "FM",  12000);
    assertSeg(435500.0, "70cm", "SAT", 0);
}

static void test_bant_icinde_bosluk_ve_bant_disi() {
    const BpBand *bd = nullptr;
    TEST_ASSERT_NULL(bpFind(144970.0, &bd));     // 144.9625-144.975 arası
    TEST_ASSERT_NOT_NULL(bd);
    TEST_ASSERT_EQUAL_STRING("2m", bd->name);

    bd = (const BpBand *)1;
    TEST_ASSERT_NULL(bpFind(27555.0, &bd));      // 11 m
    TEST_ASSERT_NULL(bd);
    TEST_ASSERT_NULL(bpFind(10368100.0));        // 3 cm: uint32 Hz taşmamalı
    TEST_ASSERT_NULL(bpFind(0.0));
    TEST_ASSERT_NULL(bpFind(-5.0));
    TEST_ASSERT_EQUAL_STRING("", bpTagOfKHz(27555.0));
    TEST_ASSERT_EQUAL_STRING("CW", bpTagOfKHz(14025.0));
}

// ---------------------------------------------------------------------
//  Biçimlendirme
// ---------------------------------------------------------------------
static void test_mhz_bicimi() {
    char b[16];
    bpFmtMHz(14070000, b, sizeof(b));   TEST_ASSERT_EQUAL_STRING("14.070", b);
    bpFmtMHz(5351500, b, sizeof(b));    TEST_ASSERT_EQUAL_STRING("5.3515", b);
    bpFmtMHz(144962500, b, sizeof(b));  TEST_ASSERT_EQUAL_STRING("144.9625", b);
    bpFmtMHz(1810000, b, sizeof(b));    TEST_ASSERT_EQUAL_STRING("1.810", b);
    bpFmtMHz(440000000, b, sizeof(b));  TEST_ASSERT_EQUAL_STRING("440.000", b);
    bpFmtMHz(135700, b, sizeof(b));     TEST_ASSERT_EQUAL_STRING("0.1357", b);
    bpFmtMHz(14070000, b, 4);           TEST_ASSERT_EQUAL_STRING("14.", b);   // taşmaz
}

static void test_bant_genisligi_bicimi() {
    char b[8];
    bpFmtBw(0, b, sizeof(b));       TEST_ASSERT_EQUAL_STRING("-", b);
    bpFmtBw(20, b, sizeof(b));      TEST_ASSERT_EQUAL_STRING("20", b);
    bpFmtBw(500, b, sizeof(b));     TEST_ASSERT_EQUAL_STRING("500", b);
    bpFmtBw(2700, b, sizeof(b));    TEST_ASSERT_EQUAL_STRING("2.7k", b);
    bpFmtBw(6000, b, sizeof(b));    TEST_ASSERT_EQUAL_STRING("6k", b);
    bpFmtBw(12000, b, sizeof(b));   TEST_ASSERT_EQUAL_STRING("12k", b);
    bpFmtBw(500000, b, sizeof(b));  TEST_ASSERT_EQUAL_STRING("500k", b);
}

// ---------------------------------------------------------------------
//  Kayan şerit
// ---------------------------------------------------------------------
static void test_serit_satirlari() {
    size_t n = bpTickerCount();
    TEST_ASSERT_TRUE(n > 50);
    char b[96];
    bpTickerLine(0, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("160m  1.810-1.838  CW (1836 CW QRP)", b);
    // 160m: 4 segment + FT8 işareti
    bpTickerLine(4, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("160m  FT8 1.840  (WSJT-X, plan dışı)", b);
    bpTickerLine(5, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("80m   3.500-3.510  CW, kıtalararası öncelik", b);
    // Döngü: n. satır 0. satırla aynı
    char c[96];
    bpTickerLine(n, c, sizeof(c));
    bpTickerLine(0, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING(b, c);
    // Gizli bantlar (630m, 4m) şeritte yok; 20m FT8 satırı var
    bool found20 = false;
    for (size_t i = 0; i < n; i++) {
        bpTickerLine(i, b, sizeof(b));
        TEST_ASSERT_TRUE(strlen(b) > 0);
        TEST_ASSERT_NULL(strstr(b, "630m"));
        TEST_ASSERT_TRUE(strncmp(b, "4m ", 3) != 0);
        if (!strcmp(b, "20m   FT8 14.074  (WSJT-X, plan dışı)")) found20 = true;
    }
    TEST_ASSERT_TRUE(found20);
}

static void test_serit_kisa_tampon_tasmaz() {
    char b[12];
    memset(b, 'X', sizeof(b));
    bpTickerLine(0, b, 8);
    TEST_ASSERT_EQUAL_UINT32(7, strlen(b));
    TEST_ASSERT_EQUAL_CHAR('X', b[8]);
}

// ---------------------------------------------------------------------
//  Test mühendisi eklemeleri (2026-12-04)
// ---------------------------------------------------------------------
// Her segmentin uçları: lo kendisini bulur, hi-1 Hz kendisini bulur,
// hi yalnız bandın son segmentiyse kendisini bulur; tek kanal ±1 Hz bulunmaz.
static void test_her_segment_uclarinda_kendisini_bulur() {
    char msg[64];
    for (size_t b = 0; b < bpBandCount(); b++) {
        const BpBand *bd = bpBandAt(b);
        for (uint16_t k = 0; k < bd->segCount; k++) {
            const BpSegment *s = bpSegmentAt(bd->firstSeg + k);
            bool last = (k + 1 == bd->segCount);
            snprintf(msg, sizeof(msg), "%s seg %u lo=%lu", bd->name, (unsigned)k, (unsigned long)s->loHz);
            const BpBand *ob = nullptr;
            TEST_ASSERT_EQUAL_PTR_MESSAGE(s, bpFind(s->loHz / 1000.0, &ob), msg);
            TEST_ASSERT_EQUAL_PTR_MESSAGE(bd, ob, msg);
            if (s->loHz == s->hiHz) {
                TEST_ASSERT_TRUE_MESSAGE(bpFind((s->loHz - 1) / 1000.0) != s, msg);
                TEST_ASSERT_TRUE_MESSAGE(bpFind((s->loHz + 1) / 1000.0) != s, msg);
                continue;
            }
            TEST_ASSERT_EQUAL_PTR_MESSAGE(s, bpFind((s->hiHz - 1) / 1000.0), msg);
            if (last) TEST_ASSERT_EQUAL_PTR_MESSAGE(s, bpFind(s->hiHz / 1000.0), msg);
            else      TEST_ASSERT_TRUE_MESSAGE(bpFind(s->hiHz / 1000.0) != s, msg);
        }
        // Bandın 1 Hz dışı: bant bulunmaz
        const BpBand *ob = (const BpBand *)1;
        TEST_ASSERT_NULL(bpFind((bd->loHz - 1) / 1000.0, &ob));
        TEST_ASSERT_NULL_MESSAGE(ob, bd->name);
        ob = (const BpBand *)1;
        TEST_ASSERT_NULL(bpFind((bd->hiHz + 1) / 1000.0, &ob));
        TEST_ASSERT_NULL_MESSAGE(ob, bd->name);
    }
}

// Bant sınırları: IARU R1 HF 2020 / VHF 2020 / UHF 2020 belgeleri
// (6m: R1 VHF planı 52-54 MHz'i "all mode, 500 kHz" satırıyla gösterir)
static void test_bant_sinirlari_iaru_r1() {
    struct { const char *n; uint32_t lo, hi; } ref[] = {
        {"630m", 472000, 479000},       {"160m", 1810000, 2000000},
        {"80m", 3500000, 3800000},      {"60m", 5351500, 5366500},
        {"40m", 7000000, 7200000},      {"30m", 10100000, 10150000},
        {"20m", 14000000, 14350000},    {"17m", 18068000, 18168000},
        {"15m", 21000000, 21450000},    {"12m", 24890000, 24990000},
        {"10m", 28000000, 29700000},    {"6m", 50000000, 54000000},
        {"4m", 70000000, 70500000},     {"2m", 144000000, 146000000},
        {"70cm", 430000000, 440000000},
    };
    TEST_ASSERT_EQUAL_UINT32(sizeof(ref) / sizeof(ref[0]), bpBandCount());
    for (size_t i = 0; i < bpBandCount(); i++) {
        const BpBand *bd = bpBandAt(i);
        TEST_ASSERT_EQUAL_STRING(ref[i].n, bd->name);
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(ref[i].lo, bd->loHz, bd->name);
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(ref[i].hi, bd->hiHz, bd->name);
    }
}

// CW-only başlangıçlar: aralığın her kHz'i "CW" etiketli olmalı
static void assertAllCw(double loK, double hiK, const char *band) {
    for (double k = loK; k < hiK; k += 0.5) {
        const char *t = bpTagOfKHz(k);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("CW", t, band);
    }
}
static void test_cw_only_baslangiclari() {
    assertAllCw(1810, 1838, "160m");
    assertAllCw(3500, 3570, "80m");
    assertAllCw(7000, 7040, "40m");
    assertAllCw(10100, 10130, "30m");
    assertAllCw(14000, 14070, "20m");
    assertAllCw(18068, 18095, "17m");
    assertAllCw(21000, 21070, "15m");
    assertAllCw(24890, 24915, "12m");
    assertAllCw(28000, 28070, "10m");
    TEST_ASSERT_EQUAL_STRING("DIG", bpTagOfKHz(14070.0));
    TEST_ASSERT_EQUAL_STRING("DIG", bpTagOfKHz(7040.0));
}

// FT8 işaretleri kendi bantlarının içinde ve plan segmentinde
static void test_ft8_isaretleri_bant_icinde() {
    for (size_t m = 0; m < bpMarkCount(); m++) {
        const BpMark *mk = bpMarkAt(m);
        const BpBand *bd = nullptr;
        TEST_ASSERT_NOT_NULL_MESSAGE(bpFind(mk->hz / 1000.0, &bd), mk->text);
        TEST_ASSERT_NOT_NULL(bd);
    }
}

// DX tablosu: spot frekansı float (Spot.freqKHz). Float yuvarlaması segment
// sınırında yanlış segment seçtirmemeli.
static void test_float_spot_frekansi_sinirda() {
    TEST_ASSERT_EQUAL_STRING("CW",  bpTagOfKHz((double)14069.9f));
    TEST_ASSERT_EQUAL_STRING("DIG", bpTagOfKHz((double)14070.0f));
    TEST_ASSERT_EQUAL_STRING("FM",  bpTagOfKHz((double)145500.0f));
    TEST_ASSERT_EQUAL_STRING("SAT", bpTagOfKHz((double)145800.0f));
    TEST_ASSERT_EQUAL_STRING("CW",  bpTagOfKHz((double)432050.0f));
}

// Şerit satırları 96 baytlık UI tamponuna kesilmeden sığmalı (UTF-8 BAYT sayısı;
// Türkçe harfler 2 bayt tutar)
static void test_serit_satirlari_ui_tamponuna_sigar() {
    char b[200];
    for (size_t i = 0; i < bpTickerCount(); i++) {
        bpTickerLine(i, b, sizeof(b));
        TEST_ASSERT_TRUE_MESSAGE(strlen(b) < 95, b);
    }
}

// UHF 2020 belgesi: 434.000-434.594 "12 KHz, All mode - ATV".
static void test_70cm_atv_bant_genisligi_belgeyle_ayni() {
    assertSeg(434300.0, "70cm", "ATV", 12000);
}

// ---- Türkiye (BTK Milli Frekans Planı 2023) ----
static void test_tr_tablosu_sirali_ve_cakismasiz() {
    TEST_ASSERT_TRUE(bpTrCount() > 0);
    for (size_t i = 0; i < bpTrCount(); i++) {
        const BpTrRange *r = bpTrAt(i);
        TEST_ASSERT_TRUE(r->loHz < r->hiHz);
        TEST_ASSERT_TRUE(r->status == 'P' || r->status == 'S');
        if (i) TEST_ASSERT_TRUE(bpTrAt(i - 1)->hiHz <= r->loHz);
    }
    TEST_ASSERT_NULL(bpTrAt(bpTrCount()));
}

static void test_tr_izinli_frekanslar_btk_mfp_2023() {
    // İzinli
    const double ok[] = {475, 1810, 1845, 1850, 3500, 3700, 3800, 5357, 7100, 10120, 14200,
                         14350, 18100, 21300, 24900, 28500, 29700, 50100, 51999,
                         145500, 430500, 431700, 432200, 433500, 436000, 439300};
    for (double f : ok) TEST_ASSERT_TRUE_MESSAGE(bpTrAllowedKHz(f), "izinli olmali");
    // R1'de var, TR'de yok
    const double no[] = {1851, 1900, 1999, 52001, 53000, 70200, 430100, 431000, 433200,
                         434500, 434800, 438500, 439500, 0, -5};
    for (double f : no) TEST_ASSERT_FALSE_MESSAGE(bpTrAllowedKHz(f), "TR'de olmamali");
}

static void test_tr_segment_etiketleri() {
    // 160m: 1810-1838 P, 1840-1843 S, 1843-2000 kısmi
    TEST_ASSERT_EQUAL_STRING("Evet",    bpTrLabel(1810000, 1838000));
    TEST_ASSERT_EQUAL_STRING("Evet(S)", bpTrLabel(1840000, 1843000));
    TEST_ASSERT_EQUAL_STRING("Kısmi",   bpTrLabel(1843000, 2000000));
    // 80m 3600-3620: 3610'da P->S geçişi; temkinli 'S'
    TEST_ASSERT_EQUAL_STRING("Evet(S)", bpTrLabel(3600000, 3620000));
    TEST_ASSERT_EQUAL_STRING("Evet",    bpTrLabel(3500000, 3510000));
    // 70cm: R1 röle girişi 433.000-433.375 TR'de yok; 435-436 uydu var
    TEST_ASSERT_EQUAL_STRING("YOK",     bpTrLabel(433000000, 433375000));
    TEST_ASSERT_EQUAL_STRING("Evet",    bpTrLabel(435000000, 436000000));
    TEST_ASSERT_EQUAL_STRING("Kısmi",   bpTrLabel(430000000, 431975000));
    // 4m tamamen yok, 6m 52-54 yok
    TEST_ASSERT_EQUAL_STRING("YOK",     bpTrLabel(70000000, 70500000));
    TEST_ASSERT_EQUAL(BP_TR_NONE,       bpTrCoverage(52000000, 54000000));
    // Tek kanal
    TEST_ASSERT_EQUAL(BP_TR_FULL,       bpTrCoverage(144500000, 144500000));
    // Her R1 segmenti için etiket boş değil ve 7 karakteri aşmıyor (TR sütunu)
    for (size_t i = 0; i < bpSegmentCount(); i++) {
        const BpSegment *s = bpSegmentAt(i);
        const char *l = bpTrLabel(s->loHz, s->hiHz);
        TEST_ASSERT_TRUE(strlen(l) > 0 && strlen(l) <= 7);   // bayt; "Kısmi" = 6 bayt
    }
}

// ---------------------------------------------------------------------
static const char *sbOf(const char *name) {
    for (size_t i = 0; i < bpBandCount(); i++)
        if (strcmp(bpBandAt(i)->name, name) == 0) return bpSsbSideband(bpBandAt(i));
    TEST_FAIL_MESSAGE(name);
    return nullptr;
}

static void test_ssb_yan_bant() {
    TEST_ASSERT_EQUAL_STRING("LSB", sbOf("160m"));
    TEST_ASSERT_EQUAL_STRING("LSB", sbOf("80m"));
    TEST_ASSERT_EQUAL_STRING("USB", sbOf("60m"));   // istisna
    TEST_ASSERT_EQUAL_STRING("LSB", sbOf("40m"));
    TEST_ASSERT_NULL(sbOf("30m"));                  // SSB yok
    TEST_ASSERT_NULL(sbOf("630m"));
    const char *usb[] = {"20m", "17m", "15m", "12m", "10m", "6m", "4m", "2m", "70cm"};
    for (const char *n : usb) TEST_ASSERT_EQUAL_STRING_MESSAGE("USB", sbOf(n), n);
    TEST_ASSERT_NULL(bpSsbSideband(nullptr));
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_tablo_segmentler_bant_icinde_sirali_ve_cakismasiz);
    RUN_TEST(test_tablo_metinleri_utf8_ve_fontta);
    RUN_TEST(test_turkce_metinler);
    RUN_TEST(test_serit_utf8_kesme_guvenli);
    RUN_TEST(test_sekme_bantlari_istenen_sirada);
    RUN_TEST(test_hf_cw_segmentleri);
    RUN_TEST(test_hf_dar_bant_ve_ft8);
    RUN_TEST(test_hf_ses_ve_beacon);
    RUN_TEST(test_segment_sinirlari);
    RUN_TEST(test_10m_fm_kanallari_tek_frekans);
    RUN_TEST(test_vhf_uhf);
    RUN_TEST(test_bant_icinde_bosluk_ve_bant_disi);
    RUN_TEST(test_mhz_bicimi);
    RUN_TEST(test_bant_genisligi_bicimi);
    RUN_TEST(test_serit_satirlari);
    RUN_TEST(test_serit_kisa_tampon_tasmaz);
    RUN_TEST(test_her_segment_uclarinda_kendisini_bulur);
    RUN_TEST(test_bant_sinirlari_iaru_r1);
    RUN_TEST(test_cw_only_baslangiclari);
    RUN_TEST(test_ft8_isaretleri_bant_icinde);
    RUN_TEST(test_float_spot_frekansi_sinirda);
    RUN_TEST(test_serit_satirlari_ui_tamponuna_sigar);
    RUN_TEST(test_70cm_atv_bant_genisligi_belgeyle_ayni);
    RUN_TEST(test_tr_tablosu_sirali_ve_cakismasiz);
    RUN_TEST(test_tr_izinli_frekanslar_btk_mfp_2023);
    RUN_TEST(test_tr_segment_etiketleri);
    RUN_TEST(test_ssb_yan_bant);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
    delay(2000);
    runAll();
}
void loop() {}
#else
int main() { return runAll(); }
#endif
