// =====================================================================
//  sat.cpp — Uydu geçişleri: TLE deposu (PSRAM), SGP4 hesap görevi,
//            hatırlatma. Bkz. sat.h
//
//  Bellek: TLE deposu, görünüm, SGP4 durumları (her uydu ~1 KB) ve
//  görev yığını PSRAM'de. Bu dosyada NVS/flash yazımı YOK.
// =====================================================================
#include "sat.h"
#include "app_state.h"
#include "station.h"
#include "satlook.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <math.h>

#define PS_CAPS (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)

volatile uint32_t g_satVersion = 0;

struct TleStore {
    char     l1[SAT_MAX][70];
    char     l2[SAT_MAX][70];
    uint32_t ver;                  // her yeni TLE'de artar
};

static TleStore *s_tle  = nullptr;     // PSRAM, g_dataMutex
static SatView  *s_view = nullptr;     // PSRAM, g_dataMutex
static uint32_t  s_nextFetchMs = 0;
static bool      s_fetchEver = false;

// ---------------------------------------------------------------------
//  TLE deposu (fetchTask yazar)
// ---------------------------------------------------------------------
bool satTleFetchDue(uint32_t nowMs) {
    if (!s_tle || !s_view) return false;
    return !s_fetchEver || (int32_t)(nowMs - s_nextFetchMs) >= 0;
}

void satTleStore(int idx, uint8_t st, const char *l1, const char *l2) {
    if (!s_tle || !s_view || idx < 0 || idx >= SAT_COUNT) return;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    if (st == TLE_OK) {
        if (strcmp(s_tle->l1[idx], l1) != 0 || strcmp(s_tle->l2[idx], l2) != 0) {
            strlcpy(s_tle->l1[idx], l1, sizeof(s_tle->l1[idx]));
            strlcpy(s_tle->l2[idx], l2, sizeof(s_tle->l2[idx]));
            s_tle->ver++;
        }
        int64_t ep = 0;
        tleEpochUnix(l1, &ep);
        s_view->tleEpoch[idx] = ep;
        s_view->tleSt[idx] = TLE_OK;
    } else if (st == TLE_NODATA) {     // yörüngede değil: eski TLE de silinir
        if (s_tle->l1[idx][0]) s_tle->ver++;
        s_tle->l1[idx][0] = s_tle->l2[idx][0] = 0;
        s_view->tleSt[idx] = TLE_NODATA;
    } else if (s_view->tleSt[idx] != TLE_OK) {
        s_view->tleSt[idx] = TLE_ERR;  // geçici hata: elde TLE varsa korunur
    }
    xSemaphoreGive(g_dataMutex);
}

void satTleFetchDone(int okCount, const char *err, uint32_t nowMs) {
    if (!s_view) return;
    s_fetchEver = true;
    s_nextFetchMs = nowMs + (okCount > 0 ? SAT_TLE_OK_MIN : SAT_TLE_ERR_MIN) * 60000UL;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    time_t now = time(nullptr);
    s_view->tleLastTry = now;
    if (okCount > 0) s_view->tleFetchedAt = now;
    int n = 0;
    for (int i = 0; i < SAT_COUNT; i++) n += s_view->tleSt[i] == TLE_OK;
    s_view->nTleOk = (uint8_t)n;
    strlcpy(s_view->err, err ? err : "", sizeof(s_view->err));
    g_satVersion = g_satVersion + 1;
    xSemaphoreGive(g_dataMutex);
    Serial.printf("[UYDU] TLE: %d/%d tamam %s\n", n, SAT_COUNT, err ? err : "");
}

bool satCopyView(SatView *out) {
    if (!s_view || !out) return false;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    memcpy(out, s_view, sizeof(SatView));
    xSemaphoreGive(g_dataMutex);
    return true;
}

// ---------------------------------------------------------------------
//  Hesap görevi
// ---------------------------------------------------------------------
static uint8_t    *s_props = nullptr;          // SAT_COUNT x satPropSize(), PSRAM
static bool        s_propOk[SAT_MAX];
static SatPassRow *s_work = nullptr;           // birleştirme tamponu, PSRAM
static NfCooldown *s_remCd = nullptr;

// Görev çalışma alanı (PSRAM): statik dizi dahili RAM'i (.bss) büyütürdü
struct SatScratch {
    SatPass    tmp[8];
    SatPassRow rows[SAT_PASS_MAX];
    float      az[SAT_MAX], el[SAT_MAX];
    bool       ok[SAT_MAX], apx[SAT_MAX];
    char       l1[70], l2[70];
};
static SatScratch *s_x = nullptr;

static SatProp *propOf(int i) { return (SatProp *)(s_props + (size_t)i * satPropSize()); }

// TLE ya da konum değişince SGP4 durumlarını yeniden kur
static void rebuildProps(double lat, double lon) {
    char *l1 = s_x->l1, *l2 = s_x->l2;
    for (int i = 0; i < SAT_COUNT; i++) {
        xSemaphoreTake(g_dataMutex, portMAX_DELAY);
        strlcpy(l1, s_tle->l1[i], sizeof(s_x->l1));
        strlcpy(l2, s_tle->l2[i], sizeof(s_x->l2));
        xSemaphoreGive(g_dataMutex);
        s_propOk[i] = l1[0] && satPropInit(propOf(i), l1, l2, lat, lon, 0);
    }
}

static int cmpAos(const void *a, const void *b) {
    int64_t x = ((const SatPassRow *)a)->p.aos, y = ((const SatPassRow *)b)->p.aos;
    return x < y ? -1 : x > y ? 1 : 0;
}

// Geçiş hesabı ~50 sn sürer ve iki çekirdeğin ortak önbelleğini doldurur: kartta
// ölçüldü, bu sırada ekran çizimi 7-8 kat yavaşlıyor. Ekrana dokunulurken ve
// fling sürerken bekler; hesap başına en çok SAT_HOLD_MAX_MS (hatırlatma gecikmesin).
#define SAT_HOLD_MS      1500u
#define SAT_HOLD_MAX_MS  120000u
static uint32_t s_holdLeft = 0;

static bool lookYield(void *ctx, int64_t t, double *az, double *el) {
    while (s_holdLeft && millis() - g_uiBusyMs < SAT_HOLD_MS) {
        vTaskDelay(pdMS_TO_TICKS(20));
        s_holdLeft = s_holdLeft > 20 ? s_holdLeft - 20 : 0;
    }
    return satPropLookCb(ctx, t, az, el);
}

// 24 saatlik geçiş listesi (GEO hariç). Uzun sürer (yazılımsal double):
// uydular arası görev bırakılır.
static void computePasses(const Settings &s, time_t now) {
    SatPass *tmp = s_x->tmp;
    int n = 0;
    s_holdLeft = SAT_HOLD_MAX_MS;
    for (int i = 0; i < SAT_COUNT; i++) {
        if (SAT_CATALOG[i].group == SG_GEO || !s_propOk[i] || !spSatEnabled(i, s.satGrp, s.satOn)) continue;
        int k = spFindPasses(lookYield, propOf(i), (int64_t)now, (int64_t)now + SAT_HORIZON_H * 3600, 60,
                             (double)s.satEl, tmp, 8);
        for (int j = 0; j < k && n < SAT_PASS_MAX * 2; j++) {
            s_work[n].p = tmp[j];
            s_work[n].idx = (uint8_t)i;
            n++;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    qsort(s_work, n, sizeof(SatPassRow), cmpAos);
    if (n > SAT_PASS_MAX) n = SAT_PASS_MAX;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    memcpy(s_view->pass, s_work, n * sizeof(SatPassRow));
    s_view->nPass = n;
    s_view->computedAt = now;
    s_view->computing = false;
    g_satVersion = g_satVersion + 1;
    xSemaphoreGive(g_dataMutex);
    Serial.printf("[UYDU] %d gecis hesaplandi (24 sa, en az %u derece)\n", n, (unsigned)s.satEl);
}

// Anlık az/el: GEO (çanak yönü) ve LEO (şu an yukarıda mı)
static void updateLooks(const Settings &s, time_t now, double lat, double lon) {
    float *az = s_x->az, *el = s_x->el;
    bool  *ok = s_x->ok, *apx = s_x->apx;
    for (int i = 0; i < SAT_COUNT; i++) {
        double a = 0, e = 0;
        ok[i] = s_propOk[i] && satPropLook(propOf(i), (int64_t)now, &a, &e);
        apx[i] = false;
        if (!ok[i] && SAT_CATALOG[i].group == SG_GEO) {   // TLE yok: katalog boylamından
            spGeoLook(SAT_CATALOG[i].geoLon, lat, lon, &a, &e);
            ok[i] = apx[i] = true;
        }
        az[i] = (float)a;
        el[i] = (float)e;
    }
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    memcpy(s_view->az, az, sizeof(s_x->az));
    memcpy(s_view->el, el, sizeof(s_x->el));
    memcpy(s_view->lookOk, ok, sizeof(s_x->ok));
    memcpy(s_view->geoApprox, apx, sizeof(s_x->apx));
    g_satVersion = g_satVersion + 1;
    xSemaphoreGive(g_dataMutex);
}

static void checkReminders(const Settings &s, time_t now) {
    SatPassRow *rows = s_x->rows;
    int n;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    n = s_view->nPass;
    memcpy(rows, s_view->pass, n * sizeof(SatPassRow));
    xSemaphoreGive(g_dataMutex);
    for (int k = 0; k < n; k++) {
        const SatPassRow &r = rows[k];
        if (r.p.inProgress || !(s.satRem & (1UL << r.idx))) continue;
        if (!spSatEnabled(r.idx, s.satGrp, s.satOn)) continue;
        if (!spReminderDue((int64_t)now, r.p.aos, s.satRmin)) continue;
        // Anahtar yalnız NORAD: aynı uydunun ardışık geçişleri en az ~90 dk
        // arayla gelir; liste 10 dk'da bir yeniden hesaplanınca AOS birkaç sn
        // kaysa da aynı geçiş iki kez hatırlatılmaz.
        if (!nfCooldownTake(*s_remCd, SAT_CATALOG[r.idx].norad, (int64_t)now, 60 * 60)) continue;
        time_t aos = (time_t)r.p.aos;
        struct tm l;
        localtime_r(&aos, &l);
        int mins = (int)((r.p.aos - (int64_t)now + 59) / 60);
        char t[NF_TEXT];
        snprintf(t, sizeof(t), "%s %d dk sonra: %02d:%02d %s'den, tepe %.0f° %s", SAT_CATALOG[r.idx].name, mins,
                 l.tm_hour, l.tm_min, spCompass8(r.p.azAos), (double)r.p.maxEl, spCompass8(r.p.azMax));
        notifyPost(NF_SAT, t);
    }
}

static void satTask(void *) {
    uint32_t seenTle = 0xFFFFFFFF, lastLookMs = 0, lastCompMs = 0;
    char     seenLoc[8] = "";
    uint8_t  seenEl = 0xFF, seenGrp = 0xFF;
    uint32_t seenOn = 0;
    bool     haveComp = false;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (!g_timeSynced) continue;
        time_t now = time(nullptr);
        Settings s = settingsGet();
        double lat, lon;
        if (!stationLatLon(s, lat, lon)) continue;

        uint32_t tv;
        xSemaphoreTake(g_dataMutex, portMAX_DELAY);
        tv = s_tle->ver;
        xSemaphoreGive(g_dataMutex);
        bool locChanged = strcmp(seenLoc, s.locator) != 0;
        if (tv != seenTle || locChanged) {
            rebuildProps(lat, lon);
            seenTle = tv;
            strlcpy(seenLoc, s.locator, sizeof(seenLoc));
            haveComp = false;
            lastLookMs = millis() - 60000;          // bakışları hemen tazele
        }
        if (s.satEl != seenEl || s.satGrp != seenGrp || s.satOn != seenOn) {
            seenEl = s.satEl; seenGrp = s.satGrp; seenOn = s.satOn;
            haveComp = false;
        }
        // Liste: değişiklikte hemen, sonra 10 dk'da bir (biten geçişler düşer)
        if (!haveComp || millis() - lastCompMs >= 10 * 60000UL) {
            xSemaphoreTake(g_dataMutex, portMAX_DELAY);
            s_view->computing = true;
            g_satVersion = g_satVersion + 1;
            xSemaphoreGive(g_dataMutex);
            computePasses(s, now);
            haveComp = true;
            lastCompMs = millis();
            now = time(nullptr);
        }
        if (millis() - lastLookMs >= 10000) {
            updateLooks(s, now, lat, lon);
            lastLookMs = millis();
        }
        checkReminders(s, now);
    }
}

void satStart() {
    s_tle   = (TleStore *)heap_caps_calloc(1, sizeof(TleStore), PS_CAPS);
    s_view  = (SatView *)heap_caps_calloc(1, sizeof(SatView), PS_CAPS);
    s_props = (uint8_t *)heap_caps_calloc(SAT_COUNT, satPropSize(), PS_CAPS);
    s_work  = (SatPassRow *)heap_caps_calloc(SAT_PASS_MAX * 2, sizeof(SatPassRow), PS_CAPS);
    s_remCd = (NfCooldown *)heap_caps_calloc(1, sizeof(NfCooldown), PS_CAPS);
    s_x     = (SatScratch *)heap_caps_calloc(1, sizeof(SatScratch), PS_CAPS);
    if (!s_tle || !s_view || !s_props || !s_work || !s_remCd || !s_x) {
        Serial.println("[UYDU] HATA: PSRAM ayrilamadi, uydu gecisleri kapali");
        heap_caps_free(s_tle); heap_caps_free(s_view); heap_caps_free(s_props);
        heap_caps_free(s_work); heap_caps_free(s_remCd); heap_caps_free(s_x);
        s_tle = nullptr; s_view = nullptr;
        return;
    }
    nfCooldownInit(*s_remCd);
    // Yığın PSRAM'de: bu görev NVS/flash'a YAZMAZ (settingsApply çağırmaz).
    BaseType_t r = xTaskCreatePinnedToCoreWithCaps(satTask, "sat", 8192, nullptr, 1, nullptr, 0, PS_CAPS);
    if (r != pdPASS) Serial.println("[UYDU] HATA: gorev baslatilamadi");
}
