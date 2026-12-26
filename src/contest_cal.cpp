// =====================================================================
//  contest_cal.cpp — DX yarışma takvimi deposu. Bkz. contest_cal.h
//
//  Önbellek: "spiffs" veri bölümü HAM kullanılır (dosya sistemi yok, bu
//  yüzden ilk açılışta biçimlendirme de yok). İki yuva dönüşümlü yazılır;
//  başlık (CRC'li) en son yazıldığından yarım kalan yazım geçersiz sayılır ve
//  öbür yuva kullanılır. Yazım 4 KB'lık adımlarla, uiTick başına bir adım.
// =====================================================================
#include "contest_cal.h"
#include "app_state.h"
#include "config.h"
#include "ota.h"
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <esp_partition.h>
#include <time.h>

#ifndef CONTEST_URL
#define CONTEST_URL "https://contestclock.com/api/contests"
#endif

#ifndef LOCAL_TZ_SHORT
#define LOCAL_TZ_SHORT "Local"
#endif

#define PS_CAPS     (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define SLOT_SIZE   0x20000u           // 128 KB; en büyük içerik CT_PACK_MAX (~72 KB)
#define SECT        4096u
#define HDR_ROOM    64u                // yuvanın başı: CtCacheHdr
#define MAX_PAYLOAD (SLOT_SIZE - HDR_ROOM)
static_assert(CT_PACK_MAX <= MAX_PAYLOAD && sizeof(CtCacheHdr) <= HDR_ROOM, "onbellek yuvasi");

volatile uint32_t g_contestVersion = 0;

static CtTable  *s_live = nullptr;     // PSRAM, g_dataMutex
static CtTable  *s_work = nullptr;     // PSRAM, yalnız çekim görevi (bitince s_live ile takas)
static CtParser *s_parser = nullptr;   // PSRAM, yalnız çekim görevi
static CtStars  *s_stars = nullptr;    // PSRAM, yalnız LVGL görevi (ve setup)
static char      s_err[56] = "";       // g_dataMutex
static int       s_fails = 0;          // yalnız çekim görevi
static uint32_t  s_nextMs = 0;
static volatile bool s_cacheDirty = false;

static bool timeOk(int64_t t) { return t > 1700000000; }

int32_t contestLocalOff(int64_t t) {
    time_t tt = (time_t)t;
    struct tm l;
    localtime_r(&tt, &l);
    // Yerel alanları UTC sayıp epoch'a çevir: fark = kayma (yaz saati dahil)
    int64_t days = 365LL * (l.tm_year - 70) + (l.tm_year - 69) / 4 + l.tm_yday;   // 1970-2099
    return (int32_t)(days * 86400 + l.tm_hour * 3600 + l.tm_min * 60 + l.tm_sec - t);
}

// ---------------------------------------------------------------------
//  Flash önbelleği
// ---------------------------------------------------------------------
static const esp_partition_t *s_part = nullptr;
static CtCacheHdr s_hdr = {};          // flash'taki geçerli başlık (LVGL görevi / setup)
static int        s_slot = -1;

static void cacheLoad() {
    uint32_t t0 = millis();
    s_part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
    if (!s_part || s_part->size < 2 * SLOT_SIZE) {
        Serial.println("[TAKVIM] Onbellek bolumu yok, takvim yalniz RAM'de");
        s_part = nullptr;
        return;
    }
    CtCacheHdr h[2];
    for (int i = 0; i < 2; i++)
        if (esp_partition_read(s_part, i * SLOT_SIZE, &h[i], sizeof(h[i])) != ESP_OK) memset(&h[i], 0, sizeof(h[i]));
    // En yeni yuva bozuksa öbürüne düş
    for (int tries = 0; tries < 2; tries++) {
        int k = ctHdrPick(h, MAX_PAYLOAD);
        if (k < 0) break;
        uint8_t *b = (uint8_t *)heap_caps_malloc(h[k].len + 1, PS_CAPS);
        bool ok = b && esp_partition_read(s_part, k * SLOT_SIZE + HDR_ROOM, b, h[k].len) == ESP_OK &&
                  ctCrc32(b, h[k].len) == h[k].crc && ctUnpack(*s_live, b, h[k].len, (int)h[k].count);
        heap_caps_free(b);
        if (ok) {
            s_live->fetchedAt = h[k].fetchedAt;
            s_live->fromDay = h[k].fromDay;
            s_live->days = (uint16_t)h[k].days;
            s_hdr = h[k];
            s_slot = k;
            break;
        }
        h[k].magic = 0;
    }
    if (s_slot < 0) ctTableClear(*s_live);
    Serial.printf("[TAKVIM] Onbellek: %d yarisma, yuva %d, %u B (%u ms)\n", s_live->n, s_slot, (unsigned)s_hdr.len,
                  (unsigned)(millis() - t0));
}

struct CacheWrite {
    uint8_t   *buf;                    // PSRAM; nullptr = yazım yok
    uint32_t   len, pos;               // pos: yazılan içerik
    int        slot;
    uint32_t   maxMs, t0;
    CtCacheHdr hdr;
};
static CacheWrite s_wr = {};

static void cacheEnd(const char *res) {
    Serial.printf("[TAKVIM] Onbellek yazimi: %s, %u B, en uzun adim %u ms, toplam %u ms\n", res, (unsigned)s_wr.len,
                  (unsigned)s_wr.maxMs, (unsigned)(millis() - s_wr.t0));
    heap_caps_free(s_wr.buf);
    s_wr.buf = nullptr;
}

// Günde en çok bir ve yalnız içerik değiştiyse
static void cacheBegin(time_t now) {
    if (s_slot >= 0 && s_hdr.wroteAt / 86400 == (uint32_t)now / 86400) return;   // bugün yazıldı: bayrak kalır
    s_cacheDirty = false;
    uint8_t *b = (uint8_t *)heap_caps_malloc(CT_PACK_MAX, PS_CAPS);
    if (!b) return;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    size_t len = ctPack(*s_live, b, CT_PACK_MAX);
    uint32_t crc = ctCrc32(b, len);
    ctHdrMake(s_wr.hdr, *s_live, s_hdr.seq + 1, (uint32_t)len, crc, (uint32_t)now);
    xSemaphoreGive(g_dataMutex);
    if (!len || (s_slot >= 0 && s_hdr.crc == crc && s_hdr.len == len && s_hdr.fromDay == s_wr.hdr.fromDay && s_hdr.days == s_wr.hdr.days)) {
        heap_caps_free(b);
        return;
    }
    s_wr.buf = b;
    s_wr.len = (uint32_t)len;
    s_wr.pos = 0;
    s_wr.slot = s_slot == 0 ? 1 : 0;
    s_wr.maxMs = 0;
    s_wr.t0 = millis();
}

// Bir sektör sil + yaz; içerik bitince başlık
static void cacheStep() {
    const uint32_t t0 = millis(), base = s_wr.slot * SLOT_SIZE;
    if (s_wr.pos < s_wr.len) {
        const uint32_t at = HDR_ROOM + s_wr.pos, sect = at / SECT * SECT;
        uint32_t k = sect + SECT - at;
        if (k > s_wr.len - s_wr.pos) k = s_wr.len - s_wr.pos;
        if (esp_partition_erase_range(s_part, base + sect, SECT) != ESP_OK ||
            esp_partition_write(s_part, base + at, s_wr.buf + s_wr.pos, k) != ESP_OK) { cacheEnd("HATA"); return; }
        s_wr.pos += k;
        const uint32_t el = millis() - t0;
        if (el > s_wr.maxMs) s_wr.maxMs = el;
        return;
    }
    if (esp_partition_write(s_part, base, &s_wr.hdr, sizeof(s_wr.hdr)) != ESP_OK) { cacheEnd("HATA"); return; }
    s_hdr = s_wr.hdr;
    s_slot = s_wr.slot;
    cacheEnd("tamam");
}

// ---------------------------------------------------------------------
//  Yıldızlar (NVS "ctStar", en çok 32 x 44 B)
// ---------------------------------------------------------------------
static void starsSave() {
    Preferences p;
    p.begin("pano", false);
    if (s_stars->n) p.putBytes("ctStar", s_stars->s, sizeof(CtStar) * (size_t)s_stars->n);
    else            p.remove("ctStar");
    p.end();
}

static void starsLoad() {
    Preferences p;
    p.begin("pano", true);
    size_t n = p.isKey("ctStar") ? p.getBytesLength("ctStar") : 0;
    CtStar *b = n && n <= sizeof(s_stars->s) ? (CtStar *)heap_caps_malloc(n, PS_CAPS) : nullptr;
    if (b && p.getBytes("ctStar", b, n) == n) ctStarsLoad(*s_stars, b, n);
    heap_caps_free(b);
    p.end();
}

bool contestStarred(const char *id) { return s_stars && ctStarFind(*s_stars, id) >= 0; }

int contestStarToggle(const char *id) {
    if (!s_stars) return -1;
    int r = ctStarToggle(*s_stars, id);
    if (r >= 0) starsSave();
    return r;
}

// ---------------------------------------------------------------------
void contestInit() {
    s_live   = (CtTable *)heap_caps_calloc(1, sizeof(CtTable), PS_CAPS);
    s_work   = (CtTable *)heap_caps_calloc(1, sizeof(CtTable), PS_CAPS);
    s_parser = (CtParser *)heap_caps_calloc(1, sizeof(CtParser), PS_CAPS);
    s_stars  = (CtStars *)heap_caps_calloc(1, sizeof(CtStars), PS_CAPS);
    if (!s_live || !s_work || !s_parser || !s_stars) {
        Serial.println("[TAKVIM] HATA: PSRAM ayrilamadi, yarisma takvimi kapali");
        heap_caps_free(s_live); heap_caps_free(s_work); heap_caps_free(s_parser); heap_caps_free(s_stars);
        s_live = s_work = nullptr;
        s_parser = nullptr;
        s_stars = nullptr;
        return;
    }
    starsLoad();
    cacheLoad();
    g_contestVersion = g_contestVersion + 1;
}

bool contestCopy(CtTable *out) {
    if (!s_live || !out) return false;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    memcpy(out, s_live, offsetof(CtTable, r) + sizeof(CtRec) * (size_t)s_live->n);
    xSemaphoreGive(g_dataMutex);
    return true;
}

void contestInfo(ContestInfo *o) {
    memset(o, 0, sizeof(*o));
    if (!s_live) { strlcpy(o->err, "PSRAM ayrılamadı", sizeof(o->err)); return; }
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    o->haveData = s_live->n > 0;
    o->fetchedAt = s_live->fetchedAt;
    strlcpy(o->err, s_err, sizeof(o->err));
    xSemaphoreGive(g_dataMutex);
}

// ---------------------------------------------------------------------
//  Çekim (fetchTask; s_live'ı yalnız bu görev değiştirir)
// ---------------------------------------------------------------------
bool contestFetchDue(uint32_t nowMs) {
    if (!s_live || g_otaState == OTAS_RUN) return false;
    const int64_t now = time(nullptr);
    if (!timeOk(now)) return false;                         // tarih aralığı saatsiz kurulamaz
    if (s_fails && (int32_t)(nowMs - s_nextMs) < 0) return false;
    return ctFetchNeeded(now, s_live->fetchedAt, s_live->days, settingsGet().ctDays);
}

CtParser *contestFetchBegin(char *url, size_t n) {
    const int64_t now = time(nullptr);
    const uint16_t days = settingsGet().ctDays;
    if (!ctBuildUrl(url, n, CONTEST_URL, now, days)) return nullptr;
    ctParseInit(*s_parser, *s_work, now, contestLocalOff);
    s_work->days = days;
    s_work->fromDay = ctDayNum(now, nullptr) - CT_BACK_DAYS;
    return s_parser;
}

void contestFetchEnd(int code, bool aborted) {
    if (aborted) return;                                    // OTA bitince (ya da başarısızsa) yeniden denenir
    char err[56] = "";
    const bool ok = code == 200 && ctParseFinish(*s_parser);   // 200 değilse ayrıştırıcı kurulmamış olabilir
    const int64_t now = time(nullptr);
    if (code != 200) snprintf(err, sizeof(err), code > 0 ? "HTTP hata %d" : "Bağlantı hatası (%d)", code);
    else if (!ok)    strlcpy(err, "Yanıt eksik ya da bozuk", sizeof(err));
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    if (ok) {
        ctMergeOngoing(*s_work, *s_live, now);
        s_work->fetchedAt = now;
        CtTable *t = s_live;
        s_live = s_work;
        s_work = t;
    }
    strlcpy(s_err, err, sizeof(s_err));
    g_contestVersion = g_contestVersion + 1;
    xSemaphoreGive(g_dataMutex);
    if (ok) {
        s_fails = 0;
        s_cacheDirty = true;                                // yazım LVGL görevinde
        Serial.printf("[TAKVIM] OK %d yarisma (%d gun), biten %d, atlanan %d\n", s_live->n, (int)s_live->days,
                      s_parser->ended, s_parser->skipped);
        if (s_live->dropped) Serial.printf("[TAKVIM] UYARI: sinir %d kayit, %d yarisma alinmadi\n", CT_MAX_REC, s_live->dropped);
    } else {
        if (s_fails < 100) s_fails++;
        const uint16_t w = ctBackoffMin(s_fails, code == 401 || code == 403 || code == 429 || code == 451);
        s_nextMs = millis() + w * 60000UL;
        Serial.printf("[TAKVIM] HATA %s, %u dk sonra yeniden\n", err, (unsigned)w);
    }
}

// ---------------------------------------------------------------------
//  LVGL görevi
// ---------------------------------------------------------------------
void contestUiTick(time_t now) {
    if (!s_live) return;
    if (s_part && g_otaState != OTAS_RUN) {                 // OTA da flash'a yazıyor: bekle
        if (s_wr.buf) { cacheStep(); return; }
        if (s_cacheDirty && timeOk(now)) cacheBegin(now);
    }
    static uint32_t last = 0;
    if (millis() - last < 5000 || !timeOk(now) || !s_stars->n) return;
    last = millis();
    const uint16_t lead = settingsGet().ctRem;
    char t[NF_TEXT + 64];
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    const int i = ctReminderNext(*s_live, *s_stars, now, lead);
    if (i >= 0) ctFmtReminder(t, sizeof(t), s_live->r[i], now, contestLocalOff, LOCAL_TZ_SHORT);
    xSemaphoreGive(g_dataMutex);
    if (i < 0) return;
    starsSave();                                            // "hatırlatıldı" kalıcı: yeniden açılışta yinelenmez
    notifyPost(NF_CONTEST, t);                              // birden çoksa sonraki 5 sn sonra
}
