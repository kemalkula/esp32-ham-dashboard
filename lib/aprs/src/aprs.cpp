// aprs.cpp — bkz. aprs.h
#include "aprs.h"
#include "hamcalc.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>

static const double KNOT_KMH = 1.852;

static void cleanComment(const char *s, char *out, size_t n) {
    size_t k = 0;
    while (*s == ' ') s++;
    for (; *s && k + 1 < n; ++s) {
        unsigned char c = (unsigned char)*s;
        if (c == '\r' || c == '\n') break;
        if (c >= 0x20 && c < 0x7F) out[k++] = (char)c;
    }
    while (k && out[k - 1] == ' ') k--;
    out[k] = 0;
}

static int16_t knotsToKmh(double kn) {
    double v = kn * KNOT_KMH;
    if (v < 0) return -1;
    if (v > 3000) v = 3000;
    return (int16_t)(v + 0.5);
}

// ---------------------------------------------------------------------
//  Sıkıştırılmamış: "DDMM.mmN/DDDMM.mmW>" (+ isteğe bağlı "ccc/sss")
// ---------------------------------------------------------------------
static bool parseUncompressed(const char *p, AprsPacket &o) {
    if (strlen(p) < 19) return false;
    char la[9], lo[10];
    memcpy(la, p, 8);
    la[8] = 0;
    memcpy(lo, p + 9, 9);
    lo[9] = 0;
    // Konum belirsizliği: rakam yerine boşluk -> 0 (bölüm 8, "position ambiguity")
    for (int i = 0; i < 7; i++) if (la[i] == ' ') la[i] = '0';
    for (int i = 0; i < 8; i++) if (lo[i] == ' ') lo[i] = '0';
    if (la[4] != '.' || lo[5] != '.') return false;
    for (int i = 0; i < 7; i++) if (i != 4 && !isdigit((unsigned char)la[i])) return false;
    for (int i = 0; i < 8; i++) if (i != 5 && !isdigit((unsigned char)lo[i])) return false;
    char ns = (char)toupper((unsigned char)la[7]), ew = (char)toupper((unsigned char)lo[8]);
    if ((ns != 'N' && ns != 'S') || (ew != 'E' && ew != 'W')) return false;
    double latDeg = (la[0] - '0') * 10 + (la[1] - '0');
    double latMin = atof(la + 2);
    double lonDeg = (lo[0] - '0') * 100 + (lo[1] - '0') * 10 + (lo[2] - '0');
    double lonMin = atof(lo + 3);
    if (latDeg > 90 || lonDeg > 180 || latMin >= 60 || lonMin >= 60) return false;
    if (latDeg + latMin / 60.0 > 90.0 || lonDeg + lonMin / 60.0 > 180.0) return false;   // ör. 90°30'
    o.lat = (latDeg + latMin / 60.0) * (ns == 'S' ? -1 : 1);
    o.lon = (lonDeg + lonMin / 60.0) * (ew == 'W' ? -1 : 1);
    o.symTable = p[8];
    o.symCode = p[18];
    o.fmt = APRS_UNCOMP;
    const char *c = p + 19;
    // Veri uzantısı: kerteriz/hız "ccc/sss"
    if (strlen(c) >= 7 && c[3] == '/' && isdigit((unsigned char)c[0]) && isdigit((unsigned char)c[1]) &&
        isdigit((unsigned char)c[2]) && isdigit((unsigned char)c[4]) && isdigit((unsigned char)c[5]) &&
        isdigit((unsigned char)c[6])) {
        int crs = atoi(c), spd = atoi(c + 4);
        if (crs >= 1 && crs <= 360) o.course = (int16_t)crs;
        if (crs >= 1 || spd > 0) o.speedKmh = knotsToKmh(spd);
        c += 7;
    }
    cleanComment(c, o.comment, sizeof(o.comment));
    return true;
}

// ---------------------------------------------------------------------
//  Sıkıştırılmış: "/YYYYXXXX$csT" (bölüm 9), base-91
// ---------------------------------------------------------------------
static bool b91(const char *s, int n, long *out) {
    long v = 0;
    for (int i = 0; i < n; i++) {
        int c = (unsigned char)s[i];
        if (c < 33 || c > 124) return false;
        v = v * 91 + (c - 33);
    }
    *out = v;
    return true;
}

static bool parseCompressed(const char *p, AprsPacket &o) {
    if (strlen(p) < 13) return false;
    long y, x;
    if (!b91(p + 1, 4, &y) || !b91(p + 5, 4, &x)) return false;
    double lat = 90.0 - y / 380926.0, lon = -180.0 + x / 190463.0;
    if (lat < -90 || lat > 90 || lon < -180 || lon > 180) return false;
    o.lat = lat;
    o.lon = lon;
    o.symTable = p[0];
    o.symCode = p[9];
    o.fmt = APRS_COMP;
    unsigned char c = (unsigned char)p[10], s = (unsigned char)p[11], T = (unsigned char)p[12];
    // cs: c ' ' -> veri yok; c '{' -> menzil; T GGA kaynağı -> irtifa; aksi kerteriz/hız
    bool gga = T >= 33 && (((T - 33) >> 3) & 3) == 2;
    if (c != ' ' && c >= '!' && c <= 'z' && !gga) {
        int crs = (c - 33) * 4;
        o.course = (int16_t)(crs == 0 ? 360 : crs);
        o.speedKmh = knotsToKmh(pow(1.08, s - 33) - 1.0);
    }
    cleanComment(p + 13, o.comment, sizeof(o.comment));
    return true;
}

static bool parsePos(const char *p, AprsPacket &o) {
    if (isdigit((unsigned char)p[0]) || p[0] == ' ') return parseUncompressed(p, o);
    char t = p[0];
    if (t == '/' || t == '\\' || (t >= 'A' && t <= 'Z') || (t >= 'a' && t <= 'j')) return parseCompressed(p, o);
    return false;
}

// ---------------------------------------------------------------------
//  Mic-E (bölüm 10): enlem hedef alanında, boylam/hız bilgi alanında
// ---------------------------------------------------------------------
static int miceDigit(char c, bool *custom) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'J') { if (custom) *custom = true; return c - 'A'; }
    if (c >= 'P' && c <= 'Y') return c - 'P';
    if (c == 'K' || c == 'L' || c == 'Z') return 0;      // belirsizlik (boşluk)
    return -1;
}

static bool parseMicE(const char *dest, const char *info, AprsPacket &o) {
    char d[7];
    int k = 0;
    while (dest[k] && dest[k] != '-' && dest[k] != ',' && k < 6) { d[k] = dest[k]; k++; }
    if (k != 6) return false;
    d[6] = 0;
    if (strlen(info) < 9) return false;
    int dig[6];
    for (int i = 0; i < 6; i++) {
        dig[i] = miceDigit(d[i], nullptr);
        if (dig[i] < 0) return false;
    }
    auto isHi = [](char c) { return (c >= 'P' && c <= 'Z'); };   // 'P'-'Z' -> 1
    bool north = isHi(d[3]), lonOfs = isHi(d[4]), west = isHi(d[5]);
    double lat = dig[0] * 10 + dig[1] + (dig[2] * 10 + dig[3] + (dig[4] * 10 + dig[5]) / 100.0) / 60.0;
    if (lat > 90) return false;
    o.lat = north ? lat : -lat;

    const unsigned char *b = (const unsigned char *)info + 1;   // info[0] = '`' ya da '\''
    for (int i = 0; i < 8; i++) if (b[i] < 28 || b[i] > 127) return false;
    int lonD = b[0] - 28;
    if (lonOfs) lonD += 100;
    if (lonD >= 180 && lonD <= 189) lonD -= 80;
    else if (lonD >= 190 && lonD <= 199) lonD -= 190;
    int lonM = b[1] - 28;
    if (lonM >= 60) lonM -= 60;
    int lonH = b[2] - 28;
    if (lonD > 180 || lonM > 59 || lonH > 99) return false;
    double lon = lonD + (lonM + lonH / 100.0) / 60.0;
    if (lon > 180) return false;
    o.lon = west ? -lon : lon;

    int sp = b[3] - 28, dc = b[4] - 28, se = b[5] - 28;
    int speed = sp * 10 + dc / 10;
    int course = (dc % 10) * 100 + se;
    if (speed >= 800) speed -= 800;
    if (course >= 400) course -= 400;
    o.speedKmh = knotsToKmh(speed);
    o.course = (course >= 1 && course <= 360) ? (int16_t)course : -1;
    o.symCode = (char)b[6];
    o.symTable = (char)b[7];
    o.fmt = APRS_MICE;
    // Yorum: tür/üretici öneki ve "xxx}" irtifası atılır
    const char *c = info + 9;
    if (*c == '`' || *c == '\'' || *c == '>' || *c == ']') c++;
    if (strlen(c) >= 4 && c[3] == '}') c += 4;
    cleanComment(c, o.comment, sizeof(o.comment));
    size_t L = strlen(o.comment);
    // Kenwood ']' ... '=' ve Yaesu "_%" gibi sondaki 2 karakterlik üretici kodları kalabilir; zararsız
    if (L && o.comment[L - 1] == '=') o.comment[L - 1] = 0;
    return true;
}

static void copyCall(char *dst, const char *s, size_t len) {
    if (len >= APRS_CALL_MAX) len = APRS_CALL_MAX - 1;
    size_t k = 0;
    for (size_t i = 0; i < len; i++) {
        char c = s[i];
        if ((unsigned char)c < 0x21 || (unsigned char)c > 0x7E) continue;   // boşluk, kontrol, UTF-8 baytı
        dst[k++] = (char)toupper((unsigned char)c);
    }
    dst[k] = 0;
}

static bool parseInner(const char *line, AprsPacket &o, int depth) {
    memset(&o, 0, sizeof(o));
    o.course = -1;
    o.speedKmh = -1;
    if (!line || line[0] == '#' || depth > 1) return false;
    const char *gt = strchr(line, '>');
    const char *colon = strchr(line, ':');
    if (!gt || !colon || gt > colon || gt == line) return false;
    if ((size_t)(gt - line) >= APRS_CALL_MAX) return false;
    copyCall(o.src, line, (size_t)(gt - line));
    strcpy(o.name, o.src);
    const char *dest = gt + 1;
    const char *info = colon + 1;
    char ty = info[0];
    switch (ty) {
    case '!':
    case '=':
        return parsePos(info + 1, o);
    case '/':
    case '@':
        if (strlen(info) < 9) return false;
        return parsePos(info + 8, o);
    case ';': {   // nesne: ";NAME_____*DDHHMMzPOS"
        if (strlen(info) < 18 + 13) return false;
        if (info[10] != '*') return false;           // '_' = silinmiş nesne
        copyCall(o.name, info + 1, 9);
        o.isObject = true;
        return o.name[0] && parsePos(info + 18, o);
    }
    case ')': {   // öğe: ")NAME!POS" (ad 3-9)
        const char *e = info + 1;
        int n = 0;
        while (e[n] && e[n] != '!' && e[n] != '_' && n < 10) n++;
        if (n < 3 || n > 9 || e[n] != '!') return false;
        copyCall(o.name, e, (size_t)n);
        o.isObject = true;
        return parsePos(e + n + 1, o);
    }
    case '`':
    case '\'':
        return parseMicE(dest, info, o);
    case '}':
        return parseInner(info + 1, o, depth + 1);
    default:
        return false;
    }
}

bool aprsParseLine(const char *line, AprsPacket &p) { return parseInner(line, p, 0); }

// ---------------------------------------------------------------------
//  Sembol adları (APRS101 ek 2, birincil '/' ve ikincil '\' tablo)
// ---------------------------------------------------------------------
const char *aprsSymbolName(char table, char code) {
    bool pri = table == '/';
    switch (code) {
    case '>': return "Araç";
    case '<': return "Motosiklet";
    case 'j': return pri ? "Jip" : "Araç";
    case 'k': case 'u': return "Kamyon";
    case 'v': return "Minibüs";
    case 'U': return "Otobüs";
    case 'R': return pri ? "Karavan" : "Röle";
    case 'b': return "Bisiklet";
    case '[': return "Yaya";
    case 'a': return pri ? "Ambulans" : "Diğer";
    case 'f': return pri ? "İtfaiye" : "Diğer";
    case '-': return "Ev";
    case '#': return "Digi";
    case '&': return "Ağ geçidi";
    case 'r': return pri ? "Röle" : "Diğer";
    case '_': return "Meteo";
    case 'Y': case 's': return "Tekne";
    case '^': case '\'': return "Uçak";
    case 'O': return "Balon";
    case 'y': return "Yagi/ev";
    case 'I': return "TCP/IP";
    case 'n': return pri ? "Düğüm" : "Diğer";
    default:  return "Diğer";
    }
}

// ---------------------------------------------------------------------
//  Çağrı karşılaştırma ve izleme listesi
// ---------------------------------------------------------------------
static size_t baseLen(const char *s) {
    size_t n = 0;
    while (s[n] && s[n] != '-') n++;
    return n;
}

bool aprsSameBase(const char *a, const char *b) {
    if (!a || !b) return false;
    size_t la = baseLen(a), lb = baseLen(b);
    if (!la || la != lb) return false;
    for (size_t i = 0; i < la; i++)
        if (toupper((unsigned char)a[i]) != toupper((unsigned char)b[i])) return false;
    return true;
}

static bool eqNoCase(const char *a, size_t la, const char *b) {
    if (strlen(b) != la) return false;
    for (size_t i = 0; i < la; i++)
        if (toupper((unsigned char)a[i]) != toupper((unsigned char)b[i])) return false;
    return true;
}

bool aprsWatchContains(const char *list, const char *call) {
    if (!list || !call) return false;
    const char *p = list;
    while (*p) {
        while (*p == ',' || *p == ' ') p++;
        const char *s = p;
        while (*p && *p != ',' && *p != ' ') p++;
        size_t n = (size_t)(p - s);
        if (!n) continue;
        bool hasSsid = memchr(s, '-', n) != nullptr;
        if (hasSsid) {
            if (eqNoCase(s, n, call)) return true;
        } else {
            size_t bl = baseLen(call);
            if (bl == n) {
                bool eq = true;
                for (size_t i = 0; i < n; i++)
                    if (toupper((unsigned char)s[i]) != toupper((unsigned char)call[i])) { eq = false; break; }
                if (eq) return true;
            }
        }
    }
    return false;
}

bool aprsWatchListValid(const char *list) {
    if (!list) return false;
    size_t n = strlen(list);
    if (n > 63) return false;
    for (size_t i = 0; i < n; i++) {
        char c = list[i];
        if (!(isalnum((unsigned char)c) || c == '-' || c == '/' || c == ',' || c == ' ')) return false;
        if ((unsigned char)c >= 0x80) return false;
    }
    return true;
}

// ---------------------------------------------------------------------
//  İstasyon tablosu
// ---------------------------------------------------------------------
void aprsTableInit(AprsTable &t) { memset(&t, 0, sizeof(t)); }

int aprsUpsert(AprsTable &t, const AprsPacket &p, double myLat, double myLon, int64_t now) {
    const char *key = p.isObject ? p.name : p.src;
    int idx = -1;
    for (int i = 0; i < t.n; i++)
        if (!strcmp(t.st[i].call, key)) { idx = i; break; }
    bool fresh = idx < 0;
    if (fresh) {
        if (t.n < APRS_MAX_ST) idx = t.n++;
        else {
            idx = 0;
            for (int i = 1; i < t.n; i++)
                if (t.st[i].lastHeard < t.st[idx].lastHeard) idx = i;
        }
        memset(&t.st[idx], 0, sizeof(AprsStation));
        strcpy(t.st[idx].call, key);
        t.st[idx].firstHeard = now;
    }
    AprsStation &s = t.st[idx];
    bool moved = false;
    if (!fresh) moved = gcDistanceKm(s.lat, s.lon, p.lat, p.lon) > 0.1;
    s.lat = p.lat;
    s.lon = p.lon;
    s.km = (float)gcDistanceKm(myLat, myLon, p.lat, p.lon);
    s.brg = (float)gcBearingDeg(myLat, myLon, p.lat, p.lon);
    s.speedKmh = p.speedKmh;
    s.course = p.course;
    s.symTable = p.symTable;
    s.symCode = p.symCode;
    s.fmt = p.fmt;
    s.moving = p.speedKmh > 0 || moved;
    s.lastHeard = now;
    strcpy(s.comment, p.comment);
    return idx;
}

int aprsExpire(AprsTable &t, int64_t now, uint32_t maxAgeSec) {
    int w = 0, removed = 0;
    for (int i = 0; i < t.n; i++) {
        if (now - t.st[i].lastHeard > (int64_t)maxAgeSec) { removed++; continue; }
        if (w != i) t.st[w] = t.st[i];
        w++;
    }
    t.n = w;
    return removed;
}

int aprsSorted(const AprsTable &t, uint8_t *idx, int max, bool byDist) {
    int n = t.n < max ? t.n : max;
    int all = t.n;
    // Önce tüm indeksler (en çok 64), ekleme sıralaması, sonra ilk n
    uint8_t tmp[APRS_MAX_ST];
    for (int i = 0; i < all; i++) tmp[i] = (uint8_t)i;
    for (int i = 1; i < all; i++) {
        uint8_t v = tmp[i];
        int j = i - 1;
        while (j >= 0) {
            const AprsStation &a = t.st[tmp[j]], &b = t.st[v];
            bool after = byDist ? (a.km > b.km) : (a.lastHeard < b.lastHeard);
            if (!after) break;
            tmp[j + 1] = tmp[j];
            j--;
        }
        tmp[j + 1] = v;
    }
    for (int i = 0; i < n; i++) idx[i] = tmp[i];
    return n;
}

bool aprsAlarmCheck(AprsStation &s, bool firstSeen, const AprsAlarmCfg &c, int64_t now) {
    bool wasInside = s.inside;
    bool in = c.radiusKm > 0 && s.km <= c.radiusKm;
    s.inside = in;
    if (!in) return false;
    if (c.excludeSelf && c.myCall && aprsSameBase(s.call, c.myCall)) return false;
    if (c.watch && c.watch[0] && !aprsWatchContains(c.watch, s.call)) return false;
    if (c.onlyMoving && !s.moving) return false;
    bool entered = firstSeen ? s.moving : !wasInside;
    if (!entered) return false;
    if (s.lastAlarm && now - s.lastAlarm < (int64_t)c.cooldownSec) return false;
    s.lastAlarm = now;
    return true;
}

static int clampI(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
uint16_t aprsClampRad(int v) { return (uint16_t)clampI(v, APRS_RAD_MIN, APRS_RAD_MAX); }
uint16_t aprsClampAl(int v) { return (uint16_t)clampI(v, 0, APRS_AL_MAX); }
uint16_t aprsClampCd(int v) { return (uint16_t)clampI(v, APRS_CD_MIN, APRS_CD_MAX); }
uint8_t  aprsClampAge(int v) { return (uint8_t)clampI(v, APRS_AGE_MIN, APRS_AGE_MAX); }

void aprsLoginLine(char *out, size_t n, const char *call, double lat, double lon, int radiusKm) {
    aprsLoginLineEx(out, n, call, -1, lat, lon, radiusKm, false);
}

void aprsLoginLineEx(char *out, size_t n, const char *call, int pass, double lat, double lon, int radiusKm,
                     bool msgFilter) {
    // APRS-IS girişinde çağrı yalnız A-Z 0-9 '-' (ör. "TA1KE/P" -> "TA1KE")
    char c[APRS_CALL_MAX];
    size_t k = 0;
    for (const char *p = call ? call : ""; *p && k + 1 < sizeof(c); ++p) {
        char ch = (char)toupper((unsigned char)*p);
        if (ch == '/') break;
        if (isalnum((unsigned char)ch) || ch == '-') c[k++] = ch;
    }
    c[k] = 0;
    if (!k) strcpy(c, "N0CALL");
    if (pass < 0 || pass > 32767) pass = -1;
    // Mesaj filtresi: temel çağrı (SSID'siz) + '*' -> tüm SSID'lere gelenler.
    // TA1KEA gibi fazlalıklar kodda (lib/aprsmsg amsgForMe) elenir.
    char g[APRS_CALL_MAX + 4] = "";
    if (msgFilter && strcmp(c, "N0CALL") != 0) {
        size_t b = 0;
        while (c[b] && c[b] != '-' && b + 1 < sizeof(c)) b++;
        if (b) snprintf(g, sizeof(g), " g/%.*s*", (int)b, c);
    }
    snprintf(out, n, "user %s pass %d vers TelsizPanosu 1.0 filter r/%.2f/%.2f/%d%s\r\n", c, pass, lat, lon,
             (int)aprsClampRad(radiusKm), g);
}
