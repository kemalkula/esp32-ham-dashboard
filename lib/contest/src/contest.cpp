// contest.cpp — DX yarışma takvimi, saf mantık. Bkz. contest.h
#include "contest.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------------
//  Yardımcılar
// ---------------------------------------------------------------------
// snprintf'i arka arkaya ekleme için: k her zaman n-1'i aşmaz
static void add(char *b, size_t n, size_t *k, const char *fmt, ...) {
    if (*k + 1 >= n) return;
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(b + *k, n - *k, fmt, ap);
    va_end(ap);
    if (r > 0) *k += (size_t)r;
    if (*k > n - 1) *k = n - 1;
}

static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static bool ieq(const char *a, const char *b) {
    while (*a && lower(*a) == lower(*b)) { a++; b++; }
    return lower(*a) == lower(*b);
}

static void copyStr(char *d, size_t n, const char *s) {      // UTF-8 karakteri bölmez
    size_t k = strlen(s);
    if (k > n - 1) {
        k = n - 1;
        while (k > 0 && ((unsigned char)s[k] & 0xC0) == 0x80) k--;
    }
    memcpy(d, s, k);
    d[k] = 0;
}

static int64_t floorDiv(int64_t a, int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

// Gregoryen takvim <-> gün sayısı (1970-01-01 = 0)
static int32_t daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const int yoe = y - era * 400;
    const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void ctCivil(int32_t day, int *y, int *m, int *d, int *wd) {
    int32_t z = day + 719468;
    const int32_t era = (z >= 0 ? z : z - 146096) / 146097;
    const int32_t doe = z - era * 146097;
    const int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int32_t mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yoe + era * 400 + (*m <= 2));
    *wd = (int)(((day % 7) + 11) % 7);                 // 1970-01-01 Perşembe (4)
}

int32_t ctDayNum(int64_t t, CtTzOff tz) { return (int32_t)floorDiv(t + (tz ? tz(t) : 0), 86400); }

// ---------------------------------------------------------------------
//  "Büyükler": kimlikler contestclock.com'un kendi kayıtlarından alındı
//  (2026-12-26 - 2027-12-25 aralığı); tahmin edilen kimlik yok.
// ---------------------------------------------------------------------
static const char *const BIG_IDS[] = {
    "cq-ww-ssb", "cq-ww-cw", "cq-ww-rtty", "cq-wpx-ssb", "cq-wpx-cw", "cq-wpx-rtty", "cq-160-cw", "cq-160-ssb",
    "arrl-dx-cw", "arrl-dx-ssb", "arrl-rtty-roundup", "arrl-10m", "arrl-160m", "arrl-iaru-hf",
    "wae-dx-cw", "wae-dx-ssb", "wae-dx-rtty", "darc-wag", "mrasz-ha-dx",
    "naqp-cw", "naqp-ssb", "naqp-rtty", "stew-perry", "rac-canada-winter", "rac-canada-day",
    "bartg-hf-rtty", "sartg-ww-rtty", "ww-digi", "jarl-aa-dx-cw", "jarl-aa-dx-phone", "jidx-cw", "jidx-phone",
    "ocdx-phone", "ocdx-cw", "srr-russian-dx", "uba-dx-ssb", "uba-dx-cw", "ref-coupe-du-ref-cw",
    "ref-coupe-du-ref-ssb", "sac-cw", "sac-ssb", "bfra-lz-dx", "frr-yo-dx-hf", "sp-dx-contest",
    "ok-om-dx-cw", "ok-om-dx-ssb", "pacc", "hrs-9a-dx", "ari-international-dx", "uska-helvetia", "rsgb-iota",
    "trac-ta-vhf-uhf",
};

bool ctIsBig(const char *id) {
    for (const char *b : BIG_IDS) if (!strcmp(b, id)) return true;
    return false;
}

// ---------------------------------------------------------------------
//  Tablo
// ---------------------------------------------------------------------
void ctTableClear(CtTable &t) {
    t.n = t.dropped = 0;
    t.fetchedAt = 0;
    t.fromDay = 0;
    t.days = 0;
}

bool ctAddRec(CtTable &t, const CtRec &r) {
    for (int i = t.n - 1; i >= 0; i--)
        if (t.r[i].start == r.start && !strcmp(t.r[i].id, r.id)) return false;
    if (t.n >= CT_MAX_REC) { t.dropped++; return false; }
    t.r[t.n] = r;
    if (ctIsBig(r.id)) t.r[t.n].flags |= CT_F_BIG;
    t.n++;
    return true;
}

static int cmpRec(const void *a, const void *b) {
    const CtRec &x = *(const CtRec *)a, &y = *(const CtRec *)b;
    if (x.start != y.start) return x.start < y.start ? -1 : 1;
    if (x.end != y.end) return x.end < y.end ? -1 : 1;
    return strcmp(x.name, y.name);
}

void ctSort(CtTable &t) {
    // Yanıt zaten sıralı gelir: gereksiz qsort (ve kayıt takası) yapılmasın
    for (int i = 1; i < t.n; i++)
        if (cmpRec(&t.r[i - 1], &t.r[i]) > 0) { qsort(t.r, (size_t)t.n, sizeof(CtRec), cmpRec); return; }
}

void ctMergeOngoing(CtTable &to, const CtTable &old, int64_t now) {
    const int64_t from = (int64_t)to.fromDay * 86400;
    for (int i = 0; i < old.n; i++)
        if (old.r[i].start < from && old.r[i].end > now) ctAddRec(to, old.r[i]);
    ctSort(to);
}

// ---------------------------------------------------------------------
//  Alan çeviriciler
// ---------------------------------------------------------------------
uint16_t ctModeBit(const char *s) {
    if (ieq(s, "CW")) return CT_M_CW;
    if (ieq(s, "SSB") || ieq(s, "Phone")) return CT_M_SSB;
    if (ieq(s, "AM")) return CT_M_AM;
    if (ieq(s, "FM")) return CT_M_FM;
    if (ieq(s, "RTTY")) return CT_M_RTTY;
    if (ieq(s, "FT8/FT4") || ieq(s, "FT8") || ieq(s, "FT4")) return CT_M_FT;
    if (ieq(s, "Digital") || ieq(s, "PSK") || ieq(s, "PSK31") || ieq(s, "PSK63")) return CT_M_DIG;
    if (ieq(s, "Mixed")) return CT_M_MIX;
    return CT_M_OTHER;
}

struct BandName { const char *api, *txt; uint8_t cm; };
static const BandName BANDS[CTB_COUNT] = {
    {"160m", "160", 0}, {"80m", "80", 0}, {"60m", "60", 0}, {"40m", "40", 0}, {"30m", "30", 0}, {"20m", "20", 0},
    {"17m", "17", 0}, {"15m", "15", 0}, {"12m", "12", 0}, {"10m", "10", 0}, {"6m", "6", 0}, {"4m", "4", 0},
    {"2m", "2", 0}, {"1.25m", "1.25", 0}, {"70cm", "70", 1}, {"33cm", "33", 1}, {"23cm", "23", 1},
    {"13cm", "13", 1}, {"9cm", "9", 1}, {"6cm", "6", 1}, {"3cm", "3", 1}, {"1.2cm", "1.2", 1}, {"", "", 1},
};

uint32_t ctBandBit(const char *s) {
    for (int i = 0; i < CTB_OTHER; i++) if (ieq(s, BANDS[i].api)) return 1UL << i;
    return 1UL << CTB_OTHER;
}

static bool digits(const char *&s, int k, int *v) {
    int x = 0;
    for (int i = 0; i < k; i++) {
        if (s[i] < '0' || s[i] > '9') return false;
        x = x * 10 + (s[i] - '0');
    }
    s += k;
    *v = x;
    return true;
}

bool ctParseIso(const char *s, int64_t *out) {
    int Y, M, D, h = 0, m = 0, sec = 0;
    if (!digits(s, 4, &Y) || *s++ != '-' || !digits(s, 2, &M) || *s++ != '-' || !digits(s, 2, &D)) return false;
    if (Y < 1970 || Y > 2105 || M < 1 || M > 12 || D < 1) return false;
    static const uint8_t md[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (Y % 4 == 0 && Y % 100 != 0) || Y % 400 == 0;
    if (D > md[M - 1] + (M == 2 && leap ? 1 : 0)) return false;
    int off = 0;
    if (*s) {
        if (*s != 'T' && *s != ' ') return false;
        s++;
        if (!digits(s, 2, &h) || *s++ != ':' || !digits(s, 2, &m)) return false;
        if (*s == ':') { s++; if (!digits(s, 2, &sec)) return false; }
        if (*s == '.') { s++; while (*s >= '0' && *s <= '9') s++; }
        if (*s == 'Z') s++;
        else if (*s == '+' || *s == '-') {
            const int sg = *s++ == '-' ? -1 : 1;
            int oh, om;
            if (!digits(s, 2, &oh)) return false;
            if (*s == ':') s++;
            if (!digits(s, 2, &om) || oh > 14 || om > 59) return false;
            off = sg * (oh * 3600 + om * 60);
        }
        if (*s) return false;
        if (h > 24 || m > 59 || sec > 60 || (h == 24 && (m || sec))) return false;   // 24:00 = ertesi gün 00:00
    }
    *out = (int64_t)daysFromCivil(Y, M, D) * 86400 + h * 3600 + m * 60 + sec - off;
    return true;
}

// 0xC0-0x17F: fontta olmayan aksanlı harf -> düz harf; '*' = fontta var, aynen
static const char LATIN[] =
    "AAAAAAA*EEEEIIIIDNOOOO*xOUUU*YTsaaaaaaa*eeeeiiiidnoooo*/ouuu*yty"
    "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGg**GgGgHhHhIiIiIiIi**IiJjKkkLlLlLlL"
    "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSs**SsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
static_assert(sizeof(LATIN) == 193, "harf tablosu 0xC0-0x17F");

void ctPutCp(char *buf, size_t cap, uint16_t *n, uint32_t cp) {
    if (cp == '\n' || cp == '\r' || cp == '\t' || cp == 0xA0) cp = ' ';
    if (cp < 0x20 || cp == 0x7F) return;
    if (cp >= 0x80) {
        if (cp >= 0xC0 && cp < 0x180) {
            const char c = LATIN[cp - 0xC0];
            if (c != '*') cp = (unsigned char)c;
        } else if (cp >= 0x2010 && cp <= 0x2015) cp = '-';
        else if (cp == 0x2018 || cp == 0x2019 || cp == 0xB4) cp = '\'';
        else if (cp == 0x201C || cp == 0x201D || cp == 0xAB || cp == 0xBB) cp = '"';
        else if (cp == 0x2022) cp = 0xB7;
        else if (cp != 0xB0 && cp != 0xB1 && cp != 0xB7) cp = '?';
    }
    if (cp < 0x80) {
        if ((size_t)*n + 1 < cap) buf[(*n)++] = (char)cp;
    } else if ((size_t)*n + 2 < cap) {                 // buraya yalnız iki baytlık karakterler gelir
        buf[(*n)++] = (char)(0xC0 | (cp >> 6));
        buf[(*n)++] = (char)(0x80 | (cp & 0x3F));
    }
}

// ---------------------------------------------------------------------
//  Akış ayrıştırıcı
// ---------------------------------------------------------------------
enum : uint8_t { ST_VAL = 0, ST_VAL_OR_END, ST_KEY, ST_KEY_OR_END, ST_COLON, ST_NEXT, ST_DONE };
enum : uint8_t { LX_NONE = 0, LX_STR, LX_ESC, LX_U, LX_LIT };

void ctParseInit(CtParser &p, CtTable &t, int64_t now, CtTzOff tz) {
    memset(&p, 0, sizeof(p));
    p.t = &t;
    p.now = now;
    p.tz = tz;
    p.count = -1;
    ctTableClear(t);
}

static void emitCp(CtParser &p, uint32_t cp) {
    if (p.hiSur) {                                     // eşi gelmeyen yüksek vekil
        p.hiSur = 0;
        emitCp(p, '?');
    }
    if (p.isKey) ctPutCp(p.key, sizeof(p.key), &p.keyN, cp);
    else         ctPutCp(p.val, sizeof(p.val), &p.valN, cp);
}

static void recBegin(CtParser &p) {
    memset(&p.cur, 0, sizeof(p.cur));
    p.rolling = false;
    p.have = 0;
}

static void recEnd(CtParser &p) {
    p.seen++;
    CtRec &r = p.cur;
    if ((p.have & 12) == 12 && (p.rolling || (p.have & 3) != 3)) {
        // Herkesin kendi yerel saatinde başlayan yarışma: duvar saati bizim dilimde
        r.start = p.tStartW - (p.tz ? p.tz(p.tStartW) : 0);
        r.end = p.tEndW - (p.tz ? p.tz(p.tEndW) : 0);
        r.flags |= CT_F_ROLLING;
    } else if ((p.have & 3) == 3) {
        r.start = p.tStart;
        r.end = p.tEnd;
    } else { p.skipped++; return; }
    if (!r.id[0] || r.end <= r.start || r.start < 0) { p.skipped++; return; }
    if (r.end <= p.now) { p.ended++; return; }
    if (!r.name[0]) copyStr(r.name, sizeof(r.name), r.id);
    ctAddRec(*p.t, r);
}

static void onValue(CtParser &p, bool isStr) {
    p.val[p.valN] = 0;
    if (p.depth == 1 && !strcmp(p.key, "count") && !isStr) { p.count = atol(p.val); return; }
    if (!p.inOcc) return;
    if (p.depth == 4 && p.stk[3] == '[' && isStr) {
        if (!strcmp(p.key, "modes")) p.cur.modes |= ctModeBit(p.val);
        else if (!strcmp(p.key, "bands")) p.cur.bands |= ctBandBit(p.val);
        return;
    }
    if (p.depth != 3) return;
    if (!strcmp(p.key, "local_rolling")) { p.rolling = !isStr && !strcmp(p.val, "true"); return; }
    if (!isStr) return;                                // null: alan yok sayılır
    if (!strcmp(p.key, "contest_id"))      copyStr(p.cur.id, sizeof(p.cur.id), p.val);
    else if (!strcmp(p.key, "name"))       copyStr(p.cur.name, sizeof(p.cur.name), p.val);
    else if (!strcmp(p.key, "sponsor"))    copyStr(p.cur.sponsor, sizeof(p.cur.sponsor), p.val);
    else if (!strcmp(p.key, "start"))      { if (ctParseIso(p.val, &p.tStart))  p.have |= 1; }
    else if (!strcmp(p.key, "end"))        { if (ctParseIso(p.val, &p.tEnd))    p.have |= 2; }
    else if (!strcmp(p.key, "start_wall")) { if (ctParseIso(p.val, &p.tStartW)) p.have |= 4; }
    else if (!strcmp(p.key, "end_wall"))   { if (ctParseIso(p.val, &p.tEndW))   p.have |= 8; }
    else if (!strcmp(p.key, "log_due"))    { if (!ctParseIso(p.val, &p.cur.logDue)) p.cur.logDue = 0; }
}

static void afterValue(CtParser &p) { p.st = p.depth ? ST_NEXT : ST_DONE; }

static bool litOk(const char *s) {
    if (!strcmp(s, "true") || !strcmp(s, "false") || !strcmp(s, "null")) return true;
    if (*s == '-') s++;
    if (*s < '0' || *s > '9') return false;
    for (; *s; s++)
        if (!((*s >= '0' && *s <= '9') || *s == '.' || *s == 'e' || *s == 'E' || *s == '+' || *s == '-')) return false;
    return true;
}

static bool openC(CtParser &p, char c) {
    if (p.depth == 0 && c != '{') return false;
    if (p.depth >= CT_JSON_DEPTH) return false;
    if (c == '[' && p.depth == 1 && !strcmp(p.key, "occurrences")) p.inOcc = p.sawOcc = true;
    p.stk[p.depth++] = c;
    if (c == '{' && p.inOcc && p.depth == 3) recBegin(p);
    p.st = c == '{' ? ST_KEY_OR_END : ST_VAL_OR_END;
    return true;
}

static bool closeC(CtParser &p, char c) {
    if (!p.depth || p.stk[p.depth - 1] != (c == '}' ? '{' : '[')) return false;
    if (p.inOcc && p.depth == 3 && c == '}') recEnd(p);
    if (p.inOcc && p.depth == 2) p.inOcc = false;
    p.depth--;
    afterValue(p);
    return true;
}

static bool structural(CtParser &p, char c) {
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') return true;
    switch (p.st) {
    case ST_KEY_OR_END:
        if (c == '}') return closeC(p, c);
        // fallthrough
    case ST_KEY:
        if (c != '"') return false;
        p.lex = LX_STR;
        p.isKey = true;
        p.keyN = 0;
        return true;
    case ST_COLON:
        if (c != ':') return false;
        p.st = ST_VAL;
        return true;
    case ST_NEXT:
        if (c == ',') { p.st = p.stk[p.depth - 1] == '{' ? ST_KEY : ST_VAL; return true; }
        return (c == '}' || c == ']') && closeC(p, c);
    case ST_VAL_OR_END:
        if (c == ']') return closeC(p, c);
        // fallthrough
    case ST_VAL:
        if (c == '{' || c == '[') return openC(p, c);
        if (!p.depth) return false;                    // kök nesne olmalı
        p.isKey = false;
        p.valN = 0;
        if (c == '"') { p.lex = LX_STR; return true; }
        p.lex = LX_LIT;
        p.val[p.valN++] = c;
        return true;
    default:
        return false;                                  // kökten sonra yalnız boşluk
    }
}

static bool feed1(CtParser &p, unsigned char c) {
    if (p.lex == LX_STR) {
        if (p.u8need) {
            if ((c & 0xC0) == 0x80) {
                p.cp = (p.cp << 6) | (c & 0x3Fu);
                if (--p.u8need == 0) emitCp(p, p.cp);
                return true;
            }
            p.u8need = 0;                              // yarım UTF-8: '?' koy, c'yi yeniden değerlendir
            emitCp(p, '?');
        }
        if (c == '"') {
            if (p.hiSur) { p.hiSur = 0; emitCp(p, '?'); }
            p.lex = LX_NONE;
            if (p.isKey) { p.key[p.keyN] = 0; p.st = ST_COLON; }
            else { onValue(p, true); afterValue(p); }
        } else if (c == '\\') p.lex = LX_ESC;
        else if (c < 0x20) return false;
        else if (c < 0x80) emitCp(p, c);
        else if ((c & 0xE0) == 0xC0) { p.cp = c & 0x1Fu; p.u8need = 1; }
        else if ((c & 0xF0) == 0xE0) { p.cp = c & 0x0Fu; p.u8need = 2; }
        else if ((c & 0xF8) == 0xF0) { p.cp = c & 0x07u; p.u8need = 3; }
        else emitCp(p, '?');
        return true;
    }
    if (p.lex == LX_ESC) {
        p.lex = LX_STR;
        switch (c) {
        case '"': case '\\': case '/': emitCp(p, c); return true;
        case 'b': case 'f': case 'n': case 'r': case 't': emitCp(p, ' '); return true;
        case 'u': p.lex = LX_U; p.uleft = 4; p.cp = 0; return true;
        default: return false;
        }
    }
    if (p.lex == LX_U) {
        const char l = lower((char)c);
        uint32_t v;
        if (l >= '0' && l <= '9') v = (uint32_t)(l - '0');
        else if (l >= 'a' && l <= 'f') v = (uint32_t)(l - 'a' + 10);
        else return false;
        p.cp = (p.cp << 4) | v;
        if (--p.uleft) return true;
        p.lex = LX_STR;
        const uint32_t cp = p.cp;
        if (cp >= 0xD800 && cp <= 0xDBFF) {
            if (p.hiSur) { p.hiSur = 0; emitCp(p, '?'); }
            p.hiSur = cp;
        } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
            const uint32_t hi = p.hiSur;
            p.hiSur = 0;
            emitCp(p, hi ? 0x10000 + ((hi - 0xD800) << 10) + (cp - 0xDC00) : (uint32_t)'?');
        } else emitCp(p, cp);
        return true;
    }
    if (p.lex == LX_LIT) {
        if (c != ',' && c != '}' && c != ']' && c != ' ' && c != '\t' && c != '\r' && c != '\n') {
            if (p.valN >= 32) return false;
            p.val[p.valN++] = (char)c;
            return true;
        }
        p.val[p.valN] = 0;
        if (!litOk(p.val)) return false;
        p.lex = LX_NONE;
        onValue(p, false);
        afterValue(p);
    }
    return structural(p, (char)c);
}

bool ctParseFeed(CtParser &p, const char *d, size_t n) {
    for (size_t i = 0; i < n && !p.err; i++)
        if (!feed1(p, (unsigned char)d[i])) p.err = true;
    return !p.err;
}

bool ctParseFinish(CtParser &p) {
    ctSort(*p.t);
    return !p.err && p.st == ST_DONE && p.sawOcc && p.seen > p.skipped && (p.count < 0 || p.count == p.seen);
}

// ---------------------------------------------------------------------
//  İstek
// ---------------------------------------------------------------------
bool ctBuildUrl(char *out, size_t n, const char *base, int64_t now, uint16_t days) {
    const int32_t today = ctDayNum(now, nullptr);
    int y1, m1, d1, y2, m2, d2, wd;
    ctCivil(today - CT_BACK_DAYS, &y1, &m1, &d1, &wd);
    ctCivil(today + days + 1, &y2, &m2, &d2, &wd);     // +1: yerel gün UTC'den ileride olabilir
    int k = snprintf(out, n, "%s?from=%04d-%02d-%02d&to=%04d-%02d-%02d", base, y1, m1, d1, y2, m2, d2);
    return k > 0 && (size_t)k < n;
}

uint16_t ctBackoffMin(int fails, bool refused) {
    if (refused) return 720;                           // sunucu reddetti (403/429): üsteleme
    static const uint16_t w[] = {5, 15, 60, 180, 360};
    if (fails < 1) fails = 1;
    return w[fails > 5 ? 4 : fails - 1];
}

bool ctFetchNeeded(int64_t now, int64_t at, uint16_t have, uint16_t want) {
    return at <= 0 || at > now + 3600 || now - at >= 86400 || have < want;
}

// ---------------------------------------------------------------------
//  Ayar sınırları
// ---------------------------------------------------------------------
const uint16_t CT_DAYS_OPT[5] = {7, 14, 31, 62, 92};
const char *const CT_DAYS_TXT[5] = {"1 hafta", "2 hafta", "1 ay", "2 ay", "3 ay"};
const uint16_t CT_REM_OPT[3] = {0, 60, 1440};
const char *const CT_REM_TXT[3] = {"Kapalı", "1 saat önce", "1 gün önce"};

int ctDaysIdx(long v) {
    for (int i = 0; i < 5; i++) if (CT_DAYS_OPT[i] == v) return i;
    return -1;
}
int ctRemIdx(long v) {
    for (int i = 0; i < 3; i++) if (CT_REM_OPT[i] == v) return i;
    return -1;
}

// ---------------------------------------------------------------------
//  Görünüm
// ---------------------------------------------------------------------
uint8_t ctModeClass(uint16_t m) {
    if (m & CT_M_MIX) return CTC_MIXED;
    const int k = ((m & CT_M_CW) != 0) + ((m & CT_M_VOICE) != 0) + ((m & CT_M_DATA) != 0);
    if (k > 1) return CTC_MIXED;
    return m & CT_M_CW ? CTC_CW : m & CT_M_VOICE ? CTC_SSB : m & CT_M_DATA ? CTC_DIG : CTC_NONE;
}

bool ctModeMatch(uint16_t m, uint8_t f) {
    if (f == CTF_ALL || (m & CT_M_MIX)) return true;
    return (m & (f == CTF_CW ? CT_M_CW : f == CTF_SSB ? CT_M_VOICE : CT_M_DATA)) != 0;
}

int ctViewBuild(const CtTable &t, const CtFilter &f, int64_t now, CtTzOff tz, uint16_t *idx, int max, int *noBand) {
    int n = 0, nb = 0;
    const int32_t last = ctDayNum(now, tz) + f.days;
    for (int i = 0; i < t.n; i++) {
        const CtRec &r = t.r[i];
        if (r.end <= now) continue;
        if (ctDayNum(r.start, tz) > last) break;       // tablo başlangıca göre sıralı
        if (f.big && !(r.flags & CT_F_BIG)) continue;
        if (!ctModeMatch(r.modes, f.mode)) continue;
        if (f.band >= 0) {
            if (!r.bands) { nb++; continue; }
            if (!(r.bands & (1UL << f.band))) continue;
        }
        if (n < max) idx[n++] = (uint16_t)i;
    }
    if (noBand) *noBand = nb;
    return n;
}

int32_t ctGroupDay(const CtRec &r, int64_t now, CtTzOff tz) {
    const int32_t d = ctDayNum(r.start, tz), t = ctDayNum(now, tz);
    return d < t ? t : d;
}

static const char *const DAYS[7] = {"Paz", "Pzt", "Sal", "Çar", "Per", "Cum", "Cmt"};
static const char *const MONS[12] = {"Oca", "Şub", "Mar", "Nis", "May", "Haz", "Tem", "Ağu", "Eyl", "Eki", "Kas", "Ara"};

void ctFmtDay(char *b, size_t n, int32_t day) {
    int y, m, d, wd;
    ctCivil(day, &y, &m, &d, &wd);
    snprintf(b, n, "%s %s", MONS[m - 1], DAYS[wd]);
}

struct Wall { int d, m, wd, hh, mm; int32_t day; };
static Wall wall(int64_t t, CtTzOff tz) {
    Wall w;
    const int64_t l = t + (tz ? tz(t) : 0);
    w.day = (int32_t)floorDiv(l, 86400);
    const int s = (int)(l - (int64_t)w.day * 86400);
    int y;
    ctCivil(w.day, &y, &w.m, &w.d, &w.wd);
    w.hh = s / 3600;
    w.mm = s / 60 % 60;
    return w;
}

void ctFmtWhen(char *b, size_t n, int64_t t, CtTzOff tz) {
    const Wall w = wall(t, tz);
    snprintf(b, n, "%02d.%02d %02d:%02d", w.d, w.m, w.hh, w.mm);
}

void ctFmtRange(char *b, size_t n, const CtRec &r, CtTzOff tz) {
    const Wall a = wall(r.start, tz), e = wall(r.end, tz);
    size_t k = 0;
    add(b, n, &k, "%s %02d.%02d %02d:%02d - ", DAYS[a.wd], a.d, a.m, a.hh, a.mm);
    if (a.day != e.day) add(b, n, &k, "%s %02d.%02d ", DAYS[e.wd], e.d, e.m);
    add(b, n, &k, "%02d:%02d", e.hh, e.mm);
}

void ctFmtModes(char *b, size_t n, uint16_t m) {
    static const struct { uint16_t bit; const char *txt; } T[] = {
        {CT_M_CW, "CW"}, {CT_M_SSB, "SSB"}, {CT_M_AM, "AM"}, {CT_M_FM, "FM"},
        {CT_M_RTTY, "RTTY"}, {CT_M_FT, "FT8/FT4"}, {CT_M_DIG, "Dijital"}, {CT_M_OTHER, "diğer"},
    };
    size_t k = 0;
    b[0] = 0;
    if (m & CT_M_MIX) { add(b, n, &k, "Karışık"); return; }
    if ((m & CT_M_DIG) && (m & CT_M_FT)) m &= (uint16_t)~CT_M_DIG;   // "FT8/FT4 Dijital" yerine kısa
    for (const auto &e : T) if (m & e.bit) add(b, n, &k, "%s%s", k ? " " : "", e.txt);
    if (!k) add(b, n, &k, "?");
}

void ctFmtBands(char *b, size_t n, uint32_t bands) {
    size_t k = 0;
    b[0] = 0;
    for (int cm = 0; cm < 2; cm++) {
        bool any = false;
        for (int i = 0; i < CTB_OTHER; i++) {
            if (BANDS[i].cm != cm || !(bands & (1UL << i))) continue;
            add(b, n, &k, "%s%s", k ? " " : "", BANDS[i].txt);
            any = true;
        }
        if (any) add(b, n, &k, cm ? " cm" : " m");
    }
    if (bands & (1UL << CTB_OTHER)) add(b, n, &k, "%s", k ? " +" : "diğer");
    if (!k) add(b, n, &k, "?");
}

// "42 dk", "14 sa", "7 gün": 1 saatin altı yukarı, üstü aşağı yuvarlanır
static void fmtSpan(char *b, size_t n, int64_t s) {
    const int64_t m = (s + 59) / 60;
    if (m < 60) snprintf(b, n, "%d dk", (int)m);
    else if (m < 48 * 60) snprintf(b, n, "%d sa", (int)(m / 60));
    else snprintf(b, n, "%d gün", (int)(m / 1440));
}

void ctFmtStatus(char *b, size_t n, const CtRec &r, int64_t now) {
    char s[16];
    if (now >= r.end) { snprintf(b, n, "BİTTİ"); return; }
    if (now >= r.start) {
        fmtSpan(s, sizeof(s), r.end - now);
        snprintf(b, n, "SÜRÜYOR, %s kaldı", s);
        return;
    }
    fmtSpan(s, sizeof(s), r.start - now);
    snprintf(b, n, "%s sonra", s);
}

void ctFmtReminder(char *b, size_t n, const CtRec &r, int64_t now, CtTzOff tz, const char *tzName) {
    char s[16];
    fmtSpan(s, sizeof(s), r.start - now);
    const Wall w = wall(r.start, tz);
    snprintf(b, n, "Yarışma %s sonra (%02d.%02d %02d:%02d %s): %s", s, w.d, w.m, w.hh, w.mm, tzName, r.name);
}

// ---------------------------------------------------------------------
//  Flash önbelleği
// ---------------------------------------------------------------------
uint32_t ctCrc32(const uint8_t *d, size_t n, uint32_t crc) {
    static const uint32_t T[16] = {0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158,
                                   0x5005713C, 0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4,
                                   0xA00AE278, 0xBDBDF21C};
    crc = ~crc;
    for (size_t i = 0; i < n; i++) {
        crc ^= d[i];
        crc = T[crc & 15] ^ (crc >> 4);
        crc = T[crc & 15] ^ (crc >> 4);
    }
    return ~crc;
}

static void w32(uint8_t *&p, uint32_t v) { for (int i = 0; i < 4; i++) *p++ = (uint8_t)(v >> (8 * i)); }
static uint32_t r32(const uint8_t *&p) {
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) v |= (uint32_t)*p++ << (8 * i);
    return v;
}

size_t ctPack(const CtTable &t, uint8_t *b, size_t cap) {
    uint8_t *p = b;
    for (int i = 0; i < t.n; i++) {
        const CtRec &r = t.r[i];
        const size_t a = strlen(r.id) + 1, c = strlen(r.name) + 1, d = strlen(r.sponsor) + 1;
        if ((size_t)(p - b) + 19 + a + c + d > cap) return 0;
        w32(p, (uint32_t)r.start);
        w32(p, (uint32_t)r.end);
        w32(p, (uint32_t)r.logDue);
        w32(p, r.bands);
        *p++ = (uint8_t)r.modes;
        *p++ = (uint8_t)(r.modes >> 8);
        *p++ = r.flags;
        memcpy(p, r.id, a); p += a;
        memcpy(p, r.name, c); p += c;
        memcpy(p, r.sponsor, d); p += d;
    }
    return (size_t)(p - b);
}

static bool rStr(const uint8_t *&p, const uint8_t *e, char *out, size_t cap) {
    const void *z = memchr(p, 0, (size_t)(e - p));
    if (!z) return false;
    const size_t k = (size_t)((const uint8_t *)z - p) + 1;
    if (k > cap) return false;
    memcpy(out, p, k);
    p += k;
    return true;
}

bool ctUnpack(CtTable &t, const uint8_t *b, size_t n, int count) {
    ctTableClear(t);
    if (count < 0 || count > CT_MAX_REC) return false;
    const uint8_t *p = b, *e = b + n;
    for (int i = 0; i < count; i++) {
        CtRec &r = t.r[i];
        memset(&r, 0, sizeof(r));
        if (e - p < 19) { t.n = 0; return false; }
        r.start = r32(p);
        r.end = r32(p);
        r.logDue = r32(p);
        r.bands = r32(p);
        r.modes = (uint16_t)(p[0] | (p[1] << 8));
        r.flags = p[2];
        p += 3;
        if (!rStr(p, e, r.id, sizeof(r.id)) || !rStr(p, e, r.name, sizeof(r.name)) ||
            !rStr(p, e, r.sponsor, sizeof(r.sponsor))) { t.n = 0; return false; }
        // "Büyükler" tablosu yazılımla değişebilir: önbellekteki bayrağa güvenme
        r.flags = (uint8_t)((r.flags & ~CT_F_BIG) | (ctIsBig(r.id) ? CT_F_BIG : 0));
        t.n = i + 1;
    }
    if (p != e) { t.n = 0; return false; }
    return true;
}

#define CT_MAGIC 0x314B5443u                           // "CTK1" (biçim değişirse artır)

static uint32_t hdrCrc(const CtCacheHdr &h) { return ctCrc32((const uint8_t *)&h, offsetof(CtCacheHdr, hcrc)); }

void ctHdrMake(CtCacheHdr &h, const CtTable &t, uint32_t seq, uint32_t len, uint32_t crc, uint32_t wroteAt) {
    memset(&h, 0, sizeof(h));
    h.magic = CT_MAGIC;
    h.seq = seq;
    h.len = len;
    h.crc = crc;
    h.count = (uint32_t)t.n;
    h.days = t.days;
    h.fetchedAt = (uint32_t)t.fetchedAt;
    h.wroteAt = wroteAt;
    h.fromDay = t.fromDay;
    h.hcrc = hdrCrc(h);
}

bool ctHdrOk(const CtCacheHdr &h, uint32_t maxLen) {
    return h.magic == CT_MAGIC && h.hcrc == hdrCrc(h) && h.len <= maxLen && h.count <= CT_MAX_REC;
}

int ctHdrPick(const CtCacheHdr h[2], uint32_t maxLen) {
    const bool a = ctHdrOk(h[0], maxLen), b = ctHdrOk(h[1], maxLen);
    if (a && b) return (int32_t)(h[1].seq - h[0].seq) > 0 ? 1 : 0;
    return a ? 0 : b ? 1 : -1;
}

// ---------------------------------------------------------------------
//  Yıldızlar ve hatırlatma
// ---------------------------------------------------------------------
int ctStarFind(const CtStars &s, const char *id) {
    for (int i = 0; i < s.n; i++) if (!strcmp(s.s[i].id, id)) return i;
    return -1;
}

int ctStarToggle(CtStars &s, const char *id) {
    const int k = ctStarFind(s, id);
    if (k >= 0) {
        s.n--;
        for (int i = k; i < s.n; i++) s.s[i] = s.s[i + 1];
        return 0;
    }
    if (s.n >= CT_STAR_MAX) return -1;
    memset(&s.s[s.n], 0, sizeof(CtStar));
    copyStr(s.s[s.n].id, CT_ID_MAX, id);
    s.n++;
    return 1;
}

bool ctStarsLoad(CtStars &s, const void *blob, size_t n) {
    s.n = 0;
    if (!blob || n % sizeof(CtStar) || n > sizeof(s.s)) return false;
    memcpy(s.s, blob, n);
    const int k = (int)(n / sizeof(CtStar));
    for (int i = 0; i < k; i++)
        if (!s.s[i].id[0] || !memchr(s.s[i].id, 0, CT_ID_MAX)) return false;
    s.n = k;
    return true;
}

int ctReminderNext(const CtTable &t, CtStars &s, int64_t now, uint16_t leadMin) {
    if (!leadMin || !s.n) return -1;
    for (int i = 0; i < t.n; i++) {
        const CtRec &r = t.r[i];
        if (r.start <= now) continue;
        if (r.start - now > (int64_t)leadMin * 60) break;      // sıralı: gerisi daha ileride
        const int k = ctStarFind(s, r.id);
        // Aynı kimlik haftada birkaç kez olabilir: yalnız daha sonraki başlangıç yeni sayılır
        if (k < 0 || r.start <= (int64_t)s.s[k].remStart) continue;
        s.s[k].remStart = (uint32_t)r.start;
        return i;
    }
    return -1;
}
