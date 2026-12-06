// =====================================================================
//  station.h — İstasyon konumu ve güneş bilgisi (UI ve web ortak)
// =====================================================================
#pragma once
#include <time.h>
#include "app_state.h"
#include "config.h"
#include "hamcalc.h"

// Ayardaki lokatör geçersizse config.h'deki STATION_LOCATOR kullanılır
inline bool stationLatLon(const Settings &s, double &lat, double &lon) {
    if (locToLatLon(s.locator, lat, lon)) return true;
    return locToLatLon(STATION_LOCATOR, lat, lon);
}

struct SunInfo {
    bool     valid;      // saat senkron ve konum var
    SunTimes official;   // gün doğumu/batımı (UTC dakika)
    SunTimes civil;      // sivil alacakaranlık
    double   elev;       // şu anki güneş yüksekliği (°)
    GrayLine gl;
};

inline SunInfo sunInfoNow(const Settings &s, time_t now, bool timeOk) {
    SunInfo si = {};
    double lat, lon;
    if (!timeOk || !stationLatLon(s, lat, lon)) return si;
    struct tm u;
    gmtime_r(&now, &u);
    si.official = sunTimesUtc(u.tm_year + 1900, u.tm_mon + 1, u.tm_mday, lat, lon, SUN_ZENITH_OFFICIAL);
    si.civil    = sunTimesUtc(u.tm_year + 1900, u.tm_mon + 1, u.tm_mday, lat, lon, SUN_ZENITH_CIVIL);
    si.elev = sunElevationDeg(now, lat, lon);
    si.gl = grayLineOf(si.elev);
    si.valid = true;
    return si;
}

// Türkiye sabit UTC+3 (LOCAL_TZ "<+03>-3"); yerel saat gösterimi için dakika farkı
#define LOCAL_OFFSET_MIN 180
