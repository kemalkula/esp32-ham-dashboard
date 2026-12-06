// spotgeo.cpp — bkz. spotgeo.h
#include "spotgeo.h"
#include "hamcalc.h"
#include "ctydb.h"
#include <string.h>

void spotGeoOf(const Spot &s, double myLat, double myLon, SpotGeo &g) {
    memset(&g, 0, sizeof(g));
    g.ctyPfx = "";
    g.ctyName = "";
    CtyResult cr;
    if (ctyLookup(s.dx, cr)) {           // ülke adı her durumda önekten
        g.ctyPfx = cr.ent->pfx;
        g.ctyName = cr.ent->name;
        g.lat = cr.lat;
        g.lon = cr.lon;
        g.ok = true;
    }
    if (findLocatorInText(s.comment, g.loc) && locToLatLon(g.loc, g.lat, g.lon)) {
        g.fromLocator = true;
        g.ok = true;
    } else {
        g.loc[0] = '\0';
    }
    if (g.ok) {
        g.bearing = gcBearingDeg(myLat, myLon, g.lat, g.lon);
        g.km = gcDistanceKm(myLat, myLon, g.lat, g.lon);
    }
}
