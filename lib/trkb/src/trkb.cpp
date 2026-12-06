// trkb.cpp — Türkçe Q klavye haritaları, Türkçe büyük/küçük harf, alan doğrulama
#include "trkb.h"
#include <string.h>

// UTF-8 karakter dizgileri (kaynak /utf-8 ile derlenir; yine de baytlar açık yazıldı)
#define TR_c_ "\xC3\xA7"   // ç
#define TR_C_ "\xC3\x87"   // Ç
#define TR_g_ "\xC4\x9F"   // ğ
#define TR_G_ "\xC4\x9E"   // Ğ
#define TR_i_ "\xC4\xB1"   // ı (noktasız küçük)
#define TR_I_ "\xC4\xB0"   // İ (noktalı büyük)
#define TR_o_ "\xC3\xB6"   // ö
#define TR_O_ "\xC3\x96"   // Ö
#define TR_s_ "\xC5\x9F"   // ş
#define TR_S_ "\xC5\x9E"   // Ş
#define TR_u_ "\xC3\xBC"   // ü
#define TR_U_ "\xC3\x9C"   // Ü

const char *const trkbMapLower[TRKB_MAP_LEN] = {
    "1#", "q", "w", "e", "r", "t", "y", "u", TR_i_, "o", "p", TR_g_, TR_u_, TRKB_SYM_BACKSPACE, "\n",
    "ABC", "a", "s", "d", "f", "g", "h", "j", "k", "l", TR_s_, "i", TRKB_SYM_NEW_LINE, "\n",
    "_", "-", "z", "x", "c", "v", "b", "n", "m", TR_o_, TR_c_, ".", ",", "@", "\n",
    TRKB_SYM_KEYBOARD, TRKB_SYM_LEFT, " ", TRKB_SYM_RIGHT, TRKB_SYM_OK, ""
};

const char *const trkbMapUpper[TRKB_MAP_LEN] = {
    "1#", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", TR_G_, TR_U_, TRKB_SYM_BACKSPACE, "\n",
    "abc", "A", "S", "D", "F", "G", "H", "J", "K", "L", TR_S_, TR_I_, TRKB_SYM_NEW_LINE, "\n",
    "_", "-", "Z", "X", "C", "V", "B", "N", "M", TR_O_, TR_C_, ".", ",", "@", "\n",
    TRKB_SYM_KEYBOARD, TRKB_SYM_LEFT, " ", TRKB_SYM_RIGHT, TRKB_SYM_OK, ""
};

int trkbBtnCount(const char *const *map) {
    int n = 0;
    for (int i = 0; map[i][0]; i++)
        if (strcmp(map[i], "\n") != 0) n++;
    return n;
}

int trkbRowCount(const char *const *map) {
    int n = 1;
    for (int i = 0; map[i][0]; i++)
        if (strcmp(map[i], "\n") == 0) n++;
    return n;
}

bool trkbIsCtrlKey(const char *k) {
    static const char *const ctrl[] = {"1#", "ABC", "abc", TRKB_SYM_BACKSPACE, TRKB_SYM_NEW_LINE,
                                       TRKB_SYM_KEYBOARD, TRKB_SYM_LEFT, TRKB_SYM_RIGHT, TRKB_SYM_OK};
    for (size_t i = 0; i < sizeof(ctrl) / sizeof(ctrl[0]); i++)
        if (!strcmp(k, ctrl[i])) return true;
    return false;
}

// ---- Türkçe büyük/küçük harf ----
uint32_t trUpperCp(uint32_t c) {
    if (c == 'i') return 0x130;                  // i -> İ
    if (c >= 'a' && c <= 'z') return c - 32;
    switch (c) {
    case 0x131: return 'I';                      // ı -> I
    case 0xE7:  return 0xC7;                     // ç -> Ç
    case 0x11F: return 0x11E;                    // ğ -> Ğ
    case 0xF6:  return 0xD6;                     // ö -> Ö
    case 0x15F: return 0x15E;                    // ş -> Ş
    case 0xFC:  return 0xDC;                     // ü -> Ü
    default:    return c;
    }
}

uint32_t trLowerCp(uint32_t c) {
    if (c == 'I') return 0x131;                  // I -> ı
    if (c >= 'A' && c <= 'Z') return c + 32;
    switch (c) {
    case 0x130: return 'i';                      // İ -> i
    case 0xC7:  return 0xE7;
    case 0x11E: return 0x11F;
    case 0xD6:  return 0xF6;
    case 0x15E: return 0x15F;
    case 0xDC:  return 0xFC;
    default:    return c;
    }
}

// Yalnız 1..3 baytlık dizileri çözer (Türkçe harfler 2 bayt); 4 baytlıklar ve
// bozuk diziler "çözülemedi" (0) döner ve olduğu gibi kopyalanır.
static size_t dec(const unsigned char *p, uint32_t &cp) {
    if (p[0] < 0x80) { cp = p[0]; return 1; }
    if ((p[0] & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
        cp = ((uint32_t)(p[0] & 0x1F) << 6) | (p[1] & 0x3F);
        return cp >= 0x80 ? 2 : 0;
    }
    if ((p[0] & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
        cp = ((uint32_t)(p[0] & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) | (p[2] & 0x3F);
        return cp >= 0x800 ? 3 : 0;
    }
    return 0;
}

static size_t enc(uint32_t cp, char *o) {
    if (cp < 0x80) { o[0] = (char)cp; return 1; }
    if (cp < 0x800) { o[0] = (char)(0xC0 | (cp >> 6)); o[1] = (char)(0x80 | (cp & 0x3F)); return 2; }
    o[0] = (char)(0xE0 | (cp >> 12)); o[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); o[2] = (char)(0x80 | (cp & 0x3F));
    return 3;
}

size_t trCaseUtf8(const char *in, char *out, size_t n, bool upper) {
    if (!out || n == 0) return 0;
    size_t k = 0;
    const unsigned char *p = (const unsigned char *)(in ? in : "");
    while (*p) {
        uint32_t cp = 0;
        size_t cl = dec(p, cp);
        char tmp[4];
        size_t tl;
        if (cl) {
            tl = enc(upper ? trUpperCp(cp) : trLowerCp(cp), tmp);
        } else {                                 // çözülemeyen bayt: olduğu gibi
            tmp[0] = (char)*p;
            tl = 1;
            cl = 1;
        }
        if (k + tl > n - 1) break;               // sığmıyor: karakteri bölmeden dur
        memcpy(out + k, tmp, tl);
        k += tl;
        p += cl;
    }
    out[k] = 0;
    return k;
}

// ---- Doğrulama ----
bool callValid(const char *s) {
    if (!s) return false;
    size_t n = strlen(s);
    if (n < 3 || n > 15) return false;
    for (const char *p = s; *p; ++p) {
        char c = *p;
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == '-')) return false;
    }
    return true;
}

bool hostValid(const char *s) {
    if (!s) return false;
    size_t n = strlen(s);
    if (n < 3 || n > 63) return false;
    if (s[0] == '.' || s[0] == '-') return false;
    for (const char *p = s; *p; ++p) {
        char c = *p;
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-'))
            return false;
    }
    return true;
}

bool asciiPrintable(const char *s) {
    if (!s) return false;
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p)
        if (*p < 0x20 || *p > 0x7E) return false;
    return true;
}
