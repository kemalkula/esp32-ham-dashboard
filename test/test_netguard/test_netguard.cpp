// lib/netguard birim testleri (Unity): çekimde sessizlik ve toplam süre sınırı
#include <unity.h>
#include "netguard.h"

void setUp() {}
void tearDown() {}

static void test_sessizlik_siniri() {
    NetGuard g;
    ngStart(g, 1000);
    TEST_ASSERT_TRUE(ngAlive(g, 1000 + NG_SILENCE_MS, 0));
    TEST_ASSERT_FALSE(ngAlive(g, 1001 + NG_SILENCE_MS, 0));
    ngStart(g, 1000);
    TEST_ASSERT_TRUE(ngAlive(g, 15000, 10));                 // veri sayacı tazeler
    TEST_ASSERT_TRUE(ngAlive(g, 15000 + NG_SILENCE_MS, 0));
    TEST_ASSERT_FALSE(ngAlive(g, 15001 + NG_SILENCE_MS, 0));
}

static void test_toplam_sinir() {                            // damla damla veri de sonsuza gitmez
    NetGuard g;
    ngStart(g, 0);
    uint32_t t = 0;
    while (t + 5000 <= NG_TOTAL_MS) { t += 5000; TEST_ASSERT_TRUE(ngAlive(g, t, 1)); }
    TEST_ASSERT_FALSE(ngAlive(g, NG_TOTAL_MS + 1, 1));
}

static void test_millis_basa_sarma() {
    NetGuard g;
    ngStart(g, 0xFFFFF000u);
    TEST_ASSERT_TRUE(ngAlive(g, 0x00000100u, 0));
    TEST_ASSERT_TRUE(ngAlive(g, 0x00000200u, 5));
    TEST_ASSERT_TRUE(ngAlive(g, 0x00000200u + NG_SILENCE_MS, 0));
    TEST_ASSERT_FALSE(ngAlive(g, 0x00000201u + NG_SILENCE_MS, 0));
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_sessizlik_siniri);
    RUN_TEST(test_toplam_sinir);
    RUN_TEST(test_millis_basa_sarma);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
