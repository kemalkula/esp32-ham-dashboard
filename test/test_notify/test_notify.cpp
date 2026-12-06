// lib/notify birim testleri: halka, sessiz aralık, tekrar bekleme, UTF-8 kısaltma
#include <unity.h>
#include <string.h>
#include <stdio.h>
#include "notify.h"

void setUp() {}
void tearDown() {}

static void test_halka_sira_ve_tasma() {
    static NfRing r;
    nfInit(r);
    NfItem out[NF_MAX + 5];
    TEST_ASSERT_EQUAL(0, nfCopy(r, out, NF_MAX));
    char t[16];
    for (int i = 0; i < NF_MAX + 3; i++) {
        snprintf(t, sizeof(t), "n%d", i);
        TEST_ASSERT_EQUAL_UINT32((uint32_t)(i + 1), nfPush(r, 1000 + i, NF_APRS, false, t));
    }
    int n = nfCopy(r, out, NF_MAX + 5);
    TEST_ASSERT_EQUAL(NF_MAX, n);
    snprintf(t, sizeof(t), "n%d", NF_MAX + 2);
    TEST_ASSERT_EQUAL_STRING(t, out[0].text);              // en yeni üstte
    TEST_ASSERT_EQUAL_STRING("n3", out[NF_MAX - 1].text);  // en eski 3 düştü
    TEST_ASSERT_EQUAL(2, nfCopy(r, out, 2));
    TEST_ASSERT_EQUAL(0, nfCopy(r, nullptr, 2));
    TEST_ASSERT_EQUAL(0, nfCopy(r, out, 0));
}

static void test_sonraki_sesli() {
    static NfRing r;
    nfInit(r);
    uint32_t a = nfPush(r, 1, NF_SAT, true, "sessiz");
    uint32_t b = nfPush(r, 2, NF_SAT, false, "ISS 5 dk");
    uint32_t c = nfPush(r, 3, NF_APRS, false, "TA1XYZ 8 km");
    NfItem it;
    TEST_ASSERT_TRUE(nfNextLoud(r, 0, &it));
    TEST_ASSERT_EQUAL_UINT32(b, it.id);                     // sessiz atlanır, en eski sesli
    TEST_ASSERT_TRUE(nfNextLoud(r, b, &it));
    TEST_ASSERT_EQUAL_UINT32(c, it.id);
    TEST_ASSERT_FALSE(nfNextLoud(r, c, &it));
    TEST_ASSERT_TRUE(a < b);
}

static void test_gece_sessiz() {
    // 23:00 - 07:00 (gece yarısını aşar)
    TEST_ASSERT_TRUE(nfQuietNow(true, 1380, 420, 1380));
    TEST_ASSERT_TRUE(nfQuietNow(true, 1380, 420, 0));
    TEST_ASSERT_TRUE(nfQuietNow(true, 1380, 420, 419));
    TEST_ASSERT_FALSE(nfQuietNow(true, 1380, 420, 420));
    TEST_ASSERT_FALSE(nfQuietNow(true, 1380, 420, 1379));
    // 13:00 - 14:00
    TEST_ASSERT_TRUE(nfQuietNow(true, 780, 840, 800));
    TEST_ASSERT_FALSE(nfQuietNow(true, 780, 840, 840));
    // Kapalı, eşit uçlar, saat bilinmiyor
    TEST_ASSERT_FALSE(nfQuietNow(false, 1380, 420, 0));
    TEST_ASSERT_FALSE(nfQuietNow(true, 600, 600, 600));
    TEST_ASSERT_FALSE(nfQuietNow(true, 1380, 420, -1));
}

static void test_tekrar_bekleme() {
    static NfCooldown c;
    nfCooldownInit(c);
    uint32_t k = nfHash("TA1XYZ-9");
    TEST_ASSERT_TRUE(nfCooldownTake(c, k, 1000, 1800));
    TEST_ASSERT_FALSE(nfCooldownTake(c, k, 1000 + 1799, 1800));
    TEST_ASSERT_TRUE(nfCooldownTake(c, k, 1000 + 1800, 1800));
    TEST_ASSERT_FALSE(nfCooldownTake(c, k, 1000 + 1801, 1800));
    // Farklı anahtar etkilenmez
    TEST_ASSERT_TRUE(nfCooldownTake(c, nfHash("TA2ABC"), 1001, 1800));
    // Tablo dolunca en eski düşer, yine çalışır
    for (int i = 0; i < NF_CD_SLOTS + 10; i++) {
        char s[16];
        snprintf(s, sizeof(s), "C%d", i);
        TEST_ASSERT_TRUE(nfCooldownTake(c, nfHash(s), 2000 + i, 1800));
    }
    TEST_ASSERT_TRUE(nfHash("") != 0);
    TEST_ASSERT_TRUE(nfHash("TA1KE") != nfHash("TA1KE-9"));
}

static void test_utf8_kisaltma() {
    char d[8];
    nfUtf8Copy(d, sizeof(d), "abc");
    TEST_ASSERT_EQUAL_STRING("abc", d);
    nfUtf8Copy(d, sizeof(d), "abcdefghij");
    TEST_ASSERT_EQUAL_STRING("abcdefg", d);
    // "abcdeşx": ş (2 bayt) 6. ve 7. baytta -> 7 bayta sığar
    nfUtf8Copy(d, sizeof(d), "abcde\xC5\x9Fx");
    TEST_ASSERT_EQUAL_STRING("abcde\xC5\x9F", d);
    // "abcdefş": ş 7.-8. bayt, sığmaz -> bölünmez
    nfUtf8Copy(d, sizeof(d), "abcdef\xC5\x9F");
    TEST_ASSERT_EQUAL_STRING("abcdef", d);
    // 3 baytlık "·" (U+00B7 2 bayt) ve "→" (E2 86 92)
    nfUtf8Copy(d, sizeof(d), "abcde\xE2\x86\x92");
    TEST_ASSERT_EQUAL_STRING("abcde", d);
    nfUtf8Copy(d, sizeof(d), nullptr);
    TEST_ASSERT_EQUAL_STRING("", d);
    // Uzun metin halkada kısalır, UTF-8 bozulmaz
    static NfRing r;
    nfInit(r);
    char big[200];
    memset(big, 0, sizeof(big));
    for (int i = 0; i < 60; i++) strcat(big, "\xC3\xBC");   // ü x 60 = 120 bayt
    nfPush(r, 1, NF_SYS, false, big);
    NfItem it;
    nfCopy(r, &it, 1);
    TEST_ASSERT_EQUAL(94, (int)strlen(it.text));             // 95 bayta sığan çift sayı
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_halka_sira_ve_tasma);
    RUN_TEST(test_sonraki_sesli);
    RUN_TEST(test_gece_sessiz);
    RUN_TEST(test_tekrar_bekleme);
    RUN_TEST(test_utf8_kisaltma);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
