//  Madde 48: telefondan konum, kod ve veri denetimi
#include <unity.h>
#include <string.h>
#include "phoneloc.h"
static PlSession s; static double la, lo; static uint32_t ac;
static const uint8_t RND[PL_TOK_LEN] = {0, 1, 2, 3, 4, 31, 32, 63, 255, 128};
void setUp() { plStart(s, RND, 1000); la = lo = 0; ac = 0; }
void tearDown() {}
static PlResult sub(const char *t, const char *a = "40.6100", const char *b = "31.2800", const char *c = "12.4", uint32_t now = 2000) {
    return plSubmit(s, now, t, a, b, c, la, lo, ac);
}
static void tDogru() {
    char t[PL_TOK_LEN + 1]; strcpy(t, s.tok);
    TEST_ASSERT_EQUAL(PL_OK, sub(t));
    TEST_ASSERT_EQUAL_DOUBLE(40.61, la); TEST_ASSERT_EQUAL_DOUBLE(31.28, lo); TEST_ASSERT_EQUAL_UINT32(12, ac);
    TEST_ASSERT_EQUAL(PL_NO_SESSION, sub(t));            // tek kullanım
}
static void tKod() {
    TEST_ASSERT_EQUAL_STRING("ABCDE9A99A", s.tok);
    TEST_ASSERT_EQUAL_UINT32(PL_TOK_LEN, strlen(s.tok));
    TEST_ASSERT_EQUAL(PL_BAD_TOKEN, sub("")); TEST_ASSERT_EQUAL(PL_BAD_TOKEN, sub(nullptr));
    char t[PL_TOK_LEN + 1]; strcpy(t, s.tok); t[9] ^= 1;
    TEST_ASSERT_EQUAL(PL_BAD_TOKEN, sub(t));
}
static void tDenemeSiniri() {
    char t[PL_TOK_LEN + 1]; strcpy(t, s.tok);
    for (int i = 0; i < PL_MAX_TRIES; i++) TEST_ASSERT_EQUAL(PL_BAD_TOKEN, sub("YANLISKODU"));
    TEST_ASSERT_EQUAL(PL_NO_SESSION, sub(t));
}
static void tSure() {
    char t[PL_TOK_LEN + 1]; strcpy(t, s.tok);
    TEST_ASSERT_TRUE(plLive(s, 1000 + PL_TTL_MS - 1)); TEST_ASSERT_FALSE(plLive(s, 1000 + PL_TTL_MS));
    TEST_ASSERT_EQUAL(PL_EXPIRED, sub(t, "1", "1", "1", 1000 + PL_TTL_MS));
    TEST_ASSERT_EQUAL(PL_NO_SESSION, sub(t));
    plStart(s, RND, 0xFFFFFF00u); TEST_ASSERT_TRUE(plLive(s, 100));   // millis taşması
}
static void tVeri() {
    char t[PL_TOK_LEN + 1]; strcpy(t, s.tok);
    const char *bad[] = {"", "nan", "inf", "1e1", "0x10", "90.1", "-90.1", " 40", "40 ", "4.0.1", "--4", "-", ".", "40,6", "000000000000000000001"};
    for (const char *b : bad) TEST_ASSERT_EQUAL_MESSAGE(PL_BAD_DATA, sub(t, b), b);
    TEST_ASSERT_EQUAL(PL_BAD_DATA, sub(t, "40", "180.5")); TEST_ASSERT_EQUAL(PL_BAD_DATA, sub(t, "40", "30", "-1"));
    TEST_ASSERT_EQUAL(PL_OK, sub(t, "-90", "-180", "0"));
}
static void tUrl() {
    char u[160], k[20];
    TEST_ASSERT_TRUE(plUrl(s, "192.168.100.126", u, sizeof(u)));
    TEST_ASSERT_NOT_NULL(strstr(u, "/konum/#h=192.168.100.126&t=")); TEST_ASSERT_FALSE(plUrl(s, "1.1.1.1", k, sizeof(k)));
}
int main() { UNITY_BEGIN(); RUN_TEST(tDogru); RUN_TEST(tKod); RUN_TEST(tDenemeSiniri); RUN_TEST(tSure); RUN_TEST(tVeri); RUN_TEST(tUrl); return UNITY_END(); }
