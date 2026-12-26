// =====================================================================
//  Küçük kütüphanelerin birim testleri (Unity):
//    lib/autonav  — otomatik sekme gezinme kararı
//    lib/jsonw    — web paneli JSON yazıcı
//    lib/flaggeo  — açılış ekranındaki Türk bayrağı geometrisi
// =====================================================================
#include <unity.h>
#include <string.h>
#include <math.h>
#include "autonav.h"
#include "jsonw.h"
#include "flaggeo.h"

void setUp() {}
void tearDown() {}

// ---------------- autonav ----------------
static void test_autonav_dongu() {
    TEST_ASSERT_EQUAL(1, anNextTab(0));    // SAAT -> YAYILIM
    TEST_ASSERT_EQUAL(2, anNextTab(1));    // -> DX
    TEST_ASSERT_EQUAL(3, anNextTab(2));    // -> BANT
    TEST_ASSERT_EQUAL(4, anNextTab(3));    // -> UYDU
    TEST_ASSERT_EQUAL(5, anNextTab(4));    // -> APRS
    TEST_ASSERT_EQUAL(6, anNextTab(5));    // -> TAKVİM (madde 44)
    TEST_ASSERT_EQUAL(0, anNextTab(6));    // -> SAAT (AYARLAR'a asla)
    TEST_ASSERT_EQUAL(-1, anNextTab(7));   // AYARLAR: kal
    TEST_ASSERT_EQUAL(-1, anNextTab(8));
    TEST_ASSERT_EQUAL(-1, anNextTab(-1));
}

static void test_autonav_sure_ve_duraklama() {
    TEST_ASSERT_EQUAL(5, anClampSec(0));
    TEST_ASSERT_EQUAL(5, anClampSec(-3));
    TEST_ASSERT_EQUAL(300, anClampSec(1000));
    TEST_ASSERT_EQUAL(20, anClampSec(20));
    // Süre doldu, dokunma eski -> geç
    TEST_ASSERT_TRUE(anShouldAdvance(20000, 120000, 20, 0));
    // Süre dolmadı
    TEST_ASSERT_FALSE(anShouldAdvance(19999, 120000, 20, 0));
    // Dokunmadan sonra 60 sn duraklar
    TEST_ASSERT_FALSE(anShouldAdvance(100000, 59999, 20, 1));
    TEST_ASSERT_TRUE(anShouldAdvance(100000, 60000, 20, 1));
    // AYARLAR'da asla; APRS'ten SAAT'e döner
    TEST_ASSERT_FALSE(anShouldAdvance(1000000, 1000000, 5, 7));
    TEST_ASSERT_TRUE(anShouldAdvance(1000000, 1000000, 5, 6));
    // Geçersiz süre sınırlanır (0 -> 5 sn)
    TEST_ASSERT_FALSE(anShouldAdvance(4999, 100000, 0, 2));
    TEST_ASSERT_TRUE(anShouldAdvance(5000, 100000, 0, 2));
}

// ---------------- jsonw ----------------
static void test_json_yapisi() {
    char b[256];
    JsonW w;
    jwInit(w, b, sizeof(b));
    jwObjOpen(w);
    jwKStr(w, "call", "TA1KE");
    jwKInt(w, "port", 23);
    jwKBool(w, "ok", true);
    jwKNum(w, "lat", 41.97917, 3);
    jwKey(w, "arr");
    jwArrOpen(w);
    jwInt(w, 1);
    jwStr(w, "a");
    jwObjOpen(w); jwKStr(w, "x", nullptr); jwObjClose(w);
    jwArrClose(w);
    jwKNum(w, "nan", NAN, 2);
    jwObjClose(w);
    TEST_ASSERT_FALSE(w.overflow);
    TEST_ASSERT_EQUAL_STRING(
        "{\"call\":\"TA1KE\",\"port\":23,\"ok\":true,\"lat\":41.979,\"arr\":[1,\"a\",{\"x\":null}],\"nan\":null}", b);
}

static void test_json_kacis_ve_utf8() {
    char b[128];
    JsonW w;
    jwInit(w, b, sizeof(b));
    jwStr(w, "a\"b\\c\nd\x01 Gündüz");
    TEST_ASSERT_EQUAL_STRING("\"a\\\"b\\\\c\\nd\\u0001 Gündüz\"", b);
    char e[32];
    jsonEscape("x\"y", e, sizeof(e));
    TEST_ASSERT_EQUAL_STRING("x\\\"y", e);
}

static void test_json_tasma() {
    char b[8];
    JsonW w;
    jwInit(w, b, sizeof(b));
    jwStr(w, "uzun bir metin");
    TEST_ASSERT_TRUE(w.overflow);
    TEST_ASSERT_TRUE(strlen(b) < sizeof(b));
}

// ---------------- flaggeo ----------------
static void test_bayrak_olculeri_kanun() {
    FlagGeom g;
    flagGeometry(400, g);
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 600, g.L);                    // boy 1.5 G
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 400.0f / 30, g.sleeve);       // uçkurluk G/30
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 200, g.cy);
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 100, g.outerR);               // çap 0.5 G
    TEST_ASSERT_FLOAT_WITHIN(1e-3, g.sleeve + 200, g.outerCx);   // uçkurluktan 0.5 G
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 80, g.innerR);                // çap 0.4 G
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 25, g.innerCx - g.outerCx);   // 0.0625 G
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 50, g.starR);                 // çap 0.25 G
    // F: iç çemberin eksende GÖNDER tarafındaki noktasından yıldız ucuna G/3
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 400.0f / 3, g.starTipX - (g.innerCx - g.innerR));
    // Yıldız bayrak içinde
    TEST_ASSERT_TRUE(g.starCx + g.starR < g.L);
}

// Bağımsız referans: Wikimedia Commons Flag_of_Turkey.svg (2026-12-06 okundu),
// viewBox 90000 x 60000 (G = 60000), uçkurluk çizilmemiş: x'ler uçkurluk iç
// kenarından. Yolu: "m41750 0 13568-4408-8386 11541V-7133l8386 11541z
// m925 8021a15000 15000 0 1 1 0-16042 12000 12000 0 1 0 0 16042z"
static void test_bayrak_wikimedia_svg_referansi() {
    const float G = 600;                 // SVG'nin 1/100 ölçeği
    const float k = G / 60000.0f;
    FlagGeom g;
    flagGeometry(G, g);
    const float s = g.sleeve;            // bizim x'ler uçkurluk dış kenarından
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 30000 * k, g.outerCx - s);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 15000 * k, g.outerR);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 33750 * k, g.innerCx - s);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 12000 * k, g.innerR);
    // Yıldız: sol uç (41750, 0); sağ uçlar (41750+13568, ±4408); alt/üst uçlar (41750+5182, ±7133)
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 41750 * k, g.vx[0] - s);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, g.cy, g.vy[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 55318 * k, g.vx[6] - s);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, g.cy - 4408 * k, g.vy[6]);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 55318 * k, g.vx[4] - s);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, g.cy + 4408 * k, g.vy[4]);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 46932 * k, g.vx[2] - s);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, g.cy + 7133 * k, g.vy[2]);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 46932 * k, g.vx[8] - s);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, g.cy - 7133 * k, g.vy[8]);
    // Ay boynuz uçları (iki çemberin kesişimi) (42675, ±8021): iki çemberde de
    float hx = 42675 * k + s, hy = 8021 * k;
    float dOut = sqrtf((hx - g.outerCx) * (hx - g.outerCx) + hy * hy);
    float dIn = sqrtf((hx - g.innerCx) * (hx - g.innerCx) + hy * hy);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, g.outerR, dOut);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, g.innerR, dIn);
    // Sonuç: yıldızın ucu boynuz uçlarından daha solda (ay yıldızı kucaklar);
    // eski hatalı hesapta yıldız ucu 0.4 G (240 px) daha sağdaydı.
    TEST_ASSERT_TRUE(g.starTipX < hx);
}

// Ekran bayrağı (G = 320): piksel ölçüleri (splash.cpp, uçkurluk çizilmez)
static void test_bayrak_ekran_pikselleri() {
    FlagGeom g;
    flagGeometry(320, g);
    // Ekranda x = model x - uçkurluk
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 160.0f, g.outerCx - g.sleeve);      // ay dış merkezi
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 180.0f, g.innerCx - g.sleeve);      // ay iç merkezi
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 222.667f, g.starTipX - g.sleeve);   // yıldız ucu (eskiden 350.67)
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 262.667f, g.starCx - g.sleeve);     // yıldız merkezi
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 40.0f, g.starR);
    // Kapsama: yıldız merkezi beyaz; iç çember merkezi al; yıldız ucu ile boynuz arası al
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 1.0f, flagWhiteCoverage(g, g.starCx, g.cy, false));
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 0.0f, flagWhiteCoverage(g, g.innerCx, g.cy, false));
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 0.0f, flagWhiteCoverage(g, g.starTipX - 4, g.cy, false));
}

static void test_yildiz_ucu_aya_bakar() {
    FlagGeom g;
    flagGeometry(400, g);
    // vx[0] sola bakan uç, eksen üzerinde ve tüm köşelerin en solunda
    TEST_ASSERT_FLOAT_WITHIN(1e-3, g.starTipX, g.vx[0]);
    TEST_ASSERT_FLOAT_WITHIN(1e-3, g.cy, g.vy[0]);
    for (int k = 1; k < 10; k++) TEST_ASSERT_TRUE(g.vx[k] > g.vx[0]);
    // Düzgün yıldız: dış uçlar R, iç köşeler r uzaklıkta; simetrik (y'ye göre)
    for (int k = 0; k < 10; k++) {
        float d = sqrtf((g.vx[k] - g.starCx) * (g.vx[k] - g.starCx) + (g.vy[k] - g.cy) * (g.vy[k] - g.cy));
        TEST_ASSERT_FLOAT_WITHIN(1e-2, k % 2 ? g.starInnerR : g.starR, d);
    }
    TEST_ASSERT_FLOAT_WITHIN(1e-2, g.vy[1] - g.cy, g.cy - g.vy[9]);
    TEST_ASSERT_FLOAT_WITHIN(1e-2, g.vx[1], g.vx[9]);
}

static void test_bayrak_renk_kapsamasi() {
    FlagGeom g;
    flagGeometry(400, g);
    // Yıldız merkezi beyaz, yıldız ucunun hemen solu al
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 1.0f, flagWhiteCoverage(g, g.starCx, g.cy, false));
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 0.0f, flagWhiteCoverage(g, g.starTipX - 3, g.cy, false));
    // İki dış uç arası (iç köşe dışı) al
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 0.0f, flagWhiteCoverage(g, g.starCx - g.starR * 0.8f, g.cy - g.starR * 0.55f, false));
    // Ay: dış çemberin sol kenarına yakın beyaz, iç çemberin merkezi al
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 1.0f, flagWhiteCoverage(g, g.outerCx - g.outerR + 10, g.cy, false));
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 0.0f, flagWhiteCoverage(g, g.innerCx, g.cy, false));
    // Ayın ağzı uçuma bakar: dış çemberin sağ-üst kısmı (30°) iç çemberin içinde -> al
    // (eksenin kendisi artık yıldızın sol kolu; yıldız ucu ayın ağzına girer)
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 0.0f, flagWhiteCoverage(g, g.outerCx + g.outerR * 0.8660254f - 4, g.cy - g.outerR * 0.5f, false));
    // Ayın sol ucu (eksende, dış çemberin hemen içi) beyaz
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 1.0f, flagWhiteCoverage(g, g.outerCx - g.outerR + 3, g.cy, false));
    // Köşe al; kenar yumuşatma: sınırda ~0.5
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 0.0f, flagWhiteCoverage(g, 1, 1, false));
    float edge = flagWhiteCoverage(g, g.outerCx - g.outerR, g.cy, false);
    TEST_ASSERT_TRUE(edge > 0.3f && edge < 0.7f);
    // Uçkurluk
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 1.0f, flagWhiteCoverage(g, 2, 200, true));
    TEST_ASSERT_FLOAT_WITHIN(1e-3, 0.0f, flagWhiteCoverage(g, 2, 200, false));
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_autonav_dongu);
    RUN_TEST(test_autonav_sure_ve_duraklama);
    RUN_TEST(test_json_yapisi);
    RUN_TEST(test_json_kacis_ve_utf8);
    RUN_TEST(test_json_tasma);
    RUN_TEST(test_bayrak_olculeri_kanun);
    RUN_TEST(test_yildiz_ucu_aya_bakar);
    RUN_TEST(test_bayrak_renk_kapsamasi);
    RUN_TEST(test_bayrak_wikimedia_svg_referansi);
    RUN_TEST(test_bayrak_ekran_pikselleri);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
