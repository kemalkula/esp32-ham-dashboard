// notify.cpp — bkz. notify.h
#include "notify.h"
#include <string.h>

void nfInit(NfRing &r) {
    memset(&r, 0, sizeof(r));
    r.nextId = 1;
}

void nfUtf8Copy(char *dst, size_t n, const char *src) {
    if (!dst || !n) return;
    size_t k = 0;
    if (src) {
        while (src[k] && k + 1 < n) k++;
        if (src[k]) {                                   // kısaltıldı: yarım karakteri at
            size_t j = k;
            while (j > 0 && ((unsigned char)src[j] & 0xC0) == 0x80) j--;   // başlangıç baytına dön
            // src[j] çok baytlı bir karakterin başıysa ve sığmadıysa j'de kes
            unsigned char c = (unsigned char)src[j];
            size_t len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
            if (j + len > k) k = j;
        }
        memcpy(dst, src, k);
    }
    dst[k] = 0;
}

uint32_t nfPush(NfRing &r, int64_t t, uint8_t kind, bool quiet, const char *text) {
    if (!r.nextId) r.nextId = 1;
    NfItem &it = r.items[r.head];
    it.id = r.nextId++;
    if (!r.nextId) r.nextId = 1;
    it.t = t;
    it.kind = kind;
    it.quiet = quiet;
    nfUtf8Copy(it.text, sizeof(it.text), text ? text : "");
    r.head = (r.head + 1) % NF_MAX;
    if (r.count < NF_MAX) r.count++;
    return it.id;
}

int nfCopy(const NfRing &r, NfItem *out, int max) {
    if (!out || max <= 0) return 0;
    int n = r.count < max ? r.count : max;
    for (int i = 0; i < n; i++) out[i] = r.items[(r.head - 1 - i + NF_MAX) % NF_MAX];
    return n;
}

bool nfNextLoud(const NfRing &r, uint32_t afterId, NfItem *out) {
    // En eskiden yeniye tara
    for (int i = r.count - 1; i >= 0; i--) {
        const NfItem &it = r.items[(r.head - 1 - i + NF_MAX) % NF_MAX];
        if (it.id > afterId && !it.quiet) {
            if (out) *out = it;
            return true;
        }
    }
    return false;
}

bool nfQuietNow(bool on, uint16_t s, uint16_t e, int localMin) {
    if (!on || localMin < 0 || s == e) return false;
    if (s < e) return localMin >= s && localMin < e;
    return localMin >= s || localMin < e;
}

void nfCooldownInit(NfCooldown &c) { memset(&c, 0, sizeof(c)); }

bool nfCooldownTake(NfCooldown &c, uint32_t key, int64_t now, uint32_t cdSec) {
    int empty = -1, oldest = 0;
    for (int i = 0; i < NF_CD_SLOTS; i++) {
        if (c.key[i] == key && key) {
            if (now - c.t[i] < (int64_t)cdSec) return false;
            c.t[i] = now;
            return true;
        }
        if (!c.key[i] && empty < 0) empty = i;
        if (c.t[i] < c.t[oldest]) oldest = i;
    }
    int k = empty >= 0 ? empty : oldest;
    c.key[k] = key;
    c.t[k] = now;
    return true;
}

uint32_t nfHash(const char *s) {
    uint32_t h = 2166136261u;
    for (; s && *s; ++s) {
        h ^= (unsigned char)*s;
        h *= 16777619u;
    }
    return h ? h : 1;
}
