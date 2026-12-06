// =====================================================================
//  dxfilter.h — DX spot filtreleri (bant VE çağrı işareti VE mod)
//
//  Donanımdan bağımsız; lib/pano_parse (Spot, bandOfKHz) ve lib/bandplan
//  (segment etiketi, FT8 işaret frekansları) kullanır. Test: test/test_dxfilter
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "pano_parse.h"

enum DxMode : uint8_t {
    DXM_ALL = 0,   // filtre: hepsi / spot: belirlenemedi
    DXM_CW,
    DXM_SSB,
    DXM_DIG,       // dijital (RTTY, PSK, FT4, ...). Filtrede FT8'i de kapsar
    DXM_FT8,
    DXM_COUNT
};

// Spotun modu. Öncelik sırası:
//  1. Yorumda "FT8" -> FT8; FT4/RTTY/PSK/JT65/JT9/JS8/MSK/Q65/FST4/WSPR/OLIVIA/
//     SSTV/DIGI/MFSK/HELL -> DİJİTAL; "CW" -> CW; SSB/USB/LSB -> SSB
//  2. Frekans bir FT8 işaret frekansına (WSJT-X dial) ±3 kHz içindeyse -> FT8
//  3. IARU R1 segment etiketi: CW -> CW, DIG -> DİJİTAL, SSB -> SSB
//  4. Aksi hâlde DXM_ALL (bilinmiyor; yalnız "HEPSİ" filtresinde görünür)
// Kelime eşleşmesi tam kelime ve büyük/küçük harf duyarsızdır.
DxMode dxModeOf(float freqKHz, const char *comment);

// Filtre modu spot moduna uyuyor mu (DİJİTAL filtresi FT8'i de kapsar)
bool dxModeMatches(DxMode filter, DxMode spotMode);

// Web/NVS kodu: "ALL","CW","SSB","DIG","FT8" <-> enum; ekran adı "HEPSİ","DİJİTAL" ...
const char *dxModeCode(DxMode m);
const char *dxModeLabel(DxMode m);           // UTF-8 Türkçe
DxMode      dxModeFromCode(const char *s);   // tanınmazsa DXM_ALL

// Büyük/küçük harf duyarsız alt dize; needle boşsa true
bool dxCallMatches(const char *call, const char *needle);

struct DxFilter {
    char   band[8];    // "ALL" ya da bandOfKHz() değeri ("20", "70cm" ...)
    char   call[16];   // çağrı işareti alt dizesi ("" = hepsi)
    DxMode mode;       // DXM_ALL = hepsi
};
void dxFilterInit(DxFilter &f);
// Bant VE çağrı VE mod
bool dxSpotPasses(const Spot &s, const DxFilter &f);
