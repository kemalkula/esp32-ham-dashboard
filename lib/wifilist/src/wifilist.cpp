// wifilist.cpp — bkz. wifilist.h
#include "wifilist.h"
#include <string.h>
#include <ctype.h>

static void copyStr(char *dst, size_t n, const char *src) {
    size_t i = 0;
    if (src) for (; src[i] && i + 1 < n; i++) dst[i] = src[i];
    dst[i] = '\0';
}

void wlInit(WlList &l) {
    memset(&l, 0, sizeof(l));
    l.nextSeq = 1;
}

bool wlValid(const char *ssid, const char *pass) {
    if (!ssid) return false;
    size_t s = strlen(ssid);
    if (s < 1 || s > WL_SSID_MAX) return false;
    size_t p = pass ? strlen(pass) : 0;
    if (p == 0) return true;                       // açık ağ
    if (p >= 8 && p <= 63) return true;
    if (p == 64) {
        for (size_t i = 0; i < 64; i++) if (!isxdigit((unsigned char)pass[i])) return false;
        return true;
    }
    return false;
}

int wlFind(const WlList &l, const char *ssid) {
    if (!ssid) return -1;
    for (int i = 0; i < l.count && i < WL_MAX; i++)
        if (!strcmp(l.e[i].ssid, ssid)) return i;
    return -1;
}

int wlAddOrUpdate(WlList &l, const char *ssid, const char *pass) {
    if (!wlValid(ssid, pass)) return -1;
    int i = wlFind(l, ssid);
    if (i < 0) {
        if (l.count < WL_MAX) {
            i = l.count++;
        } else {
            i = 0;                                  // en eskiyi çıkar
            for (int k = 1; k < WL_MAX; k++) if (l.e[k].seq < l.e[i].seq) i = k;
        }
        copyStr(l.e[i].ssid, sizeof(l.e[i].ssid), ssid);
    }
    copyStr(l.e[i].pass, sizeof(l.e[i].pass), pass ? pass : "");
    l.e[i].seq = l.nextSeq++;
    return i;
}

bool wlWouldEvict(const WlList &l, const char *ssid) {
    return l.count >= WL_MAX && wlFind(l, ssid) < 0;
}

bool wlRemove(WlList &l, int idx) {
    if (idx < 0 || idx >= l.count) return false;
    for (int k = idx; k + 1 < l.count; k++) l.e[k] = l.e[k + 1];
    l.count--;
    memset(&l.e[l.count], 0, sizeof(WlEntry));
    return true;
}

bool wlSanitize(WlList &l) {
    bool fixed = false;
    if (l.count > WL_MAX) { l.count = WL_MAX; fixed = true; }
    uint32_t maxSeq = 0;
    for (int i = 0; i < WL_MAX; i++) {
        l.e[i].ssid[WL_SSID_MAX] = '\0';
        l.e[i].pass[WL_PASS_MAX] = '\0';
    }
    // Boş SSID'li kayıtları at
    for (int i = 0; i < l.count;) {
        if (!l.e[i].ssid[0]) { wlRemove(l, i); fixed = true; continue; }
        if (l.e[i].seq > maxSeq) maxSeq = l.e[i].seq;
        i++;
    }
    if (l.nextSeq <= maxSeq) { l.nextSeq = maxSeq + 1; fixed = true; }
    return fixed;
}

static int bestRssi(const char *ssid, const WlScan *scan, size_t n) {
    int best = WL_RSSI_NONE;
    for (size_t i = 0; i < n; i++)
        if (scan[i].ssid && !strcmp(scan[i].ssid, ssid) && scan[i].rssi > best) best = scan[i].rssi;
    return best;
}

size_t wlPlan(const WlList &l, const char *cfgSsid, const char *cfgPass,
              const WlScan *scan, size_t nScan, WlCand *out, size_t maxOut) {
    if (!out || maxOut == 0) return 0;
    // Aday havuzu: kayıtlılar (yeniden eskiye) + config ağı
    WlCand pool[WL_MAX + 1];
    uint32_t seq[WL_MAX + 1];
    size_t np = 0;
    for (int i = 0; i < l.count && i < WL_MAX; i++) {
        copyStr(pool[np].ssid, sizeof(pool[np].ssid), l.e[i].ssid);
        copyStr(pool[np].pass, sizeof(pool[np].pass), l.e[i].pass);
        pool[np].fromConfig = false;
        seq[np] = l.e[i].seq;
        np++;
    }
    if (cfgSsid && *cfgSsid && wlFind(l, cfgSsid) < 0 && wlValid(cfgSsid, cfgPass)) {
        copyStr(pool[np].ssid, sizeof(pool[np].ssid), cfgSsid);
        copyStr(pool[np].pass, sizeof(pool[np].pass), cfgPass ? cfgPass : "");
        pool[np].fromConfig = true;
        seq[np] = 0;                                 // görülmeyenler arasında en sonda
        np++;
    }
    for (size_t i = 0; i < np; i++) pool[i].rssi = bestRssi(pool[i].ssid, scan, nScan);

    // Sıralama (en çok WL_MAX + 1 = 11 öğe: basit seçmeli sıralama)
    for (size_t i = 0; i < np; i++) {
        size_t b = i;
        for (size_t k = i + 1; k < np; k++) {
            bool kSeen = pool[k].rssi != WL_RSSI_NONE, bSeen = pool[b].rssi != WL_RSSI_NONE;
            bool better;
            if (kSeen != bSeen) better = kSeen;
            else if (kSeen) better = pool[k].rssi > pool[b].rssi;
            else better = seq[k] > seq[b];
            if (better) b = k;
        }
        if (b != i) {
            WlCand t = pool[i]; pool[i] = pool[b]; pool[b] = t;
            uint32_t s = seq[i]; seq[i] = seq[b]; seq[b] = s;
        }
    }
    size_t n = np < maxOut ? np : maxOut;
    for (size_t i = 0; i < n; i++) out[i] = pool[i];
    return n;
}

// ---------------------------------------------------------------------
//  Tarama listesi (web paneli "Ağları tara")
// ---------------------------------------------------------------------
static bool scanSsidOk(const char *s) {
    if (!s || !*s) return false;                    // gizli ağ
    return strlen(s) <= WL_SSID_MAX;
}

// a, b'den önce mi: RSSI büyük önce, eşitse SSID alfabetik
static bool scanBefore(const WlScanItem &a, const WlScanItem &b) {
    if (a.rssi != b.rssi) return a.rssi > b.rssi;
    return strcmp(a.ssid, b.ssid) < 0;
}

size_t wlScanMerge(const WlScanRaw *raw, size_t nRaw, WlScanItem *out, size_t maxOut) {
    if (!raw || !out || maxOut == 0) return 0;
    size_t n = 0;
    for (size_t i = 0; i < nRaw; i++) {
        if (!scanSsidOk(raw[i].ssid)) continue;
        bool seen = false;                          // aynı SSID daha önce işlendi mi
        for (size_t j = 0; j < i && !seen; j++)
            seen = scanSsidOk(raw[j].ssid) && !strcmp(raw[j].ssid, raw[i].ssid);
        if (seen) continue;
        WlScanItem it;
        copyStr(it.ssid, sizeof(it.ssid), raw[i].ssid);
        int best = raw[i].rssi;
        bool open = raw[i].open;
        for (size_t k = i + 1; k < nRaw; k++) {
            if (!raw[k].ssid || strcmp(raw[k].ssid, raw[i].ssid)) continue;
            if (raw[k].rssi > best) best = raw[k].rssi;
            open = open || raw[k].open;
        }
        if (best > 0) best = 0;                     // RSSI dBm: 0'dan büyük olamaz
        if (best < -127) best = -127;
        it.rssi = (int8_t)best;
        it.open = open;
        // Sıralı ekleme; liste doluysa en zayıftan güçlüyse onun yerine
        size_t pos = n;
        while (pos > 0 && scanBefore(it, out[pos - 1])) pos--;
        if (pos >= maxOut) continue;
        size_t last = n < maxOut ? n : maxOut - 1;  // kaydırılacak son yer
        for (size_t m = last; m > pos; m--) out[m] = out[m - 1];
        out[pos] = it;
        if (n < maxOut) n++;
    }
    return n;
}

static bool fontHas(uint32_t c) {
    if (c >= 0x20 && c <= 0x7E) return true;
    static const uint16_t X[] = {0xB0, 0xB1, 0xB7, 0xC7, 0xD6, 0xDC, 0xE7, 0xF6, 0xFC,
                                 0x11E, 0x11F, 0x130, 0x131, 0x15E, 0x15F};
    for (size_t i = 0; i < sizeof(X) / sizeof(X[0]); i++) if (X[i] == c) return true;
    return false;
}

void wlDisplayName(const char *ssid, char *out, size_t n) {
    if (!out || n == 0) return;
    size_t k = 0;
    const unsigned char *p = (const unsigned char *)(ssid ? ssid : "");
    while (*p) {
        size_t len = *p < 0x80 ? 1 : (*p >= 0xC2 && *p <= 0xDF) ? 2 : (*p & 0xF0) == 0xE0 ? 3 : (*p >= 0xF0 && *p <= 0xF4) ? 4 : 0;
        uint32_t c = len == 1 ? *p : len ? (uint32_t)(*p & (0x7F >> len)) : 0;
        for (size_t i = 1; i < len; i++) {           // NUL devam baytı değildir: dizi dışına çıkılmaz
            if ((p[i] & 0xC0) != 0x80) { len = 0; break; }
            c = (c << 6) | (p[i] & 0x3F);
        }
        const bool ok = len && fontHas(c);
        const size_t w = ok ? len : 1;
        if (k + w >= n) break;
        if (ok) memcpy(out + k, p, len); else out[k] = '?';
        k += w;
        p += len ? len : 1;
    }
    out[k] = '\0';
}

int wlSignalLevel(int rssi) { return rssi >= -60 ? 3 : rssi >= -75 ? 2 : 1; }

// ---------------------------------------------------------------------
//  Eski 5'lik NVS kaydından taşıma
// ---------------------------------------------------------------------
bool wlFromV1(const void *blob, size_t n, WlList &out) {
    wlInit(out);
    if (!blob || n != sizeof(WlListV1)) return false;
    // Eski biçim yeni biçimin başıyla aynı yerleşimde (test_v1_gecis offsetof denetler):
    // doğrudan hedefe kopyalanır, şifreli ara kopya yığında kalmaz.
    memcpy(&out, blob, sizeof(WlListV1));
    if (out.count > WL_MAX_V1) out.count = WL_MAX_V1;
    wlSanitize(out);
    return true;
}
