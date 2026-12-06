// =====================================================================
//  satpass.h — Uydu geçişleri: katalog, TLE yardımcıları, geçiş arama
//              (README "Sonraki adımlar" 18). Saf C++, testli.
//
//  - Katalog: NORAD numaraları Celestrak'tan, etkinlik durumu AMSAT durum
//    sayfasından 2026-12-06'da doğrulandı (README "Uydu geçişleri" bölümü).
//    "uncertain" = durumu ya da frekansı kesin değil (ekranda '?' ile).
//  - TLE: Celestrak gp.php?CATNR=n&FORMAT=TLE yanıtı (ad + 2 satır)
//  - Geçiş arama: yükseklik fonksiyonu geri çağırmayla verilir (SGP4 ya da
//    testte sahte fonksiyon). Kaba adım + ikiye bölme (1 sn) + tepe arama.
//  - GEO uydular için geçiş yok: anlık azimut/yükseklik (çanak yönü).
//
//  SGP4 sarmalayıcı: satlook.h (Hopperpop Sgp4 kütüphanesinin alt düzey
//  fonksiyonları; Arduino'ya bağımlı değil).
// =====================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

enum SatGroup : uint8_t { SG_WX = 0, SG_HAM = 1, SG_TR = 2, SG_GEO = 3, SG_COUNT = 4 };

struct SatInfo {
    uint32_t    norad;
    const char *name;      // ekranda (kısa, ASCII + Türkçe)
    uint8_t     group;     // SatGroup
    const char *freq;      // frekans / mod (bilgi)
    bool        defOn;     // varsayılan açık
    bool        uncertain; // durum/frekans kesin değil
    float       geoLon;    // GEO: yörünge konumu (°D, bilgi); diğerleri 0
};

#define SAT_MAX 32                     // maske uint32
extern const SatInfo SAT_CATALOG[];
extern const int     SAT_COUNT;
extern const char   *SAT_GROUP_NAMES[SG_COUNT];   // "Hava", "Amatör", "Yerli", "Yerli GEO"

uint32_t spDefaultOnMask();
uint32_t spDefaultRemMask();           // varsayılan hatırlatma: ISS
int      spIndexOfNorad(uint32_t norad);
// Uydu açık mı: grup biti ve uydu biti ikisi de açık olmalı
bool     spSatEnabled(int idx, uint8_t grpMask, uint32_t onMask);
// Katalog büyüdüyse (yeni uydular sona eklenir) kayıtlı maskeye yalnız YENİ
// indekslerin varsayılan-açık bitlerini ekler; eski bitlere dokunmaz.
// savedCount: maskenin kaydedildiği andaki katalog uzunluğu.
uint32_t spMigrateOnMask(uint32_t saved, int savedCount);
#define SP_LEGACY_COUNT 17   // "satCnt" anahtarından önceki katalog uzunluğu

// ---- TLE ----
bool     tleLineChecksumOk(const char *line);          // 69 karakter, son hane mod 10
uint32_t tleNorad(const char *l1);                       // 0 = geçersiz
bool     tleEpochUnix(const char *l1, int64_t *out);     // epoch (UTC, sn)
// Celestrak yanıtı: 1 = tamam (l1/l2 doldu, ad/norad/sağlama doğru),
// 0 = "No GP data found" (yörüngede değil / yok), -1 = beklenmeyen biçim.
// l1, l2 en az 70 bayt.
int      tleParseResponse(const char *body, uint32_t expectNorad, char *l1, char *l2);

// ---- Geçiş arama ----
typedef bool (*SpLookFn)(void *ctx, int64_t unixT, double *azDeg, double *elDeg);

struct SatPass {
    int64_t aos, los, tmax;   // unix sn
    float   maxEl;            // °
    float   azAos, azMax, azLos;
    bool    inProgress;       // t0'da zaten ufkun üstündeydi (aos = t0)
};
// [t0, t1] arasında en yüksek açısı >= minEl olan geçişler (aos sırasıyla).
// stepSec kaba adım (LEO için 30-60 sn). Dönen: bulunan sayı; fn hata
// verirse -1.
int spFindPasses(SpLookFn fn, void *ctx, int64_t t0, int64_t t1, int stepSec, double minEl,
                 SatPass *out, int maxOut);

// 8 yönlü pusula (Türkçe kısaltma): K KD D GD G GB B KB
const char *spCompass8(double azDeg);

// GEO uydu: yörünge boylamından (°D) gözlemci için azimut/yükseklik (küresel
// Dünya, 42164 km yarıçap). SGP4 çıktısını doğrulamak ve yedek için.
void spGeoLook(double satLonDeg, double lat, double lon, double *azDeg, double *elDeg);

// Hatırlatma zamanı: aos'tan remMin dk önce ile aos arası
bool spReminderDue(int64_t now, int64_t aos, int remMin);

// Ayar sınırları
#define SP_EL_MIN       0
#define SP_EL_MAX       60
#define SP_EL_DEFAULT   20
#define SP_REM_MIN      1
#define SP_REM_MAX      60
#define SP_REM_DEFAULT  5
uint8_t spClampEl(int v);
uint8_t spClampRemMin(int v);
