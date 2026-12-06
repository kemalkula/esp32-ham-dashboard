// =====================================================================
//  cat480.cpp — Kenwood TS-480 CAT protokolü. Bkz. cat480.h
// =====================================================================
#include "cat480.h"
#include "bandplan.h"
#include <stdio.h>
#include <string.h>

const uint32_t CAT_BAUDS[6] = {4800, 9600, 19200, 38400, 57600, 115200};

static bool isDigit(char c) { return c >= '0' && c <= '9'; }

static bool allDigits(const char *s, size_t n) {
    for (size_t i = 0; i < n; i++)
        if (!isDigit(s[i])) return false;
    return true;
}

// ---------------------------------------------------------------------
//  İzin listesi. Kural tablosu bilinçli olarak küçük ve açık yazıldı:
//  yeni bir komut eklemek bu fonksiyonu VE test/test_cat480'i değiştirmeyi
//  gerektirir. Yayına geçirme / güç / anten / menü komutu EKLENMEZ.
// ---------------------------------------------------------------------
bool catCmdAllowed(const char *s) {
    if (!s) return false;
    size_t n = strnlen(s, CAT_CMD_MAX);
    if (n == 0 || n >= CAT_CMD_MAX) return false;     // boş ya da fazla uzun
    if (s[n - 1] != ';') return false;
    if (memchr(s, ';', n - 1)) return false;          // tek komut: araya ';' yok
    // okuma komutları
    if (n == 3) {
        return !strcmp(s, "FA;") || !strcmp(s, "MD;") || !strcmp(s, "IF;") || !strcmp(s, "ID;");
    }
    // MDn;  (n: geçerli mod kodu)
    if (n == 4 && s[0] == 'M' && s[1] == 'D')
        return isDigit(s[2]) && catModeValid((uint8_t)(s[2] - '0'));
    // FA + 11 hane + ;
    if (n == 14 && s[0] == 'F' && s[1] == 'A')
        return allDigits(s + 2, 11);
    return false;
}

static size_t finish(char *out, size_t n, int w) {
    if (w <= 0 || (size_t)w >= n || !catCmdAllowed(out)) {
        if (n) out[0] = 0;
        return 0;
    }
    return (size_t)w;
}

size_t catBuildRead(CatRead r, char *out, size_t n) {
    if (!out || n == 0) return 0;
    static const char *k[CAT_RD_COUNT] = {"FA;", "MD;", "IF;", "ID;"};
    if (r >= CAT_RD_COUNT) { out[0] = 0; return 0; }
    return finish(out, n, snprintf(out, n, "%s", k[r]));
}

size_t catBuildSetFreq(uint32_t hz, char *out, size_t n) {
    if (!out || n == 0) return 0;
    if (hz == 0) { out[0] = 0; return 0; }
    return finish(out, n, snprintf(out, n, "FA%011lu;", (unsigned long)hz));
}

size_t catBuildSetMode(uint8_t mode, char *out, size_t n) {
    if (!out || n == 0) return 0;
    if (!catModeValid(mode)) { out[0] = 0; return 0; }
    return finish(out, n, snprintf(out, n, "MD%u;", (unsigned)mode));
}

// ---------------------------------------------------------------------
bool catModeValid(uint8_t m) { return (m >= 1 && m <= 7) || m == 9; }

const char *catModeName(uint8_t m) {
    switch (m) {
        case 1: return "LSB";
        case 2: return "USB";
        case 3: return "CW";
        case 4: return "FM";
        case 5: return "AM";
        case 6: return "FSK";
        case 7: return "CW-R";
        case 9: return "FSK-R";
        default: return "?";
    }
}

// ---------------------------------------------------------------------
//  Akış çözücü
// ---------------------------------------------------------------------
void catRxInit(CatRx &rx) {
    rx.len = 0;
    rx.bad = false;
    rx.buf[0] = 0;
}

CatRxResult catRxFeed(CatRx &rx, char c, char *out, size_t n) {
    if (out && n) out[0] = 0;
    if (c == '\r' || c == '\n') return CAT_RX_NONE;
    if (c == ';') {
        bool bad = rx.bad;
        uint8_t len = rx.len;
        rx.buf[len] = 0;
        rx.len = 0;
        rx.bad = false;
        if (bad) return CAT_RX_BAD;
        if (len == 0) return CAT_RX_NONE;            // ";;" boş çerçeve: sessizce geç
        if (!out || n <= len) return CAT_RX_BAD;
        memcpy(out, rx.buf, len + 1);
        return CAT_RX_FRAME;
    }
    if (rx.bad) return CAT_RX_NONE;                  // ';'e kadar at
    unsigned char u = (unsigned char)c;
    if (u < 0x20 || u > 0x7E || rx.len >= CAT_FRAME_MAX) {
        rx.bad = true;
        rx.len = 0;
        return CAT_RX_NONE;
    }
    rx.buf[rx.len++] = c;
    return CAT_RX_NONE;
}

// ---------------------------------------------------------------------
//  Yanıtlar (çerçeve ';' hariç)
// ---------------------------------------------------------------------
static bool parseU32(const char *s, size_t n, uint32_t &v) {
    uint64_t a = 0;
    for (size_t i = 0; i < n; i++) {
        if (!isDigit(s[i])) return false;
        a = a * 10 + (uint64_t)(s[i] - '0');
    }
    if (a > 0xFFFFFFFFull) return false;
    v = (uint32_t)a;
    return true;
}

// IF yanıtı (Hamlib kenwood.c'deki indeksler, 0 = 'I'):
//  [0..1] "IF"  [2..12] frekans 11 hane  [13..22] boşluk + RIT/XIT kayması
//  (Hamlib RIT'i [17..22]'den okur)  [23] RIT  [24] XIT  [25..27] bellek
//  [28] TX/RX  [29] mod  [30] VFO/bellek  [31] tarama  [32] split  [33] ton
//  [34..35] ton no  [36] kayma  -> 37 karakter. Yalnız 2..12, 28, 29, 30, 32
//  denetlenir; diğer alanlar cihaza göre değişebilir (boşluk/işaret).
bool catParseIF(const char *f, CatStatus &st) {
    if (!f || strlen(f) != 37 || f[0] != 'I' || f[1] != 'F') return false;
    uint32_t hz;
    if (!parseU32(f + 2, 11, hz)) return false;
    if (f[28] != '0' && f[28] != '1') return false;
    if (!isDigit(f[29]) || !catModeValid((uint8_t)(f[29] - '0'))) return false;
    if (f[30] < '0' || f[30] > '2') return false;
    if (f[32] != '0' && f[32] != '1') return false;
    st.hz = hz;
    st.tx = f[28] == '1';
    st.mode = (uint8_t)(f[29] - '0');
    st.vfo = (uint8_t)(f[30] - '0');
    st.split = f[32] == '1';
    return true;
}

bool catParseFA(const char *f, uint32_t &hz) {
    if (!f || strlen(f) != 13 || f[0] != 'F' || f[1] != 'A') return false;
    return parseU32(f + 2, 11, hz);
}

bool catParseMD(const char *f, uint8_t &mode) {
    if (!f || strlen(f) != 3 || f[0] != 'M' || f[1] != 'D' || !isDigit(f[2])) return false;
    uint8_t m = (uint8_t)(f[2] - '0');
    if (!catModeValid(m)) return false;
    mode = m;
    return true;
}

bool catParseID(const char *f, uint16_t &id) {
    if (!f || strlen(f) != 5 || f[0] != 'I' || f[1] != 'D') return false;
    uint32_t v;
    if (!parseU32(f + 2, 3, v)) return false;
    id = (uint16_t)v;
    return true;
}

bool catIsError(const char *f) {
    return f && (!strcmp(f, "?") || !strcmp(f, "E") || !strcmp(f, "O"));
}

// ---------------------------------------------------------------------
//  QSY uyarısı (engel değil)
// ---------------------------------------------------------------------
CatQsyWarn catQsyCheck(uint32_t hz) {
    double kHz = hz / 1000.0;
    const BpBand *band = nullptr;
    bpFind(kHz, &band);
    if (!band) return CAT_QSY_OUT_OF_BAND;
    if (!bpTrAllowedKHz(kHz)) return CAT_QSY_NOT_TR;
    return CAT_QSY_OK;
}

const char *catQsyWarnText(CatQsyWarn w) {
    switch (w) {
        case CAT_QSY_NOT_TR:      return "Türkiye tahsisi dışında. Bulunduğunuz ülkenin kurallarını kontrol edin.";
        case CAT_QSY_OUT_OF_BAND: return "Amatör bant dışı. Yayın yapmadan önce yasal durumu kontrol edin.";
        default:                  return "";
    }
}

bool catRigCanTune(uint32_t hz) { return hz >= CAT_RIG_MIN_HZ && hz <= CAT_RIG_MAX_HZ; }

uint8_t catModeForSpot(uint32_t hz, uint8_t kind) {
    if (kind == 1) return 3;                       // CW
    if (kind == 3 || kind == 4) return 2;          // dijital / FT8 -> USB
    double kHz = hz / 1000.0;
    const BpBand *band = nullptr;
    const BpSegment *seg = bpFind(kHz, &band);
    if (kind == 0 && seg && seg->tag && (!strcmp(seg->tag, "FM") || !strcmp(seg->tag, "RPT"))) return 4;
    if (kind == 0 && seg && seg->tag && !strcmp(seg->tag, "CW")) return 3;
    if (band) {
        const char *sb = bpSsbSideband(band);
        if (sb) return strcmp(sb, "LSB") == 0 ? 1 : 2;
    }
    return hz < 10000000UL ? 1 : 2;
}

void catFmtFreq(uint32_t hz, char *out, size_t n) {
    if (!out || n == 0) return;
    if (hz == 0) { snprintf(out, n, "-"); return; }
    snprintf(out, n, "%lu.%03lu.%03lu", (unsigned long)(hz / 1000000UL),
             (unsigned long)(hz / 1000UL % 1000UL), (unsigned long)(hz % 1000UL));
}

bool catBaudValid(uint32_t b) {
    for (uint32_t v : CAT_BAUDS)
        if (v == b) return true;
    return false;
}

uint32_t catBaudClamp(uint32_t b) { return catBaudValid(b) ? b : CAT_BAUD_DEFAULT; }
