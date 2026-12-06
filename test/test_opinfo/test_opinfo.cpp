// =====================================================================
//  lib/opinfo birim testleri (Unity): açılış ekranı operatör bilgisi
//  (ad soyad / e-posta) temizleme ve doğrulama
// =====================================================================
#include <unity.h>
#include <string.h>
#include "opinfo.h"

void setUp() {}
void tearDown() {}

static void test_temizle() {
    char o[64];
    opClean("  Kemal   Kula  ", o, sizeof(o));
    TEST_ASSERT_EQUAL_STRING("Kemal Kula", o);
    opClean("Ali\tVeli\r\n", o, sizeof(o));
    TEST_ASSERT_EQUAL_STRING("Ali Veli", o);
    opClean("Şükrü Öztürk", o, sizeof(o));              // UTF-8 olduğu gibi
    TEST_ASSERT_EQUAL_STRING("Şükrü Öztürk", o);
    opClean("a\x01" "b\x7f" "c", o, sizeof(o));         // kontrol karakterleri atılır
    TEST_ASSERT_EQUAL_STRING("abc", o);
    opClean(nullptr, o, sizeof(o));
    TEST_ASSERT_EQUAL_STRING("", o);
    opClean("   ", o, sizeof(o));
    TEST_ASSERT_EQUAL_STRING("", o);
}

static void test_temizle_utf8_bolmez() {
    // "ŞŞŞ" = 6 bayt; 5 baytlık tampona (4 + NUL) iki harf sığar, üçüncü bölünmez
    char o[5];
    opClean("ŞŞŞ", o, sizeof(o));
    TEST_ASSERT_EQUAL_STRING("ŞŞ", o);
    char p[4];                                           // 3 bayt: tek "Ş" (2 bayt)
    opClean("ŞŞ", p, sizeof(p));
    TEST_ASSERT_EQUAL_STRING("Ş", p);
    // Boşluk + harf sığmıyorsa sondaki boşluk da yazılmaz
    char q[3];
    opClean("a Ş", q, sizeof(q));
    TEST_ASSERT_EQUAL_STRING("a", q);
    // Bozuk UTF-8 baytı atlanır
    char r[16];
    opClean("a\xC3" "b", r, sizeof(r));
    TEST_ASSERT_EQUAL_STRING("ab", r);
    TEST_ASSERT_TRUE(opUtf8Valid(r));
}

static void test_utf8_gecerlilik() {
    TEST_ASSERT_TRUE(opUtf8Valid(""));
    TEST_ASSERT_TRUE(opUtf8Valid("ğüşıöç ĞÜŞİÖÇ"));
    TEST_ASSERT_FALSE(opUtf8Valid("\xC3"));              // yarım
    TEST_ASSERT_FALSE(opUtf8Valid("\xC0\xAF"));          // fazla uzun '/'
    TEST_ASSERT_FALSE(opUtf8Valid("\xED\xA0\x80"));      // vekil (U+D800)
    TEST_ASSERT_FALSE(opUtf8Valid("\xF4\x90\x80\x80"));  // > U+10FFFF
    TEST_ASSERT_FALSE(opUtf8Valid(nullptr));
}

static void test_ad_soyad() {
    TEST_ASSERT_TRUE(opNameValid(""));
    TEST_ASSERT_TRUE(opNameValid("AD SOYAD"));
    TEST_ASSERT_TRUE(opNameValid("Kemal Kula"));
    TEST_ASSERT_TRUE(opNameValid("Çağrı Işık"));
    char s[64];
    memset(s, 'a', OP_NAME_MAX);
    s[OP_NAME_MAX] = 0;
    TEST_ASSERT_TRUE(opNameValid(s));                    // tam 40 bayt
    s[OP_NAME_MAX] = 'a';
    s[OP_NAME_MAX + 1] = 0;
    TEST_ASSERT_FALSE(opNameValid(s));                   // 41 bayt
    // 20 Türkçe harf = 40 bayt: geçerli; 21 = 42 bayt: geçersiz
    char t[64] = "";
    for (int i = 0; i < 20; i++) strcat(t, "ş");
    TEST_ASSERT_TRUE(opNameValid(t));
    strcat(t, "ş");
    TEST_ASSERT_FALSE(opNameValid(t));
    TEST_ASSERT_FALSE(opNameValid("Ali\nVeli"));
    TEST_ASSERT_FALSE(opNameValid("bozuk \xC3"));
    TEST_ASSERT_FALSE(opNameValid(nullptr));
}

static void test_eposta() {
    TEST_ASSERT_TRUE(opEmailValid(""));                  // boş: satır gizlenir
    TEST_ASSERT_TRUE(opEmailValid("ta0xyz@example.com"));
    TEST_ASSERT_TRUE(opEmailValid("ornek@eposta.com"));
    TEST_ASSERT_TRUE(opEmailValid("a@b"));
    TEST_ASSERT_FALSE(opEmailValid("ab"));
    TEST_ASSERT_FALSE(opEmailValid("kemal.gmail.com"));  // @ yok
    TEST_ASSERT_FALSE(opEmailValid("@gmail.com"));       // önünde karakter yok
    TEST_ASSERT_FALSE(opEmailValid("kemal@"));           // arkasında karakter yok
    TEST_ASSERT_FALSE(opEmailValid("a@b@c"));            // iki @
    TEST_ASSERT_FALSE(opEmailValid("kemal kula@gmail.com"));
    TEST_ASSERT_FALSE(opEmailValid("kemal@gmail.com\t"));
    char s[80];
    memset(s, 'a', sizeof(s));
    s[10] = '@';
    s[OP_EMAIL_MAX] = 0;
    TEST_ASSERT_TRUE(opEmailValid(s));                   // tam 64 bayt
    s[OP_EMAIL_MAX] = 'a';
    s[OP_EMAIL_MAX + 1] = 0;
    TEST_ASSERT_FALSE(opEmailValid(s));                  // 65 bayt
    TEST_ASSERT_FALSE(opEmailValid(nullptr));
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_temizle);
    RUN_TEST(test_temizle_utf8_bolmez);
    RUN_TEST(test_utf8_gecerlilik);
    RUN_TEST(test_ad_soyad);
    RUN_TEST(test_eposta);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
