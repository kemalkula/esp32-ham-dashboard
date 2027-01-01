// lib/netguard birim testleri (Unity): çekimde sessizlik ve toplam süre sınırı
#include <unity.h>
#include <string.h>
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

// Uzunluk bildirmeyen yanıt: gövde bağlantı kapanınca biter (sahte bağlantı ve saat)
struct FakeNet {
    uint32_t now = 0;
    int left = 0;                 // gelecek bayt
    bool closes = true;           // veri bitince sunucu kapatıyor mu
    int calls = 0;
    bool connected() { return ++calls < 100000 && (left > 0 || !closes); }
    int available() { return left > 700 ? 700 : left; }
    size_t readBytes(uint8_t *b, size_t n) { memset(b, 'x', n); left -= (int)n; return n; }
};
struct FakeSink {
    FakeNet &net;
    NetGuard g;
    size_t got = 0, cap = 100000;
    bool err = false;
    explicit FakeSink(FakeNet &n) : net(n) { ngStart(g, n.now); }
    size_t write(const uint8_t *, size_t n) {
        const bool alive = ngAlive(g, net.now, n);
        if (!n) net.now += 5;
        if (!alive) { err = true; return 0; }
        if (got + n > cap) return 0;
        got += n;
        return n;
    }
    int getWriteError() { return err; }
};

static void test_uzunluksuz_govde_kapaninca_biter() {
    FakeNet net; net.left = 1600;
    FakeSink sink(net);
    TEST_ASSERT_EQUAL_INT(1600, ngPumpToClose(net, net, sink));
    TEST_ASSERT_EQUAL_UINT32(1600, sink.got);
}

static void test_uzunluksuz_govde_susarsa_birakilir() {
    FakeNet net; net.left = 1600; net.closes = false;
    FakeSink sink(net);
    TEST_ASSERT_EQUAL_INT(-1, ngPumpToClose(net, net, sink));
    TEST_ASSERT_TRUE(net.now >= NG_SILENCE_MS && net.now <= NG_SILENCE_MS + 10);
}

static void test_uzunluksuz_govde_tasarsa_birakilir() {
    FakeNet net; net.left = 5000;
    FakeSink sink(net); sink.cap = 1000;
    TEST_ASSERT_EQUAL_INT(-1, ngPumpToClose(net, net, sink));
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_sessizlik_siniri);
    RUN_TEST(test_toplam_sinir);
    RUN_TEST(test_millis_basa_sarma);
    RUN_TEST(test_uzunluksuz_govde_kapaninca_biter);
    RUN_TEST(test_uzunluksuz_govde_susarsa_birakilir);
    RUN_TEST(test_uzunluksuz_govde_tasarsa_birakilir);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
