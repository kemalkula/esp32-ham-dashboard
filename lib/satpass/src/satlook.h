// =====================================================================
//  satlook.h — SGP4 ile gözlemciden azimut/yükseklik (Hopperpop Sgp4
//  kütüphanesinin alt düzey fonksiyonları: twoline2rv, sgp4, rv2azel).
//  Sgp4 sınıfı kullanılmaz: her adımda güneş/görünürlük hesabı yapıyor
//  (gereksiz yavaş) ve Arduino.h istiyor. Bu dosya bilgisayarda da derlenir.
// =====================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

struct SatProp;   // elsetrec içerir (~1 KB): çağıran PSRAM'de ayırır
size_t satPropSize();
// l1/l2 kopyalanır (twoline2rv girdiyi değiştirir). altM: gözlemci yüksekliği (m)
bool satPropInit(SatProp *p, const char *l1, const char *l2, double lat, double lon, double altM);
bool satPropLook(SatProp *p, int64_t unixT, double *azDeg, double *elDeg);
// spFindPasses için geri çağırma (ctx = SatProp*)
bool satPropLookCb(void *ctx, int64_t unixT, double *azDeg, double *elDeg);
