// =====================================================================
//  contest.h — DX yarışma takvimi (madde 44), saf C++ (Arduino'suz), testli:
//              test/test_contest
//
//  - CtParser   : contestclock.com /api/contests yanıtını AKIŞ halinde (bayt
//                 bayt) ayrıştırır; yalnız gereken alanlar CtRec'e yazılır.
//                 Gövde hiçbir zaman tümüyle belleğe alınmaz.
//  - CtTable    : başlangıca göre sıralı, en çok CT_MAX_REC kayıt (PSRAM)
//  - ctViewBuild: süre / mod / bant / "Büyükler" filtresi
//  - ctFmt*     : ekrandaki metinler (gün, aralık, mod, bant, kalan süre)
//  - ctPack     : flash önbelleği için sıkışık biçim + CRC'li başlık
//  - CtStars    : yıldızlı yarışmalar ve tek seferlik hatırlatma
//
//  Veri: contestclock.com, CC BY 4.0 (ekranda ve README'de atıf).
//  Zamanlar unix sn (UTC). Yerel saat CtTzOff ile (o andaki kayma, sn);
//  nullptr = UTC.
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

#define CT_MAX_REC   400
#define CT_ID_MAX    40      // sonlandırıcı dahil
#define CT_NAME_MAX  64
#define CT_SPON_MAX  56

typedef int32_t (*CtTzOff)(int64_t utc);

// ---- Modlar ----
#define CT_M_CW    0x0001
#define CT_M_SSB   0x0002
#define CT_M_AM    0x0004
#define CT_M_FM    0x0008
#define CT_M_RTTY  0x0010
#define CT_M_FT    0x0020    // FT8/FT4
#define CT_M_DIG   0x0040    // diğer dijital
#define CT_M_MIX   0x0080    // "Mixed": her mod filtresinden geçer
#define CT_M_OTHER 0x0100    // tanınmayan ad
#define CT_M_VOICE (CT_M_SSB | CT_M_AM | CT_M_FM)
#define CT_M_DATA  (CT_M_RTTY | CT_M_FT | CT_M_DIG)

enum CtModeClass : uint8_t { CTC_NONE = 0, CTC_CW, CTC_SSB, CTC_DIG, CTC_MIXED };
enum CtModeFilter : uint8_t { CTF_ALL = 0, CTF_CW, CTF_SSB, CTF_DIG };

// ---- Bantlar: bit sırası düşük frekanstan yükseğe ----
enum CtBand : uint8_t {
    CTB_160 = 0, CTB_80, CTB_60, CTB_40, CTB_30, CTB_20, CTB_17, CTB_15, CTB_12, CTB_10, CTB_6, CTB_4, CTB_2,
    CTB_125M, CTB_70CM, CTB_33CM, CTB_23CM, CTB_13CM, CTB_9CM, CTB_6CM, CTB_3CM, CTB_12MM, CTB_OTHER, CTB_COUNT
};
#define CT_BAND_ALL (-1)

#define CT_F_BIG     0x01    // "Büyükler" tablosunda
#define CT_F_ROLLING 0x02    // herkes kendi yerel saatinde başlar

struct CtRec {
    int64_t  start, end, logDue;     // logDue 0 = bilinmiyor
    uint32_t bands;                  // 1 << CtBand; 0 = bilinmiyor
    uint16_t modes;                  // CT_M_*
    uint8_t  flags;                  // CT_F_*
    char     id[CT_ID_MAX];
    char     name[CT_NAME_MAX];      // fontta olan karakterlere süzülmüş
    char     sponsor[CT_SPON_MAX];
};

struct CtTable {
    int      n;
    int      dropped;                // sınır dolduğu için atılan
    int64_t  fetchedAt;              // başarılı çekim (0 = hiç)
    int32_t  fromDay;                // istenen pencerenin ilk günü (unix gün, UTC)
    uint16_t days;                   // istenen süre (gün)
    CtRec    r[CT_MAX_REC];
};

void ctTableClear(CtTable &t);
// Aynı id+start varsa ya da yer yoksa eklemez. "Büyükler" bayrağını da koyar.
bool ctAddRec(CtTable &t, const CtRec &r);
void ctSort(CtTable &t);             // başlangıç, bitiş, ad
// Eski tabloda, pencereden önce başlamış ama hâlâ süren kayıtları yeniye taşır
void ctMergeOngoing(CtTable &to, const CtTable &old, int64_t now);

// ---- Akış ayrıştırıcı ----
#define CT_JSON_DEPTH 10
struct CtParser {
    CtTable *t;
    CtTzOff  tz;
    int64_t  now;                    // bitişi bundan önce olanlar alınmaz
    uint8_t  st, lex, depth, u8need, uleft;
    bool     isKey, inOcc, sawOcc, err;
    char     stk[CT_JSON_DEPTH];
    uint32_t cp, hiSur;
    char     key[24];
    uint16_t keyN, valN;
    char     val[160];
    long     count;                  // yanıttaki "count" (-1 = yok)
    int      seen, skipped, ended;   // görülen / kullanılamayan / bitmiş kayıt
    // o anki kayıt
    CtRec    cur;
    bool     rolling;
    int64_t  tStart, tEnd, tStartW, tEndW;
    uint8_t  have;                   // 1 start, 2 end, 4 start_wall, 8 end_wall
};
void ctParseInit(CtParser &p, CtTable &t, int64_t now, CtTzOff tz);
bool ctParseFeed(CtParser &p, const char *d, size_t n);   // false: bozuk JSON
// Yanıt tam ve tutarlı mı (kök nesne kapandı, "count" tuttu, en az 1
// kullanılabilir kayıt).
// Tabloyu sıralar. false ise tablo KULLANILMAMALI (eski veri korunur).
bool ctParseFinish(CtParser &p);

// "2026-12-26T08:30:00Z", "...+03:00", saniyesiz ve bölgesiz de olur (UTC sayılır)
bool ctParseIso(const char *s, int64_t *out);
uint16_t ctModeBit(const char *name);
uint32_t ctBandBit(const char *name);
bool ctIsBig(const char *id);
// Kod noktasını fontta olan karaktere çevirip ekler (UTF-8); sığmazsa eklemez
void ctPutCp(char *buf, size_t cap, uint16_t *n, uint32_t cp);

// ---- İstek ----
#define CT_BACK_DAYS 6               // pencere bugünden bu kadar önce başlar (sürenler için)
bool ctBuildUrl(char *out, size_t n, const char *base, int64_t now, uint16_t days);
uint16_t ctBackoffMin(int fails, bool refused);   // hatadan sonra bekleme (dk)
bool ctFetchNeeded(int64_t now, int64_t fetchedAt, uint16_t haveDays, uint16_t wantDays);

// ---- Ayar sınırları ----
#define CT_DAYS_DEF 31
#define CT_REM_DEF  60
extern const uint16_t CT_DAYS_OPT[5];             // 7 14 31 62 92
extern const char *const CT_DAYS_TXT[5];
extern const uint16_t CT_REM_OPT[3];              // 0 60 1440 (dk)
extern const char *const CT_REM_TXT[3];
int ctDaysIdx(long days);                         // -1: geçersiz
int ctRemIdx(long min);

// ---- Görünüm ----
struct CtFilter {
    uint8_t  mode;                   // CtModeFilter
    int8_t   band;                   // CtBand ya da CT_BAND_ALL
    bool     big;
    uint16_t days;
};
// idx: tablo indeksleri (başlangıç sırası; sürenler en üstte). noBand: bant
// filtresi yüzünden elenen, bandı bilinmeyen yarışma sayısı.
int ctViewBuild(const CtTable &t, const CtFilter &f, int64_t now, CtTzOff tz, uint16_t *idx, int max, int *noBand);
uint8_t ctModeClass(uint16_t modes);
bool ctModeMatch(uint16_t modes, uint8_t filter);

int32_t ctDayNum(int64_t t, CtTzOff tz);          // gösterilen dilimdeki gün
// Ajandada kaydın grubu: başlangıç günü, süren/dünden kalan ise bugün
int32_t ctGroupDay(const CtRec &r, int64_t now, CtTzOff tz);
void ctCivil(int32_t day, int *y, int *m, int *d, int *wd);    // wd: 0 = Pazar

void ctFmtDay(char *b, size_t n, int32_t day);                 // "Ara Cmt"
void ctFmtWhen(char *b, size_t n, int64_t t, CtTzOff tz);      // "26.12 08:30"
void ctFmtRange(char *b, size_t n, const CtRec &r, CtTzOff tz);
void ctFmtModes(char *b, size_t n, uint16_t modes);            // "CW SSB", yoksa "?"
void ctFmtBands(char *b, size_t n, uint32_t bands);            // "80 40 m 70 cm", yoksa "?"
void ctFmtStatus(char *b, size_t n, const CtRec &r, int64_t now);
void ctFmtReminder(char *b, size_t n, const CtRec &r, int64_t now, CtTzOff tz, const char *tzName);

// ---- Flash önbelleği ----
uint32_t ctCrc32(const uint8_t *d, size_t n, uint32_t crc = 0);
size_t ctPack(const CtTable &t, uint8_t *b, size_t cap);       // 0 = sığmadı
bool   ctUnpack(CtTable &t, const uint8_t *b, size_t n, int count);
#define CT_PACK_MAX (CT_MAX_REC * (19 + CT_ID_MAX + CT_NAME_MAX + CT_SPON_MAX))
struct CtCacheHdr {
    uint32_t magic, seq, len, crc, count, days, fetchedAt, wroteAt;
    int32_t  fromDay;
    uint32_t hcrc;
};
void ctHdrMake(CtCacheHdr &h, const CtTable &t, uint32_t seq, uint32_t len, uint32_t crc, uint32_t wroteAt);
bool ctHdrOk(const CtCacheHdr &h, uint32_t maxLen);
int  ctHdrPick(const CtCacheHdr h[2], uint32_t maxLen);        // yeni geçerli yuva, -1 = yok

// ---- Yıldızlar ve hatırlatma ----
#define CT_STAR_MAX 32
struct CtStar {
    char     id[CT_ID_MAX];
    uint32_t remStart;               // son hatırlatılan başlangıç (0 = yok)
};
struct CtStars {
    int    n;
    CtStar s[CT_STAR_MAX];
};
int  ctStarFind(const CtStars &s, const char *id);             // -1 = yok
int  ctStarToggle(CtStars &s, const char *id);                 // 1 eklendi, 0 silindi, -1 dolu
bool ctStarsLoad(CtStars &s, const void *blob, size_t n);
// Hatırlatma zamanı gelen ilk kayıt (tablo indeksi) ya da -1; yıldızı
// "hatırlatıldı" işaretler (çağıran NVS'e yazar). Başlamış yarışma hatırlatılmaz.
int  ctReminderNext(const CtTable &t, CtStars &s, int64_t now, uint16_t leadMin);
