// =====================================================================
//  Sınır testleri (test-muhendisi, 2026-12-05)
//   - /api/spots: 60 spotluk en kötü durum JSON'u 24 KB tampona sığıyor mu
//     (web.cpp hSpots ile aynı anahtarlar; JSON_CAP = 24 * 1024)
//   - jsonw: 32 baytlık SSID'de tırnak/ters bölü, DEL ve UTF-8 geçişi
//   - wifilist: liste doluyken eklemede EN ESKİ kayıt düşer (portal
//     zaman aşımında yeniden ekleme riskinin dayandığı davranış)
// =====================================================================
#include <unity.h>
#include <string.h>
#include <stdlib.h>
#include "jsonw.h"
#include "wifilist.h"
#include "pano_parse.h"

void setUp() {}
void tearDown() {}

static const size_t JSON_CAP = 24 * 1024;

// web.cpp hSpots'un yazdığı alanlar; metin alanları verilen dolgu ile
static size_t spotsJson(char fill, bool withGeo) {
    char *buf = (char *)malloc(JSON_CAP);
    char dx[16], sp[16], cmt[36], name[40];
    memset(dx, 'W', 15);  dx[15] = 0;           // Spot.dx[16]
    memset(sp, 'W', 15);  sp[15] = 0;           // Spot.spotter[16]
    memset(cmt, fill, 35); cmt[35] = 0;         // Spot.comment[36]
    strcpy(name, "Democratic Republic of the Congo"); // uzun cty.dat adı
    JsonW w;
    jwInit(w, buf, JSON_CAP);
    jwObjOpen(w);
    jwKInt(w, "total", 60);
    jwKey(w, "spots");
    jwArrOpen(w);
    for (int i = 0; i < 60; i++) {
        jwObjOpen(w);
        jwKStr(w, "t", "2359");
        jwKNum(w, "f", 432174.5, 1);
        jwKStr(w, "dx", dx);
        jwKStr(w, "sp", sp);
        jwKStr(w, "cmt", cmt);
        jwKStr(w, "band", "70cm");
        jwKStr(w, "seg", "SSB");
        jwKStr(w, "mode", "DIG");
        jwKStr(w, "cty", "9Q");
        jwKStr(w, "ctyName", name);
        if (withGeo) {
            jwKInt(w, "brg", 359);
            jwKInt(w, "km", 19999);
            jwKStr(w, "loc", "KN41GX");
        }
        jwObjClose(w);
    }
    jwArrClose(w);
    jwKInt(w, "count", 60);
    jwObjClose(w);
    size_t n = w.overflow ? 0 : w.len;
    free(buf);
    return n;
}

static void test_spots_json_normal_sigar() {
    size_t n = spotsJson('A', true);
    TEST_ASSERT_TRUE_MESSAGE(n > 0, "normal 60 spot 24 KB'a sigmadi");
    TEST_ASSERT_TRUE(n < JSON_CAP * 3 / 4);
}

static void test_spots_json_tirnakli_yorum_sigar() {
    // Yorumun tamamı '"' (her biri 2 bayt): kötü niyetli spot yorumu
    size_t n = spotsJson('"', true);
    TEST_ASSERT_TRUE_MESSAGE(n > 0, "tirnakli yorumla 60 spot 24 KB'a sigmadi");
}

// Yorumun tamamı 0x01 olsaydı (\u0001 = 6 bayt) 60 spot 24 KB'a SIĞMAZDI
// (denendi: taşma). Bu yüzden telnet okuyucunun kontrol ve 8-bit baytları
// satıra almadığı garanti edilmeli: bu test o garantiyi kilitler.
static void test_telnet_kontrol_karakterlerini_atar() {
    TelnetReader tr;
    telnetReset(tr);
    const char *in = "DX de A\x01\x02\x7f\xC3\xBC" "B\r\n";
    int last = TELNET_NONE;
    for (const char *p = in; *p; ++p) last = telnetFeed(tr, (uint8_t)*p);
    TEST_ASSERT_EQUAL(TELNET_LINE, last);
    TEST_ASSERT_EQUAL_STRING("DX de AB", tr.line);
}

static void test_json_ssid_kacis() {
    char b[256];
    JsonW w;
    jwInit(w, b, sizeof(b));
    // 32 baytlık SSID: tırnak, ters bölü, DEL (0x7F) ve Türkçe UTF-8
    jwStr(w, "a\"b\\c\x7f" "\xC3\xBC\xC4\x9F" "0123456789012345678901");
    TEST_ASSERT_FALSE(w.overflow);
    TEST_ASSERT_EQUAL_STRING("\"a\\\"b\\\\c\x7f\xC3\xBC\xC4\x9F" "0123456789012345678901\"", b);
}

static void test_wifilist_dolu_listede_en_eski_duser() {
    WlList l;
    wlInit(l);
    // 2026-12-07: WL_MAX 5 -> 10; liste WL_MAX kayıtla doldurulur
    const char *n[10] = {"ev", "is", "tel", "yazlik", "kamp", "k6", "k7", "k8", "k9", "k10"};
    for (int i = 0; i < WL_MAX; i++) TEST_ASSERT_TRUE(wlAddOrUpdate(l, n[i], "12345678") >= 0);
    // config.h ağı gibi listede olmayan bir ağ eklenince "ev" (en eski) silinir
    TEST_ASSERT_TRUE(wlAddOrUpdate(l, "WIFI_CONFIG", "12345678") >= 0);
    TEST_ASSERT_EQUAL(WL_MAX, l.count);
    TEST_ASSERT_EQUAL(-1, wlFind(l, "ev"));
    TEST_ASSERT_TRUE(wlFind(l, "is") >= 0);
    TEST_ASSERT_TRUE(wlFind(l, "WIFI_CONFIG") >= 0);
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_spots_json_normal_sigar);
    RUN_TEST(test_spots_json_tirnakli_yorum_sigar);
    RUN_TEST(test_telnet_kontrol_karakterlerini_atar);
    RUN_TEST(test_json_ssid_kacis);
    RUN_TEST(test_wifilist_dolu_listede_en_eski_duser);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
