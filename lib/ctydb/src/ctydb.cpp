// ctydb.cpp — bkz. ctydb.h
#include "ctydb.h"
#include <string.h>
#include <ctype.h>

static bool isIgnoredSuffix(const char *s, size_t n) {
    static const char *const ign[] = {"P", "M", "MM", "AM", "QRP", "A", "B", "LH", "R", "J", "E", "T"};
    for (const char *x : ign)
        if (strlen(x) == n && !strncmp(s, x, n)) return true;
    if (n == 1 && isdigit((unsigned char)s[0])) return true;   // W1ABC/4: önek değişmez sayılır
    return false;
}

void ctyNormalizeCall(const char *call, char *out, size_t n) {
    if (!out || n == 0) return;
    out[0] = '\0';
    if (!call) return;
    char up[32];
    size_t L = 0;
    for (const char *c = call; *c && L + 1 < sizeof(up); ++c) {
        if (isspace((unsigned char)*c)) continue;
        up[L++] = (char)toupper((unsigned char)*c);
    }
    up[L] = '\0';
    // '/' ile böl, önemsiz ekleri at
    const char *part[4];
    size_t plen[4];
    int np = 0;
    const char *s = up;
    while (*s && np < 4) {
        const char *e = strchr(s, '/');
        size_t len = e ? (size_t)(e - s) : strlen(s);
        if (len && !isIgnoredSuffix(s, len)) { part[np] = s; plen[np] = len; np++; }
        if (!e) break;
        s = e + 1;
    }
    if (np == 0) return;
    size_t pick = 0;
    if (np >= 2) {
        // İki anlamlı kısım: kısa olan önektir (EA8/DL1ABC, DL1ABC/EA8)
        pick = plen[1] < plen[0] ? 1 : 0;
    }
    size_t len = plen[pick] < n - 1 ? plen[pick] : n - 1;
    memcpy(out, part[pick], len);
    out[len] = '\0';
}

static int findExact(const char *key, size_t len) {
    int lo = 0, hi = (int)CTY_PREFIX_COUNT - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        const char *p = CTY_PREFIXES[mid].p;
        int c = strncmp(p, key, len);
        if (c == 0 && p[len] != '\0') c = 1;   // p daha uzun -> p > key
        if (c == 0) return mid;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

bool ctyLookup(const char *call, CtyResult &out) {
    out.ent = nullptr;
    out.lat = out.lon = 0;
    out.matched[0] = '\0';
    char key[16];
    ctyNormalizeCall(call, key, sizeof(key));
    size_t L = strlen(key);
    if (L == 0) return false;
    size_t maxL = L < CTY_PREFIX_MAXLEN ? L : CTY_PREFIX_MAXLEN;
    for (size_t len = maxL; len >= 1; len--) {
        int i = findExact(key, len);
        if (i < 0) continue;
        const CtyPrefix &pr = CTY_PREFIXES[i];
        if (pr.ent >= CTY_ENTITY_COUNT) return false;
        out.ent = &CTY_ENTITIES[pr.ent];
        out.lat = out.ent->lat100 / 100.0;
        out.lon = out.ent->lon100 / 100.0;
        for (uint16_t k = 0; k < CTY_OVERRIDE_COUNT; k++) {
            if (CTY_OVERRIDES[k].prefixIdx == (uint16_t)i) {
                out.lat = CTY_OVERRIDES[k].lat100 / 100.0;
                out.lon = CTY_OVERRIDES[k].lon100 / 100.0;
                break;
            }
        }
        size_t m = len < sizeof(out.matched) - 1 ? len : sizeof(out.matched) - 1;
        memcpy(out.matched, key, m);
        out.matched[m] = '\0';
        return true;
    }
    return false;
}
