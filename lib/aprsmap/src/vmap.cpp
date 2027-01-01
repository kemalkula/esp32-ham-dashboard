// vmap.cpp — APRS haritasının vektör altlığı (bkz. vmap.h)
#include "vmap.h"
#include <math.h>
#include <string.h>

// Kartta derleme boyuta göre (-Os); bu dosya on binlerce nokta ve piksel işler
#if defined(ESP_PLATFORM) && defined(__GNUC__)
#pragma GCC optimize("O3")
#endif

static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static int32_t  i32(const uint8_t *p) { return (int32_t)u32(p); }

#define VM_HEAD  32u
#define VM_CHUNK 16u

// ---------------------------------------------------------------------
//  Veri
// ---------------------------------------------------------------------
bool vmOpen(VmMap &m, const uint8_t *d, uint32_t len) {
    memset(&m, 0, sizeof(m));
    if (!d || len < VM_HEAD || memcmp(d, "TMAP", 4) != 0 || d[4] != 1) return false;
    const uint32_t nl = d[5];
    if (!u16(d + 6) || VM_HEAD + nl * 12u > len) return false;
    for (uint32_t i = 0; i < nl; i++) {
        const uint8_t *t = d + VM_HEAD + i * 12u;
        const uint32_t ofs = u32(t + 4), n = u32(t + 8);
        if (t[0] >= VMK_N || t[1] > 2 || ofs > len || n > (len - ofs) / VM_CHUNK) { memset(&m, 0, sizeof(m)); return false; }
        m.chunkOfs[t[0]][t[1]] = ofs;
        m.chunkN[t[0]][t[1]] = n;
    }
    m.placeOfs = u32(d + 24);
    m.placeN = u32(d + 28);
    if (m.placeOfs > len) { memset(&m, 0, sizeof(m)); return false; }
    m.unit = u16(d + 6) * 1e-6;
    m.latMin = i32(d + 8);
    m.latMax = i32(d + 12);
    m.lonMin = i32(d + 16);
    m.lonMax = i32(d + 20);
    if (m.latMin * m.unit < -90 || m.latMax * m.unit > 90 || m.lonMin * m.unit < -180 || m.lonMax * m.unit > 180) {
        memset(&m, 0, sizeof(m));
        return false;
    }
    m.d = d;
    m.len = len;
    return true;
}

bool vmCovers(const VmMap &m, double lat, double lon) {
    if (!m.d) return false;
    const double a = lat / m.unit, o = lon / m.unit;
    return a >= m.latMin && a <= m.latMax && o >= m.lonMin && o <= m.lonMax;
}

void vmUnprojectKm(const AmProj &p, float xKm, float yKm, double &lat, double &lon) {
    const double R2D = 57.29577951308232;
    const double rho = sqrt((double)xKm * xKm + (double)yKm * yKm);
    if (rho < 1e-6) { lat = p.lat0; lon = p.lon0; return; }
    const double c = rho / AM_EARTH_R, sc = sin(c), cc = cos(c);
    double sl = cc * p.sin0 + yKm * sc * p.cos0 / rho;
    if (sl > 1) sl = 1;
    if (sl < -1) sl = -1;
    lat = asin(sl) * R2D;
    lon = p.lon0 + atan2(xKm * sc, rho * p.cos0 * cc - yKm * p.sin0 * sc) * R2D;
}

uint32_t vmSymbolColor(char table, char code, bool moving) {
    switch (code) {
    case '#': case '&': case 'I': case 'n': return 0x4FC3F7;            // digi, ağ geçidi, düğüm
    case 'r': return 0xBA9BF0;                                          // röle
    case 'R': if (table != '/') return 0xBA9BF0; break;
    case '_': return 0x81C784;                                          // meteo
    case '-': case 'y': return moving ? 0xFFB74D : 0xE6EDF3;            // ev
    case '>': case '<': case 'j': case 'k': case 'u': case 'v': case 'U': case 'b': case '[': case 'a':
    case 'f': case 's': case 'Y': case '^': case '\'': case 'O': return 0xFFB74D;   // araç, yaya, tekne, hava aracı
    default: break;
    }
    return moving ? 0xFFB74D : 0xE6EDF3;
}

struct ChunkIter { const VmMap *m; const uint8_t *p, *end; int32_t la, lo; uint16_t left; bool first; };

static bool chunkOpen(const VmMap &m, const uint8_t *c, ChunkIter &it) {
    const uint32_t o = u32(c);
    it.left = u16(c + 4);
    it.first = true;
    if (o > m.len || m.len - o < 8 || it.left < 2) return false;
    it.m = &m;
    it.p = m.d + o;
    it.end = m.d + m.len;
    return true;
}

static bool chunkNext(ChunkIter &it) {
    if (!it.left) return false;
    if (it.first) {
        it.la = i32(it.p);
        it.lo = i32(it.p + 4);
        it.p += 8;
        it.first = false;
    } else if (it.end - it.p < 2) {
        it.left = 0;
        return false;
    } else if ((int8_t)it.p[0] == -128) {
        if (it.end - it.p < 5) { it.left = 0; return false; }
        it.la += (int16_t)u16(it.p + 1);
        it.lo += (int16_t)u16(it.p + 3);
        it.p += 5;
    } else {
        it.la += (int8_t)it.p[0];
        it.lo += (int8_t)it.p[1];
        it.p += 2;
    }
    // Kutu dışı nokta = bozuk veri: izdüşümde sonsuz/NaN üretmesin, parça bırakılır
    if (it.la < it.m->latMin || it.la > it.m->latMax || it.lo < it.m->lonMin || it.lo > it.m->lonMax) { it.left = 0; return false; }
    it.left--;
    return true;
}

// ---------------------------------------------------------------------
//  İlkeller (piksel merkezi = tam sayı koordinat)
// ---------------------------------------------------------------------
static inline void blendPx(AmSurf &s, int x, int y, uint16_t c, int a) {
    if (a <= 0 || x < 0 || y < 0 || x >= s.w || y >= s.h) return;
    uint16_t *q = s.px + (size_t)y * s.w + x;
    if (a >= 248) { *q = c; return; }
    // Üç kanal tek çarpımda, 5 bit saydamlık (bölme yok)
    const uint32_t k = (uint32_t)(a + 4) >> 3, bg = (*q | ((uint32_t)*q << 16)) & 0x07E0F81Fu,
                   fg = (c | ((uint32_t)c << 16)) & 0x07E0F81Fu;
    const uint32_t m = (bg + (((fg - bg) * k) >> 5)) & 0x07E0F81Fu;
    *q = (uint16_t)(m | (m >> 16));
}

void vmLine(AmSurf &s, float x0, float y0, float x1, float y1, float w, uint16_t c, uint8_t a) {
    if (!s.px || !(w > 0) || !isfinite(x0) || !isfinite(y0) || !isfinite(x1) || !isfinite(y1)) return;
    const float hw = w * 0.5f, pad = hw + 2.0f;
    const bool steep = fabsf(y1 - y0) > fabsf(x1 - x0);
    // u: büyük eksen, t: küçük eksen
    float u0 = steep ? y0 : x0, t0 = steep ? x0 : y0, u1 = steep ? y1 : x1, t1 = steep ? x1 : y1;
    if (u0 > u1) { float q = u0; u0 = u1; u1 = q; q = t0; t0 = t1; t1 = q; }
    const float maxU = (float)(steep ? s.h : s.w) - 1, maxT = (float)(steep ? s.w : s.h) - 1;
    if (!(u1 >= 0 && u0 <= maxU) || (t0 < -pad && t1 < -pad) || (t0 > maxT + pad && t1 > maxT + pad)) return;
    const float du = u1 - u0, g = du > 1e-4f ? (t1 - t0) / du : 0.0f;
    const float cosA = 1.0f / sqrtf(1.0f + g * g), span = (hw + 0.5f) / cosA;
    // Küçük eksende de kırp: uzun eğik çizgide boş sütunlar gezilmesin
    float ua = u0 < 0 ? 0 : u0, ub = u1 > maxU ? maxU : u1;
    if (fabsf(g) > 1e-3f) {
        float e0 = u0 + (-pad - span - t0) / g, e1 = u0 + (maxT + pad + span - t0) / g;
        if (e0 > e1) { float q = e0; e0 = e1; e1 = q; }
        if (e0 > ua) ua = e0;
        if (e1 < ub) ub = e1;
        if (ua > ub) return;
    }
    // İç döngü tam sayı (16.16 konum, 8 bit örtme): kartta ceilf/floorf pahalı
    const int i0 = (int)(ua + 0.5f), i1 = (int)(ub + 0.5f);
    int32_t tc = (int32_t)((t0 + ((float)i0 - u0) * g) * 65536.0f);
    const int32_t gF = (int32_t)(g * 65536.0f), spF = (int32_t)(span * 65536.0f), cosF = (int32_t)(cosA * 256.0f),
                  hwF = (int32_t)((hw + 0.5f) * 256.0f), cap = w < 1 ? (int32_t)(w * 256.0f) : 256;   // ince çizgi soluk olur
    for (int i = i0; i <= i1; i++, tc += gF) {
        const int j0 = (tc - spF + 0xFFFF) >> 16, j1 = (tc + spF) >> 16;
        for (int j = j0; j <= j1; j++) {
            int32_t d = j * 65536 - tc;
            if (d < 0) d = -d;
            int32_t cov = hwF - (((d >> 8) * cosF) >> 8);
            if (cov <= 0) continue;
            if (cov > cap) cov = cap;
            const int al = (cov * a) >> 8;
            if (steep) blendPx(s, j, i, c, al); else blendPx(s, i, j, c, al);
        }
    }
}

void vmCircle(AmSurf &s, float cx, float cy, float r, uint16_t c, uint8_t a) {
    if (!s.px || !(r > 1) || r > 1e6f) return;
    // Her sekizlide büyük eksen boyunca ilerle: yalnız tuvaldeki sütun/satırlar
    const float k = r * 0.70710678f;
    for (int ax = 0; ax < 2; ax++) {
        const float c1 = ax ? cy : cx, c2 = ax ? cx : cy;
        const int lim = ax ? s.h : s.w, lim2 = ax ? s.w : s.h;
        int i0 = (int)ceilf(c1 - k), i1 = (int)floorf(c1 + k);
        if (ax && (float)i0 == c1 - k) i0++;             // 45° noktası iki kez çizilmesin
        if (ax && (float)i1 == c1 + k) i1--;
        if (i0 < 0) i0 = 0;
        if (i1 > lim - 1) i1 = lim - 1;
        for (int i = i0; i <= i1; i++) {
            const float d = (float)i - c1, h = sqrtf(r * r - d * d);
            for (int sg = -1; sg <= 1; sg += 2) {
                const float t = c2 + sg * h;
                if (t < -1 || t > lim2) continue;
                const int j = (int)floorf(t);
                const float f = t - j;
                const int a0 = (int)((1 - f) * a), a1 = (int)(f * a);
                if (ax) { blendPx(s, j, i, c, a0); blendPx(s, j + 1, i, c, a1); }
                else    { blendPx(s, i, j, c, a0); blendPx(s, i, j + 1, c, a1); }
            }
        }
    }
}

void vmDisc(AmSurf &s, float cx, float cy, float r, uint16_t c) {
    if (!s.px || !(r > 0) || r > 200 || fabsf(cx) > 1e5f || fabsf(cy) > 1e5f) return;
    for (int y = (int)floorf(cy - r - 1); y <= (int)ceilf(cy + r + 1); y++)
        for (int x = (int)floorf(cx - r - 1); x <= (int)ceilf(cx + r + 1); x++) {
            const float dx = x - cx, dy = y - cy, v = r + 0.5f - sqrtf(dx * dx + dy * dy);
            if (v > 0) blendPx(s, x, y, c, v >= 1 ? 255 : (int)(v * 255));
        }
}

// ---------------------------------------------------------------------
//  Altlık
// ---------------------------------------------------------------------
static int stride(int w) { return (w + 7) / 8; }
uint32_t vmBitsSize(int w, int h) { return (uint32_t)stride(w) * (uint32_t)h; }

enum { VS_FILL_LAND = 0, VS_FILL_LAKE, VS_ROWS, VS_LAKE, VS_PROV, VS_COAST, VS_BORDER, VS_PRIMARY,
       VS_TRUNK, VS_CASING, VS_MOTOR, VS_END };

static uint16_t boxU(double v) { return v <= 0 ? 0 : v >= 65535.0 ? 65535 : (uint16_t)v; }

// Tuvalin gösterdiği enlem/boylam kutusu (derece): enlemMin, enlemMax, boylamMin, boylamMax
static void viewBox(const AmView &v, const AmProj &p, double b[4]) {
    b[0] = b[2] = 1e9;
    b[1] = b[3] = -1e9;
    for (int i = 0; i <= 16; i++)
        for (int e = 0; e < 4; e++) {
            const float fx = e == 0 ? 0 : e == 1 ? 1 : i / 16.0f, fy = e == 2 ? 0 : e == 3 ? 1 : i / 16.0f;
            double la, lo;
            vmUnprojectKm(p, (fx * v.w - v.cx) / v.pxPerKm, (v.cy - fy * v.h) / v.pxPerKm, la, lo);
            if (la < b[0]) b[0] = la;
            if (la > b[1]) b[1] = la;
            if (lo < b[2]) b[2] = lo;
            if (lo > b[3]) b[3] = lo;
        }
}

void vmBegin(VmDraw &d, const VmMap &m, const AmView &v, const AmProj &p, const VmStyle &st, uint8_t *bits) {
    memset(&d, 0, sizeof(d));
    d.m = &m;
    d.v = v;
    d.p = p;
    d.st = st;
    d.bits = bits;
    d.lod = v.pxPerKm >= 4.5f ? 1 : v.pxPerKm >= 0.95f ? 2 : 0;
    if (bits) memset(bits, 0, vmBitsSize(v.w, v.h));
    if (!m.d || !bits) { d.stage = VS_ROWS; return; }        // veri yok: düz zemin
    const double qa = p.lat0 / m.unit, qo = p.lon0 / m.unit;
    d.q0[0] = (int32_t)lround(qa);
    d.q0[1] = (int32_t)lround(qo);
    d.f0[0] = (float)(qa - d.q0[0]);
    d.f0[1] = (float)(qo - d.q0[1]);
    d.rad = (float)(m.unit * 0.017453292519943295);
    d.scale = AM_EARTH_R * v.pxPerKm;
    double b[4];
    viewBox(v, p, b);
    const double pa = 0.06 + (b[1] - b[0]) * 0.02, po = 0.06 + (b[3] - b[2]) * 0.02;
    const double la0 = m.latMin * m.unit, lo0 = m.lonMin * m.unit;
    d.cLon = (int32_t)((p.lon0 - lo0) * 100);
    d.box[0] = boxU((b[0] - pa - la0) * 100);
    d.box[1] = boxU((b[1] + pa - la0) * 100 + 1);
    d.box[2] = boxU((b[2] - po - lo0) * 100);
    d.box[3] = boxU((b[3] + po - lo0) * 100 + 1);
}

static bool visible(const VmDraw &d, const uint8_t *c) {
    return !(u16(c + 10) < d.box[0] || u16(c + 8) > d.box[1] || u16(c + 14) < d.box[2] || u16(c + 12) > d.box[3]);
}

// amProjectKm'in hızlı eşi: çift duyarlık ve trigonometri çağrısı yok (seri
// açılım; merkezden ~35 dereceye kadar). Bir çizimde on binlerce kez çağrılır.
void vmProjectFast(const VmDraw &d, int32_t la, int32_t lo, float &x, float &y) {
    const float a = ((float)(la - d.q0[0]) - d.f0[0]) * d.rad, l = ((float)(lo - d.q0[1]) - d.f0[1]) * d.rad;
    const float a2 = a * a, l2 = l * l;
    const float sa = a * (1 - a2 / 6 * (1 - a2 / 20 * (1 - a2 / 42)));
    const float ca1 = a2 / 2 * (1 - a2 / 12 * (1 - a2 / 30 * (1 - a2 / 56)));       // 1 - cos a
    const float sl = l * (1 - l2 / 6 * (1 - l2 / 20 * (1 - l2 / 42 * (1 - l2 / 72))));
    const float cl1 = l2 / 2 * (1 - l2 / 12 * (1 - l2 / 30 * (1 - l2 / 56)));
    const float cp = d.p.cos0 * (1 - ca1) - d.p.sin0 * sa;                          // cos(enlem)
    const float h = (ca1 + d.p.cos0 * cp * cl1) * 0.5f;                             // haversine
    const float c2 = 4 * h * (1 + h * (1 / 3.0f + h * (8 / 45.0f + h * (4 / 35.0f))));
    const float k = d.scale * (1 + c2 * (1 / 6.0f + c2 * (7 / 360.0f + c2 * (31 / 15120.0f))));
    x = d.v.cx + k * cp * sl;
    y = d.v.cy - k * (sa + d.p.sin0 * cp * cl1);
}

static void project(VmDraw &d, int32_t la, int32_t lo, float &x, float &y) {
    vmProjectFast(d, la, lo, x, y);
    d.points++;
}

// Kenarın geçtiği her satırda çevirme biti (x sütunundan itibaren içerisi/dışarısı değişir)
static int edgeFlip(VmDraw &d, float x0, float y0, float x1, float y1) {
    if (y0 == y1 || !isfinite(x0) || !isfinite(y0) || !isfinite(x1) || !isfinite(y1)) return 0;
    if (y0 > y1) { float t = y0; y0 = y1; y1 = t; t = x0; x0 = x1; x1 = t; }
    if (y1 <= 0 || y0 > d.v.h - 1) return 0;
    const int r0 = y0 <= 0 ? 0 : (int)ceilf(y0);
    int r1 = y1 >= d.v.h ? d.v.h - 1 : (int)ceilf(y1) - 1;      // yarı açık: [y0, y1)
    const float g = (x1 - x0) / (y1 - y0);
    const int st = stride(d.v.w);
    for (int r = r0; r <= r1; r++) {
        const float x = x0 + ((float)r - y0) * g;
        if (x > d.v.w - 1) continue;
        const int c = x <= 0 ? 0 : (int)ceilf(x);
        d.bits[r * st + (c >> 3)] ^= (uint8_t)(1u << (c & 7));
    }
    return r1 - r0 + 1;
}

static int fillChunk(VmDraw &d, const uint8_t *c) {
    // Görünümün sağında kalan parça hiçbir satırı çevirmez. Kuzeyde/güneyde kalan
    // parça, merkezden 25 boylam derecesi içindeyse satırlara değmez (paralellerin
    // eğriliği orada 3 derecelik payın altında); daha uzaktakinin kirişi alınır.
    const int lo0 = u16(c + 12), lo1 = u16(c + 14);
    if (lo0 > d.box[3]) return 1;
    if (lo0 > d.cLon - 2500 && lo1 < d.cLon + 2500 && (u16(c + 8) > d.box[1] + 300 || u16(c + 10) + 300 < d.box[0])) return 1;
    ChunkIter it;
    if (!chunkOpen(*d.m, c, it) || !chunkNext(it)) return 1;
    float x0, y0, x1, y1;
    int cost = 2;
    project(d, it.la, it.lo, x0, y0);
    if (!visible(d, c)) {                     // yalnız kiriş
        while (chunkNext(it)) {}
        project(d, it.la, it.lo, x1, y1);
        return cost + edgeFlip(d, x0, y0, x1, y1) / 16;
    }
    while (chunkNext(it)) {
        project(d, it.la, it.lo, x1, y1);
        cost += 1 + edgeFlip(d, x0, y0, x1, y1) / 16;
        x0 = x1;
        y0 = y1;
    }
    return cost;
}

static int strokeChunk(VmDraw &d, AmSurf &s, const uint8_t *c, float w, uint16_t col, uint8_t a, float on, float off) {
    ChunkIter it;
    if ((c[6] & 1) || !visible(d, c) || !chunkOpen(*d.m, c, it) || !chunkNext(it)) return 0;
    float x0, y0, x1, y1, ph = 0;
    int cost = 2;
    project(d, it.la, it.lo, x0, y0);
    while (chunkNext(it)) {
        project(d, it.la, it.lo, x1, y1);
        cost++;
        const float dx = x1 - x0, dy = y1 - y0, L2 = dx * dx + dy * dy;
        if (L2 < 1.0f && it.left) continue;            // alt piksel adımlar birleşir
        const bool out = (x0 < -4 && x1 < -4) || (y0 < -4 && y1 < -4) || (x0 > d.v.w + 4 && x1 > d.v.w + 4) ||
                         (y0 > d.v.h + 4 && y1 > d.v.h + 4);
        if (!out) {
            const float L = sqrtf(L2);
            cost += (int)((L > 1000 ? 1000 : L) * w) / 8;
            if (on <= 0 || L > 4000) vmLine(s, x0, y0, x1, y1, w, col, a);
            else
                for (float t = -ph; t < L; t += on + off) {
                    const float ta = t < 0 ? 0 : t, tb = t + on > L ? L : t + on;
                    if (tb > ta) vmLine(s, x0 + dx * ta / L, y0 + dy * ta / L, x0 + dx * tb / L, y0 + dy * tb / L, w, col, a);
                }
            if (on > 0) ph = fmodf(ph + L, on + off);
        }
        x0 = x1;
        y0 = y1;
    }
    return cost;
}

static int fillRow(VmDraw &d, AmSurf &s, int r) {
    uint16_t *q = s.px + (size_t)r * s.w;
    if (!d.bits) { for (int x = 0; x < s.w; x++) q[x] = d.st.sea; return 20; }
    const uint8_t *b = d.bits + (size_t)r * stride(d.v.w);
    bool in = false;
    for (int x = 0; x < s.w; x++) {
        if ((x & 7) == 0 && !b[x >> 3]) {              // 8 piksellik düz koşu
            const uint16_t c = in ? d.st.land : d.st.sea;
            const int e = x + 8 < s.w ? x + 8 : s.w;
            for (; x < e; x++) q[x] = c;
            x--;
            continue;
        }
        if (b[x >> 3] & (1u << (x & 7))) in = !in;
        q[x] = in ? d.st.land : d.st.sea;
    }
    return 20;
}

bool vmStep(VmDraw &d, AmSurf &s, int cost) {
    if (d.done) return true;
    if (!s.px || s.w != d.v.w || s.h != d.v.h) { d.done = true; return true; }
    const float k = d.v.pxPerKm;
    while (cost > 0) {
        int kind = -1;
        float w = 1, on = 0, off = 0;
        uint16_t col = 0;
        uint8_t a = 255;
        bool show = true, fill = false;
        switch (d.stage) {
        case VS_FILL_LAND: kind = VMK_LAND; fill = true; break;
        case VS_FILL_LAKE: kind = VMK_LAKE; fill = true; break;
        case VS_ROWS:
            if (d.row < d.v.h) { cost -= fillRow(d, s, d.row++); continue; }
            d.stage = d.m->d && d.bits ? VS_LAKE : VS_END;
            d.chunk = 0;
            continue;
        case VS_LAKE:    kind = VMK_LAKE;    col = d.st.lakeEdge; a = d.lod ? 255 : 130; break;
        case VS_PROV:    kind = VMK_PROV;    col = d.st.prov; a = 200; on = 2; off = 4; show = k >= 0.6f; break;
        case VS_COAST:   kind = VMK_LAND;    col = d.st.coast; w = 1.3f; break;
        case VS_BORDER:  kind = VMK_BORDER;  col = d.st.border; w = 1.4f; on = 7; off = 4; break;
        case VS_PRIMARY: kind = VMK_PRIMARY; col = d.st.primary; w = k >= 5 ? 1.8f : 1.1f; show = k >= 1.4f; break;
        case VS_TRUNK:   kind = VMK_TRUNK;   col = d.st.trunk; w = k >= 5 ? 2.4f : k >= 1.4f ? 1.6f : 1.0f; show = k >= 0.3f; break;
        case VS_CASING:  kind = VMK_MOTOR;   col = d.st.casing; w = k >= 3 ? 5.0f : 3.4f; show = k >= 0.7f; break;
        case VS_MOTOR:   kind = VMK_MOTOR;   col = d.st.motor; w = k >= 3 ? 2.8f : k >= 0.7f ? 1.7f : 1.2f; break;
        default: d.done = true; return true;
        }
        const uint32_t n = show ? d.m->chunkN[kind][d.lod] : 0;
        if (d.chunk >= n) { d.chunk = 0; d.stage++; continue; }
        const uint8_t *c = d.m->d + d.m->chunkOfs[kind][d.lod] + d.chunk * VM_CHUNK;
        d.chunk++;
        cost -= fill ? fillChunk(d, c) : 1 + strokeChunk(d, s, c, w, col, a, on, off);
    }
    return false;
}

// ---------------------------------------------------------------------
//  Metin
// ---------------------------------------------------------------------
static uint32_t utf8(const char *&p) {
    const uint8_t c = (uint8_t)*p;
    if (!c) return 0;
    p++;
    if (c < 0x80) return c;
    const int n = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : 0;
    if (!n) return '?';
    uint32_t v = c & (0x3F >> n);
    for (int i = 0; i < n; i++) {
        if (((uint8_t)*p & 0xC0) != 0x80) return '?';
        v = (v << 6) | ((uint8_t)*p++ & 0x3F);
    }
    return v;
}

int vmTextWidth(const VmFont &f, const char *t) {
    int w = 0;
    while (uint32_t cp = utf8(t)) {
        const char *q = t;
        VmGlyph g;
        if (f.fn(f.font, cp, utf8(q), g)) w += g.adv;
    }
    return w;
}

static void blit(AmSurf &s, const VmGlyph &g, int x, int y, uint16_t c) {
    if (!g.bmp) return;
    uint32_t i = 0;
    for (int yy = 0; yy < g.h; yy++)
        for (int xx = 0; xx < g.w; xx++, i++) {
            const int v = i & 1 ? g.bmp[i >> 1] & 15 : g.bmp[i >> 1] >> 4;
            if (v) blendPx(s, x + xx, y + yy, c, v * 17);
        }
}

void vmText(AmSurf &s, const VmFont &f, int x, int y, const char *t, uint16_t c, bool halo, uint16_t hc) {
    if (!s.px || !t) return;
    for (int pass = halo ? 0 : 1; pass < 2; pass++) {
        const char *p = t;
        int cx = x;
        while (uint32_t cp = utf8(p)) {
            const char *q = p;
            VmGlyph g;
            if (!f.fn(f.font, cp, utf8(q), g)) continue;
            const int gx = cx + g.x, gy = y + g.y;
            if (pass) blit(s, g, gx, gy, c);
            else
                for (int k = 0; k < 9; k++)
                    if (k != 4) blit(s, g, gx + k % 3 - 1, gy + k / 3 - 1, hc);
            cx += g.adv;
        }
    }
}

// ---------------------------------------------------------------------
//  Yerleştirme
// ---------------------------------------------------------------------
bool vmFree(const VmBoxes &o, const AmBox &b, int w, int h) {
    if (b.x < 1 || b.y < 1 || b.x + b.w > w - 1 || b.y + b.h > h - 1) return false;
    for (int i = 0; i < o.n; i++)
        if (amBoxOverlap(o.b[i], b)) return false;
    return true;
}

void vmAddBox(VmBoxes &o, int x, int y, int w, int h) {
    if (o.n >= VM_MAX_BOX) return;
    AmBox b = {(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h};
    o.b[o.n++] = b;
}

bool vmPlace(VmBoxes &o, int px, int py, int r, int w, int h, int cw, int ch, AmBox &out) {
    const int cand[4][2] = {{px + r, py - h / 2}, {px - r - w, py - h / 2}, {px - w / 2, py - r - h}, {px - w / 2, py + r}};
    for (int i = 0; i < 4; i++) {
        AmBox b = {(int16_t)cand[i][0], (int16_t)cand[i][1], (int16_t)w, (int16_t)h};
        if (!vmFree(o, b, cw, ch)) continue;
        out = b;
        vmAddBox(o, b.x, b.y, b.w, b.h);
        return true;
    }
    return false;
}

float vmTierMin(uint8_t t) {
    static const float M[6] = {0, 0, 0.3f, 0.9f, 2.0f, 7.0f};
    return t < 6 ? M[t] : 1e9f;
}

void vmPlacesBegin(VmPlaceCur &c, const VmMap &m, const AmView &v, const AmProj &p) {
    memset(&c, 0, sizeof(c));
    if (!m.d) return;
    double b[4];
    viewBox(v, p, b);
    for (int i = 0; i < 4; i++) c.box[i] = (int32_t)lround(b[i] / m.unit) + (i & 1 ? 100 : -100);
    c.ofs = m.placeOfs;
    c.i = 0;
    c.drawn = 0;
}

bool vmPlacesStep(VmPlaceCur &c, const VmMap &m, AmSurf &s, const AmView &v, const AmProj &p, const VmFont &big,
                  const VmFont &small, VmBoxes &occ, uint16_t colBig, uint16_t colSmall, uint16_t halo,
                  int maxDraw, int maxScan) {
    if (!m.d) return true;
    while (c.i < m.placeN && c.drawn < VM_MAX_PLACES && occ.n < VM_MAX_BOX) {
        if (maxDraw <= 0 || maxScan-- <= 0) return false;
        if (c.ofs > m.len || m.len - c.ofs < 10) return true;
        const uint8_t *r = m.d + c.ofs;
        const uint8_t tier = r[8], n = r[9];
        if (m.len - c.ofs - 10 < n) return true;
        c.ofs += 10u + n;
        c.i++;
        if (v.pxPerKm < vmTierMin(tier)) return true;      // kademe sıralı: sonrakiler de görünmez
        const int32_t qa = i32(r), qo = i32(r + 4);
        if (qa < c.box[0] || qa > c.box[1] || qo < c.box[2] || qo > c.box[3]) continue;     // çoğu burada elenir
        const double la = qa * m.unit, lo = qo * m.unit;
        float kx, ky;
        amProjectKm(p, la, lo, kx, ky);
        int32_t px, py;
        amKmToPx(v, kx, ky, px, py);
        if (!amInCanvas(v, px, py)) continue;
        char t[64];
        const int L = n < 63 ? n : 63;
        memcpy(t, r + 10, L);
        t[L] = 0;
        const VmFont &f = tier <= 2 ? big : small;
        AmBox dot = {(int16_t)(px - 2), (int16_t)(py - 2), 5, 5}, b;
        if (!vmFree(occ, dot, v.w, v.h)) continue;
        if (!vmPlace(occ, px, py, 5, vmTextWidth(f, t) + 2, f.lineH, v.w, v.h, b)) continue;
        vmAddBox(occ, dot.x, dot.y, 5, 5);
        const uint16_t col = tier <= 2 ? colBig : colSmall;
        vmDisc(s, (float)px, (float)py, tier <= 2 ? 1.8f : 1.3f, col);
        vmText(s, f, b.x + 1, b.y, t, col, true, halo);
        c.drawn++;
        maxDraw--;
    }
    return true;
}
