// aprsmap.cpp — APRS haritası saf hesapları (bkz. aprsmap.h)
#include "aprsmap.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

static const double KM_PER_DEG = 6371.0 * 3.14159265358979323846 / 180.0;   // 111.195
static const float  DEG2RAD_F = 0.017453292519943295f;

// ---------------------------------------------------------------------
//  Kıyı verisi
// ---------------------------------------------------------------------
bool amCoastLineBegin(const AmCoastSet &cs, int line, AmCoastIter &it) {
    it.cs = &cs;
    it.p = it.end = 0;
    it.qLat = it.qLon = 0;
    it.first = true;
    if (line < 0 || line >= (int)cs.nLines || !cs.lineOfs || !cs.stream) return false;
    uint32_t a = cs.lineOfs[line], b = cs.lineOfs[line + 1];
    if (a > b || b > cs.streamLen) return false;
    it.p = a;
    it.end = b;
    return true;
}

static int16_t rdI16(const uint8_t *p) { return (int16_t)(uint16_t)(p[0] | (p[1] << 8)); }

bool amCoastNext(AmCoastIter &it, int32_t &qLat, int32_t &qLon) {
    if (!it.cs || it.p >= it.end) return false;
    const uint8_t *s = it.cs->stream;
    if (it.first) {
        if (it.end - it.p < 4) { it.p = it.end; return false; }
        it.qLat = rdI16(s + it.p);
        it.qLon = rdI16(s + it.p + 2);
        it.p += 4;
        it.first = false;
    } else {
        int8_t d0 = (int8_t)s[it.p];
        if (d0 == -128) {
            if (it.end - it.p < 5) { it.p = it.end; return false; }
            it.qLat = rdI16(s + it.p + 1);
            it.qLon = rdI16(s + it.p + 3);
            it.p += 5;
        } else {
            if (it.end - it.p < 2) { it.p = it.end; return false; }
            it.qLat += d0;
            it.qLon += (int8_t)s[it.p + 1];
            it.p += 2;
        }
    }
    qLat = it.qLat;
    qLon = it.qLon;
    return true;
}

double amCoastLat(const AmCoastSet &cs, int32_t q) { return (double)(q + cs.q0Lat) * cs.unitE5 * 1e-5; }
double amCoastLon(const AmCoastSet &cs, int32_t q) { return (double)(q + cs.q0Lon) * cs.unitE5 * 1e-5; }

// Dairenin enlem/boylam kutusu (derece)
static void circleBoxDeg(double lat0, double lon0, float radiusKm, double b[4]) {
    double dlat = radiusKm / KM_PER_DEG;
    b[0] = lat0 - dlat;
    b[1] = lat0 + dlat;
    double edge = fabs(b[0]) > fabs(b[1]) ? fabs(b[0]) : fabs(b[1]);
    double c = edge >= 89.0 ? 0.0 : cos(edge * 3.14159265358979323846 / 180.0);
    double dlon = c < 0.01 ? 180.0 : radiusKm / (KM_PER_DEG * c);
    if (dlon > 180.0) dlon = 180.0;
    b[2] = lon0 - dlon;
    b[3] = lon0 + dlon;
}

AmCover amCoverage(const AmCoastSet &cs, double lat0, double lon0, float radiusKm) {
    if (cs.nLines == 0 || cs.unitE5 <= 0) return AM_COVER_NONE;
    const double la0 = cs.latMinE5 * 1e-5, la1 = cs.latMaxE5 * 1e-5;
    const double lo0 = cs.lonMinE5 * 1e-5, lo1 = cs.lonMaxE5 * 1e-5;
    if (!(lat0 >= la0 && lat0 <= la1 && lon0 >= lo0 && lon0 <= lo1)) return AM_COVER_NONE;
    double b[4];
    circleBoxDeg(lat0, lon0, radiusKm, b);
    if (b[0] >= la0 && b[1] <= la1 && b[2] >= lo0 && b[3] <= lo1) return AM_COVER_FULL;
    return AM_COVER_PARTIAL;
}

void amCullBox(const AmCoastSet &cs, double lat0, double lon0, float radiusKm, int32_t out[4]) {
    double b[4];
    circleBoxDeg(lat0, lon0, radiusKm, b);
    const double u = cs.unitE5 > 0 ? cs.unitE5 * 1e-5 : 1.0;
    out[0] = (int32_t)floor(b[0] / u) - cs.q0Lat - 1;
    out[1] = (int32_t)ceil(b[1] / u) - cs.q0Lat + 1;
    out[2] = (int32_t)floor(b[2] / u) - cs.q0Lon - 1;
    out[3] = (int32_t)ceil(b[3] / u) - cs.q0Lon + 1;
}

bool amBoxHit(const int16_t lb[4], const int32_t c[4]) {
    return !(lb[1] < c[0] || lb[0] > c[1] || lb[3] < c[2] || lb[2] > c[3]);
}

// ---------------------------------------------------------------------
//  İzdüşüm (azimuthal equidistant, küre)
// ---------------------------------------------------------------------
void amProjInit(AmProj &p, double lat0, double lon0) {
    p.lat0 = lat0;
    p.lon0 = lon0;
    p.sin0 = sinf((float)lat0 * DEG2RAD_F);
    p.cos0 = cosf((float)lat0 * DEG2RAD_F);
}

void amProjectKm(const AmProj &p, double lat, double lon, float &xKm, float &yKm) {
    double dl = lon - p.lon0;
    while (dl > 180.0) dl -= 360.0;
    while (dl < -180.0) dl += 360.0;
    const float dphi = (float)(lat - p.lat0) * DEG2RAD_F;
    const float dlam = (float)dl * DEG2RAD_F;
    const float cphi = cosf((float)lat * DEG2RAD_F);
    const float s1 = sinf(dphi * 0.5f), s2 = sinf(dlam * 0.5f);
    float h = s1 * s1 + p.cos0 * cphi * s2 * s2;
    if (h < 0) h = 0;
    if (h > 1) h = 1;
    const float c = 2.0f * asinf(sqrtf(h));          // merkez açısı (rad)
    float k = 1.0f;
    if (c > 1e-6f) {
        float sc = sinf(c);
        if (sc < 1e-6f) sc = 1e-6f;                  // antipod yakını: sonlu kalsın
        k = c / sc;
    }
    xKm = AM_EARTH_R * k * cphi * sinf(dlam);
    yKm = AM_EARTH_R * k * (sinf(dphi) + p.sin0 * cphi * 2.0f * s2 * s2);
}

// ---------------------------------------------------------------------
//  Görünüm
// ---------------------------------------------------------------------
void amViewInit(AmView &v, int w, int h, int margin, float radiusKm) {
    v.w = w > 1 ? w : 1;
    v.h = h > 1 ? h : 1;
    v.cx = v.w / 2;
    v.cy = v.h / 2;
    int m = (v.w < v.h ? v.w : v.h) / 2 - margin;
    v.ringPx = m > 1 ? m : 1;
    v.radiusKm = radiusKm >= 1.0f ? radiusKm : 1.0f;
    v.pxPerKm = v.ringPx / v.radiusKm;
}

static int32_t clampPx(float f) {
    if (f > 1e6f) return 1000000;
    if (f < -1e6f) return -1000000;
    return (int32_t)lroundf(f);
}

void amKmToPx(const AmView &v, float xKm, float yKm, int32_t &px, int32_t &py) {
    px = clampPx(v.cx + xKm * v.pxPerKm);
    py = clampPx(v.cy - yKm * v.pxPerKm);
}

bool amInCanvas(const AmView &v, int32_t px, int32_t py) { return px >= 0 && py >= 0 && px < v.w && py < v.h; }

// ---------------------------------------------------------------------
//  Halkalar
// ---------------------------------------------------------------------
float amNiceFloor(float v) {
    if (!(v > 0)) return 0;
    float base = 1.0f;
    while (base * 10.0f <= v) base *= 10.0f;
    while (base > v) base /= 10.0f;
    static const float M[4] = {5.0f, 2.5f, 2.0f, 1.0f};
    for (int i = 0; i < 4; i++)
        if (M[i] * base <= v * 1.0001f) return M[i] * base;
    return base;
}

int amRings(float radiusKm, float *out, int max) {
    if (max <= 0) return 0;
    if (!(radiusKm > 0)) radiusKm = 1.0f;
    float cand[2] = {amNiceFloor(radiusKm / 4.0f), amNiceFloor(radiusKm / 2.0f)};
    int n = 0;
    for (int i = 0; i < 2 && n < max - 1; i++) {
        float r = cand[i];
        if (r <= 0 || r >= radiusKm * 0.9f) continue;
        if (n && fabsf(out[n - 1] - r) < 1e-3f) continue;
        out[n++] = r;
    }
    out[n++] = radiusKm;
    return n;
}

void amFmtKm(float km, char *out, size_t n) {
    if (!out || !n) return;
    if (fabsf(km - roundf(km)) < 0.05f) snprintf(out, n, "%d km", (int)lroundf(km));
    else snprintf(out, n, "%.1f km", (double)km);
}

int amAlarmRingPx(const AmView &v, float alKm) {
    if (!(alKm > 0) || alKm > v.radiusKm * 1.001f) return -1;
    int r = (int)lroundf(alKm * v.pxPerKm);
    return r < 1 ? 1 : r;
}

// ---------------------------------------------------------------------
//  Yüzey
// ---------------------------------------------------------------------
uint16_t amBlend565(uint16_t fg, uint16_t bg, uint8_t a) {
    if (a == 255) return fg;
    if (a == 0) return bg;
    int r = ((fg >> 11) * a + (bg >> 11) * (255 - a) + 127) / 255;
    int g = (((fg >> 5) & 63) * a + ((bg >> 5) & 63) * (255 - a) + 127) / 255;
    int b = ((fg & 31) * a + (bg & 31) * (255 - a) + 127) / 255;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline void fillSpan(uint16_t *row, int x0, int x1, uint16_t c) {
    for (int x = x0; x <= x1; x++) row[x] = c;
}

void amFillRows(AmSurf &s, int y0, int y1, uint16_t inside, uint16_t outside) {
    if (!s.px) return;
    if (y0 < 0) y0 = 0;
    if (y1 > s.h) y1 = s.h;
    for (int y = y0; y < y1; y++) {
        uint16_t *row = s.px + (size_t)y * s.w;
        int dy = y - s.ccy;
        if (s.cr <= 0 || dy > s.cr || dy < -s.cr) { fillSpan(row, 0, s.w - 1, outside); continue; }
        int hw = (int)sqrtf((float)s.cr * s.cr - (float)dy * dy);
        int a = s.ccx - hw, b = s.ccx + hw;
        if (a > s.w - 1 || b < 0) { fillSpan(row, 0, s.w - 1, outside); continue; }
        if (a < 0) a = 0;
        if (b > s.w - 1) b = s.w - 1;
        if (a > 0) fillSpan(row, 0, a - 1, outside);
        fillSpan(row, a, b, inside);
        if (b < s.w - 1) fillSpan(row, b + 1, s.w - 1, outside);
    }
}

void amPlot(AmSurf &s, int x, int y, uint16_t c) {
    if (!s.px || x < 0 || y < 0 || x >= s.w || y >= s.h) return;
    s.px[(size_t)y * s.w + x] = c;
}

void amFillRect(AmSurf &s, int x, int y, int w, int h, uint16_t c) {
    if (!s.px) return;
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > s.w ? s.w : x + w, y1 = y + h > s.h ? s.h : y + h;
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *row = s.px + (size_t)yy * s.w;
        for (int xx = x0; xx < x1; xx++) row[xx] = c;
    }
}

enum { CS_L = 1, CS_R = 2, CS_T = 4, CS_B = 8 };
static int outCode(double x, double y, double xmax, double ymax) {
    int c = 0;
    if (x < 0) c |= CS_L; else if (x > xmax) c |= CS_R;
    if (y < 0) c |= CS_T; else if (y > ymax) c |= CS_B;
    return c;
}

bool amClipRect(int32_t &ix0, int32_t &iy0, int32_t &ix1, int32_t &iy1, int w, int h) {
    if (w <= 0 || h <= 0) return false;
    double x0 = ix0, y0 = iy0, x1 = ix1, y1 = iy1;
    const double xmax = w - 1, ymax = h - 1;
    int c0 = outCode(x0, y0, xmax, ymax), c1 = outCode(x1, y1, xmax, ymax);
    for (int iter = 0; iter < 8; iter++) {
        if (!(c0 | c1)) {
            ix0 = (int32_t)lround(x0); iy0 = (int32_t)lround(y0);
            ix1 = (int32_t)lround(x1); iy1 = (int32_t)lround(y1);
            return true;
        }
        if (c0 & c1) return false;
        int co = c0 ? c0 : c1;
        double x = 0, y = 0;
        if (co & CS_B)      { x = x0 + (x1 - x0) * (ymax - y0) / (y1 - y0); y = ymax; }
        else if (co & CS_T) { x = x0 + (x1 - x0) * (0 - y0) / (y1 - y0);    y = 0; }
        else if (co & CS_R) { y = y0 + (y1 - y0) * (xmax - x0) / (x1 - x0); x = xmax; }
        else                { y = y0 + (y1 - y0) * (0 - x0) / (x1 - x0);    x = 0; }
        if (co == c0) { x0 = x; y0 = y; c0 = outCode(x0, y0, xmax, ymax); }
        else          { x1 = x; y1 = y; c1 = outCode(x1, y1, xmax, ymax); }
    }
    return false;
}

void amLine(AmSurf &s, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c, bool circleMask) {
    if (!s.px || !amClipRect(x0, y0, x1, y1, s.w, s.h)) return;
    const int32_t r2 = (int32_t)s.cr * s.cr;
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int32_t dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;   // dy <= 0
    int32_t err = dx + dy;
    int32_t guard = (int32_t)s.w + s.h + 4;
    for (;;) {
        bool ok = true;
        if (circleMask) {
            int32_t ex = x0 - s.ccx, ey = y0 - s.ccy;
            ok = s.cr > 0 && ex * ex + ey * ey <= r2;
        }
        if (ok && x0 >= 0 && y0 >= 0 && x0 < s.w && y0 < s.h) s.px[(size_t)y0 * s.w + x0] = c;
        if ((x0 == x1 && y0 == y1) || --guard < 0) break;
        int32_t e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void amCircle(AmSurf &s, int cx, int cy, int r, uint16_t c) {
    if (r <= 0) { amPlot(s, cx, cy, c); return; }
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        amPlot(s, cx + x, cy + y, c); amPlot(s, cx - x, cy + y, c);
        amPlot(s, cx + x, cy - y, c); amPlot(s, cx - x, cy - y, c);
        amPlot(s, cx + y, cy + x, c); amPlot(s, cx - y, cy + x, c);
        amPlot(s, cx + y, cy - x, c); amPlot(s, cx - y, cy - x, c);
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x) + 1; }
    }
}

void amDisc(AmSurf &s, int cx, int cy, int r, uint16_t c) {
    if (r < 0) return;
    for (int dy = -r; dy <= r; dy++) {
        int hw = (int)sqrtf((float)(r * r - dy * dy) + 0.25f);
        amFillRect(s, cx - hw, cy + dy, 2 * hw + 1, 1, c);
    }
}

// ---------------------------------------------------------------------
//  Kıyı çizimi (dilimli)
// ---------------------------------------------------------------------
void amCoastCursorInit(AmCoastCursor &c) {
    memset(&c, 0, sizeof(c));
}

bool amDrawCoastStep(AmCoastCursor &c, AmSurf &s, const AmView &v, const AmProj &p,
                     const AmCoastSet &cs, const int32_t cull[4], uint16_t color, int maxPts) {
    if (c.done) return true;
    int pts = 0;
    while (pts < maxPts) {
        if (!c.inLine) {
            if (c.line >= (int)cs.nLines) { c.done = true; return true; }
            if (!cs.lineBox || !amBoxHit(&cs.lineBox[c.line * 4], cull) || !amCoastLineBegin(cs, c.line, c.it)) {
                c.line++;
                continue;
            }
            c.inLine = true;
            c.haveLast = false;
        }
        int32_t ql, qn;
        if (!amCoastNext(c.it, ql, qn)) { c.inLine = false; c.line++; continue; }
        pts++;
        c.points++;
        float x, y;
        amProjectKm(p, amCoastLat(cs, ql), amCoastLon(cs, qn), x, y);
        int32_t px, py;
        amKmToPx(v, x, y, px, py);
        if (c.haveLast) amLine(s, c.lx, c.ly, px, py, color, true);
        c.lx = px;
        c.ly = py;
        c.haveLast = true;
    }
    return false;
}

// ---------------------------------------------------------------------
//  İstasyonlar
// ---------------------------------------------------------------------
uint8_t amAgeFade(int64_t ageSec, uint32_t maxAgeSec) {
    if (!maxAgeSec || ageSec <= 0) return 255;
    double f = (double)ageSec / maxAgeSec;
    if (f <= 0.25) return 255;
    if (f >= 1.0) return AM_FADE_MIN;
    return (uint8_t)lround(255.0 - (255.0 - AM_FADE_MIN) * (f - 0.25) / 0.75);
}

void amArrow(int x, int y, int courseDeg, int len, int out[6]) {
    const float a = (float)(courseDeg % 360) * DEG2RAD_F;
    const float tx = x + sinf(a) * len, ty = y - cosf(a) * len;
    out[0] = (int)lroundf(tx);
    out[1] = (int)lroundf(ty);
    const float wl = len >= 10 ? 5.0f : len * 0.5f;
    const float b1 = a + 3.14159265f - 0.5236f, b2 = a + 3.14159265f + 0.5236f;   // ±30°
    out[2] = (int)lroundf(tx + sinf(b1) * wl);
    out[3] = (int)lroundf(ty - cosf(b1) * wl);
    out[4] = (int)lroundf(tx + sinf(b2) * wl);
    out[5] = (int)lroundf(ty - cosf(b2) * wl);
}

bool amHasArrow(int courseDeg, int speedKmh, bool moving) {
    return courseDeg >= 1 && courseDeg <= 360 && (moving || speedKmh > 0);
}

// ---------------------------------------------------------------------
//  Etiketler
// ---------------------------------------------------------------------
bool amBoxOverlap(const AmBox &a, const AmBox &b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

int amPlaceLabels(const int16_t *ax, const int16_t *ay, const int16_t *lw, const int16_t *lh, int n,
                  int W, int H, int dotR, AmBox *out, bool *placed) {
    int cnt = 0;
    const int g = dotR + 2;
    for (int i = 0; i < n; i++) {
        placed[i] = false;
        out[i] = AmBox{0, 0, 0, 0};
        const int w = lw[i], h = lh[i], x = ax[i], y = ay[i];
        if (w <= 0 || h <= 0) continue;
        const int cxs[8] = {x + g, x - g - w, x - w / 2, x - w / 2, x + g, x + g, x - g - w, x - g - w};
        const int cys[8] = {y - h / 2, y - h / 2, y - g - h, y + g, y - g - h + 2, y + g - 2, y - g - h + 2, y + g - 2};
        for (int k = 0; k < 8 && !placed[i]; k++) {
            AmBox b{(int16_t)cxs[k], (int16_t)cys[k], (int16_t)w, (int16_t)h};
            if (b.x < 0 || b.y < 0 || b.x + b.w > W || b.y + b.h > H) continue;
            bool hit = false;
            for (int j = 0; j < n && !hit; j++) {
                if (j < i && placed[j] && amBoxOverlap(b, out[j])) hit = true;
                if (j != i) {
                    AmBox d{(int16_t)(ax[j] - dotR - 1), (int16_t)(ay[j] - dotR - 1), (int16_t)(2 * dotR + 3), (int16_t)(2 * dotR + 3)};
                    if (amBoxOverlap(b, d)) hit = true;
                }
            }
            if (!hit) { out[i] = b; placed[i] = true; cnt++; }
        }
    }
    return cnt;
}

// ---------------------------------------------------------------------
//  Yeniden çizim zamanı
// ---------------------------------------------------------------------
bool amRedrawDue(uint32_t nowMs, uint32_t lastMs, bool everDrawn, bool dataChanged, bool forced) {
    if (!everDrawn) return true;
    uint32_t el = nowMs - lastMs;          // taşmaya dayanıklı
    if (forced) return el >= AM_REDRAW_FORCE_MS;
    if (dataChanged && el >= AM_REDRAW_DATA_MS) return true;
    return el >= AM_REDRAW_AGE_MS;
}

// ---------------------------------------------------------------------
//  Yakınlaştırma / kaydırma (madde 34)
// ---------------------------------------------------------------------
void amZoomReset(AmZoom &v) { v.z = 1.0f; v.ox = 0.0f; v.oy = 0.0f; }

static bool finiteF(float f) { return f == f && f < 3.0e38f && f > -3.0e38f; }

void amZoomClamp(AmZoom &v, float R) {
    if (!finiteF(v.z)) v.z = AMZ_MIN;
    if (!finiteF(v.ox)) v.ox = 0.0f;
    if (!finiteF(v.oy)) v.oy = 0.0f;
    if (v.z < AMZ_MIN) v.z = AMZ_MIN;
    if (v.z > AMZ_MAX) v.z = AMZ_MAX;
    if (!(R > 0)) R = 0;
    float lim = R * (1.0f - 1.0f / v.z);
    float d = sqrtf(v.ox * v.ox + v.oy * v.oy);
    if (d > lim) {
        float k = lim > 0 ? lim / d : 0.0f;
        v.ox *= k;
        v.oy *= k;
    }
}

void amZoomAt(AmZoom &v, float f, float px, float py, float cx, float cy, float s0, float R) {
    if (!(s0 > 0) || !finiteF(f) || !(f > 0)) return;
    float s = s0 * v.z;
    float x = v.ox + (px - cx) / s, y = v.oy - (py - cy) / s;
    float z = v.z * f;
    if (z < AMZ_MIN) z = AMZ_MIN;
    if (z > AMZ_MAX) z = AMZ_MAX;
    float s2 = s0 * z;
    v.z = z;
    v.ox = x - (px - cx) / s2;
    v.oy = y + (py - cy) / s2;
    amZoomClamp(v, R);
}

void amZoomPanBy(AmZoom &v, float dx, float dy, float s0, float R) {
    if (!(s0 > 0)) return;
    float s = s0 * v.z;
    v.ox -= dx / s;
    v.oy += dy / s;
    amZoomClamp(v, R);
}

void amViewApplyZoom(AmView &v, const AmZoom &z) {
    float s = v.pxPerKm * z.z;
    v.cx = (int)lroundf((float)v.cx - z.ox * s);
    v.cy = (int)lroundf((float)v.cy + z.oy * s);
    v.ringPx = (int)lroundf((float)v.ringPx * z.z);
    if (v.ringPx < 1) v.ringPx = 1;
    v.pxPerKm = s;
}

bool amZoomFromBlob(const float b[4], float R, AmZoom &out) {
    amZoomReset(out);
    if (!b) return false;
    for (int i = 0; i < 4; i++) if (!finiteF(b[i])) return false;
    if (!(R > 0) || fabsf(b[0] - R) > 0.5f) return false;       // başka filtre yarıçapı
    if (b[1] < AMZ_MIN || b[1] > AMZ_MAX) return false;
    out.z = b[1];
    out.ox = b[2];
    out.oy = b[3];
    amZoomClamp(out, R);
    return true;
}

void amZoomToBlob(const AmZoom &v, float R, float b[4]) {
    b[0] = R;
    b[1] = v.z;
    b[2] = v.ox;
    b[3] = v.oy;
}

bool amZoomSame(const AmZoom &a, const AmZoom &b) {
    return fabsf(a.z - b.z) < 0.001f && fabsf(a.ox - b.ox) < 0.001f && fabsf(a.oy - b.oy) < 0.001f;
}

bool amZoomSaveDue(uint32_t nowMs, uint32_t lastChangeMs, uint32_t lastSaveMs, bool dirty, bool everSaved) {
    if (!dirty) return false;
    if (nowMs - lastChangeMs < AMZ_SAVE_IDLE_MS) return false;   // taşmaya dayanıklı
    if (everSaved && nowMs - lastSaveMs < AMZ_SAVE_GAP_MS) return false;
    return true;
}
