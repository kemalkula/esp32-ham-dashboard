// =====================================================================
//  aprsmsg.cpp — APRS mesajları + ack. Bkz. aprsmsg.h
// =====================================================================
#include "aprsmsg.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>

static bool isAl(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }
static bool isUpAl(char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }

// ---------------------------------------------------------------------
//  Çağrı işaretleri
// ---------------------------------------------------------------------
void amsgBaseCall(const char *call, char *out, size_t n) {
    if (!out || !n) return;
    size_t k = 0;
    for (const char *p = call ? call : ""; *p && k + 1 < n; ++p) {
        char ch = (char)toupper((unsigned char)*p);
        if (ch == '/' || ch == '-' || ch == ' ') break;
        if (!isUpAl(ch)) { k = 0; break; }     // beklenmeyen karakter: temel çağrı yok
        out[k++] = ch;
    }
    out[k] = 0;
}

// Kırpılmış, büyük harfli alıcı (en çok 9) -> out
static void trimUpper(const char *in, size_t inLen, char *out, size_t n) {
    size_t a = 0, b = inLen;
    while (a < b && in[a] == ' ') a++;
    while (b > a && in[b - 1] == ' ') b--;
    size_t k = 0;
    for (size_t i = a; i < b && k + 1 < n; i++) out[k++] = (char)toupper((unsigned char)in[i]);
    out[k] = 0;
}

// "TEMEL" ya da "TEMEL-S" / "TEMEL-SS" (S: A-Z 0-9) mi
static bool callMatches(const char *c, const char *base) {
    size_t bl = strlen(base);
    if (!bl || strncmp(c, base, bl) != 0) return false;
    const char *r = c + bl;
    if (!*r) return true;
    if (*r != '-') return false;
    size_t sl = strlen(r + 1);
    if (sl < 1 || sl > 2) return false;
    for (size_t i = 1; i <= sl; i++) if (!isUpAl(r[i])) return false;
    return true;
}

bool amsgForMe(const char *addressee, const char *myCall) {
    if (!addressee) return false;
    char base[AMSG_CALL_MAX], to[AMSG_CALL_MAX + 2];
    amsgBaseCall(myCall, base, sizeof(base));
    if (!base[0]) return false;
    size_t al = strlen(addressee);
    if (al > 9) return false;
    trimUpper(addressee, al, to, sizeof(to));
    return callMatches(to, base);
}

// ---------------------------------------------------------------------
//  Metin süzgeci (font_tr_16 kapsamı: 0x20-0x7E, ° ± · Ç Ö Ü ç ö ü Ğ ğ İ ı Ş ş)
// ---------------------------------------------------------------------
static bool cpInFont(uint32_t cp) {
    if (cp >= 0x20 && cp <= 0x7E) return true;
    static const uint16_t ok[] = {0xB0, 0xB1, 0xB7, 0xC7, 0xD6, 0xDC, 0xE7, 0xF6, 0xFC,
                                  0x11E, 0x11F, 0x130, 0x131, 0x15E, 0x15F};
    for (size_t i = 0; i < sizeof(ok) / sizeof(ok[0]); i++) if (ok[i] == cp) return true;
    return false;
}

void amsgSanitize(const char *in, size_t inLen, char *out, size_t n, int maxChars) {
    if (!out || !n) return;
    size_t k = 0, i = 0;
    int chars = 0;
    while (i < inLen && in[i] && chars < maxChars) {
        unsigned char c = (unsigned char)in[i];
        uint32_t cp = 0;
        size_t len = 1;
        bool bad = false;
        if (c < 0x80) cp = c;
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; len = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; len = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; len = 4; }
        else bad = true;
        if (!bad) {
            for (size_t j = 1; j < len; j++) {
                if (i + j >= inLen || ((unsigned char)in[i + j] & 0xC0) != 0x80) { bad = true; break; }
                cp = (cp << 6) | ((unsigned char)in[i + j] & 0x3F);
            }
            if (!bad && len == 2 && cp < 0x80) bad = true;   // aşırı uzun kodlama
        }
        if (bad) len = 1;
        char enc[3];
        size_t el;
        if (bad || !cpInFont(cp)) { enc[0] = '?'; el = 1; }
        else if (cp < 0x80) { enc[0] = (char)cp; el = 1; }
        else { enc[0] = (char)(0xC0 | (cp >> 6)); enc[1] = (char)(0x80 | (cp & 0x3F)); el = 2; }
        if (k + el + 1 > n) break;
        memcpy(out + k, enc, el);
        k += el;
        chars++;
        i += len;
    }
    out[k] = 0;
}

// ---------------------------------------------------------------------
//  Satır çözümü
// ---------------------------------------------------------------------
static bool isAckRejText(const char *t) {
    if (strncmp(t, "ack", 3) != 0 && strncmp(t, "rej", 3) != 0) return false;
    const char *p = t + 3;
    int a = 0;
    while (isAl(*p) && a < 6) { p++; a++; }
    if (a < 1 || a > 5) return false;
    if (*p == '}') {                         // replyack: "ackNN}AA" / "ackNN}"
        p++;
        int b = 0;
        while (isAl(*p) && b < 6) { p++; b++; }
        if (b > 5) return false;
    }
    return *p == 0;
}

static bool parseInner(const char *line, AmsgPacket &m, int depth) {
    memset(&m, 0, sizeof(m));
    if (!line) return false;
    const char *gt = strchr(line, '>');
    const char *co = strchr(line, ':');
    if (!gt || !co || gt > co) return false;
    size_t sl = (size_t)(gt - line);
    if (sl < 1 || sl > 9) return false;
    for (size_t i = 0; i < sl; i++) if (!isAl(line[i]) && line[i] != '-') return false;
    const char *info = co + 1;
    if (*info == '}' && depth == 0) return parseInner(info + 1, m, 1);
    if (*info != ':') return false;
    const char *ad = info + 1;
    for (int i = 0; i < 9; i++) if (!ad[i] || ad[i] == ':') return false;
    if (ad[9] != ':') return false;
    memcpy(m.src, line, sl);
    m.src[sl] = 0;
    trimUpper(ad, 9, m.to, sizeof(m.to));
    if (!m.to[0]) return false;
    const char *txt = ad + 10;
    size_t tl = strlen(txt);
    while (tl && (txt[tl - 1] == '\r' || txt[tl - 1] == '\n')) tl--;
    // Mesaj numarası: son '{' sonrası 1-5 harf/rakam, isteğe bağlı "}AA"
    const char *br = nullptr;
    for (size_t i = 0; i < tl; i++) if (txt[i] == '{') br = txt + i;
    size_t bodyLen = tl;
    if (br) {
        const char *p = br + 1, *end = txt + tl;
        int a = 0;
        while (p < end && isAl(*p) && a < 6) { p++; a++; }
        bool ok = a >= 1 && a <= 5;
        if (ok && p < end && *p == '}') {
            p++;
            int b = 0;
            while (p < end && isAl(*p) && b < 6) { p++; b++; }
            ok = b <= 5;
        }
        if (ok && p == end) {
            memcpy(m.msgno, br + 1, (size_t)a);
            m.msgno[a] = 0;
            bodyLen = (size_t)(br - txt);
        }
    }
    char raw[AMSG_TEXT_CHARS * 4 + 8];
    size_t rl = bodyLen < sizeof(raw) - 1 ? bodyLen : sizeof(raw) - 1;
    memcpy(raw, txt, rl);
    raw[rl] = 0;
    m.isAckRej = isAckRejText(raw);
    m.isTelemetry = !strncmp(raw, "PARM.", 5) || !strncmp(raw, "UNIT.", 5) || !strncmp(raw, "EQNS.", 5) ||
                    !strncmp(raw, "BITS.", 5);
    amsgSanitize(raw, rl, m.text, sizeof(m.text), AMSG_TEXT_CHARS);
    return true;
}

bool amsgParseLine(const char *line, AmsgPacket &m) { return parseInner(line, m, 0); }

// ---------------------------------------------------------------------
//  Tekrar eleme
// ---------------------------------------------------------------------
void amsgDedupInit(AmsgDedup &d) { memset(&d, 0, sizeof(d)); }

void amsgDedupKey(const AmsgPacket &m, char out[AMSG_ID_MAX]) {
    if (m.msgno[0]) { snprintf(out, AMSG_ID_MAX, "%s", m.msgno); return; }
    uint32_t h = 2166136261u;                        // FNV-1a
    for (const char *p = m.text; *p; ++p) { h ^= (uint8_t)*p; h *= 16777619u; }
    snprintf(out, AMSG_ID_MAX, "~%06x", (unsigned)(h & 0xFFFFFFu));
}

int amsgDedupSeen(AmsgDedup &d, const char *src, const char *id, uint32_t nowS, bool *isNew) {
    for (int i = 0; i < AMSG_DEDUP_N; i++) {
        AmsgSeen &e = d.e[i];
        if (!e.used || strcmp(e.src, src) || strcmp(e.id, id)) continue;
        if (nowS - e.firstS > AMSG_DEDUP_TTL) {      // eski: yeni mesaj gibi
            e.firstS = nowS;
            e.acked = false;
            e.lastAckS = 0;
            if (isNew) *isNew = true;
        } else if (isNew) *isNew = false;
        return i;
    }
    int i = d.next;
    d.next = (d.next + 1) % AMSG_DEDUP_N;
    AmsgSeen &e = d.e[i];
    memset(&e, 0, sizeof(e));
    snprintf(e.src, sizeof(e.src), "%s", src ? src : "");
    snprintf(e.id, sizeof(e.id), "%s", id ? id : "");
    e.firstS = nowS;
    e.used = true;
    if (isNew) *isNew = true;
    return i;
}

// ---------------------------------------------------------------------
//  Hız sınırı
// ---------------------------------------------------------------------
void amsgRateInit(AmsgRate &r) { memset(&r, 0, sizeof(r)); }

bool amsgAckAllowed(AmsgRate &r, AmsgSeen &e, uint32_t nowS) {
    if (e.acked && nowS - e.lastAckS < AMSG_ACK_MIN_GAP_S) return false;
    int recent = 0;
    for (int i = 0; i < r.n; i++) if (nowS - r.t[i] < 60u) recent++;
    if (recent >= AMSG_ACK_PER_MIN) return false;
    r.t[r.head] = nowS;
    r.head = (r.head + 1) % AMSG_ACK_PER_MIN;
    if (r.n < AMSG_ACK_PER_MIN) r.n++;
    e.acked = true;
    e.lastAckS = nowS;
    return true;
}

// ---------------------------------------------------------------------
//  Ack satırı ve gönderme izni
// ---------------------------------------------------------------------
bool amsgAckLine(char *out, size_t n, const char *from, const char *to, const char *msgno) {
    if (!out || !n) return false;
    out[0] = 0;
    if (!from || !to || !msgno) return false;
    size_t fl = strlen(from), tl = strlen(to), ml = strlen(msgno);
    if (fl < 1 || fl > 9 || tl < 1 || tl > 9 || ml < 1 || ml > 5) return false;
    for (size_t i = 0; i < ml; i++) if (!isAl(msgno[i])) return false;
    for (size_t i = 0; i < tl; i++) if (!isAl(to[i]) && to[i] != '-') return false;
    int w = snprintf(out, n, "%s>%s,TCPIP*::%-9s:ack%s", from, AMSG_TOCALL, to, msgno);
    if (w < 0 || (size_t)w >= n) { out[0] = 0; return false; }
    return true;
}

bool amsgTxAllowed(const char *line, const char *myCall) {
    if (!line) return false;
    char base[AMSG_CALL_MAX];
    amsgBaseCall(myCall, base, sizeof(base));
    if (!base[0]) return false;
    size_t L = strlen(line);
    if (L > AMSG_LINE_MAX) return false;
    for (size_t i = 0; i < L; i++) if ((unsigned char)line[i] < 0x20 || (unsigned char)line[i] > 0x7E) return false;
    // Kaynak
    const char *gt = strchr(line, '>');
    if (!gt) return false;
    char src[AMSG_CALL_MAX];
    size_t sl = (size_t)(gt - line);
    if (sl < 1 || sl > 9) return false;
    memcpy(src, line, sl);
    src[sl] = 0;
    if (!callMatches(src, base)) return false;
    // TOCALL: APZ + 0-3 büyük harf/rakam, ardından ",TCPIP*::"
    const char *p = gt + 1;
    if (strncmp(p, "APZ", 3) != 0) return false;
    p += 3;
    int k = 0;
    while (isUpAl(*p) && k < 4) { p++; k++; }
    if (k > 3) return false;
    static const char MID[] = ",TCPIP*::";
    if (strncmp(p, MID, sizeof(MID) - 1) != 0) return false;
    p += sizeof(MID) - 1;
    // Alıcı: 9 karakter, sola yaslı (harf/rakam/'-', sonra boşluk), boş değil
    bool sp = false;
    for (int i = 0; i < 9; i++) {
        char c = p[i];
        if (!c) return false;
        if (c == ' ') { if (i == 0) return false; sp = true; continue; }
        if (sp || !(isAl(c) || c == '-')) return false;
    }
    p += 9;
    if (strncmp(p, ":ack", 4) != 0) return false;
    p += 4;
    k = 0;
    while (isAl(*p) && k < 6) { p++; k++; }
    return k >= 1 && k <= 5 && *p == 0;
}

// ---------------------------------------------------------------------
//  logresp + passcode biçimi
// ---------------------------------------------------------------------
int amsgLogresp(const char *line, char *server, size_t n) {
    if (server && n) server[0] = 0;
    if (!line || line[0] != '#') return -1;
    const char *p = strstr(line, "logresp ");
    if (!p) return -1;
    p += 8;
    while (*p == ' ') p++;
    while (*p && *p != ' ') p++;                 // çağrı
    while (*p == ' ') p++;
    int r;
    if (!strncmp(p, "verified", 8) && (p[8] == ',' || p[8] == ' ' || !p[8])) r = 1;
    else r = 0;                                  // "unverified" ya da bilinmeyen: doğrulanmamış
    const char *sv = strstr(p, "server ");
    if (sv && server && n) {
        sv += 7;
        size_t k = 0;
        while (sv[k] && sv[k] != '\r' && sv[k] != '\n' && k + 1 < n) { server[k] = sv[k]; k++; }
        server[k] = 0;
    }
    return r;
}

bool amsgPassValid(const char *s, int *out) {
    if (!s) return false;
    size_t L = strlen(s);
    if (L < 1 || L > 5) return false;
    long v = 0;
    for (size_t i = 0; i < L; i++) {
        if (s[i] < '0' || s[i] > '9') return false;
        v = v * 10 + (s[i] - '0');
    }
    if (v > 32767) return false;
    if (out) *out = (int)v;
    return true;
}

// ---------------------------------------------------------------------
//  Son mesajlar
// ---------------------------------------------------------------------
void amsgListInit(AmsgList &l) { memset(&l, 0, sizeof(l)); }

AmsgItem *amsgListAdd(AmsgList &l, const AmsgPacket &m, int64_t t) {
    AmsgItem &it = l.it[l.head];
    memset(&it, 0, sizeof(it));
    snprintf(it.from, sizeof(it.from), "%s", m.src);
    snprintf(it.to, sizeof(it.to), "%s", m.to);
    snprintf(it.msgno, sizeof(it.msgno), "%s", m.msgno);
    snprintf(it.text, sizeof(it.text), "%s", m.text);
    it.t = t;
    it.ack = m.msgno[0] ? AMSG_ACK_NO : AMSG_ACK_NONE;
    l.head = (l.head + 1) % AMSG_LIST_N;
    if (l.n < AMSG_LIST_N) l.n++;
    l.total++;
    return &it;
}

AmsgItem *amsgListFind(AmsgList &l, const char *from, const char *msgno) {
    if (!from || !msgno || !msgno[0]) return nullptr;
    for (int k = 0; k < l.n; k++) {
        int i = (l.head - 1 - k + AMSG_LIST_N) % AMSG_LIST_N;
        if (!strcmp(l.it[i].from, from) && !strcmp(l.it[i].msgno, msgno)) return &l.it[i];
    }
    return nullptr;
}

int amsgListCopy(const AmsgList &l, AmsgItem *out, int max) {
    int c = 0;
    for (int k = 0; k < l.n && c < max; k++) {
        int i = (l.head - 1 - k + AMSG_LIST_N) % AMSG_LIST_N;
        out[c++] = l.it[i];
    }
    return c;
}

const char *amsgModeText(bool passSet, int verified) {
    if (!passSet) return "Yalnız dinleme (passcode yok)";
    if (verified == 1) return "Passcode doğrulandı: mesajlara ack gönderilir";
    if (verified == 0) return "Passcode doğrulanmadı: yalnız dinleme, ack yok";
    return "Passcode ile giriş bekleniyor";
}
