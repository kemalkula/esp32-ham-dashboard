// satlook.cpp — bkz. satlook.h
// Sgp4 kütüphanesi yoksa (ör. pio test -e native) bu dosya boş derlenir.
#if defined(__has_include)
#if !__has_include("sgp4unit.h")
#define SATLOOK_NO_SGP4 1
#endif
#endif
#ifndef SATLOOK_NO_SGP4
#include <stddef.h>
#include <string.h>
#include <math.h>
#include "satlook.h"
#include "sgp4unit.h"
#include "sgp4io.h"
#include "sgp4coord.h"

struct SatProp {
    elsetrec rec;
    double   latRad, lonRad, altKm;
    bool     ok;
};

size_t satPropSize() { return sizeof(SatProp); }

bool satPropInit(SatProp *p, const char *l1, const char *l2, double lat, double lon, double altM) {
    if (!p || !l1 || !l2) return false;
    memset(p, 0, sizeof(*p));
    char a[130], b[130];
    strncpy(a, l1, sizeof(a) - 1);
    a[sizeof(a) - 1] = 0;
    strncpy(b, l2, sizeof(b) - 1);
    b[sizeof(b) - 1] = 0;
    twoline2rv(a, b, 'i', wgs84, p->rec);
    const double D2R = 3.14159265358979323846 / 180.0;
    p->latRad = lat * D2R;
    p->lonRad = lon * D2R;
    p->altKm = altM / 1000.0;
    p->ok = p->rec.error == 0;
    return p->ok;
}

bool satPropLook(SatProp *p, int64_t unixT, double *azDeg, double *elDeg) {
    if (!p || !p->ok) return false;
    double jd = getJulianFromUnix((double)unixT);
    double tsince = (jd - p->rec.jdsatepoch) * 1440.0;
    double r[3], v[3], razel[3];
    sgp4(wgs84, p->rec, tsince, r, v);
    if (p->rec.error) return false;    // yörünge bozuldu (ör. eski TLE, düşmüş uydu)
    rv2azel(r, p->latRad, p->lonRad, p->altKm, jd, razel);
    const double R2D = 180.0 / 3.14159265358979323846;
    double az = fmod(razel[1] * R2D + 360.0, 360.0);
    *azDeg = az;
    *elDeg = razel[2] * R2D;
    return true;
}

bool satPropLookCb(void *ctx, int64_t unixT, double *azDeg, double *elDeg) {
    return satPropLook((SatProp *)ctx, unixT, azDeg, elDeg);
}
#endif  // SATLOOK_NO_SGP4
