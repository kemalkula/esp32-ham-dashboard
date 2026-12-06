// jsonw.cpp — bkz. jsonw.h
#include "jsonw.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

static void put(JsonW &w, const char *s, size_t n) {
    if (w.overflow) return;
    if (w.len + n + 1 > w.cap) { w.overflow = true; return; }
    memcpy(w.buf + w.len, s, n);
    w.len += n;
    w.buf[w.len] = '\0';
}
static void puts_(JsonW &w, const char *s) { put(w, s, strlen(s)); }
static void comma(JsonW &w) {
    if (w.needComma) put(w, ",", 1);
    w.needComma = false;
}

void jwInit(JsonW &w, char *buf, size_t cap) {
    w.buf = buf; w.cap = cap; w.len = 0; w.overflow = (cap == 0); w.needComma = false;
    if (cap) buf[0] = '\0';
}
void jwObjOpen(JsonW &w)  { comma(w); put(w, "{", 1); w.needComma = false; }
void jwObjClose(JsonW &w) { put(w, "}", 1); w.needComma = true; }
void jwArrOpen(JsonW &w)  { comma(w); put(w, "[", 1); w.needComma = false; }
void jwArrClose(JsonW &w) { put(w, "]", 1); w.needComma = true; }

static void escaped(JsonW &w, const char *s) {
    put(w, "\"", 1);
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
        char tmp[8];
        if (*p == '"')       put(w, "\\\"", 2);
        else if (*p == '\\') put(w, "\\\\", 2);
        else if (*p == '\n') put(w, "\\n", 2);
        else if (*p == '\r') put(w, "\\r", 2);
        else if (*p == '\t') put(w, "\\t", 2);
        else if (*p < 0x20) { snprintf(tmp, sizeof(tmp), "\\u%04x", *p); puts_(w, tmp); }
        else put(w, (const char *)p, 1);
    }
    put(w, "\"", 1);
}

void jwKey(JsonW &w, const char *key) {
    comma(w);
    escaped(w, key);
    put(w, ":", 1);
    w.needComma = false;
}
void jwStr(JsonW &w, const char *s) {
    comma(w);
    if (!s) puts_(w, "null"); else escaped(w, s);
    w.needComma = true;
}
void jwInt(JsonW &w, long v) {
    comma(w);
    char t[24];
    snprintf(t, sizeof(t), "%ld", v);
    puts_(w, t);
    w.needComma = true;
}
void jwNum(JsonW &w, double v, int dec) {
    comma(w);
    if (isnan(v) || isinf(v)) puts_(w, "null");
    else {
        char t[40];
        snprintf(t, sizeof(t), "%.*f", dec < 0 ? 0 : (dec > 9 ? 9 : dec), v);
        puts_(w, t);
    }
    w.needComma = true;
}
void jwBool(JsonW &w, bool v) { comma(w); puts_(w, v ? "true" : "false"); w.needComma = true; }
void jwNull(JsonW &w)         { comma(w); puts_(w, "null"); w.needComma = true; }

void jwKStr(JsonW &w, const char *k, const char *s)          { jwKey(w, k); jwStr(w, s); }
void jwKInt(JsonW &w, const char *k, long v)                 { jwKey(w, k); jwInt(w, v); }
void jwKNum(JsonW &w, const char *k, double v, int decimals) { jwKey(w, k); jwNum(w, v, decimals); }
void jwKBool(JsonW &w, const char *k, bool v)                { jwKey(w, k); jwBool(w, v); }

size_t jsonEscape(const char *in, char *out, size_t n) {
    if (!out || n == 0) return 0;
    JsonW w;
    jwInit(w, out, n);
    escaped(w, in ? in : "");
    if (w.overflow) out[n - 1] = '\0';
    // Baştaki ve sondaki tırnakları at
    size_t L = strlen(out);
    if (!w.overflow && L >= 2) {
        memmove(out, out + 1, L - 2);
        out[L - 2] = '\0';
        return L - 2;
    }
    return strlen(out);
}
