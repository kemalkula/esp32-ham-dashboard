//  phoneloc.cpp — bkz. phoneloc.h
#include "phoneloc.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define PL_PAGE "https://kemalkula.github.io/esp32-ham-dashboard/konum/"

void plStart(PlSession &s, const uint8_t *rnd, uint32_t nowMs) {
    static const char A[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";   // 32 karakter; karışan I O 0 1 yok
    for (int i = 0; i < PL_TOK_LEN; i++) s.tok[i] = A[rnd[i] & 31];
    s.tok[PL_TOK_LEN] = 0;
    s.startMs = nowMs;
    s.tries = 0;
    s.active = true;
}

void plStop(PlSession &s) { memset(&s, 0, sizeof(s)); }

bool plLive(const PlSession &s, uint32_t nowMs) { return s.active && (uint32_t)(nowMs - s.startMs) < PL_TTL_MS; }

bool plParseNum(const char *t, double lo, double hi, double &out) {
    if (!t) return false;
    size_t n = strlen(t), dig = 0, dot = 0;
    if (n == 0 || n > 20) return false;
    for (size_t i = 0; i < n; i++) {
        char c = t[i];
        if (c >= '0' && c <= '9') dig++;
        else if (c == '.') { if (++dot > 1) return false; }
        else if (c == '-') { if (i) return false; }
        else return false;
    }
    if (!dig) return false;
    double v = strtod(t, nullptr);
    if (!(v >= lo && v <= hi)) return false;
    out = v;
    return true;
}

PlResult plSubmit(PlSession &s, uint32_t nowMs, const char *tok, const char *lat, const char *lon, const char *acc,
                  double &oLat, double &oLon, uint32_t &oAccM) {
    if (!s.active) return PL_NO_SESSION;
    if (!plLive(s, nowMs)) { plStop(s); return PL_EXPIRED; }
    // Sabit süreli karşılaştırma
    uint8_t diff = (!tok || strlen(tok) != PL_TOK_LEN) ? 1 : 0;
    if (!diff) for (int i = 0; i < PL_TOK_LEN; i++) diff |= (uint8_t)(tok[i] ^ s.tok[i]);
    if (diff) {
        if (++s.tries >= PL_MAX_TRIES) plStop(s);
        return PL_BAD_TOKEN;
    }
    double la, lo, ac;
    if (!plParseNum(lat, -90, 90, la) || !plParseNum(lon, -180, 180, lo) || !plParseNum(acc, 0, 1000000, ac)) return PL_BAD_DATA;
    oLat = la;
    oLon = lo;
    oAccM = (uint32_t)(ac + 0.5);
    plStop(s);
    return PL_OK;
}

bool plUrl(const PlSession &s, const char *ip, char *out, size_t n) {
    int k = snprintf(out, n, PL_PAGE "#h=%s&t=%s", ip, s.tok);
    return k > 0 && (size_t)k < n;
}
