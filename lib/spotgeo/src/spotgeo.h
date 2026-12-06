// =====================================================================
//  spotgeo.h — DX spotunun konumu, yönü ve mesafesi (saf C++)
//
//  Konum önceliği: spot yorumunda 4/6 karakterlik lokatör varsa o (sonuncu),
//  yoksa çağrı işaretinin cty.dat öneki (lib/ctydb). Yön/mesafe istasyon
//  lokatöründen büyük daire (lib/hamcalc). Test: test/test_cty
// =====================================================================
#pragma once
#include "pano_parse.h"

struct SpotGeo {
    bool        ok;          // konum bulundu
    bool        fromLocator; // yorumdaki lokatörden (true) / önekten (false)
    double      lat, lon;
    double      bearing;     // istasyondan, °
    double      km;
    const char *ctyPfx;      // ülke kısaltması (birincil önek) ya da ""
    const char *ctyName;     // ülke adı (İngilizce, cty.dat) ya da ""
    char        loc[7];      // fromLocator ise lokatör
};

void spotGeoOf(const Spot &s, double myLat, double myLon, SpotGeo &out);
