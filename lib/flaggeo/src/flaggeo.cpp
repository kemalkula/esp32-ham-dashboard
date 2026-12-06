// flaggeo.cpp — bkz. flaggeo.h
#include "flaggeo.h"
#include <math.h>

static const float PI_F = 3.14159265358979f;

void flagGeometry(float G, FlagGeom &g) {
    g.G = G;
    g.L = 1.5f * G;
    g.sleeve = G / 30.0f;
    g.cy = G / 2.0f;
    g.outerR = 0.25f * G;                        // çap 0.5 G
    g.outerCx = g.sleeve + 0.5f * G;
    g.innerR = 0.2f * G;                         // çap 0.4 G
    g.innerCx = g.outerCx + 0.0625f * G;
    g.starR = 0.125f * G;                        // çap 0.25 G
    // Cetvel F = 1/3 G: ay İÇ çemberi ile yıldız çemberi arası. Ölçü, iç çemberin
    // eksende GÖNDER tarafındaki noktasından (innerCx - innerR) yıldızın sola bakan
    // ucuna kadardır. (2026-12-06 düzeltmesi: önceden uçum tarafındaki nokta
    // (innerCx + innerR) alınmıştı; yıldız 0.4 G = 128 px fazla sağdaydı.)
    // Doğrulama: Wikimedia Flag_of_Turkey.svg (G = 60000): uç x = 41750 = 0.69583 G.
    g.starTipX = g.innerCx - g.innerR + G / 3.0f;
    g.starCx = g.starTipX + g.starR;
    // Düzgün beş köşeli yıldız: iç yarıçap = R * cos(72°) / cos(36°)
    g.starInnerR = g.starR * cosf(72.0f * PI_F / 180.0f) / cosf(36.0f * PI_F / 180.0f);
    for (int k = 0; k < 10; k++) {
        float a = (180.0f + 36.0f * k) * PI_F / 180.0f;    // k=0: sola (180°)
        float r = (k % 2 == 0) ? g.starR : g.starInnerR;
        g.vx[k] = g.starCx + r * cosf(a);
        g.vy[k] = g.cy - r * sinf(a);                      // ekran y aşağı
    }
}

bool flagInStar(const FlagGeom &g, float x, float y) {
    bool in = false;
    for (int i = 0, j = 9; i < 10; j = i++) {
        if (((g.vy[i] > y) != (g.vy[j] > y)) &&
            (x < (g.vx[j] - g.vx[i]) * (y - g.vy[i]) / (g.vy[j] - g.vy[i]) + g.vx[i]))
            in = !in;
    }
    return in;
}

static float segDist(float px, float py, float ax, float ay, float bx, float by) {
    float dx = bx - ax, dy = by - ay;
    float t = ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy);
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    float qx = ax + t * dx - px, qy = ay + t * dy - py;
    return sqrtf(qx * qx + qy * qy);
}

static inline float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

float flagWhiteCoverage(const FlagGeom &g, float x, float y, bool drawSleeve) {
    float w = 0;
    // Uçkurluk
    if (drawSleeve) w = clamp01(g.sleeve - x + 0.5f);

    // Ay: dış daire içi, iç daire dışı
    float dyc = y - g.cy;
    float dOut = sqrtf((x - g.outerCx) * (x - g.outerCx) + dyc * dyc) - g.outerR;
    if (dOut < 1.0f) {
        float dIn = sqrtf((x - g.innerCx) * (x - g.innerCx) + dyc * dyc) - g.innerR;
        float a = clamp01(0.5f - dOut);       // dış daire kapsaması
        float b = clamp01(0.5f - dIn);        // iç daire kapsaması
        float c = a * (1.0f - b);
        if (c > w) w = c;
    }
    // Yıldız (sınır kutusu dışında hesaplama yok)
    if (x > g.starCx - g.starR - 1 && x < g.starCx + g.starR + 1 &&
        y > g.cy - g.starR - 1 && y < g.cy + g.starR + 1) {
        float d = 1e9f;
        for (int i = 0, j = 9; i < 10; j = i++) {
            float s = segDist(x, y, g.vx[j], g.vy[j], g.vx[i], g.vy[i]);
            if (s < d) d = s;
        }
        if (flagInStar(g, x, y)) d = -d;
        float c = clamp01(0.5f - d);
        if (c > w) w = c;
    }
    return w;
}
