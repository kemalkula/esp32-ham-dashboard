// =====================================================================
//  sat.h — Uydu geçişleri (README "Sonraki adımlar" 18)
//
//  - TLE: Celestrak (gp.php?CATNR=n&FORMAT=TLE), net.cpp fetchTask çeker
//    (TLS, tek oturum, sırayla). TLE yalnız PSRAM'de tutulur; NVS/flash'a
//    YAZILMAZ (PSRAM yığınlı görevden flash yazmak yasak; açılışta yeniden
//    çekilir).
//  - Hesap: ayrı "sat" görevi (PSRAM yığını). SGP4 (lib/satpass satlook),
//    geçiş arama spFindPasses, 24 saat ileri. GEO uydular için anlık az/el.
//  - Hatırlatma: notifyPost (yalnız RAM).
//  UI ve web yalnız satCopyView ile kopya okur (g_dataMutex).
// =====================================================================
#pragma once
#include <stdint.h>
#include <time.h>
#include "satpass.h"

#define SAT_PASS_MAX   40
#define SAT_HORIZON_H  24          // geçiş arama ufku (saat)
#define SAT_TLE_OK_MIN (12 * 60)   // TLE yenileme (en az biri alındıysa)
#define SAT_TLE_ERR_MIN 30         // hepsi başarısızsa tekrar
#define SAT_TLE_STALE_D 14         // bu kadar günden eski TLE "eski" sayılır

enum SatTleSt : uint8_t { TLE_NONE = 0, TLE_OK = 1, TLE_NODATA = 2, TLE_ERR = 3 };

struct SatPassRow {
    SatPass p;
    uint8_t idx;                   // SAT_CATALOG indeksi
};

struct SatView {
    uint8_t    tleSt[SAT_MAX];
    int64_t    tleEpoch[SAT_MAX];
    float      az[SAT_MAX], el[SAT_MAX];   // anlık bakış; lookOk false ise geçersiz
    bool       lookOk[SAT_MAX];
    bool       geoApprox[SAT_MAX];          // GEO: TLE yok, katalog boylamından yaklaşık
    SatPassRow pass[SAT_PASS_MAX];
    int        nPass;
    time_t     tleFetchedAt, tleLastTry, computedAt;
    uint8_t    nTleOk;
    bool       computing;
    char       err[48];
};

extern volatile uint32_t g_satVersion;     // görünüm değişince artar

void satStart();                           // PSRAM ayırır + "sat" görevini başlatır (netStart)
bool satCopyView(SatView *out);            // g_dataMutex altında kopya

// ---- net.cpp fetchTask arayüzü ----
bool satTleFetchDue(uint32_t nowMs);
void satTleStore(int idx, uint8_t st, const char *l1, const char *l2);
void satTleFetchDone(int okCount, const char *err, uint32_t nowMs);
