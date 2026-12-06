// pano_parse.cpp — net.cpp/ui.cpp'den taşınan saf ayrıştırma kodu.
// Davranış, taşınmadan önceki Arduino String tabanlı sürümle aynıdır.
#include "pano_parse.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// strlcpy ile aynı anlam (bazı masaüstü libc'lerinde strlcpy yok)
static void copyStr(char *dst, const char *src, size_t n) {
    if (n == 0) return;
    size_t len = strlen(src);
    if (len > n - 1) len = n - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

// [a, b) aralığını baş/son boşlukları kırparak dst'ye kopyalar (String::trim gibi)
static void copyTrimmed(const char *a, const char *b, char *dst, size_t n) {
    while (a < b && isspace((unsigned char)*a)) a++;
    while (b > a && isspace((unsigned char)b[-1])) b--;
    if (n == 0) return;
    size_t len = (size_t)(b - a);
    if (len > n - 1) len = n - 1;
    memcpy(dst, a, len);
    dst[len] = '\0';
}

// ---------------------------------------------------------------------
//  hamqsl.com solar XML
// ---------------------------------------------------------------------
// <tag>deger</tag> içeriği (kırpılmış); yoksa ""
static void xmlTag(const char *xml, const char *tag, char *dst, size_t n) {
    char open[32], close[32];
    snprintf(open, sizeof(open), "<%s>", tag);
    snprintf(close, sizeof(close), "</%s>", tag);
    copyStr(dst, "", n);
    const char *a = strstr(xml, open);
    if (!a) return;
    a += strlen(open);
    const char *b = strstr(a, close);
    if (!b) return;
    copyTrimmed(a, b, dst, n);
}

// Sayı yoksa veya sayı değilse ("No Report", "") 0 döner ve *valid=false olur.
static int xmlInt(const char *xml, const char *tag, bool *valid) {
    char v[32];
    xmlTag(xml, tag, v, sizeof(v));
    char *end = nullptr;
    long n = strtol(v, &end, 10);
    // Geçerli: en az bir rakam okundu ve geriye yalnız boşluk kaldı
    bool ok = (end != v);
    if (ok) {
        while (*end && isspace((unsigned char)*end)) end++;
        ok = (*end == '\0');
    }
    if (valid) *valid = ok;
    return ok ? (int)n : 0;
}

// <band name="80m-40m" time="day">Good</band> ; yoksa "?"
static void xmlBand(const char *xml, const char *name, const char *when, char *dst, size_t n) {
    char key[64];
    snprintf(key, sizeof(key), "name=\"%s\" time=\"%s\">", name, when);
    copyStr(dst, "?", n);
    const char *a = strstr(xml, key);
    if (!a) return;
    a += strlen(key);
    const char *b = strchr(a, '<');
    if (!b) return;
    copyTrimmed(a, b, dst, n);
}

bool solarXmlLooksValid(const char *body) {
    return body && strstr(body, "<solardata>") != nullptr;
}

void parseSolarXml(const char *xml, SolarData &out) {
    static const char *bandNames[SOLAR_BAND_COUNT] = {"80m-40m", "30m-20m", "17m-15m", "12m-10m"};
    out.sfi    = xmlInt(xml, "solarflux", &out.sfiValid);
    out.ssn    = xmlInt(xml, "sunspots",  &out.ssnValid);
    out.aIndex = xmlInt(xml, "aindex",    &out.aValid);
    out.kIndex = xmlInt(xml, "kindex",    &out.kValid);
    xmlTag(xml, "xray",    out.xray,    sizeof(out.xray));
    xmlTag(xml, "updated", out.updated, sizeof(out.updated));
    for (int i = 0; i < SOLAR_BAND_COUNT; i++) {
        xmlBand(xml, bandNames[i], "day",   out.bandDay[i],   sizeof(out.bandDay[i]));
        xmlBand(xml, bandNames[i], "night", out.bandNight[i], sizeof(out.bandNight[i]));
    }
}

// ---------------------------------------------------------------------
//  DX cluster spot satırı
// ---------------------------------------------------------------------
bool parseSpotLine(const char *line, Spot &out) {
    if (strncmp(line, "DX de ", 6) != 0) return false;
    const char *p = line + 6;
    const char *colon = strchr(p, ':');
    if (!colon) return false;
    memset(&out, 0, sizeof(out));
    size_t n = (size_t)(colon - p);
    if (n > sizeof(out.spotter) - 1) n = sizeof(out.spotter) - 1;
    memcpy(out.spotter, p, n);
    out.spotter[n] = '\0';

    // Geri kalanı kopyala ve parçala
    char rest[128];
    copyStr(rest, colon + 1, sizeof(rest));
    char *save = nullptr;
    char *tFreq = strtok_r(rest, " \t", &save);
    char *tDx   = strtok_r(nullptr, " \t", &save);
    if (!tFreq || !tDx) return false;
    out.freqKHz = atof(tFreq);
    if (out.freqKHz < 100) return false;
    copyStr(out.dx, tDx, sizeof(out.dx));

    // Kalan metinde "HHMMZ" biçimli son belirteci bul -> saat; öncesi yorum
    char empty[1] = {'\0'};
    char *remain = save ? save : empty;   // newlib son belirteçte save=NULL yapar
    char *timePos = nullptr;
    for (char *q = remain; *q; ++q) {
        if (isdigit((unsigned char)q[0]) && isdigit((unsigned char)q[1]) &&
            isdigit((unsigned char)q[2]) && isdigit((unsigned char)q[3]) && q[4] == 'Z' &&
            (q == remain || q[-1] == ' ')) {
            timePos = q;
        }
    }
    if (timePos) {
        memcpy(out.timeZ, timePos, 4);
        out.timeZ[4] = '\0';
        *timePos = '\0';
    } else {
        copyStr(out.timeZ, "----", sizeof(out.timeZ));
    }
    // Yorumu kırp
    while (*remain == ' ') remain++;
    copyStr(out.comment, remain, sizeof(out.comment));
    for (int i = (int)strlen(out.comment) - 1; i >= 0 && out.comment[i] == ' '; --i) out.comment[i] = '\0';
    return true;
}

// ---------------------------------------------------------------------
//  Frekans -> bant
// ---------------------------------------------------------------------
const char *bandOfKHz(float k) {
    if (k >= 472 && k <= 479)     return "630";
    if (k >= 1800 && k <= 2000)   return "160";
    if (k >= 3500 && k <= 4000)   return "80";
    if (k >= 5250 && k <= 5450)   return "60";
    if (k >= 7000 && k <= 7300)   return "40";
    if (k >= 10100 && k <= 10150) return "30";
    if (k >= 14000 && k <= 14350) return "20";
    if (k >= 18068 && k <= 18168) return "17";
    if (k >= 21000 && k <= 21450) return "15";
    if (k >= 24890 && k <= 24990) return "12";
    if (k >= 28000 && k <= 29700) return "10";
    if (k >= 50000 && k <= 54000) return "6";
    if (k >= 70000 && k <= 70500) return "4";
    if (k >= 144000 && k <= 146000) return "2";
    if (k >= 430000 && k <= 440000) return "70cm";
    return "?";
}

// ---------------------------------------------------------------------
//  Telnet satır okuyucu
// ---------------------------------------------------------------------
enum {
    TS_DATA = 0,   // normal veri
    TS_IAC,        // IAC görüldü, komut bekleniyor
    TS_OPT,        // WILL/WONT/DO/DONT sonrası seçenek baytı bekleniyor
    TS_SB,         // alt anlaşma içinde
    TS_SB_IAC,     // alt anlaşma içinde IAC görüldü
};
static const uint8_t T_IAC = 255, T_DONT = 254, T_WILL = 251, T_SB = 250, T_SE = 240;

void telnetReset(TelnetReader &r) {
    r.state = TS_DATA;
    r.overflow = false;
    r.lineDone = false;
    r.len = 0;
    r.line[0] = '\0';
}

int telnetFeed(TelnetReader &r, uint8_t ch) {
    if (r.lineDone) {               // önceki satır teslim edildi, yenisine başla
        r.lineDone = false;
        r.overflow = false;
        r.len = 0;
        r.line[0] = '\0';
    }
    switch (r.state) {
    case TS_IAC:
        if (ch == T_IAC) { r.state = TS_DATA; return TELNET_NONE; }       // IAC IAC = 0xFF veri (yazdırılamaz)
        if (ch >= T_WILL && ch <= T_DONT) { r.state = TS_OPT; return TELNET_NONE; }
        if (ch == T_SB) { r.state = TS_SB; return TELNET_NONE; }
        r.state = TS_DATA;          // NOP, GA, AYT ... tek baytlık komutlar
        return TELNET_NONE;
    case TS_OPT:
        r.state = TS_DATA;
        return TELNET_NONE;
    case TS_SB:
        if (ch == T_IAC) r.state = TS_SB_IAC;
        return TELNET_NONE;
    case TS_SB_IAC:
        // IAC SE alt anlaşmayı bitirir; IAC IAC alt anlaşma içinde veri baytıdır
        r.state = (ch == T_SE) ? TS_DATA : TS_SB;
        return TELNET_NONE;
    default:
        break;
    }
    // TS_DATA
    if (ch == T_IAC) { r.state = TS_IAC; return TELNET_NONE; }
    if (ch == '\n') {
        r.line[r.len] = '\0';
        r.lineDone = true;
        return TELNET_LINE;
    }
    if (ch < 0x20 || ch >= 0x7F) return TELNET_NONE;     // '\r', NUL, 8 bit
    if (r.len >= TELNET_LINE_MAX - 1) {                  // taşma: kes, '\n'e kadar at
        r.overflow = true;
        return TELNET_NONE;
    }
    r.line[r.len++] = (char)ch;
    r.line[r.len] = '\0';
    return TELNET_CHAR;
}

// ---------------------------------------------------------------------
//  Cluster giriş istemi / oturum doğrulama
// ---------------------------------------------------------------------
// Büyük/küçük harf duyarsız alt dizgi arama (strcasestr her libc'de yok)
static const char *findNoCase(const char *hay, const char *needle) {
    size_t n = strlen(needle);
    if (n == 0) return hay;
    for (; *hay; ++hay) {
        size_t i = 0;
        while (i < n && hay[i] &&
               tolower((unsigned char)hay[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == n) return hay;
    }
    return nullptr;
}

// Sondaki boşluklar atıldıktan sonra s, suffix ile mi bitiyor (harf duyarsız)
static bool endsWithNoCase(const char *s, const char *suffix) {
    size_t ls = strlen(s);
    while (ls > 0 && s[ls - 1] == ' ') ls--;
    size_t lx = strlen(suffix);
    if (lx > ls) return false;
    const char *a = s + ls - lx;
    for (size_t i = 0; i < lx; i++)
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)suffix[i])) return false;
    return true;
}

bool looksLikeLoginPrompt(const char *p) {
    if (!p) return false;
    // En fazla bir sondaki boşluğa izin ver (eski davranış)
    size_t l = strlen(p);
    if (l >= 2 && p[l - 1] == ' ' && p[l - 2] == ' ') return false;
    return endsWithNoCase(p, "login:") || endsWithNoCase(p, "call:") ||
           endsWithNoCase(p, "callsign:");
}

// Çağrı işaretini kelime olarak arar: önünde/arkasında harf-rakam olmamalı
// ("TA1KE" -> "TA1KEX" içinde eşleşmez; "TA1KE-2" içinde eşleşir)
static bool containsCall(const char *line, const char *call) {
    size_t n = strlen(call);
    for (const char *q = findNoCase(line, call); q; q = findNoCase(q + 1, call)) {
        bool okL = (q == line) || !isalnum((unsigned char)q[-1]);
        bool okR = !isalnum((unsigned char)q[n]);
        if (okL && okR) return true;
    }
    return false;
}

bool clusterLineConfirmsLogin(const char *line, const char *call) {
    if (!line || !call || !*call) return false;
    static const char *reject[] = {"invalid", "not valid", "sorry", "denied",
                                   "not allowed", "refused", "unknown call"};
    for (size_t i = 0; i < sizeof(reject) / sizeof(reject[0]); i++)
        if (findNoCase(line, reject[i])) return false;
    if (!containsCall(line, call)) return false;
    if (endsWithNoCase(line, ">")) return true;                 // DXSpider/AR/CC istemi
    if (findNoCase(line, "hello") || findNoCase(line, "welcome")) return true;
    return false;
}
