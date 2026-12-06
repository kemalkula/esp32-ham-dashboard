// =====================================================================
//  lib/battery birim testleri (Unity): Li-ion gerilim -> yüzde eğrisi,
//  bölücü oranı, yumuşatma, histerezis, şarj/dolu/düşük durumu
// =====================================================================
#include <unity.h>
#include <string.h>
#include "battery.h"

void setUp() {}
void tearDown() {}

static void test_bolucu() {
    TEST_ASSERT_EQUAL(4200, batMvFromAdc(2100, 2.0f));   // 100k/100k: 4.2 V -> 2.1 V
    TEST_ASSERT_EQUAL(3700, batMvFromAdc(1850, 2.0f));
    TEST_ASSERT_EQUAL(0, batMvFromAdc(0, 2.0f));
    TEST_ASSERT_EQUAL(0, batMvFromAdc(-5, 2.0f));
    TEST_ASSERT_EQUAL(0, batMvFromAdc(2000, 0.0f));
    TEST_ASSERT_EQUAL(0, batMvFromAdc(2000, -1.0f));
    TEST_ASSERT_EQUAL(3300, batMvFromAdc(1000, 3.3f));
}

static void test_egri_noktalari() {
    TEST_ASSERT_EQUAL(100, batPctFromMv(4300));
    TEST_ASSERT_EQUAL(100, batPctFromMv(4200));
    TEST_ASSERT_EQUAL(90, batPctFromMv(4110));
    TEST_ASSERT_EQUAL(50, batPctFromMv(3840));
    TEST_ASSERT_EQUAL(10, batPctFromMv(3690));
    TEST_ASSERT_EQUAL(0, batPctFromMv(3270));
    TEST_ASSERT_EQUAL(0, batPctFromMv(2900));
    TEST_ASSERT_EQUAL(0, batPctFromMv(-1));
    // ara değer: 3870 (60) ile 3910 (65) arası 3890 -> 62 ya da 63
    int p = batPctFromMv(3890);
    TEST_ASSERT_TRUE(p == 62 || p == 63);
    TEST_ASSERT_EQUAL(98, batPctFromMv(4180));             // 4150(95)..4200(100)
}

static void test_egri_tekduze() {
    int prev = -1;
    for (int mv = 3000; mv <= 4400; mv++) {
        int p = batPctFromMv(mv);
        TEST_ASSERT_TRUE(p >= 0 && p <= 100);
        TEST_ASSERT_TRUE_MESSAGE(p >= prev, "egri azalmamali");
        prev = p;
    }
}

static void test_yumusatma() {
    BatFilter f;
    batFilterReset(f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 3900.0f, batFilterAdd(f, 3900, 0.2f));   // ilk örnek doğrudan
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 3880.0f, batFilterAdd(f, 3800, 0.2f));   // 3900 + 0.2*(-100)
    // tek bir sıçrama (ör. telsiz yayınında gerilim çöküşü) az etkiler
    float v = batFilterAdd(f, 3000, 0.1f);
    TEST_ASSERT_TRUE(v > 3780 && v < 3800);
    // sabit girdide yakınsar
    for (int i = 0; i < 200; i++) v = batFilterAdd(f, 4000, 0.2f);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 4000.0f, v);
    // alpha sınırları
    batFilterReset(f);
    batFilterAdd(f, 100, 5.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 200.0f, batFilterAdd(f, 200, 5.0f));     // 1'e kırpılır
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 200.0f, batFilterAdd(f, 900, -1.0f));    // 0'a kırpılır
}

static void test_histerezis() {
    TEST_ASSERT_EQUAL(57, batPctHyst(-1, 57));     // ilk değer
    TEST_ASSERT_EQUAL(57, batPctHyst(57, 58));     // küçük titreşim gizlenir
    TEST_ASSERT_EQUAL(57, batPctHyst(57, 55));
    TEST_ASSERT_EQUAL(54, batPctHyst(57, 54));     // 3 puan: güncellenir
    TEST_ASSERT_EQUAL(60, batPctHyst(57, 60));
    TEST_ASSERT_EQUAL(100, batPctHyst(99, 100));   // uçlar hep gösterilir
    TEST_ASSERT_EQUAL(0, batPctHyst(1, 0));
    TEST_ASSERT_EQUAL(100, batPctHyst(50, 150));   // kırpma
    TEST_ASSERT_EQUAL(0, batPctHyst(50, -4));
    // 1 puanlık adımlarla yavaş düşüş de sonunda görünür
    int shown = 80;
    for (int fresh = 80; fresh >= 70; fresh--) shown = batPctHyst(shown, fresh);
    TEST_ASSERT_TRUE(shown <= 72);
}

static void test_egilim_ve_durum() {
    BatTrend t;
    batTrendReset(t);
    TEST_ASSERT_EQUAL(0, batTrendDelta(t));
    TEST_ASSERT_EQUAL(BAT_ST_NONE, batStatus(0, t));
    TEST_ASSERT_EQUAL(BAT_ST_ABSENT, batStatus(800, t));          // yüzen giriş
    TEST_ASSERT_EQUAL(BAT_ST_DISCHARGING, batStatus(3850, t));
    TEST_ASSERT_EQUAL(BAT_ST_LOW, batStatus(3450, t));
    TEST_ASSERT_EQUAL(BAT_ST_FULL, batStatus(4190, t));
    // yükselen gerilim: şarj
    for (int i = 0; i < 4; i++) batTrendPush(t, 3900 + i * 10);  // 3900..3930
    TEST_ASSERT_EQUAL(30, batTrendDelta(t));
    TEST_ASSERT_EQUAL(BAT_ST_CHARGING, batStatus(3930, t));
    // tek büyük adım (yük toparlanması) şarj değil
    BatTrend u;
    batTrendReset(u);
    batTrendPush(u, 3700);
    batTrendPush(u, 3800);
    int r = 0;
    TEST_ASSERT_EQUAL(1, batTrendRiseRun(u, &r));
    TEST_ASSERT_EQUAL(100, r);
    TEST_ASSERT_EQUAL(BAT_ST_DISCHARGING, batStatus(3800, u));
    // pencere dolup kayınca eski yükseliş unutulur
    for (int i = 0; i < BAT_TREND_SAMPLES; i++) batTrendPush(t, 3925);
    TEST_ASSERT_EQUAL(0, batTrendDelta(t));
    TEST_ASSERT_EQUAL(BAT_ST_DISCHARGING, batStatus(3925, t));
    // düşüş şarj sayılmaz
    batTrendReset(t);
    for (int i = 0; i < BAT_TREND_SAMPLES; i++) batTrendPush(t, 4000 - i * 15);
    TEST_ASSERT_TRUE(batTrendDelta(t) < 0);
    TEST_ASSERT_EQUAL(BAT_ST_DISCHARGING, batStatus(3925, t));
    // pencereden fazla örnek: halka taşmaz, n sınırlı
    for (int i = 0; i < 100; i++) batTrendPush(t, 3700 + i);
    TEST_ASSERT_EQUAL(BAT_TREND_SAMPLES, t.n);
    TEST_ASSERT_EQUAL(BAT_TREND_SAMPLES - 1, batTrendDelta(t));
}

static void test_metinler() {
    for (int s = 0; s <= BAT_ST_FULL; s++) TEST_ASSERT_TRUE(strlen(batStatusText((BatStatus)s)) > 0);
    TEST_ASSERT_EQUAL_STRING("Şarj oluyor", batStatusText(BAT_ST_CHARGING));
    TEST_ASSERT_EQUAL_STRING("Ölçüm yok", batStatusText((BatStatus)99));
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_bolucu);
    RUN_TEST(test_egri_noktalari);
    RUN_TEST(test_egri_tekduze);
    RUN_TEST(test_yumusatma);
    RUN_TEST(test_histerezis);
    RUN_TEST(test_egilim_ve_durum);
    RUN_TEST(test_metinler);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
