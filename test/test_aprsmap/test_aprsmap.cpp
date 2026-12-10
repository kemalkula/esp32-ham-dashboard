// =====================================================================
//  lib/aprsmap birim testleri: kıyı verisi (Natural Earth 1:10m, üretilmiş),
//  izdüşüm (lib/hamcalc büyük daire ile karşılaştırma), ölçek, halkalar,
//  kapsama, kırpma ve çizim (sınır taşması yok), dilimli kıyı çizimi,
//  bozuk veri, etiket çakışma önleme, soluklaşma, ok, zamanlama.
// =====================================================================
#include <unity.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <vector>
#include "aprsmap.h"
#include "hamcalc.h"

void setUp() {}
void tearDown() {}

// İstasyon: KN40GX karesinin merkezi (hamcalc locToLatLon("KN40GX") = 40.9792, 28.5417;
// elle: N -> 40°, 0 -> +0°, X -> +23 x 2.5' + 1.25' = 58.75' ; K -> 20°, 4 -> +8°, G -> +6 x 5' + 2.5' = 32.5').
// Kıyı verisi bu merkez için üretildi (gen_coast.py --center=40.98,28.54, 520 km).
static const double ST_LAT = 40.979, ST_LON = 28.542;
// Eski (yanlış) lokatör KN41GX: Karadeniz'de, ~111 km kuzeyde
static const double OLD_LAT = 41.979, OLD_LON = 28.542;

// Verilen noktaya en yakın kıyı noktasının uzaklığı (km)
static double nearestCoastKm(double lat, double lon) {
    double best = 1e9;
    for (int l = 0; l < amCoast.nLines; l++) {
        AmCoastIter it;
        if (!amCoastLineBegin(amCoast, l, it)) continue;
        int32_t a, b;
        while (amCoastNext(it, a, b)) {
            double d = gcDistanceKm(lat, lon, amCoastLat(amCoast, a), amCoastLon(amCoast, b));
            if (d < best) best = d;
        }
    }
    return best;
}

static void test_kiyi_verisi_butunlugu() {
    TEST_ASSERT_TRUE(amCoast.nLines > 10);
    TEST_ASSERT_TRUE(amCoast.nPoints > 1000);
    TEST_ASSERT_EQUAL_UINT32(amCoast.streamLen, amCoast.lineOfs[amCoast.nLines]);
    const double la0 = amCoast.latMinE5 * 1e-5, la1 = amCoast.latMaxE5 * 1e-5;
    const double lo0 = amCoast.lonMinE5 * 1e-5, lo1 = amCoast.lonMaxE5 * 1e-5;
    const double eps = amCoast.unitE5 * 1e-5;
    uint32_t total = 0;
    for (int l = 0; l < amCoast.nLines; l++) {
        AmCoastIter it;
        TEST_ASSERT_TRUE(amCoastLineBegin(amCoast, l, it));
        int32_t a, b, n = 0;
        const int16_t *bx = &amCoast.lineBox[l * 4];
        while (amCoastNext(it, a, b)) {
            n++;
            double lat = amCoastLat(amCoast, a), lon = amCoastLon(amCoast, b);
            TEST_ASSERT_TRUE(lat >= la0 - eps && lat <= la1 + eps);
            TEST_ASSERT_TRUE(lon >= lo0 - eps && lon <= lo1 + eps);
            TEST_ASSERT_TRUE(a >= bx[0] && a <= bx[1] && b >= bx[2] && b <= bx[3]);   // satır kutusu doğru
        }
        TEST_ASSERT_TRUE_MESSAGE(n >= 2, "her çizgide en az 2 nokta");
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(it.end, it.p, "akış tam tüketilmeli (kesik yok)");
        total += n;
    }
    TEST_ASSERT_EQUAL_UINT32(amCoast.nPoints, total);
    // Veri kutusu KN40GX'i ve 500 km'yi kapsıyor (README: üretim merkezi 40.98, 28.54; 520 km)
    TEST_ASSERT_EQUAL(AM_COVER_FULL, amCoverage(amCoast, ST_LAT, ST_LON, 500));
    // Kutu yeni merkeze göre: enlem ~36.30..45.66 (40.98 ± 520/111.195)
    TEST_ASSERT_DOUBLE_WITHIN(0.01, 40.98 - 520 / 111.195, amCoast.latMinE5 * 1e-5);
    TEST_ASSERT_DOUBLE_WITHIN(0.01, 40.98 + 520 / 111.195, amCoast.latMaxE5 * 1e-5);
    // Eski KN41GX merkezi 500 km'de artık kutunun kuzeyine taşar (kısmi); 100 km'de tam
    TEST_ASSERT_EQUAL(AM_COVER_PARTIAL, amCoverage(amCoast, OLD_LAT, OLD_LON, 500));
    TEST_ASSERT_EQUAL(AM_COVER_FULL, amCoverage(amCoast, OLD_LAT, OLD_LON, 100));
    // Geçersiz çizgi indeksi
    AmCoastIter it;
    TEST_ASSERT_FALSE(amCoastLineBegin(amCoast, -1, it));
    TEST_ASSERT_FALSE(amCoastLineBegin(amCoast, amCoast.nLines, it));
}

static void test_kiyi_bilinen_noktalar() {
    // İstanbul Boğazı kuzey girişi (Rumeli Feneri açığı) ve Yenikapı (Marmara): kıyı yakın
    TEST_ASSERT_TRUE(nearestCoastKm(41.235, 29.110) < 3.0);
    TEST_ASSERT_TRUE(nearestCoastKm(41.000, 28.950) < 3.0);
    // İğneada (Trakya Karadeniz kıyısı)
    TEST_ASSERT_TRUE(nearestCoastKm(41.880, 27.990) < 3.0);
    // Karadeniz ortası: en yakın kıyı uzak
    TEST_ASSERT_TRUE(nearestCoastKm(43.000, 32.000) > 80.0);
    // KN40GX merkezi Büyükçekmece koyunun ağzında: Natural Earth kıyısı aynı
    // boylamda ~1,2 km kuzeyde (40.9896, 28.5414; geojson'dan elle bakıldı)
    TEST_ASSERT_TRUE(nearestCoastKm(ST_LAT, ST_LON) < 2.0);
    // Marmara'nın güney/batı kıyısı: Gelibolu ve Bandırma
    TEST_ASSERT_TRUE(nearestCoastKm(40.405, 26.670) < 3.0);
    TEST_ASSERT_TRUE(nearestCoastKm(40.355, 27.975) < 3.0);
}

static void test_izdusum_mesafe_ve_yon() {
    AmProj p;
    amProjInit(p, ST_LAT, ST_LON);
    float x, y;
    amProjectKm(p, ST_LAT, ST_LON, x, y);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, y);
    // Kuzey: x ~ 0, y > 0; doğu: x > 0
    amProjectKm(p, ST_LAT + 0.5, ST_LON, x, y);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, x);
    TEST_ASSERT_TRUE(y > 55 && y < 56);
    amProjectKm(p, ST_LAT, ST_LON + 1.0, x, y);
    // 1° doğu, 40.979°K: 2R asin(cos φ sin 0.5°) = 83.94 km (elle hesap)
    TEST_ASSERT_TRUE(x > 83.5 && x < 84.4);
    // Rastgele noktalar: mesafe ve kerteriz hamcalc ile aynı (eşit uzaklıklı izdüşüm)
    srand(12345);
    for (int i = 0; i < 400; i++) {
        double la = ST_LAT + ((rand() % 20001) - 10000) * 0.0006;    // ±6°
        double lo = ST_LON + ((rand() % 20001) - 10000) * 0.0008;    // ±8°
        amProjectKm(p, la, lo, x, y);
        double d = gcDistanceKm(ST_LAT, ST_LON, la, lo);
        double r = sqrt((double)x * x + (double)y * y);
        TEST_ASSERT_TRUE_MESSAGE(fabs(r - d) < 0.05 + d * 1e-4, "mesafe korunmalı");
        if (d > 1.0) {
            double b = atan2((double)x, (double)y) * 180.0 / 3.14159265358979323846;
            if (b < 0) b += 360.0;
            double bb = gcBearingDeg(ST_LAT, ST_LON, la, lo);
            double diff = fabs(b - bb);
            if (diff > 180) diff = 360 - diff;
            TEST_ASSERT_TRUE_MESSAGE(diff < 0.1, "kerteriz korunmalı");
        }
    }
    // Kısa mesafe (5 km haritada 1 px ~ 33 m): 1 km'de hata < 10 m
    amProjectKm(p, ST_LAT + 0.006, ST_LON + 0.006, x, y);
    double d = gcDistanceKm(ST_LAT, ST_LON, ST_LAT + 0.006, ST_LON + 0.006);
    TEST_ASSERT_TRUE(fabs(sqrt((double)x * x + (double)y * y) - d) < 0.01);
    // Antipod ve tarih çizgisi: sonlu değer
    amProjectKm(p, -ST_LAT, ST_LON - 180.0, x, y);
    TEST_ASSERT_TRUE(isfinite(x) && isfinite(y));
    AmProj q;
    amProjInit(q, 10.0, 179.5);
    amProjectKm(q, 10.0, -179.5, x, y);                     // 1° doğu, tarih çizgisinin öte yanı
    TEST_ASSERT_TRUE(x > 108 && x < 111);
}

static void test_gorunum_ve_halkalar() {
    AmView v;
    amViewInit(v, 440, 316, 8, 50);
    TEST_ASSERT_EQUAL(220, v.cx);
    TEST_ASSERT_EQUAL(158, v.cy);
    TEST_ASSERT_EQUAL(150, v.ringPx);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 3.0f, v.pxPerKm);
    int32_t px, py;
    amKmToPx(v, 0, 50, px, py);              // kuzeyde dış halka
    TEST_ASSERT_EQUAL(220, px);
    TEST_ASSERT_EQUAL(8, py);
    amKmToPx(v, 50, 0, px, py);              // doğuda
    TEST_ASSERT_EQUAL(370, px);
    TEST_ASSERT_EQUAL(158, py);
    amKmToPx(v, 1e9f, -1e9f, px, py);        // taşma yok
    TEST_ASSERT_EQUAL(1000000, px);
    TEST_ASSERT_EQUAL(1000000, py);
    TEST_ASSERT_FALSE(amInCanvas(v, px, py));
    // Yarıçap değişince ölçek
    amViewInit(v, 440, 316, 8, 500);
    TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.3f, v.pxPerKm);
    amViewInit(v, 440, 316, 8, 0);           // geçersiz -> 1 km
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, v.radiusKm);

    struct { float R; int n; float r[3]; } cases[] = {
        {50, 3, {10, 25, 50}}, {100, 3, {25, 50, 100}}, {5, 3, {1, 2.5f, 5}}, {500, 3, {100, 250, 500}},
        {7, 3, {1, 2.5f, 7}}, {30, 3, {5, 10, 30}}, {12, 3, {2.5f, 5, 12}}, {20, 3, {5, 10, 20}},
    };
    for (auto &c : cases) {
        float r[AM_MAX_RINGS];
        int n = amRings(c.R, r, AM_MAX_RINGS);
        TEST_ASSERT_EQUAL(c.n, n);
        for (int i = 0; i < n; i++) TEST_ASSERT_FLOAT_WITHIN(1e-3f, c.r[i], r[i]);
    }
    float r1[1];
    TEST_ASSERT_EQUAL(1, amRings(50, r1, 1));      // yalnız dış halka sığar
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 50, r1[0]);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 2.5f, amNiceFloor(3.0f));
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5.0f, amNiceFloor(5.0f));
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 100.0f, amNiceFloor(125.0f));
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.0f, amNiceFloor(-1.0f));
    char b[16];
    amFmtKm(2.5f, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("2.5 km", b);
    amFmtKm(25.0f, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("25 km", b);
    // Alarm halkası
    amViewInit(v, 440, 316, 8, 50);
    TEST_ASSERT_EQUAL(30, amAlarmRingPx(v, 10));
    TEST_ASSERT_EQUAL(-1, amAlarmRingPx(v, 0));
    TEST_ASSERT_EQUAL(-1, amAlarmRingPx(v, 60));    // harita dışında: çizilmez
    TEST_ASSERT_EQUAL(150, amAlarmRingPx(v, 50));
}

static void test_kapsama_ve_ayiklama() {
    TEST_ASSERT_EQUAL(AM_COVER_FULL, amCoverage(amCoast, ST_LAT, ST_LON, 50));
    TEST_ASSERT_EQUAL(AM_COVER_FULL, amCoverage(amCoast, 41.5, 29.0, 300));          // KN41 merkezi
    TEST_ASSERT_EQUAL(AM_COVER_NONE, amCoverage(amCoast, 50.0, 8.0, 50));            // Almanya: veri yok
    TEST_ASSERT_EQUAL(AM_COVER_NONE, amCoverage(amCoast, 39.75, 37.02, 50));         // Sivas: kutu dışında
    TEST_ASSERT_EQUAL(AM_COVER_PARTIAL, amCoverage(amCoast, 38.0, 23.0, 300));       // kenarda
    TEST_ASSERT_EQUAL(AM_COVER_NONE, amCoverage(amCoast, 89.0, 0.0, 500));           // kutup: çökme yok
    // Ayıklama kutusu: 50 km'lik dairede yalnız yakındaki çizgiler
    int32_t cull[4];
    amCullBox(amCoast, ST_LAT, ST_LON, 50, cull);
    int hit = 0;
    for (int l = 0; l < amCoast.nLines; l++) hit += amBoxHit(&amCoast.lineBox[l * 4], cull);
    TEST_ASSERT_TRUE(hit >= 1 && hit < amCoast.nLines);
    amCullBox(amCoast, 50.0, 8.0, 50, cull);
    hit = 0;
    for (int l = 0; l < amCoast.nLines; l++) hit += amBoxHit(&amCoast.lineBox[l * 4], cull);
    TEST_ASSERT_EQUAL(0, hit);
}

// Yüzey + etrafında nöbetçi bölge (taşma denetimi)
struct Guarded {
    std::vector<uint16_t> buf;
    AmSurf s;
    int w, h;
    static const int G = 64;
    Guarded(int W, int H) : buf((size_t)W * H + 2 * G, 0xABCD), w(W), h(H) {
        s.px = buf.data() + G; s.w = W; s.h = H; s.ccx = W / 2; s.ccy = H / 2; s.cr = 0;
        for (int i = 0; i < W * H; i++) s.px[i] = 0;
    }
    bool guardsOk() const {
        for (int i = 0; i < G; i++) if (buf[i] != 0xABCD || buf[buf.size() - 1 - i] != 0xABCD) return false;
        return true;
    }
    int count(uint16_t c) const { int n = 0; for (int i = 0; i < w * h; i++) n += s.px[i] == c; return n; }
};

static void test_kirpma_ve_cizgi() {
    int32_t x0 = -10, y0 = 5, x1 = 30, y1 = 5;
    TEST_ASSERT_TRUE(amClipRect(x0, y0, x1, y1, 20, 10));
    TEST_ASSERT_EQUAL(0, x0); TEST_ASSERT_EQUAL(19, x1); TEST_ASSERT_EQUAL(5, y0);
    x0 = -10; y0 = -10; x1 = -1; y1 = 50;
    TEST_ASSERT_FALSE(amClipRect(x0, y0, x1, y1, 20, 10));                 // tamamen solda
    x0 = -1000000; y0 = -1000000; x1 = 1000000; y1 = 1000000;              // köşegen, uçlar çok uzakta
    TEST_ASSERT_TRUE(amClipRect(x0, y0, x1, y1, 20, 10));
    TEST_ASSERT_TRUE(x0 >= 0 && x0 < 20 && y0 >= 0 && y0 < 10 && x1 >= 0 && x1 < 20 && y1 >= 0 && y1 < 10);

    Guarded g(20, 10);
    amLine(g.s, -50, 5, 70, 5, 1, false);
    TEST_ASSERT_EQUAL(20, g.count(1));
    amLine(g.s, -5, -5, -1, 100, 2, false);                                // dışarıda: çizmez
    TEST_ASSERT_EQUAL(0, g.count(2));
    amLine(g.s, 3, 3, 3, 3, 3, false);                                     // tek nokta
    TEST_ASSERT_EQUAL(1, g.count(3));
    amLine(g.s, -1000000, -1000000, 1000000, 1000000, 4, false);
    TEST_ASSERT_TRUE(g.count(4) >= 9 && g.count(4) <= 12);
    // Daire maskesi: merkezden geçen yatay çizgi yalnız r içinde
    Guarded m(41, 41);
    m.s.cr = 5;
    amLine(m.s, 0, 20, 40, 20, 7, true);
    TEST_ASSERT_EQUAL(11, m.count(7));
    for (int x = 0; x < 41; x++) if (m.s.px[20 * 41 + x] == 7) TEST_ASSERT_TRUE(abs(x - 20) <= 5);
    TEST_ASSERT_TRUE(g.guardsOk());
    TEST_ASSERT_TRUE(m.guardsOk());
}

static void test_dolgu_daire_dikdortgen() {
    Guarded g(101, 81);
    g.s.ccx = 50; g.s.ccy = 40; g.s.cr = 30;
    amFillRows(g.s, -5, 200, 1, 2);
    int in = g.count(1);
    TEST_ASSERT_TRUE(fabs(in - 3.14159 * 30 * 30) < 200);
    TEST_ASSERT_EQUAL(101 * 81, in + g.count(2));
    // Merkez tuval dışında: hepsi dış renk
    g.s.ccx = 1000; amFillRows(g.s, 0, 81, 3, 4);
    TEST_ASSERT_EQUAL(101 * 81, g.count(4));
    amDisc(g.s, 0, 0, 3, 5);                       // köşede: kırpılır
    TEST_ASSERT_TRUE(g.count(5) > 8 && g.count(5) < 20);
    amDisc(g.s, 50, 40, 0, 6);
    TEST_ASSERT_EQUAL(1, g.count(6));
    amCircle(g.s, 50, 40, 20, 7);
    for (int y = 0; y < 81; y++)
        for (int x = 0; x < 101; x++)
            if (g.s.px[y * 101 + x] == 7) {
                double r = sqrt((double)(x - 50) * (x - 50) + (double)(y - 40) * (y - 40));
                TEST_ASSERT_TRUE(fabs(r - 20) < 1.0);
            }
    amCircle(g.s, 100, 80, 60, 8);                 // çoğu dışarıda
    amFillRect(g.s, 90, 70, 50, 50, 9);
    TEST_ASSERT_EQUAL(11 * 11, g.count(9));
    amFillRect(g.s, -10, -10, 5, 5, 10);
    TEST_ASSERT_EQUAL(0, g.count(10));
    TEST_ASSERT_TRUE(g.guardsOk());
    // Harmanlama
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, amBlend565(0xFFFF, 0x0000, 255));
    TEST_ASSERT_EQUAL_HEX16(0x0000, amBlend565(0xFFFF, 0x0000, 0));
    uint16_t h = amBlend565(0xFFFF, 0x0000, 128);
    TEST_ASSERT_EQUAL(16, h >> 11);
    TEST_ASSERT_EQUAL_HEX16(0xF800, amRgb565(0xFF0000));
}

static uint32_t hashBuf(const uint16_t *p, size_t n) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

static void drawCoast(Guarded &g, double lat, double lon, float rad, int slice, uint32_t &pts) {
    AmView v;
    amViewInit(v, g.w, g.h, 8, rad);
    g.s.ccx = v.cx; g.s.ccy = v.cy; g.s.cr = v.ringPx;
    AmProj p;
    amProjInit(p, lat, lon);
    int32_t cull[4];
    amCullBox(amCoast, lat, lon, rad, cull);
    AmCoastCursor c;
    amCoastCursorInit(c);
    int guard = 0;
    while (!amDrawCoastStep(c, g.s, v, p, amCoast, cull, 0x07E0, slice) && ++guard < 100000) {}
    TEST_ASSERT_TRUE(c.done);
    pts = c.points;
}

static void test_kiyi_dilimli_cizim() {
    Guarded a(440, 316), b(440, 316);
    uint32_t pa, pb;
    drawCoast(a, ST_LAT, ST_LON, 50, 1000000, pa);
    drawCoast(b, ST_LAT, ST_LON, 50, 37, pb);          // küçük dilimler
    TEST_ASSERT_EQUAL_UINT32(pa, pb);
    TEST_ASSERT_EQUAL_UINT32(hashBuf(a.s.px, 440 * 316), hashBuf(b.s.px, 440 * 316));
    int lit = a.count(0x07E0);
    TEST_ASSERT_TRUE_MESSAGE(lit > 100, "50 km'de Marmara kıyısı görünmeli");
    // Çizilen her piksel dış halkanın içinde
    for (int y = 0; y < 316; y++)
        for (int x = 0; x < 440; x++)
            if (a.s.px[y * 440 + x] == 0x07E0) TEST_ASSERT_TRUE((x - 220) * (x - 220) + (y - 158) * (y - 158) <= 150 * 150);
    // 500 km: daha çok nokta işlenir
    Guarded c(440, 316);
    uint32_t pc;
    drawCoast(c, ST_LAT, ST_LON, 500, 500, pc);
    TEST_ASSERT_TRUE(pc > pa);
    // Veri dışı bölge: hiçbir şey çizilmez, çökme yok
    Guarded d(440, 316);
    uint32_t pd;
    drawCoast(d, 50.0, 8.0, 100, 500, pd);
    TEST_ASSERT_EQUAL_UINT32(0, pd);
    TEST_ASSERT_EQUAL(0, d.count(0x07E0));
    TEST_ASSERT_TRUE(a.guardsOk() && b.guardsOk() && c.guardsOk() && d.guardsOk());
}

// Uçtan uca yön: veri -> izdüşüm -> piksel. İğneada kıyısı (41.880, 27.990)
// merkezin GÜNEYBATISINDA kalacak şekilde harita kurulur; kıyı sol-altta
// çizilmeli, ayna konumlarında (sağ-alt: doğu/batı ters, sol-üst: kuzey/güney
// ters) çizilmemeli. Ayna konumlarının coğrafi karşılıkları açık deniz.
static bool litNear(const Guarded &g, double fx, double fy, double r, uint16_t c) {
    for (int y = 0; y < g.h; y++)
        for (int x = 0; x < g.w; x++)
            if (g.s.px[y * g.w + x] == c && (x - fx) * (x - fx) + (y - fy) * (y - fy) <= r * r) return true;
    return false;
}

static void test_kiyi_ayna_degil_uctan_uca() {
    const double kLat = 41.880, kLon = 27.990;                  // İğneada (kıyı < 3 km)
    const double cLat = kLat + 0.3, cLon = kLon + 0.4;          // merkez: kuzeydoğusu
    // Ayna konumlarının coğrafi karşılıkları kıyıdan uzak olmalı (testin ayırt ediciliği)
    TEST_ASSERT_TRUE(nearestCoastKm(kLat, cLon + 0.4) > 15.0);  // doğu/batı aynası
    TEST_ASSERT_TRUE(nearestCoastKm(cLat + 0.3, kLon) > 15.0);  // kuzey/güney aynası
    Guarded g(440, 316);
    uint32_t pts;
    drawCoast(g, cLat, cLon, 100, 1000000, pts);                // 1.5 px/km
    const double ppk = 1.5;
    const double dxKm = (kLon - cLon) * 111.195 * cos((kLat + cLat) * 0.5 * 3.14159265358979 / 180.0);
    const double dyKm = (kLat - cLat) * 111.195;
    const double ex = 220 + dxKm * ppk, ey = 158 - dyKm * ppk;  // beklenen: sol-alt
    TEST_ASSERT_TRUE(ex < 220 && ey > 158);
    const double tol = 3.0 * ppk + 3.0;
    TEST_ASSERT_TRUE_MESSAGE(litNear(g, ex, ey, tol, 0x07E0), "İğneada kıyısı sol-altta çizilmeli");
    TEST_ASSERT_FALSE_MESSAGE(litNear(g, 440 - ex, ey, tol, 0x07E0), "doğu/batı ayna görüntüsü");
    TEST_ASSERT_FALSE_MESSAGE(litNear(g, ex, 316 - ey, tol, 0x07E0), "kuzey/güney ayna görüntüsü");
}

static void test_bozuk_veri() {
    // Kesik akış: ilk nokta 4 bayt ister, 3 var; fark baytı yarım; kaçış kesik
    static const uint8_t s1[] = {0x10, 0x00, 0x20};
    static const uint8_t s2[] = {0x10, 0x00, 0x20, 0x00, 0x05};
    static const uint8_t s3[] = {0x10, 0x00, 0x20, 0x00, 0x80, 0x01, 0x00};
    static const uint32_t o1[] = {0, 3}, o2[] = {0, 5}, o3[] = {0, 7}, obad[] = {5, 2};
    static const int16_t box[] = {0, 0, 0, 0};
    AmCoastSet cs = {0, 100000, 0, 100000, 0, 0, 25, 1, 0, o1, box, s1, 3};
    AmCoastIter it;
    int32_t a, b;
    TEST_ASSERT_TRUE(amCoastLineBegin(cs, 0, it));
    TEST_ASSERT_FALSE(amCoastNext(it, a, b));
    cs.lineOfs = o2; cs.stream = s2; cs.streamLen = 5;
    TEST_ASSERT_TRUE(amCoastLineBegin(cs, 0, it));
    TEST_ASSERT_TRUE(amCoastNext(it, a, b));
    TEST_ASSERT_EQUAL(16, a); TEST_ASSERT_EQUAL(32, b);
    TEST_ASSERT_FALSE(amCoastNext(it, a, b));
    TEST_ASSERT_FALSE(amCoastNext(it, a, b));                 // tekrar da güvenli
    cs.lineOfs = o3; cs.stream = s3; cs.streamLen = 7;
    TEST_ASSERT_TRUE(amCoastLineBegin(cs, 0, it));
    TEST_ASSERT_TRUE(amCoastNext(it, a, b));
    TEST_ASSERT_FALSE(amCoastNext(it, a, b));
    // Ofset akış dışında / ters
    cs.streamLen = 6;                                          // ofset 7 > 6
    TEST_ASSERT_FALSE(amCoastLineBegin(cs, 0, it));
    cs.lineOfs = obad; cs.streamLen = 7;
    TEST_ASSERT_FALSE(amCoastLineBegin(cs, 0, it));
    // nLines = 0: kapsama yok
    AmCoastSet empty = {0, 100000, 0, 100000, 0, 0, 25, 0, 0, nullptr, nullptr, nullptr, 0};
    TEST_ASSERT_EQUAL(AM_COVER_NONE, amCoverage(empty, 0.5, 0.5, 10));
    // Bozuk kümeyle dilimli çizim: çökme yok
    Guarded g(64, 64);
    AmView v; amViewInit(v, 64, 64, 2, 10);
    AmProj p; amProjInit(p, 0.0, 0.0);
    int32_t cull[4] = {-100000, 100000, -100000, 100000};
    AmCoastCursor c; amCoastCursorInit(c);
    cs.lineOfs = o2; cs.stream = s2; cs.streamLen = 5;
    while (!amDrawCoastStep(c, g.s, v, p, cs, cull, 1, 3)) {}
    TEST_ASSERT_TRUE(g.guardsOk());
}

static bool anyOverlap(const AmBox *b, const bool *pl, int n) {
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (pl[i] && pl[j] && amBoxOverlap(b[i], b[j])) return true;
    return false;
}

static void test_etiket_yerlesimi() {
    int16_t ax[40], ay[40], lw[40], lh[40];
    AmBox out[40];
    bool pl[40];
    // İki istasyon aynı noktada: ikisi de yerleşir, çakışmaz
    ax[0] = ax[1] = 200; ay[0] = ay[1] = 150; lw[0] = lw[1] = 70; lh[0] = lh[1] = 18;
    TEST_ASSERT_EQUAL(2, amPlaceLabels(ax, ay, lw, lh, 2, 440, 316, 3, out, pl));
    TEST_ASSERT_FALSE(amBoxOverlap(out[0], out[1]));
    TEST_ASSERT_EQUAL(200 + 5, out[0].x);           // ilk aday: sağ
    // Sağ kenar: sola geçer
    ax[0] = 430; ay[0] = 100;
    TEST_ASSERT_EQUAL(1, amPlaceLabels(ax, ay, lw, lh, 1, 440, 316, 3, out, pl));
    TEST_ASSERT_TRUE(out[0].x + out[0].w <= 440 && out[0].x < 430);
    // Kalabalık: 40 istasyon küçük bir alanda -> yerleşenler çakışmaz, tuval içinde
    for (int i = 0; i < 40; i++) { ax[i] = 100 + (i % 5) * 6; ay[i] = 100 + (i / 5) * 5; lw[i] = 60; lh[i] = 18; }
    int n = amPlaceLabels(ax, ay, lw, lh, 40, 440, 316, 3, out, pl);
    TEST_ASSERT_TRUE(n >= 1 && n < 40);
    TEST_ASSERT_FALSE(anyOverlap(out, pl, 40));
    for (int i = 0; i < 40; i++) {
        if (!pl[i]) continue;
        TEST_ASSERT_TRUE(out[i].x >= 0 && out[i].y >= 0 && out[i].x + out[i].w <= 440 && out[i].y + out[i].h <= 316);
        // hiçbir etiket başka bir noktanın üstünde değil
        for (int j = 0; j < 40; j++) {
            if (j == i) continue;
            AmBox d{(int16_t)(ax[j] - 4), (int16_t)(ay[j] - 4), 9, 9};
            TEST_ASSERT_FALSE(amBoxOverlap(out[i], d));
        }
    }
    TEST_ASSERT_TRUE(pl[0]);                         // en yüksek öncelikli yerleşir
    // Etiket tuvalden büyükse yerleşmez
    lw[0] = 500;
    TEST_ASSERT_EQUAL(0, amPlaceLabels(ax, ay, lw, lh, 1, 440, 316, 3, out, pl));
}

static void test_solma_ok_zamanlama() {
    TEST_ASSERT_EQUAL(255, amAgeFade(0, 3600));
    TEST_ASSERT_EQUAL(255, amAgeFade(900, 3600));
    TEST_ASSERT_EQUAL(AM_FADE_MIN, amAgeFade(3600, 3600));
    TEST_ASSERT_EQUAL(AM_FADE_MIN, amAgeFade(99999, 3600));
    TEST_ASSERT_EQUAL(255, amAgeFade(5000, 0));
    uint8_t prev = 255;
    for (int a = 0; a <= 3600; a += 60) { uint8_t f = amAgeFade(a, 3600); TEST_ASSERT_TRUE(f <= prev); prev = f; }

    int o[6];
    amArrow(100, 100, 90, 14, o);                    // doğu: sağ
    TEST_ASSERT_EQUAL(114, o[0]); TEST_ASSERT_EQUAL(100, o[1]);
    TEST_ASSERT_TRUE(o[2] < 114 && o[4] < 114);      // kanatlar geride
    amArrow(100, 100, 360, 14, o);                   // kuzey: yukarı
    TEST_ASSERT_EQUAL(100, o[0]); TEST_ASSERT_EQUAL(86, o[1]);
    amArrow(100, 100, 180, 10, o);
    TEST_ASSERT_EQUAL(110, o[1]);
    TEST_ASSERT_TRUE(amHasArrow(45, 30, true));
    TEST_ASSERT_TRUE(amHasArrow(45, 0, true));
    TEST_ASSERT_FALSE(amHasArrow(-1, 50, true));     // rota bilinmiyor
    TEST_ASSERT_FALSE(amHasArrow(45, 0, false));     // sabit
    TEST_ASSERT_FALSE(amHasArrow(0, 20, true));

    TEST_ASSERT_TRUE(amRedrawDue(5, 0, false, false, false));          // hiç çizilmedi
    TEST_ASSERT_FALSE(amRedrawDue(1000, 0, true, true, false));        // yeni veri ama 15 sn dolmadı
    TEST_ASSERT_TRUE(amRedrawDue(15000, 0, true, true, false));
    TEST_ASSERT_FALSE(amRedrawDue(30000, 0, true, false, false));      // veri yok: dakikada bir
    TEST_ASSERT_TRUE(amRedrawDue(60000, 0, true, false, false));
    TEST_ASSERT_FALSE(amRedrawDue(1000, 0, true, false, true));        // zorlama: en az 2 sn
    TEST_ASSERT_TRUE(amRedrawDue(2000, 0, true, false, true));
    TEST_ASSERT_TRUE(amRedrawDue(15000 - 16, 0xFFFFFFF0u, true, true, false));   // millis taşması
}

// ---- Madde 34: yakınlaştırma / kaydırma (web amClamp/amZoomAt/amPanBy ile aynı) ----
static void test_zoom_sinir_ve_kirpma() {
    AmZoom v;
    amZoomReset(v);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, v.z);
    v.z = 40; v.ox = 0; v.oy = 0;
    amZoomClamp(v, 50);
    TEST_ASSERT_EQUAL_FLOAT(AMZ_MAX, v.z);
    v.z = 0.2f;
    amZoomClamp(v, 50);
    TEST_ASSERT_EQUAL_FLOAT(AMZ_MIN, v.z);
    // x1'de kaydırma yok; x2'de merkez en çok R/2
    v.z = 1; v.ox = 30; v.oy = 0;
    amZoomClamp(v, 50);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, v.ox);
    v.z = 2; v.ox = 1000; v.oy = 0;
    amZoomClamp(v, 50);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 25.0f, v.ox);
    v.z = NAN; v.ox = INFINITY; v.oy = 1;
    amZoomClamp(v, 50);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, v.z);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, v.ox);
}

static void test_zoom_noktada_ve_surukleme() {
    const float s0 = 150.0f / 50.0f, R = 50, cx = 220, cy = 158;
    AmZoom v;
    amZoomReset(v);
    // Merkezde x2: kaydırma olmaz
    amZoomAt(v, 2, cx, cy, cx, cy, s0, R);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 2.0f, v.z);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, v.ox);
    // İmleç altındaki nokta sabit kalır: (cx+60, cy) = 10 km doğu
    amZoomReset(v);
    amZoomAt(v, 2, cx + 60, cy, cx, cy, s0, R);
    float kmUnder = v.ox + 60 / (s0 * v.z);
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 20.0f, kmUnder);   // x1'de 60 px = 20 km
    // Sürükleme: sağa 30 px -> merkez batıya s0*z'ye göre
    amZoomReset(v);
    v.z = 4;
    amZoomPanBy(v, 30, 0, s0, R);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, -30.0f / (s0 * 4), v.ox);
    amZoomPanBy(v, 0, -24, s0, R);                       // yukarı sürükle -> güneye bak
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, -24.0f / (s0 * 4), v.oy);
    // Çok uzağa sürükleme kırpılır
    amZoomPanBy(v, -100000, 0, s0, R);
    TEST_ASSERT_FLOAT_WITHIN(1e-2f, R * 0.75f, sqrtf(v.ox * v.ox + v.oy * v.oy));
    // x16 sınırı, sonra uzaklaşınca merkez yeni sınıra çekilir
    for (int i = 0; i < 20; i++) amZoomAt(v, 1.5f, cx, cy, cx, cy, s0, R);
    TEST_ASSERT_EQUAL_FLOAT(AMZ_MAX, v.z);
    for (int i = 0; i < 20; i++) amZoomAt(v, 1 / 1.5f, cx, cy, cx, cy, s0, R);
    TEST_ASSERT_EQUAL_FLOAT(AMZ_MIN, v.z);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, v.ox);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, v.oy);
    // Geçersiz katsayı/ölçek yok sayılır
    AmZoom w = v;
    amZoomAt(v, 0, cx, cy, cx, cy, s0, R);
    amZoomAt(v, NAN, cx, cy, cx, cy, s0, R);
    amZoomPanBy(v, 10, 10, 0, R);
    TEST_ASSERT_TRUE(amZoomSame(v, w));
}

static void test_zoom_gorunume_uygulama() {
    AmView v;
    amViewInit(v, 440, 316, 8, 50);
    const int ring0 = v.ringPx;
    const float s0 = v.pxPerKm;
    AmZoom z = {4, 10, -5};
    amViewApplyZoom(v, z);
    TEST_ASSERT_EQUAL(ring0 * 4, v.ringPx);
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, s0 * 4, v.pxPerKm);
    // Görünüm merkezi (10 km doğu, 5 km güney) tuval ortasına düşer
    int32_t px, py;
    amKmToPx(v, 10, -5, px, py);
    TEST_ASSERT_INT_WITHIN(1, 220, px);
    TEST_ASSERT_INT_WITHIN(1, 158, py);
    // İstasyon (0,0) sola-yukarı kayar
    amKmToPx(v, 0, 0, px, py);
    TEST_ASSERT_EQUAL(v.cx, px);
    TEST_ASSERT_TRUE(px < 220 && py < 158);
    // x1 = değişiklik yok
    AmView a, b;
    amViewInit(a, 440, 316, 8, 50);
    b = a;
    AmZoom one;
    amZoomReset(one);
    amViewApplyZoom(b, one);
    TEST_ASSERT_EQUAL(a.cx, b.cx);
    TEST_ASSERT_EQUAL(a.cy, b.cy);
    TEST_ASSERT_EQUAL(a.ringPx, b.ringPx);
}

static void test_zoom_kayit() {
    float b[4];
    AmZoom v = {3, 5, -7}, o;
    amZoomToBlob(v, 50, b);
    TEST_ASSERT_TRUE(amZoomFromBlob(b, 50, o));
    TEST_ASSERT_TRUE(amZoomSame(v, o));
    TEST_ASSERT_FALSE(amZoomFromBlob(b, 100, o));          // yarıçap değişti -> sıfırla
    TEST_ASSERT_EQUAL_FLOAT(1.0f, o.z);
    float bad1[4] = {50, 17, 0, 0}, bad2[4] = {50, 0.5f, 0, 0}, bad3[4] = {50, 2, NAN, 0}, bad4[4] = {50, INFINITY, 0, 0};
    TEST_ASSERT_FALSE(amZoomFromBlob(bad1, 50, o));
    TEST_ASSERT_FALSE(amZoomFromBlob(bad2, 50, o));
    TEST_ASSERT_FALSE(amZoomFromBlob(bad3, 50, o));
    TEST_ASSERT_FALSE(amZoomFromBlob(bad4, 50, o));
    TEST_ASSERT_FALSE(amZoomFromBlob(nullptr, 50, o));
    float far[4] = {50, 2, 1000, 0};                       // sınır dışı merkez kırpılır
    TEST_ASSERT_TRUE(amZoomFromBlob(far, 50, o));
    TEST_ASSERT_FLOAT_WITHIN(1e-3f, 25.0f, o.ox);
    // Gecikmeli kayıt: 10 sn hareketsizlik, kayıtlar arası 60 sn
    TEST_ASSERT_FALSE(amZoomSaveDue(20000, 15000, 0, true, false));
    TEST_ASSERT_TRUE(amZoomSaveDue(25000, 15000, 0, true, false));
    TEST_ASSERT_FALSE(amZoomSaveDue(25000, 15000, 0, false, false));
    TEST_ASSERT_FALSE(amZoomSaveDue(80000, 60000, 30000, true, true));   // son kayıt 50 sn önce
    TEST_ASSERT_TRUE(amZoomSaveDue(90000, 60000, 30000, true, true));
    TEST_ASSERT_TRUE(amZoomSaveDue(9000, 0xFFFFF000u, 0xFFFF0000u, true, true));   // millis taşması
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_kiyi_verisi_butunlugu);
    RUN_TEST(test_kiyi_bilinen_noktalar);
    RUN_TEST(test_izdusum_mesafe_ve_yon);
    RUN_TEST(test_gorunum_ve_halkalar);
    RUN_TEST(test_kapsama_ve_ayiklama);
    RUN_TEST(test_kirpma_ve_cizgi);
    RUN_TEST(test_dolgu_daire_dikdortgen);
    RUN_TEST(test_kiyi_dilimli_cizim);
    RUN_TEST(test_kiyi_ayna_degil_uctan_uca);
    RUN_TEST(test_bozuk_veri);
    RUN_TEST(test_etiket_yerlesimi);
    RUN_TEST(test_solma_ok_zamanlama);
    RUN_TEST(test_zoom_sinir_ve_kirpma);
    RUN_TEST(test_zoom_noktada_ve_surukleme);
    RUN_TEST(test_zoom_gorunume_uygulama);
    RUN_TEST(test_zoom_kayit);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
