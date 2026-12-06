// opinfo.cpp — operatör adı / e-posta doğrulama
#include "opinfo.h"
#include <string.h>
#include <stdint.h>

// p'deki UTF-8 karakterin bayt uzunluğu (geçersizse 0)
static size_t u8len(const unsigned char *p) {
    unsigned c = p[0];
    if (c < 0x80) return 1;
    size_t n;
    uint32_t cp;
    if ((c & 0xE0) == 0xC0) { n = 2; cp = c & 0x1F; }
    else if ((c & 0xF0) == 0xE0) { n = 3; cp = c & 0x0F; }
    else if ((c & 0xF8) == 0xF0) { n = 4; cp = c & 0x07; }
    else return 0;
    for (size_t i = 1; i < n; i++) {
        if ((p[i] & 0xC0) != 0x80) return 0;
        cp = (cp << 6) | (p[i] & 0x3F);
    }
    if ((n == 2 && cp < 0x80) || (n == 3 && cp < 0x800) || (n == 4 && cp < 0x10000)) return 0;   // fazla uzun
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return 0;
    return n;
}

bool opUtf8Valid(const char *s) {
    if (!s) return false;
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        size_t n = u8len(p);
        if (!n) return false;
        p += n;
    }
    return true;
}

static bool isCtl(unsigned char c) { return c < 0x20 || c == 0x7F; }

void opClean(const char *in, char *out, size_t n) {
    if (!out || n == 0) return;
    out[0] = 0;
    if (!in) return;
    size_t k = 0;
    bool pendingSpace = false;
    const unsigned char *p = (const unsigned char *)in;
    while (*p) {
        if (*p == ' ' || *p == '\t') { pendingSpace = k > 0; p++; continue; }
        if (isCtl(*p)) { p++; continue; }
        size_t cl = u8len(p);
        if (!cl) { p++; continue; }          // bozuk bayt atlanır
        size_t need = cl + (pendingSpace ? 1 : 0);
        if (k + need > n - 1) break;          // sığmıyor: karakteri bölmeden dur
        if (pendingSpace) out[k++] = ' ';
        pendingSpace = false;
        memcpy(out + k, p, cl);
        k += cl;
        p += cl;
    }
    out[k] = 0;
}

bool opNameValid(const char *s) {
    if (!s) return false;
    size_t n = strlen(s);
    if (n > OP_NAME_MAX) return false;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++)
        if (isCtl(*p)) return false;
    return opUtf8Valid(s);
}

bool opEmailValid(const char *s) {
    if (!s) return false;
    size_t n = strlen(s);
    if (n == 0) return true;
    if (n < 3 || n > OP_EMAIL_MAX) return false;
    const char *at = strchr(s, '@');
    if (!at || at == s || !at[1] || strchr(at + 1, '@')) return false;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++)
        if (*p == ' ' || isCtl(*p)) return false;
    return opUtf8Valid(s);
}
