// test_vmap — APRS haritasının vektör altlığı (madde 47), gerçek data/harita.bin ile
#include <unity.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "vmap.h"

static std::vector<uint8_t> g_bin;
static const uint16_t SEA = 0x0001, LAND = 0x0002;

static void load() {
    std::string p = __FILE__;
    for (size_t i = 0; i < p.size(); i++) if (p[i] == '\\') p[i] = '/';
    const size_t k = p.rfind("test/test_vmap");
    p = (k == std::string::npos ? std::string("") : p.substr(0, k)) + "data/harita.bin";
    FILE *f = fopen(p.c_str(), "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    g_bin.resize((size_t)ftell(f));
    fseek(f, 0, SEEK_SET);
    if (fread(g_bin.data(), 1, g_bin.size(), f) != g_bin.size()) g_bin.clear();
    fclose(f);
}

static int ozel = 0;                                     // VmStyle içinde renk sırası (0 = yok)
struct Kare {
    VmMap m;
    AmView v;
    AmProj p;
    AmSurf s;
    VmDraw d;
    std::vector<uint16_t> px;
    std::vector<uint8_t> bits;
    int adim;
    // Bütün çizgiler zeminle aynı renkte değil: yalnız dolguyu sınamak için okumadan önce durdurulur
    void ciz(const uint8_t *b, uint32_t n, double la, double lo, float R, float z, float ox, float oy, int W, bool cizgi, int cost = 300) {
        vmOpen(m, b, n);
        amViewInit(v, 440, 316, 8, R);
        AmZoom zz = {z, ox, oy};
        amViewApplyZoom(v, zz);
        v.w = W;
        amProjInit(p, la, lo);
        px.assign((size_t)W * 316, 0xFFFF);
        bits.assign(vmBitsSize(W, 316), 0xAA);
        s.px = px.data(); s.w = W; s.h = 316; s.ccx = v.cx; s.ccy = v.cy; s.cr = v.ringPx;
        VmStyle st = {SEA, LAND, 3, 4, 5, 6, 7, 8, 9, 10};
        if (ozel) *(&st.sea + ozel) = 0xF81F;              // ayırt edici renk: karışımla oluşmaz
        vmBegin(d, m, v, p, st, bits.data());
        adim = 0;
        while (!d.done) {
            if (!cizgi && d.stage > 2) break;              // dolgu bitti
            vmStep(d, s, cizgi ? cost : 1);
            TEST_ASSERT_TRUE(++adim < 2000000);
        }
    }
    uint16_t at(double la, double lo) {
        float x, y;
        int32_t a, b;
        amProjectKm(p, la, lo, x, y);
        amKmToPx(v, x, y, a, b);
        TEST_ASSERT_TRUE_MESSAGE(amInCanvas(v, a, b), "nokta tuval disinda");
        return px[(size_t)b * s.w + a];
    }
};

static void tVeri() {
    VmMap m;
    TEST_ASSERT_TRUE(g_bin.size() > 500000);
    TEST_ASSERT_TRUE(vmOpen(m, g_bin.data(), (uint32_t)g_bin.size()));
    TEST_ASSERT_TRUE(m.placeN > 5000);
    for (int k = 0; k < VMK_N; k++) TEST_ASSERT_TRUE_MESSAGE(m.chunkN[k][1] > 50 && m.chunkN[k][2] > 50, "katman eksik");
    TEST_ASSERT_TRUE(vmCovers(m, 41, 28.5));
    TEST_ASSERT_TRUE(vmCovers(m, 37, 44.5));
    TEST_ASSERT_FALSE(vmCovers(m, 41, -28.5));
}

// Yaygın noktalar: kara / deniz / göl, üç ölçekte ve iki genişlikte
static void tKaraDeniz() {
    struct N { double la, lo; uint16_t c; };
    static const N T[] = {{39.93, 32.86, LAND}, {38.7, 33.35, SEA /* Tuz Gölü */}, {38.63, 42.8, SEA /* Van Gölü */},
                          {43.2, 34.0, SEA}, {34.5, 31.0, SEA}, {37.87, 32.48, LAND}, {35.1, 33.3, LAND /* Kıbrıs */},
                          {39.9, 41.27, LAND}, {38.4, 24.9, SEA}, {37.77, 31.5, SEA /* Beyşehir */}};
    Kare k;
    for (int W = 440; W <= 776; W += 336) {
        k.ciz(g_bin.data(), (uint32_t)g_bin.size(), 39.0, 35.0, 1000, 1, 0, 0, W, false);
        for (size_t i = 0; i < sizeof(T) / sizeof(T[0]); i++) TEST_ASSERT_EQUAL_HEX16(T[i].c, k.at(T[i].la, T[i].lo));
    }
    for (size_t i = 0; i < sizeof(T) / sizeof(T[0]); i++)
        for (float z = 1; z <= 16; z *= 4) {
            k.ciz(g_bin.data(), (uint32_t)g_bin.size(), T[i].la, T[i].lo, 50, z, 0, 0, 776, false);
            TEST_ASSERT_EQUAL_HEX16(T[i].c, k.at(T[i].la, T[i].lo));
        }
}

// Dolgu her kaydırmada aynı coğrafyayı vermeli: aynı noktalar, farklı görünümler.
// (Kiriş kestirmesi bozuk olsaydı satır boyu yanlış renk çıkardı.)
static void tGorunumTutarli() {
    Kare a, b;
    const uint32_t n = (uint32_t)g_bin.size();
    srand(7);
    int fark = 0, top = 0;
    for (int t = 0; t < 30; t++) {
        const double la = 36.2 + (rand() % 560) / 100.0, lo = 26.5 + (rand() % 1750) / 100.0;
        a.ciz(g_bin.data(), n, la, lo, 100, 2, 0, 0, 776, false);
        b.ciz(g_bin.data(), n, la, lo, 100, 2, (float)(rand() % 60 - 30), (float)(rand() % 60 - 30), 440, false);
        for (int y = 0; y < 316; y += 3)
            for (int x = 0; x < 440; x += 3) {
                const int X = x + a.v.cx - b.v.cx, Y = y + a.v.cy - b.v.cy;
                if (X < 0 || Y < 0 || X >= 776 || Y >= 316) continue;
                top++;
                fark += a.px[(size_t)Y * 776 + X] != b.px[(size_t)y * 440 + x];
            }
    }
    TEST_ASSERT_TRUE(top > 100000);
    TEST_ASSERT_TRUE_MESSAGE(fark * 1000 < top, "gorunumler uyusmuyor");   // yalnız kıyı pikselleri oynar
}

static void tDilimBagimsiz() {
    Kare a, b;
    a.ciz(g_bin.data(), (uint32_t)g_bin.size(), 40.98, 28.54, 50, 1, 0, 0, 776, true, 37);
    b.ciz(g_bin.data(), (uint32_t)g_bin.size(), 40.98, 28.54, 50, 1, 0, 0, 776, true, 100000);
    TEST_ASSERT_TRUE(a.adim > b.adim);
    TEST_ASSERT_TRUE(a.px == b.px);
}

static void tHizliIzdusum() {
    Kare k;
    static const double C[4][2] = {{41, 28.5}, {36.1, 36.2}, {42, 44}, {31, 12}};
    for (int c = 0; c < 4; c++) {
        k.ciz(g_bin.data(), (uint32_t)g_bin.size(), C[c][0], C[c][1], 500, 1, 0, 0, 440, false);
        for (double dla = -12; dla <= 12; dla += 1.7)
            for (double dlo = -18; dlo <= 18; dlo += 1.3) {
                const int32_t qa = (int32_t)lround((C[c][0] + dla) / k.m.unit), qo = (int32_t)lround((C[c][1] + dlo) / k.m.unit);
                float x, y, kx, ky;
                vmProjectFast(k.d, qa, qo, x, y);
                amProjectKm(k.p, qa * k.m.unit, qo * k.m.unit, kx, ky);
                TEST_ASSERT_FLOAT_WITHIN(0.05f, k.v.cx + kx * k.v.pxPerKm, x);
                TEST_ASSERT_FLOAT_WITHIN(0.05f, k.v.cy - ky * k.v.pxPerKm, y);
            }
    }
}

static void tTersIzdusum() {
    AmProj p;
    amProjInit(p, 39, 35);
    for (float x = -900; x <= 900; x += 150)
        for (float y = -700; y <= 700; y += 140) {
            double la, lo;
            float a, b;
            vmUnprojectKm(p, x, y, la, lo);
            amProjectKm(p, la, lo, a, b);
            TEST_ASSERT_FLOAT_WITHIN(0.3f, x, a);
            TEST_ASSERT_FLOAT_WITHIN(0.3f, y, b);
        }
}

// Bozuk/kesik veri: taşma yok (ASan), sonlu sürede biter
static void tBozukVeri() {
    VmMap m;
    std::vector<uint8_t> b(g_bin);
    TEST_ASSERT_FALSE(vmOpen(m, nullptr, 0));
    TEST_ASSERT_FALSE(vmOpen(m, b.data(), 20));
    TEST_ASSERT_FALSE(vmOpen(m, b.data(), 60));
    b[0] = 'X';
    TEST_ASSERT_FALSE(vmOpen(m, b.data(), (uint32_t)b.size()));
    Kare k;
    k.ciz(b.data(), (uint32_t)b.size(), 41, 28.5, 50, 1, 0, 0, 440, true);     // açılmadı: düz deniz
    for (size_t i = 0; i < k.px.size(); i++) TEST_ASSERT_EQUAL_HEX16(SEA, k.px[i]);
    srand(3);
    for (int t = 0; t < 12; t++) {
        std::vector<uint8_t> c(g_bin.begin(), g_bin.begin() + (t % 3 == 2 ? g_bin.size() / 3 : g_bin.size()));
        for (int i = 0; i < 4000; i++) c[200 + ((size_t)rand() * 32768u + rand()) % (c.size() - 200)] = (uint8_t)rand();
        if (!vmOpen(m, c.data(), (uint32_t)c.size())) continue;
        k.ciz(c.data(), (uint32_t)c.size(), 40, 30 + t, 150, 1 + (float)(t % 4), 0, 0, 776, true, 2000);
    }
}

static const uint8_t BMP[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static bool glif(void *, uint32_t cp, uint32_t, VmGlyph &g) {
    if (cp == '~') return false;
    g.bmp = cp == ' ' ? nullptr : BMP; g.adv = 6; g.w = 4; g.h = 4; g.x = 1; g.y = 4;
    return true;
}
static const VmFont F = {glif, nullptr, 12};

static void tYerler() {
    Kare k;
    k.ciz(g_bin.data(), (uint32_t)g_bin.size(), 40.98, 28.54, 50, 1, 0, 0, 776, false);
    static VmBoxes o, o2;
    o.n = 0;
    vmAddBox(o, 0, 0, 226, 50);
    VmPlaceCur c;
    vmPlacesBegin(c, k.m, k.v, k.p);
    std::vector<uint16_t> once(k.px);
    int guard = 0;
    while (!vmPlacesStep(c, k.m, k.s, k.v, k.p, F, F, o, 0xFFFF, 0xEEEE, 0, 2, 300)) TEST_ASSERT_TRUE(++guard < 1000);
    TEST_ASSERT_TRUE(c.drawn > 15 && c.drawn <= VM_MAX_PLACES);
    for (int i = 0; i < o.n; i++)
        for (int j = i + 1; j < o.n; j++) TEST_ASSERT_FALSE(amBoxOverlap(o.b[i], o.b[j]));
    for (int y = 0; y < 50; y++)                          // düğmelerin altına yazı girmez
        for (int x = 0; x < 226; x++) TEST_ASSERT_EQUAL_HEX16(once[(size_t)y * 776 + x], k.px[(size_t)y * 776 + x]);
    // Uzak görünümde yalnız büyük şehirler
    k.ciz(g_bin.data(), (uint32_t)g_bin.size(), 39, 35, 2000, 1, 0, 0, 440, false);
    o2.n = 0;
    vmPlacesBegin(c, k.m, k.v, k.p);
    while (!vmPlacesStep(c, k.m, k.s, k.v, k.p, F, F, o2, 1, 1, 0, 5, 500)) {}
    TEST_ASSERT_TRUE(c.i < 200);
}

static void tMetinVeIlkel() {
    TEST_ASSERT_EQUAL(12, vmTextWidth(F, "\xC4\xB0z"));       // İz: 2 glif
    TEST_ASSERT_EQUAL(6, vmTextWidth(F, "a~"));
    TEST_ASSERT_EQUAL(12, vmTextWidth(F, "\xC4" "a"));        // kesik UTF-8: '?' + a
    std::vector<uint16_t> px(40 * 30 + 80, 0);                 // sonda koruma bölgesi
    AmSurf s = {px.data() + 40, 40, 30, 0, 0, 0};
    for (int i = -60; i < 90; i += 7)
        for (int j = -60; j < 90; j += 7) {
            vmLine(s, (float)i, (float)j, (float)(j * 3), (float)(-i * 2), 3.0f, 0xFFFF);
            vmDisc(s, (float)i, (float)j, 6, 0xFFFF);
            vmCircle(s, (float)i, (float)j, 20, 0xFFFF, 255);
            vmText(s, F, i, j, "deneme", 0xFFFF, true, 0x1111);
        }
    vmLine(s, 5, 5, 5, 5, 2, 0xFFFF);
    vmLine(s, NAN, 5, 5, 5, 2, 0xFFFF);
    vmLine(s, -1e6f, -1e6f, 1e6f, 1e6f, 2, 0xFFFF);
    vmCircle(s, 20, 15, 5e5f, 0xFFFF, 255);
    for (int i = 0; i < 40; i++) {
        TEST_ASSERT_EQUAL_HEX16(0, px[i]);
        TEST_ASSERT_EQUAL_HEX16(0, px[px.size() - 1 - i]);
    }
    // Yatay 1 px çizgi tam örtücü, çember üstünde doğru yerde
    std::fill(px.begin(), px.end(), (uint16_t)0);
    vmLine(s, 2, 10, 30, 10, 1, 0xFFFF);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, s.px[10 * 40 + 15]);
    TEST_ASSERT_EQUAL_HEX16(0, s.px[12 * 40 + 15]);
    vmCircle(s, 20, 15, 8, 0xFFFF, 255);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, s.px[23 * 40 + 20]);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, s.px[15 * 40 + 12]);
}

static void tYerlestir() {
    static VmBoxes o;
    o.n = 0;
    AmBox b;
    TEST_ASSERT_TRUE(vmPlace(o, 50, 50, 5, 20, 10, 100, 100, b));
    TEST_ASSERT_EQUAL(55, b.x);
    TEST_ASSERT_TRUE(vmPlace(o, 50, 50, 5, 20, 10, 100, 100, b));
    TEST_ASSERT_EQUAL(25, b.x);
    TEST_ASSERT_TRUE(vmPlace(o, 95, 80, 5, 20, 10, 100, 100, b));      // sağa sığmaz: sola
    TEST_ASSERT_EQUAL(70, b.x);
    while (o.n < VM_MAX_BOX) vmAddBox(o, 200, 200, 1, 1);
    vmAddBox(o, 1, 1, 1, 1);
    TEST_ASSERT_EQUAL(VM_MAX_BOX, o.n);
    TEST_ASSERT_EQUAL_HEX32(0xFFB74D, vmSymbolColor('/', '>', false));
    TEST_ASSERT_EQUAL_HEX32(0xBA9BF0, vmSymbolColor('/', 'r', false));
    TEST_ASSERT_EQUAL_HEX32(0x4FC3F7, vmSymbolColor('\\', '&', false));
    TEST_ASSERT_EQUAL_HEX32(0xE6EDF3, vmSymbolColor('/', '-', false));
}

// Çizgi katmanları: renkler yerinde ve doğru ölçekte
static bool yakin(const Kare &k, double la, double lo, uint16_t c, int r) {
    float x, y;
    int32_t a, b;
    amProjectKm(k.p, la, lo, x, y);
    amKmToPx(k.v, x, y, a, b);
    for (int j = b - r; j <= b + r; j++)
        for (int i = a - r; i <= a + r; i++)
            if (i >= 0 && j >= 0 && i < k.s.w && j < k.s.h && k.px[(size_t)j * k.s.w + i] == c) return true;
    return false;
}
static void tKatmanlar() {
    Kare k;
    const uint32_t n = (uint32_t)g_bin.size();
    // VmStyle sırası: 2 kıyı, 3 göl, 4 il, 5 sınır, 6 ana yol, 7 devlet yolu, 8 otoyol, 9 otoyol kenarı
    struct G { int kat; double la, lo; float R, z; bool var; };
    static const G T[] = {
        {2, 41, 28.6, 50, 1, true}, {3, 41, 28.6, 50, 1, true}, {6, 41, 28.6, 50, 1, true}, {7, 41, 28.6, 50, 1, true},
        {8, 41, 28.6, 50, 1, true}, {9, 41, 28.6, 50, 1, true}, {4, 39.9, 32.8, 50, 1, true}, {5, 41.68, 26.56, 50, 2, true},
        {8, 39, 35, 500, 1, true}, {5, 39, 35, 800, 1, true}, {2, 39, 35, 800, 1, true},
        {6, 39, 35, 500, 1, false}, {4, 39, 35, 500, 1, false}, {9, 39, 35, 500, 1, false}, {7, 39, 35, 800, 1, false}};
    for (size_t i = 0; i < sizeof(T) / sizeof(T[0]); i++) {
        ozel = 0;
        k.ciz(g_bin.data(), n, T[i].la, T[i].lo, T[i].R, T[i].z, 0, 0, 440, true);
        const std::vector<uint16_t> once(k.px);
        ozel = T[i].kat;                                   // yalnız bu katmanın rengi değişti
        k.ciz(g_bin.data(), n, T[i].la, T[i].lo, T[i].R, T[i].z, 0, 0, 440, true);
        char m[40];
        snprintf(m, sizeof(m), "satir %d", (int)i);
        int fark = 0;
        for (size_t q = 0; q < once.size(); q++) fark += once[q] != k.px[q];
        if (T[i].var) TEST_ASSERT_TRUE_MESSAGE(fark > 60, m);
        else TEST_ASSERT_EQUAL_MESSAGE(0, fark, m);
        if (i == 4) TEST_ASSERT_TRUE_MESSAGE(yakin(k, 41.091, 29.061, 0xF81F, 4), "FSM Koprusu otoyolu yok");
        if (i == 7) TEST_ASSERT_TRUE_MESSAGE(yakin(k, 41.717, 26.355, 0xF81F, 14), "Kapikule siniri yerinde degil");
    }
    // Kesilen veri kutusunun kenarı kıyı çizgisi gibi çizilmez (Libya çölü, 30. enlem)
    ozel = 2;
    k.ciz(g_bin.data(), n, 30.5, 25.0, 100, 1, 0, 0, 440, true);
    TEST_ASSERT_FALSE(yakin(k, 30.0, 25.0, 0xF81F, 6));
    ozel = 0;
}

static void tDikCizgi() {
    std::vector<uint16_t> px(40 * 30, 0);
    AmSurf s = {px.data(), 40, 30, 0, 0, 0};
    vmLine(s, 12, 3, 12, 25, 1, 0xFFFF);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[14 * 40 + 12]);
    TEST_ASSERT_EQUAL_HEX16(0, px[14 * 40 + 10]);
    TEST_ASSERT_EQUAL_HEX16(0, px[14 * 40 + 14]);
    TEST_ASSERT_EQUAL_HEX16(0, px[28 * 40 + 12]);
    std::fill(px.begin(), px.end(), (uint16_t)0);
    vmLine(s, 0, NAN, 10, 10, 2, 0xFFFF);
    vmLine(s, 0, 0, INFINITY, 10, 2, 0xFFFF);
    for (size_t i = 0; i < px.size(); i++) TEST_ASSERT_EQUAL_HEX16(0, px[i]);
}

static const uint8_t ASIM[2] = {0xF0, 0x0F};             // 2x2: sol üst ve sağ alt dolu
static bool asim(void *, uint32_t, uint32_t, VmGlyph &g) {
    g.bmp = ASIM; g.adv = 5; g.w = 2; g.h = 2; g.x = 1; g.y = 3;
    return true;
}
static void tGlif() {
    std::vector<uint16_t> px(40 * 30, 0);
    AmSurf s = {px.data(), 40, 30, 0, 0, 0};
    const VmFont f = {asim, nullptr, 8};
    vmText(s, f, 10, 10, "ab", 0xFFFF, false, 0);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[13 * 40 + 11]);
    TEST_ASSERT_EQUAL_HEX16(0, px[13 * 40 + 12]);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[14 * 40 + 12]);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[13 * 40 + 16]);
    vmText(s, f, 10, 20, "a", 0xFFFF, true, 0x1111);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, px[23 * 40 + 11]);
    TEST_ASSERT_EQUAL_HEX16(0x1111, px[22 * 40 + 10]);
    TEST_ASSERT_EQUAL_HEX16(0x1111, px[23 * 40 + 12]);
}

// Parça başı koordinatları bozuk; ayrıca veri tam uzunlukta ayrılmış bellekte kesik
static void tBozukKoordinat() {
    VmMap m;
    vmOpen(m, g_bin.data(), (uint32_t)g_bin.size());
    srand(11);
    for (int t = 0; t < 6; t++) {
        std::vector<uint8_t> c(g_bin);
        for (int kd = 0; kd < VMK_N; kd++)
            for (int l = 0; l < 3; l++)
                for (uint32_t i = (uint32_t)(rand() % 3); i < m.chunkN[kd][l]; i += 3) {
                    const uint8_t *h = &c[m.chunkOfs[kd][l] + i * 16];
                    const uint32_t o = h[0] | (h[1] << 8) | (h[2] << 16) | ((uint32_t)h[3] << 24);
                    for (int b = 0; b < 8; b++) c[o + b] = (uint8_t)(rand() >> 3);
                }
        Kare k;
        k.ciz(c.data(), (uint32_t)c.size(), 41, 28.5 + t, t & 1 ? 50.f : 400.f, 1, 0, 0, 776, true, 3000);
    }
    for (int t = 1; t <= 40; t++) {
        const uint32_t n = t <= 20 ? m.placeOfs + (uint32_t)t * 7 : 200000u + (uint32_t)t * 15003u;
        std::vector<uint8_t> c(g_bin.begin(), g_bin.begin() + n);
        VmMap q;
        if (!vmOpen(q, c.data(), n)) continue;
        Kare k;
        k.ciz(c.data(), n, 41, 28.5, 100, 1, 0, 0, 440, true, 3000);
        static VmBoxes o;
        o.n = 0;
        VmPlaceCur p;
        vmPlacesBegin(p, k.m, k.v, k.p);
        while (!vmPlacesStep(p, k.m, k.s, k.v, k.p, F, F, o, 1, 1, 0, 9, 900)) {}
    }
}

void setUp() {}
void tearDown() {}
int main(int, char **) {
    load();
    UNITY_BEGIN();
    RUN_TEST(tVeri);
    RUN_TEST(tKaraDeniz);
    RUN_TEST(tGorunumTutarli);
    RUN_TEST(tDilimBagimsiz);
    RUN_TEST(tHizliIzdusum);
    RUN_TEST(tTersIzdusum);
    RUN_TEST(tBozukVeri);
    RUN_TEST(tYerler);
    RUN_TEST(tMetinVeIlkel);
    RUN_TEST(tYerlestir);
    RUN_TEST(tKatmanlar);
    RUN_TEST(tDikCizgi);
    RUN_TEST(tGlif);
    RUN_TEST(tBozukKoordinat);
    return UNITY_END();
}
