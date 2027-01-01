// dispset.cpp — yazılım parlaklığı ve SAAT görünümü kararları
#include "dispset.h"

uint8_t dimClampPct(int pct) {
    if (pct < DIM_MIN_PCT) return DIM_MIN_PCT;
    if (pct > DIM_MAX_PCT) return DIM_MAX_PCT;
    return (uint8_t)pct;
}

uint8_t dimOverlayOpa(int pct) {
    int p = dimClampPct(pct);
    return (uint8_t)(((100 - p) * 255 + 50) / 100);   // yuvarlamalı
}

uint8_t clkViewSanitize(int v) {
    return (v == CLK_UTC || v == CLK_LOCAL) ? (uint8_t)v : (uint8_t)CLK_BOTH;
}

uint8_t clkViewOnTap(uint8_t cur, uint8_t tapped) {
    if (clkViewSanitize(cur) != CLK_BOTH) return CLK_BOTH;
    return clkViewSanitize(tapped);
}

void dsInit(DeferSave &d, uint8_t saved) {
    d.pending = false;
    d.cur = d.saved = saved;
    d.lastMs = 0;
}

bool dsChange(DeferSave &d, uint8_t v, uint32_t nowMs) {
    if (v == d.cur) return false;
    d.cur = v;
    d.lastMs = nowMs;
    d.pending = d.cur != d.saved;              // kayıtlı değere geri dönüldüyse yazma yok
    return true;
}

bool dsDue(DeferSave &d, uint32_t nowMs, uint32_t delayMs) {
    if (!d.pending || (uint32_t)(nowMs - d.lastMs) < delayMs) return false;   // taşmaya dayanıklı
    d.pending = false;
    d.saved = d.cur;
    return true;
}

void dsSaved(DeferSave &d, uint8_t v) {
    d.cur = d.saved = v;
    d.pending = false;
}

uint8_t ssClampMin(int m) {
    if (m < 0) return 0;
    if (m > SS_MAX_MIN) return SS_MAX_MIN;
    return (uint8_t)m;
}

uint16_t ssClampMinOfDay(int m) {
    if (m < 0) return 0;
    if (m > 1439) return 1439;
    return (uint16_t)m;
}

bool ssInWindow(int s, int e, int now) {
    if (now < 0 || s == e) return false;
    if (s < e) return now >= s && now < e;          // ör. 01:00-05:00
    return now >= s || now < e;                     // gece yarısını geçer: 23:00-07:00
}

bool ssShouldBeOff(uint32_t idleMs, uint8_t timeoutMin, bool nightOn, int ns, int ne, int localMin) {
    uint8_t t = ssClampMin(timeoutMin);
    if (t > 0 && idleMs >= (uint32_t)t * 60000UL) return true;
    if (nightOn && ssInWindow(ns, ne, localMin) && idleMs >= SS_NIGHT_IDLE_MS) return true;
    return false;
}

int ssParseHHMM(const char *s) {
    if (!s) return -1;
    int h = 0, m = 0, i = 0, nd = 0;
    while (s[i] >= '0' && s[i] <= '9' && nd < 2) { h = h * 10 + (s[i] - '0'); i++; nd++; }
    if (nd == 0 || s[i] != ':') return -1;
    i++;
    nd = 0;
    while (s[i] >= '0' && s[i] <= '9' && nd < 2) { m = m * 10 + (s[i] - '0'); i++; nd++; }
    if (nd != 2 || s[i] != 0 || h > 23 || m > 59) return -1;
    return h * 60 + m;
}

bool rgDue(RefreshGate &g, bool visible, bool scrolling, uint32_t nowMs, uint32_t periodMs) {
    if (!visible || scrolling) { g.fresh = false; return false; }
    if (g.fresh && nowMs - g.last < periodMs) return false;
    g.fresh = true;
    g.last = nowMs;
    return true;
}

void shMark(ScrollHold &h, uint32_t nowMs) { h.on = true; h.last = nowMs; }

bool shActive(ScrollHold &h, uint32_t nowMs, bool held) {
    if (h.on && nowMs - h.last >= (held ? SH_HELD_MAX_MS : SH_TAIL_MS)) h.on = false;
    return h.on;
}

uint8_t hdrClockMode(bool onClockTab, uint8_t clockView) {
    if (!onClockTab) return HDR_CLK_UTC;
    switch (clkViewSanitize(clockView)) {
        case CLK_UTC:   return HDR_CLK_LOCAL;   // büyük saat UTC -> üstte yerel
        case CLK_LOCAL: return HDR_CLK_UTC;     // büyük saat yerel -> üstte UTC
        default:        return HDR_CLK_HIDDEN;  // iki saat ekranda
    }
}

int setKbShift(int taTop, int taH, int visH) {
    if (taTop + taH <= visH || taTop <= SET_KB_TITLE) return 0;
    return taTop - SET_KB_TITLE;
}
