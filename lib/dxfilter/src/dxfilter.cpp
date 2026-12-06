// dxfilter.cpp — bkz. dxfilter.h
#include "dxfilter.h"
#include "bandplan.h"
#include <string.h>
#include <ctype.h>
#include <math.h>

// Yorumda tam kelime olarak geçiyor mu (büyük/küçük harf duyarsız)
static bool hasWord(const char *text, const char *word) {
    if (!text || !*text) return false;
    size_t wl = strlen(word);
    for (const char *p = text; *p; ++p) {
        if (p != text && isalnum((unsigned char)p[-1])) continue;      // kelime başı değil
        size_t i = 0;
        while (i < wl && p[i] && toupper((unsigned char)p[i]) == word[i]) i++;
        if (i == wl && !isalnum((unsigned char)p[wl])) return true;
    }
    return false;
}

DxMode dxModeOf(float freqKHz, const char *comment) {
    if (hasWord(comment, "FT8")) return DXM_FT8;
    static const char *const dig[] = {"FT4", "RTTY", "PSK", "PSK31", "PSK63", "BPSK", "BPSK31", "JT65", "JT9",
                                      "JS8", "MSK144", "MSK", "Q65", "FST4", "WSPR", "OLIVIA", "SSTV",
                                      "DIGI", "DIGITAL", "MFSK", "HELL", "VARAC", "FSK441"};
    for (const char *w : dig)
        if (hasWord(comment, w)) return DXM_DIG;
    if (hasWord(comment, "CW")) return DXM_CW;
    if (hasWord(comment, "SSB") || hasWord(comment, "USB") || hasWord(comment, "LSB")) return DXM_SSB;

    // FT8 dial frekansı ±3 kHz (FT8 sinyalleri dial'ın 0-3 kHz üstündedir)
    for (size_t m = 0; m < bpMarkCount(); m++) {
        const BpMark *mk = bpMarkAt(m);
        if (strcmp(mk->text, "FT8") != 0) continue;
        double d = (double)freqKHz - mk->hz / 1000.0;
        if (fabs(d) <= 3.0) return DXM_FT8;
    }
    const char *tag = bpTagOfKHz((double)freqKHz);
    if (!strcmp(tag, "CW")) return DXM_CW;
    if (!strcmp(tag, "DIG")) return DXM_DIG;
    if (!strcmp(tag, "SSB")) return DXM_SSB;
    return DXM_ALL;
}

bool dxModeMatches(DxMode filter, DxMode spot) {
    if (filter == DXM_ALL) return true;
    if (filter == DXM_DIG) return spot == DXM_DIG || spot == DXM_FT8;
    return filter == spot;
}

static const char *const CODES[DXM_COUNT]  = {"ALL", "CW", "SSB", "DIG", "FT8"};
static const char *const LABELS[DXM_COUNT] = {"HEPSİ", "CW", "SSB", "DİJİTAL", "FT8"};

const char *dxModeCode(DxMode m)  { return m < DXM_COUNT ? CODES[m] : "ALL"; }
const char *dxModeLabel(DxMode m) { return m < DXM_COUNT ? LABELS[m] : LABELS[0]; }

DxMode dxModeFromCode(const char *s) {
    if (!s) return DXM_ALL;
    for (int i = 0; i < DXM_COUNT; i++) {
        const char *c = CODES[i];
        size_t k = 0;
        while (c[k] && s[k] && toupper((unsigned char)s[k]) == c[k]) k++;
        if (!c[k] && !s[k]) return (DxMode)i;
    }
    return DXM_ALL;
}

bool dxCallMatches(const char *call, const char *needle) {
    if (!needle || !*needle) return true;
    if (!call) return false;
    size_t nl = strlen(needle);
    for (const char *p = call; *p; ++p) {
        size_t i = 0;
        while (i < nl && p[i] && toupper((unsigned char)p[i]) == toupper((unsigned char)needle[i])) i++;
        if (i == nl) return true;
    }
    return false;
}

void dxFilterInit(DxFilter &f) {
    strcpy(f.band, "ALL");
    f.call[0] = '\0';
    f.mode = DXM_ALL;
}

bool dxSpotPasses(const Spot &s, const DxFilter &f) {
    if (strcmp(f.band, "ALL") != 0 && strcmp(f.band, bandOfKHz(s.freqKHz)) != 0) return false;
    if (!dxCallMatches(s.dx, f.call)) return false;
    if (f.mode != DXM_ALL && !dxModeMatches(f.mode, dxModeOf(s.freqKHz, s.comment))) return false;
    return true;
}
