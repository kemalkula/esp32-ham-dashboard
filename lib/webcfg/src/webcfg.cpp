// webcfg.cpp — web şifre kuralları + düz JSON ayrıştırıcı (bkz. webcfg.h)
#include "webcfg.h"
#include <string.h>

bool wcPassLenOk(size_t n) { return n == 0 || (n >= WC_PASS_MIN && n <= WC_PASS_MAX); }
bool wcAuthRequired(const char *pass) { return pass && pass[0]; }
bool wcDangerAllowed(const char *pass) { return wcAuthRequired(pass); }

// ---------------------------------------------------------------------
namespace {

struct P {
    const char *s;
    size_t n, i;
};

void ws(P &p) {
    while (p.i < p.n && (p.s[p.i] == ' ' || p.s[p.i] == '\t' || p.s[p.i] == '\r' || p.s[p.i] == '\n')) p.i++;
}

int hex4(P &p, uint32_t *out) {
    if (p.i + 4 > p.n) return WCJ_SYNTAX;
    uint32_t v = 0;
    for (int k = 0; k < 4; k++) {
        char c = p.s[p.i++];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (uint32_t)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (uint32_t)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (uint32_t)(c - 'A' + 10);
        else return WCJ_SYNTAX;
    }
    *out = v;
    return WCJ_OK;
}

// UTF-8 yaz; yer yoksa WCJ_TOO_LONG. out == nullptr: yalnız atla.
int put(char *out, size_t cap, size_t *len, uint32_t cp) {
    char b[4];
    size_t k;
    if (cp < 0x80) { b[0] = (char)cp; k = 1; }
    else if (cp < 0x800) { b[0] = (char)(0xC0 | (cp >> 6)); b[1] = (char)(0x80 | (cp & 0x3F)); k = 2; }
    else if (cp < 0x10000) { b[0] = (char)(0xE0 | (cp >> 12)); b[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); b[2] = (char)(0x80 | (cp & 0x3F)); k = 3; }
    else { b[0] = (char)(0xF0 | (cp >> 18)); b[1] = (char)(0x80 | ((cp >> 12) & 0x3F)); b[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); b[3] = (char)(0x80 | (cp & 0x3F)); k = 4; }
    if (!out) return WCJ_OK;
    if (*len + k >= cap) return WCJ_TOO_LONG;
    memcpy(out + *len, b, k);
    *len += k;
    return WCJ_OK;
}

// p.s[p.i] == '"' iken çağrılır. out == nullptr: yalnız atla.
int str(P &p, char *out, size_t cap) {
    size_t len = 0;
    p.i++;   // açılış tırnağı
    while (p.i < p.n) {
        unsigned char c = (unsigned char)p.s[p.i++];
        if (c == '"') {
            if (out) out[len] = 0;
            return WCJ_OK;
        }
        if (c < 0x20) return WCJ_SYNTAX;   // kaçışsız denetim karakteri
        if (c != '\\') {
            if (out) {
                if (len + 1 >= cap) return WCJ_TOO_LONG;
                out[len++] = (char)c;
            }
            continue;
        }
        if (p.i >= p.n) return WCJ_SYNTAX;
        char e = p.s[p.i++];
        uint32_t cp;
        switch (e) {
            case '"': cp = '"'; break;
            case '\\': cp = '\\'; break;
            case '/': cp = '/'; break;
            case 'b': cp = 8; break;
            case 'f': cp = 12; break;
            case 'n': cp = 10; break;
            case 'r': cp = 13; break;
            case 't': cp = 9; break;
            case 'u': {
                int r = hex4(p, &cp);
                if (r) return r;
                if (cp >= 0xD800 && cp <= 0xDBFF) {          // yüksek vekil: düşüğü şart
                    uint32_t lo;
                    if (p.i + 2 > p.n || p.s[p.i] != '\\' || p.s[p.i + 1] != 'u') return WCJ_SYNTAX;
                    p.i += 2;
                    if ((r = hex4(p, &lo)) != 0) return r;
                    if (lo < 0xDC00 || lo > 0xDFFF) return WCJ_SYNTAX;
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    return WCJ_SYNTAX;                        // yalnız düşük vekil
                }
                if (cp == 0) return WCJ_SYNTAX;               // \u0000 metni keserdi
                break;
            }
            default: return WCJ_SYNTAX;
        }
        int r = put(out, cap, &len, cp);
        if (r) return r;
    }
    return WCJ_SYNTAX;   // kapanmayan metin
}

bool lit(P &p, const char *w) {
    size_t k = strlen(w);
    if (p.i + k > p.n || memcmp(p.s + p.i, w, k) != 0) return false;
    p.i += k;
    return true;
}

// Sayı: -?[0-9]+(\.[0-9]+)?([eE][+-]?[0-9]+)?  (ham metin out'a)
int num(P &p, char *out, size_t cap) {
    size_t st = p.i;
    if (p.i < p.n && p.s[p.i] == '-') p.i++;
    size_t d = p.i;
    while (p.i < p.n && p.s[p.i] >= '0' && p.s[p.i] <= '9') p.i++;
    if (p.i == d) return WCJ_SYNTAX;
    if (p.i < p.n && p.s[p.i] == '.') {
        p.i++;
        size_t f = p.i;
        while (p.i < p.n && p.s[p.i] >= '0' && p.s[p.i] <= '9') p.i++;
        if (p.i == f) return WCJ_SYNTAX;
    }
    if (p.i < p.n && (p.s[p.i] == 'e' || p.s[p.i] == 'E')) {
        p.i++;
        if (p.i < p.n && (p.s[p.i] == '+' || p.s[p.i] == '-')) p.i++;
        size_t f = p.i;
        while (p.i < p.n && p.s[p.i] >= '0' && p.s[p.i] <= '9') p.i++;
        if (p.i == f) return WCJ_SYNTAX;
    }
    size_t k = p.i - st;
    if (out) {
        if (k + 1 > cap) return WCJ_TOO_LONG;
        memcpy(out, p.s + st, k);
        out[k] = 0;
    }
    return WCJ_OK;
}

// İç içe nesne/dizi ya da herhangi bir değeri atla
int skipVal(P &p, int depth) {
    ws(p);
    if (p.i >= p.n) return WCJ_SYNTAX;
    char c = p.s[p.i];
    if (c == '"') return str(p, nullptr, 0);
    if (c == '{' || c == '[') {
        if (depth >= WCJ_DEPTH) return WCJ_DEEP;
        char close = c == '{' ? '}' : ']';
        p.i++;
        ws(p);
        if (p.i < p.n && p.s[p.i] == close) { p.i++; return WCJ_OK; }
        for (;;) {
            int r;
            if (c == '{') {
                ws(p);
                if (p.i >= p.n || p.s[p.i] != '"') return WCJ_SYNTAX;
                if ((r = str(p, nullptr, 0)) != 0) return r;
                ws(p);
                if (p.i >= p.n || p.s[p.i] != ':') return WCJ_SYNTAX;
                p.i++;
            }
            if ((r = skipVal(p, depth + 1)) != 0) return r;
            ws(p);
            if (p.i >= p.n) return WCJ_SYNTAX;
            if (p.s[p.i] == ',') { p.i++; continue; }
            if (p.s[p.i] == close) { p.i++; return WCJ_OK; }
            return WCJ_SYNTAX;
        }
    }
    if (lit(p, "true") || lit(p, "false") || lit(p, "null")) return WCJ_OK;
    return num(p, nullptr, 0);
}

}  // namespace

int wcJsonEach(const char *js, size_t n, WcKvCb cb, void *ctx) {
    if (!js) return WCJ_SYNTAX;
    P p = {js, n, 0};
    if (n >= 3 && (unsigned char)js[0] == 0xEF && (unsigned char)js[1] == 0xBB && (unsigned char)js[2] == 0xBF) p.i = 3;
    ws(p);
    if (p.i >= p.n || p.s[p.i] != '{') return WCJ_SYNTAX;
    p.i++;
    ws(p);
    bool first = true;
    char key[WCJ_KEY_MAX + 1], val[WCJ_VAL_MAX + 1];
    for (;;) {
        ws(p);
        if (p.i >= p.n) return WCJ_SYNTAX;
        if (p.s[p.i] == '}') {
            if (!first) return WCJ_SYNTAX;   // "{"a":1,}" sondaki virgül
            p.i++;
            break;
        }
        if (p.s[p.i] != '"') return WCJ_SYNTAX;
        int r = str(p, key, sizeof(key));
        if (r) return r;
        ws(p);
        if (p.i >= p.n || p.s[p.i] != ':') return WCJ_SYNTAX;
        p.i++;
        ws(p);
        if (p.i >= p.n) return WCJ_SYNTAX;
        char c = p.s[p.i];
        bool have = true, isStr = false;
        if (c == '"') { r = str(p, val, sizeof(val)); isStr = true; }
        else if (c == '{' || c == '[') { r = skipVal(p, 1); have = false; }
        else if (lit(p, "true")) { strcpy(val, "true"); r = WCJ_OK; }
        else if (lit(p, "false")) { strcpy(val, "false"); r = WCJ_OK; }
        else if (lit(p, "null")) { have = false; r = WCJ_OK; }
        else r = num(p, val, sizeof(val));
        if (r) return r;
        if (have && cb && !cb(key, val, isStr, ctx)) return WCJ_STOP;
        first = false;
        ws(p);
        if (p.i >= p.n) return WCJ_SYNTAX;
        if (p.s[p.i] == ',') {
            p.i++;
            ws(p);
            if (p.i < p.n && p.s[p.i] == '}') return WCJ_SYNTAX;   // sondaki virgül
            continue;
        }
        if (p.s[p.i] == '}') { p.i++; break; }
        return WCJ_SYNTAX;
    }
    ws(p);
    return p.i == p.n ? WCJ_OK : WCJ_SYNTAX;   // nesneden sonra yalnız boşluk
}
