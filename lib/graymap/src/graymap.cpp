// graymap.cpp — bkz. graymap.h
#include "graymap.h"
#include <math.h>
#include <string.h>

static const double D2R = 3.14159265358979323846 / 180.0;
static const double R2D = 180.0 / 3.14159265358979323846;

bool gmDecodeRow(int y, uint8_t *bits) {
    memset(bits, 0, GM_W / 8);
    if (y < 0 || y >= GM_H) return false;
    uint16_t p = gmMaskRowOfs[y], end = gmMaskRowOfs[y + 1];
    int x = 0, color = 0;
    while (p < end && x < GM_W) {
        int n = gmMaskRle[p++];
        if (x + n > GM_W) return false;          // bozuk satır
        if (color)
            for (int i = 0; i < n; i++, x++) bits[x >> 3] |= (uint8_t)(1u << (x & 7));
        else
            x += n;
        color ^= 1;
    }
    return x == GM_W;
}

int gmLatToY(double lat) {
    double f = (GM_LAT_TOP - lat) * GM_H / GM_LAT_SPAN;
    if (f < 0 || f >= GM_H) return -1;
    return (int)f;
}

int gmLonToX(double lon) {
    while (lon < -180) lon += 360;
    while (lon >= 180) lon -= 360;
    int x = (int)((lon + 180.0) * GM_W / 360.0);
    return x < 0 ? 0 : (x >= GM_W ? GM_W - 1 : x);
}

double gmYToLat(int y) { return GM_LAT_TOP - (y + 0.5) * GM_LAT_SPAN / GM_H; }
double gmXToLon(int x) { return -180.0 + (x + 0.5) * 360.0 / GM_W; }

bool gmIsLand(double lat, double lon) {
    int y = gmLatToY(lat);
    if (y < 0) return false;
    uint8_t bits[GM_W / 8];
    gmDecodeRow(y, bits);
    return gmBit(bits, gmLonToX(lon));
}

void gmSunAt(time_t utc, GmSun &s) {
    double jd = (double)utc / 86400.0 + 2440587.5;
    double T = (jd - 2451545.0) / 36525.0;
    double L0 = fmod(280.46646 + T * (36000.76983 + T * 0.0003032), 360.0);
    if (L0 < 0) L0 += 360.0;
    double M = 357.52911 + T * (35999.05029 - 0.0001537 * T);
    double e = 0.016708634 - T * (0.000042037 + 0.0000001267 * T);
    double Mr = M * D2R;
    double C = sin(Mr) * (1.914602 - T * (0.004817 + 0.000014 * T)) + sin(2 * Mr) * (0.019993 - 0.000101 * T) +
               sin(3 * Mr) * 0.000289;
    double omega = 125.04 - 1934.136 * T;
    double lambda = L0 + C - 0.00569 - 0.00478 * sin(omega * D2R);
    double eps0 = 23.0 + (26.0 + (21.448 - T * (46.815 + T * (0.00059 - T * 0.001813))) / 60.0) / 60.0;
    double eps = eps0 + 0.00256 * cos(omega * D2R);
    s.decDeg = asin(sin(eps * D2R) * sin(lambda * D2R)) * R2D;
    double y = tan(eps * D2R / 2.0);
    y *= y;
    double L0r = L0 * D2R;
    s.eotMin = 4.0 * R2D * (y * sin(2 * L0r) - 2 * e * sin(Mr) + 4 * e * y * sin(Mr) * cos(2 * L0r) -
                            0.5 * y * y * sin(4 * L0r) - 1.25 * e * e * sin(2 * Mr));
    long sod = (long)(utc % 86400);
    if (sod < 0) sod += 86400;
    double lon = -15.0 * (sod / 3600.0 - 12.0 + s.eotMin / 60.0);
    while (lon < -180) lon += 360;
    while (lon >= 180) lon -= 360;
    s.subLonDeg = lon;
}

double gmSinElev(const GmSun &s, double lat, double lon) {
    double d = s.decDeg * D2R, p = lat * D2R;
    return sin(p) * sin(d) + cos(p) * cos(d) * cos((lon - s.subLonDeg) * D2R);
}

// ---- Renk ----
// Gündüz/gece kara-deniz renkleri; gray line bandında (0° .. -6°) gündüzden
// geceye geçerken kehribar bir ton eklenir.
#define C_DAY_SEA    0x1E5A8Cu
#define C_DAY_LAND   0x5E8C3Au
#define C_DAY_COAST  0x9CC27Au
#define C_NGT_SEA    0x0A1626u
#define C_NGT_LAND   0x1F2C1Du
#define C_NGT_COAST  0x46604Au
#define C_AMBER      0xE0A030u
static const double SIN_M6 = -0.10452846326765347;   // sin(-6°)

static uint32_t mix888(uint32_t a, uint32_t b, double t) {   // t=0 -> a, t=1 -> b
    if (t <= 0) return a;
    if (t >= 1) return b;
    uint32_t r = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        double ca = (a >> sh) & 0xFF, cb = (b >> sh) & 0xFF;
        r |= (uint32_t)(ca + (cb - ca) * t + 0.5) << sh;
    }
    return r;
}

uint32_t gmColor888(bool land, bool coast, double sinEl) {
    uint32_t day = land ? (coast ? C_DAY_COAST : C_DAY_LAND) : C_DAY_SEA;
    uint32_t ngt = land ? (coast ? C_NGT_COAST : C_NGT_LAND) : C_NGT_SEA;
    if (sinEl >= 0) return day;
    if (sinEl <= SIN_M6) return ngt;
    double t = sinEl / SIN_M6;                       // 0 (ufuk) .. 1 (-6°)
    uint32_t base = mix888(day, ngt, t);
    return mix888(base, C_AMBER, 0.45 * sin(3.14159265358979 * t));
}

void gmPrepare(GmCtx &c, time_t utc) {
    gmSunAt(utc, c.sun);
    c.sd = (float)sin(c.sun.decDeg * D2R);
    c.cd = (float)cos(c.sun.decDeg * D2R);
    for (int x = 0; x < GM_W; x++) c.cosH[x] = (float)cos((gmXToLon(x) - c.sun.subLonDeg) * D2R);
}

void gmRenderRows(const GmCtx &c, int y0, int y1, uint16_t *out) {
    if (y0 < 0) y0 = 0;
    if (y1 > GM_H) y1 = GM_H;
    uint8_t up[GM_W / 8], cur[GM_W / 8], dn[GM_W / 8];
    // 16 renk düzeyi + gündüz/gece uçları önbelleği yerine doğrudan hesap:
    // gray line bandı dar (~%7 piksel), diğer pikseller sabit renk.
    const uint16_t dS = gmTo565(C_DAY_SEA), dL = gmTo565(C_DAY_LAND), dC = gmTo565(C_DAY_COAST);
    const uint16_t nS = gmTo565(C_NGT_SEA), nL = gmTo565(C_NGT_LAND), nC = gmTo565(C_NGT_COAST);
    const float sm6 = (float)SIN_M6;
    for (int y = y0; y < y1; y++) {
        gmDecodeRow(y - 1, up);          // harita dışı satır: deniz
        gmDecodeRow(y, cur);
        gmDecodeRow(y + 1, dn);
        double lat = gmYToLat(y) * D2R;
        float a = (float)sin(lat) * c.sd, b = (float)cos(lat) * c.cd;
        uint16_t *row = out + (size_t)(y - y0) * GM_W;
        for (int x = 0; x < GM_W; x++) {
            bool land = gmBit(cur, x), coast = false;
            if (land) {
                int xl = x ? x - 1 : GM_W - 1, xr = x + 1 < GM_W ? x + 1 : 0;
                coast = !gmBit(cur, xl) || !gmBit(cur, xr) || (y > 0 && !gmBit(up, x)) ||
                        (y + 1 < GM_H && !gmBit(dn, x));
            }
            float s = a + b * c.cosH[x];
            if (s >= 0)        row[x] = land ? (coast ? dC : dL) : dS;
            else if (s <= sm6) row[x] = land ? (coast ? nC : nL) : nS;
            else               row[x] = gmTo565(gmColor888(land, coast, s));
        }
    }
}

bool gmDue(uint32_t nowMs, uint32_t lastMs, bool everDrawn, uint8_t intervalMin) {
    if (!everDrawn) return true;
    return (uint32_t)(nowMs - lastMs) >= (uint32_t)gmClampMin(intervalMin) * 60000UL;
}

uint8_t gmClampMin(int m) {
    if (m < GM_MIN_MIN) return GM_MIN_MIN;
    if (m > GM_MAX_MIN) return GM_MAX_MIN;
    return (uint8_t)m;
}
