// battery.cpp — Li-ion gerilim -> yüzde, yumuşatma, histerezis, durum
#include "battery.h"
#include <math.h>

int batMvFromAdc(int adcMv, float divRatio) {
    if (adcMv <= 0 || !(divRatio > 0.0f)) return 0;
    return (int)lroundf(adcMv * divRatio);
}

// Tek hücre Li-ion yüksüz gerilim eğrisi (yaygın kullanılan yaklaşık tablo,
// 3.0 V kesimli hücre): mV -> %. Azalan gerilim sırasıyla.
static const int16_t kCurve[][2] = {
    {4200, 100}, {4150, 95}, {4110, 90}, {4080, 85}, {4020, 80}, {3980, 75},
    {3950, 70},  {3910, 65}, {3870, 60}, {3850, 55}, {3840, 50}, {3820, 45},
    {3800, 40},  {3790, 35}, {3770, 30}, {3750, 25}, {3730, 20}, {3710, 15},
    {3690, 10},  {3610, 5},  {3270, 0},
};

int batPctFromMv(int mv) {
    const int n = sizeof(kCurve) / sizeof(kCurve[0]);
    if (mv >= kCurve[0][0]) return 100;
    if (mv <= kCurve[n - 1][0]) return 0;
    for (int i = 1; i < n; i++) {
        if (mv >= kCurve[i][0]) {
            int v0 = kCurve[i][0], p0 = kCurve[i][1];
            int v1 = kCurve[i - 1][0], p1 = kCurve[i - 1][1];
            return p0 + (int)lroundf((float)(mv - v0) * (p1 - p0) / (float)(v1 - v0));
        }
    }
    return 0;
}

void batFilterReset(BatFilter &f) { f.init = false; f.mv = 0; }

float batFilterAdd(BatFilter &f, float mv, float alpha) {
    if (alpha < 0) alpha = 0;
    if (alpha > 1) alpha = 1;
    if (!f.init) { f.init = true; f.mv = mv; return mv; }
    f.mv += alpha * (mv - f.mv);
    return f.mv;
}

int batPctHyst(int shown, int fresh) {
    if (fresh < 0) fresh = 0;
    if (fresh > 100) fresh = 100;
    if (shown < 0 || fresh == 0 || fresh == 100) return fresh;
    int d = fresh - shown;
    if (d < 0) d = -d;
    return d >= BAT_HYST_PCT ? fresh : shown;
}

void batTrendReset(BatTrend &t) { t.n = 0; t.head = 0; }

void batTrendPush(BatTrend &t, int mv) {
    t.mv[t.head] = mv;
    t.head = (t.head + 1) % BAT_TREND_SAMPLES;
    if (t.n < BAT_TREND_SAMPLES) t.n++;
}

int batTrendDelta(const BatTrend &t) {
    if (t.n < 2) return 0;
    int newest = t.mv[(t.head - 1 + BAT_TREND_SAMPLES) % BAT_TREND_SAMPLES];
    int oldest = t.mv[(t.head - t.n + BAT_TREND_SAMPLES) % BAT_TREND_SAMPLES];
    return newest - oldest;
}

int batTrendRiseRun(const BatTrend &t, int *riseMv) {
    int steps = 0, rise = 0;
    for (int k = 0; k + 1 < t.n; k++) {
        int cur  = t.mv[(t.head - 1 - k + 2 * BAT_TREND_SAMPLES) % BAT_TREND_SAMPLES];
        int prev = t.mv[(t.head - 2 - k + 2 * BAT_TREND_SAMPLES) % BAT_TREND_SAMPLES];
        if (cur <= prev) break;
        steps++;
        rise += cur - prev;
    }
    if (riseMv) *riseMv = rise;
    return steps;
}

BatStatus batStatus(int mv, const BatTrend &t) {
    if (mv <= 0) return BAT_ST_NONE;
    if (mv < BAT_MV_ABSENT) return BAT_ST_ABSENT;
    int rise = 0;
    if (batTrendRiseRun(t, &rise) >= BAT_TREND_MIN_RISES && rise >= BAT_TREND_RISE_MV) return BAT_ST_CHARGING;
    if (mv >= BAT_MV_FULL) return BAT_ST_FULL;
    if (mv < BAT_MV_LOW) return BAT_ST_LOW;
    return BAT_ST_DISCHARGING;
}

const char *batStatusText(BatStatus s) {
    switch (s) {
        case BAT_ST_ABSENT:      return "Pil bağlı değil";
        case BAT_ST_DISCHARGING: return "Pilden";
        case BAT_ST_LOW:         return "Düşük";
        case BAT_ST_CHARGING:    return "Şarj oluyor";
        case BAT_ST_FULL:        return "Dolu / şarjda";
        default:                 return "Ölçüm yok";
    }
}
