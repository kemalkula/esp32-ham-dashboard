// =====================================================================
//  lib/webcfg + lib/rstlog birim testleri (2026-12-10)
//    - web şifresi kuralları (madde 42): boş = şifresiz, 4-32, tehlikeli işlem
//    - yedek JSON ayrıştırıcı (madde 39): düz nesne, kaçışlar, bozuk girdi
//    - açılış nedeni halka listesi ve Türkçe metinler (madde 37)
// =====================================================================
#include <unity.h>
#include <string.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "webcfg.h"
#include "rstlog.h"

void setUp() {}
void tearDown() {}

// ---------------- şifre ----------------
static void test_sifre_uzunlugu() {
    TEST_ASSERT_TRUE(wcPassLenOk(0));            // boş = şifreyi kaldır
    TEST_ASSERT_FALSE(wcPassLenOk(1));
    TEST_ASSERT_FALSE(wcPassLenOk(3));
    TEST_ASSERT_TRUE(wcPassLenOk(4));
    TEST_ASSERT_TRUE(wcPassLenOk(32));
    TEST_ASSERT_FALSE(wcPassLenOk(33));
}

static void test_sifre_bos_yetki_ve_tehlikeli_islem() {
    TEST_ASSERT_FALSE(wcAuthRequired(""));
    TEST_ASSERT_FALSE(wcAuthRequired(nullptr));
    TEST_ASSERT_TRUE(wcAuthRequired("abcd"));
    // Şifre boşken geri yükleme / OTA kapalı; tanımlıyken açık
    TEST_ASSERT_FALSE(wcDangerAllowed(""));
    TEST_ASSERT_FALSE(wcDangerAllowed(nullptr));
    TEST_ASSERT_TRUE(wcDangerAllowed("telsiz73"));
}

// ---------------- JSON ----------------
struct Kv { std::string k, v; bool str; };
static bool collect(const char *k, const char *v, bool isStr, void *c) {
    ((std::vector<Kv> *)c)->push_back({k, v, isStr});
    return true;
}
static int parse(const char *js, std::vector<Kv> &out) {
    out.clear();
    return wcJsonEach(js, strlen(js), collect, &out);
}

static void test_json_duz_nesne() {
    std::vector<Kv> o;
    TEST_ASSERT_EQUAL(WCJ_OK, parse("{\"app\":\"telsiz-panosu\",\"ver\":1,\"anOn\":true,\"x\":false,\"n\":-1.5e3}", o));
    TEST_ASSERT_EQUAL(5, (int)o.size());
    TEST_ASSERT_EQUAL_STRING("app", o[0].k.c_str());
    TEST_ASSERT_EQUAL_STRING("telsiz-panosu", o[0].v.c_str());
    TEST_ASSERT_TRUE(o[0].str);
    TEST_ASSERT_EQUAL_STRING("1", o[1].v.c_str());
    TEST_ASSERT_FALSE(o[1].str);
    TEST_ASSERT_EQUAL_STRING("true", o[2].v.c_str());
    TEST_ASSERT_EQUAL_STRING("false", o[3].v.c_str());
    TEST_ASSERT_EQUAL_STRING("-1.5e3", o[4].v.c_str());
    TEST_ASSERT_EQUAL(WCJ_OK, parse("  {  }  ", o));
    TEST_ASSERT_EQUAL(0, (int)o.size());
}

static void test_json_bosluk_bom_girinti() {
    std::vector<Kv> o;
    const char *js = "\xEF\xBB\xBF{\r\n \"call\" : \"TA1ABC\" ,\n\t\"cport\":7300\n}\n";
    TEST_ASSERT_EQUAL(WCJ_OK, parse(js, o));
    TEST_ASSERT_EQUAL(2, (int)o.size());
    TEST_ASSERT_EQUAL_STRING("TA1ABC", o[0].v.c_str());
    TEST_ASSERT_EQUAL_STRING("7300", o[1].v.c_str());
}

static void test_json_kacislar_ve_utf8() {
    std::vector<Kv> o;
    TEST_ASSERT_EQUAL(WCJ_OK, parse("{\"a\":\"x\\\"y\\\\z\\/\\n\\t\",\"b\":\"\\u00c7\\u0131\",\"c\":\"\xC3\x87" "ift\",\"d\":\"\\ud83d\\ude00\"}", o));
    TEST_ASSERT_EQUAL(4, (int)o.size());
    TEST_ASSERT_EQUAL_STRING("x\"y\\z/\n\t", o[0].v.c_str());
    TEST_ASSERT_EQUAL_STRING("\xC3\x87\xC4\xB1", o[1].v.c_str());          // Çı
    TEST_ASSERT_EQUAL_STRING("\xC3\x87" "ift", o[2].v.c_str());           // ham UTF-8 aynen
    TEST_ASSERT_EQUAL_STRING("\xF0\x9F\x98\x80", o[3].v.c_str());          // vekil çifti
}

static void test_json_ic_ice_ve_null_atlanir() {
    std::vector<Kv> o;
    TEST_ASSERT_EQUAL(WCJ_OK, parse("{\"a\":{\"b\":[1,{\"c\":\"}\"}],\"d\":null},\"e\":null,\"f\":[],\"g\":\"son\"}", o));
    TEST_ASSERT_EQUAL(1, (int)o.size());
    TEST_ASSERT_EQUAL_STRING("g", o[0].k.c_str());
    TEST_ASSERT_EQUAL_STRING("son", o[0].v.c_str());
    // Çok derin yapı reddedilir (yığın taşmasın)
    std::string deep = "{\"a\":";
    for (int i = 0; i < 40; i++) deep += "[";
    for (int i = 0; i < 40; i++) deep += "]";
    deep += "}";
    TEST_ASSERT_EQUAL(WCJ_DEEP, parse(deep.c_str(), o));
}

static void test_json_bozuk_girdiler() {
    std::vector<Kv> o;
    const char *bad[] = {
        "", "   ", "[1,2]", "\"x\"", "{", "{\"a\"}", "{\"a\":}", "{\"a\":1,}", "{,}", "{\"a\":1 \"b\":2}",
        "{\"a\":tru}", "{\"a\":01x}", "{\"a\":-}", "{\"a\":1.}", "{\"a\":1e}", "{\"a\":\"x}", "{\"a\":\"\\q\"}",
        "{\"a\":\"\\u12\"}", "{\"a\":\"\\ud800\"}", "{\"a\":\"\\udc00\"}", "{\"a\":\"\\u0000\"}",
        "{\"a\":\"sat\x01ir\"}", "{\"a\":1}x", "{\"a\":1}{}", "{a:1}", "{'a':1}",
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        char m[64];
        snprintf(m, sizeof(m), "girdi %u", (unsigned)i);
        TEST_ASSERT_NOT_EQUAL_MESSAGE(WCJ_OK, parse(bad[i], o), m);
    }
    TEST_ASSERT_EQUAL(WCJ_SYNTAX, wcJsonEach(nullptr, 0, collect, &o));
    // Uzunluk n ile sınırlı: sonrası okunmaz
    TEST_ASSERT_EQUAL(WCJ_OK, wcJsonEach("{\"a\":1}GARBAGE", 7, collect, &o));
}

static void test_json_uzunluk_siniri() {
    std::vector<Kv> o;
    std::string v(WCJ_VAL_MAX, 'a');
    TEST_ASSERT_EQUAL(WCJ_OK, parse(("{\"k\":\"" + v + "\"}").c_str(), o));
    TEST_ASSERT_EQUAL(WCJ_VAL_MAX, (int)o[0].v.size());
    TEST_ASSERT_EQUAL(WCJ_TOO_LONG, parse(("{\"k\":\"" + v + "a\"}").c_str(), o));
    std::string k(WCJ_KEY_MAX + 1, 'k');
    TEST_ASSERT_EQUAL(WCJ_TOO_LONG, parse(("{\"" + k + "\":1}").c_str(), o));
    // UTF-8 çok baytlı karakter sınırda bölünmez: sığmıyorsa hata
    std::string u(WCJ_VAL_MAX - 1, 'a');
    TEST_ASSERT_EQUAL(WCJ_TOO_LONG, parse(("{\"k\":\"" + u + "\\u00e7\"}").c_str(), o));
}

static bool stopAt2(const char *, const char *, bool, void *c) { return ++*(int *)c < 2; }
static void test_json_geri_cagirma_durdurur() {
    int n = 0;
    const char *js = "{\"a\":1,\"b\":2,\"c\":3}";
    TEST_ASSERT_EQUAL(WCJ_STOP, wcJsonEach(js, strlen(js), stopAt2, &n));
    TEST_ASSERT_EQUAL(2, n);
    TEST_ASSERT_EQUAL(WCJ_OK, wcJsonEach(js, strlen(js), nullptr, nullptr));   // yalnız doğrulama
}

// ---------------- açılış nedeni ----------------
static void test_rr_halka_en_yeni_ustte() {
    RrLog l;
    rrInit(l);
    TEST_ASSERT_EQUAL(0, l.n);
    for (int i = 1; i <= 7; i++) rrPush(l, (uint8_t)i, 1765400000LL + i);
    TEST_ASSERT_EQUAL(RR_MAX, l.n);
    TEST_ASSERT_EQUAL(7, l.e[0].reason);
    TEST_ASSERT_EQUAL_UINT32(1765400007u, l.e[0].epoch);
    TEST_ASSERT_EQUAL(3, l.e[RR_MAX - 1].reason);   // 1 ve 2 düştü
}

static void test_rr_saat_yok() {
    TEST_ASSERT_EQUAL_UINT32(0, rrEpoch(0));
    TEST_ASSERT_EQUAL_UINT32(0, rrEpoch(1000));             // açılışta saat 1970
    TEST_ASSERT_EQUAL_UINT32(0, rrEpoch(RR_MIN_EPOCH - 1));
    TEST_ASSERT_EQUAL_UINT32((uint32_t)RR_MIN_EPOCH, rrEpoch(RR_MIN_EPOCH));
    TEST_ASSERT_EQUAL_UINT32(0, rrEpoch(0x100000000LL));    // 2106 sonrası sığmaz
    RrLog l;
    rrInit(l);
    rrPush(l, 1, 5);
    TEST_ASSERT_EQUAL_UINT32(0, l.e[0].epoch);
}

static void test_rr_bozuk_blob_sifirlanir() {
    RrLog l;
    memset(&l, 0xAB, sizeof(l));
    TEST_ASSERT_FALSE(rrSanitize(l));
    TEST_ASSERT_EQUAL(RR_VER, l.ver);
    TEST_ASSERT_EQUAL(0, l.n);
    rrInit(l);
    l.n = RR_MAX + 1;
    TEST_ASSERT_FALSE(rrSanitize(l));
    TEST_ASSERT_EQUAL(0, l.n);
    rrInit(l);
    rrPush(l, 3, 0);
    l.e[3].reason = 9;                                       // n dışındaki çöp temizlenir
    TEST_ASSERT_TRUE(rrSanitize(l));
    TEST_ASSERT_EQUAL(0, l.e[3].reason);
    // Blob boyutu NVS'te sabit (sürüm değişirse ver artırılmalı)
    TEST_ASSERT_EQUAL(4 + RR_MAX * 8, (int)sizeof(RrLog));
}

// Metinler: ekran fontlarında olan karakterler (ASCII + Türkçe harfler)
static bool fontSafe(const char *s) {
    static const char *tr[] = {"ç", "ğ", "ı", "ö", "ş", "ü", "Ç", "Ğ", "İ", "Ö", "Ş", "Ü"};
    while (*s) {
        unsigned char c = (unsigned char)*s;
        if (c >= 0x20 && c < 0x7F) { s++; continue; }
        bool ok = false;
        for (const char *t : tr)
            if (!strncmp(s, t, strlen(t))) { s += strlen(t); ok = true; break; }
        if (!ok) return false;
    }
    return true;
}

static void test_rr_metinler() {
    TEST_ASSERT_EQUAL_STRING("Güç verildi", rrText(1));
    TEST_ASSERT_EQUAL_STRING("Yazılımla yeniden başlatma", rrText(3));
    TEST_ASSERT_EQUAL_STRING("Çökme (panik)", rrText(4));
    TEST_ASSERT_EQUAL_STRING("Güç düşmesi (brownout)", rrText(9));
    TEST_ASSERT_EQUAL_STRING("Bilinmiyor", rrText(0));
    TEST_ASSERT_EQUAL_STRING("Bilinmiyor", rrText(99));
    TEST_ASSERT_EQUAL_STRING("Bilinmiyor", rrText(-1));
    for (int i = -1; i <= 20; i++) {
        char m[32];
        snprintf(m, sizeof(m), "neden %d", i);
        TEST_ASSERT_TRUE_MESSAGE(fontSafe(rrText(i)), m);
        TEST_ASSERT_TRUE_MESSAGE(strlen(rrText(i)) <= 32, m);     // durum satırına sığsın
    }
    TEST_ASSERT_TRUE(rrIsFault(4));
    TEST_ASSERT_TRUE(rrIsFault(6));
    TEST_ASSERT_TRUE(rrIsFault(9));
    TEST_ASSERT_FALSE(rrIsFault(1));
    TEST_ASSERT_FALSE(rrIsFault(3));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_sifre_uzunlugu);
    RUN_TEST(test_sifre_bos_yetki_ve_tehlikeli_islem);
    RUN_TEST(test_json_duz_nesne);
    RUN_TEST(test_json_bosluk_bom_girinti);
    RUN_TEST(test_json_kacislar_ve_utf8);
    RUN_TEST(test_json_ic_ice_ve_null_atlanir);
    RUN_TEST(test_json_bozuk_girdiler);
    RUN_TEST(test_json_uzunluk_siniri);
    RUN_TEST(test_json_geri_cagirma_durdurur);
    RUN_TEST(test_rr_halka_en_yeni_ustte);
    RUN_TEST(test_rr_saat_yok);
    RUN_TEST(test_rr_bozuk_blob_sifirlanir);
    RUN_TEST(test_rr_metinler);
    return UNITY_END();
}
