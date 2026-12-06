// hamcalc.cpp — bkz. hamcalc.h
#include "hamcalc.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

static const double PI_D = 3.14159265358979323846;
static inline double rad(double d) { return d * PI_D / 180.0; }
static inline double deg(double r) { return r * 180.0 / PI_D; }

// ---------------------------------------------------------------------
//  Maidenhead
// ---------------------------------------------------------------------
bool locValid(const char *loc) {
    if (!loc) return false;
    size_t n = strlen(loc);
    if (n != 4 && n != 6) return false;
    char a = (char)toupper((unsigned char)loc[0]), b = (char)toupper((unsigned char)loc[1]);
    if (a < 'A' || a > 'R' || b < 'A' || b > 'R') return false;
    if (!isdigit((unsigned char)loc[2]) || !isdigit((unsigned char)loc[3])) return false;
    if (n == 6) {
        char c = (char)toupper((unsigned char)loc[4]), d = (char)toupper((unsigned char)loc[5]);
        if (c < 'A' || c > 'X' || d < 'A' || d > 'X') return false;
    }
    return true;
}

bool locToLatLon(const char *loc, double &lat, double &lon) {
    if (!locValid(loc)) return false;
    size_t n = strlen(loc);
    lon = (toupper((unsigned char)loc[0]) - 'A') * 20.0 - 180.0 + (loc[2] - '0') * 2.0;
    lat = (toupper((unsigned char)loc[1]) - 'A') * 10.0 - 90.0 + (loc[3] - '0') * 1.0;
    if (n == 6) {
        lon += (toupper((unsigned char)loc[4]) - 'A') * (2.0 / 24.0) + (1.0 / 24.0);       // alt kare merkezi
        lat += (toupper((unsigned char)loc[5]) - 'A') * (1.0 / 24.0) + (0.5 / 24.0);
    } else {
        lon += 1.0;                                                                       // kare merkezi
        lat += 0.5;
    }
    return true;
}

void latLonToLoc(double lat, double lon, char *out) {
    if (!out) return;
    double x = lon + 180.0, y = lat + 90.0;
    if (x < 0) x = 0;
    if (x >= 360) x = 359.999999;
    if (y < 0) y = 0;
    if (y >= 180) y = 179.999999;
    int A = (int)(x / 20), B = (int)(y / 10);
    x -= A * 20; y -= B * 10;
    int c = (int)(x / 2), d = (int)y;
    x -= c * 2; y -= d;
    int e = (int)(x * 12), f = (int)(y * 24);
    out[0] = (char)('A' + A); out[1] = (char)('A' + B);
    out[2] = (char)('0' + c); out[3] = (char)('0' + d);
    out[4] = (char)('A' + e); out[5] = (char)('A' + f);
    out[6] = '\0';
}

// ---------------------------------------------------------------------
//  Büyük daire
// ---------------------------------------------------------------------
double gcDistanceKm(double lat1, double lon1, double lat2, double lon2) {
    double p1 = rad(lat1), p2 = rad(lat2), dp = rad(lat2 - lat1), dl = rad(lon2 - lon1);
    double a = sin(dp / 2) * sin(dp / 2) + cos(p1) * cos(p2) * sin(dl / 2) * sin(dl / 2);
    if (a > 1) a = 1;
    return 6371.0 * 2.0 * atan2(sqrt(a), sqrt(1 - a));
}

double gcBearingDeg(double lat1, double lon1, double lat2, double lon2) {
    double p1 = rad(lat1), p2 = rad(lat2), dl = rad(lon2 - lon1);
    double y = sin(dl) * cos(p2);
    double x = cos(p1) * sin(p2) - sin(p1) * cos(p2) * cos(dl);
    double b = fmod(deg(atan2(y, x)) + 360.0, 360.0);
    return b;
}

void fmtBearingDist(double bearing, double km, char *out, size_t n) {
    if (!out || !n) return;
    int b = (int)floor(bearing + 0.5) % 360;
    snprintf(out, n, "%d\xC2\xB0 %ldkm", b, (long)floor(km + 0.5));
}

// ---------------------------------------------------------------------
//  Güneş — NOAA Global Monitoring Division, "NOAA Solar Calculator"
//  (gml.noaa.gov/grad/solcalc, JavaScript/Spreadsheet sürümü; Meeus'tan)
// ---------------------------------------------------------------------
static double julianDay(int year, int month, int day) {
    if (month <= 2) { year -= 1; month += 12; }
    double A = floor(year / 100.0);
    double B = 2 - A + floor(A / 4.0);
    return floor(365.25 * (year + 4716)) + floor(30.6001 * (month + 1)) + day + B - 1524.5;
}
static double jCent(double jd) { return (jd - 2451545.0) / 36525.0; }
static double geomMeanLongSun(double t) {
    double l0 = 280.46646 + t * (36000.76983 + t * 0.0003032);
    l0 = fmod(l0, 360.0);
    if (l0 < 0) l0 += 360.0;
    return l0;
}
static double geomMeanAnomalySun(double t) { return 357.52911 + t * (35999.05029 - 0.0001537 * t); }
static double eccentricityEarthOrbit(double t) { return 0.016708634 - t * (0.000042037 + 0.0000001267 * t); }
static double sunEqOfCenter(double t) {
    double m = rad(geomMeanAnomalySun(t));
    return sin(m) * (1.914602 - t * (0.004817 + 0.000014 * t)) + sin(2 * m) * (0.019993 - 0.000101 * t) +
           sin(3 * m) * 0.000289;
}
static double sunApparentLong(double t) {
    double o = geomMeanLongSun(t) + sunEqOfCenter(t);
    double omega = 125.04 - 1934.136 * t;
    return o - 0.00569 - 0.00478 * sin(rad(omega));
}
static double meanObliquityOfEcliptic(double t) {
    double seconds = 21.448 - t * (46.8150 + t * (0.00059 - t * 0.001813));
    return 23.0 + (26.0 + seconds / 60.0) / 60.0;
}
static double obliquityCorrection(double t) {
    double omega = 125.04 - 1934.136 * t;
    return meanObliquityOfEcliptic(t) + 0.00256 * cos(rad(omega));
}
static double sunDeclination(double t) {
    double e = obliquityCorrection(t), lambda = sunApparentLong(t);
    return deg(asin(sin(rad(e)) * sin(rad(lambda))));
}
static double equationOfTime(double t) {            // dakika
    double eps = obliquityCorrection(t), l0 = geomMeanLongSun(t);
    double e = eccentricityEarthOrbit(t), m = geomMeanAnomalySun(t);
    double y = tan(rad(eps) / 2.0);
    y *= y;
    double s2l0 = sin(2.0 * rad(l0)), sm = sin(rad(m)), c2l0 = cos(2.0 * rad(l0));
    double s4l0 = sin(4.0 * rad(l0)), s2m = sin(2.0 * rad(m));
    double E = y * s2l0 - 2.0 * e * sm + 4.0 * e * y * sm * c2l0 - 0.5 * y * y * s4l0 - 1.25 * e * e * s2m;
    return deg(E) * 4.0;
}
// Doğuş için pozitif saat açısı (radyan); olay yoksa |arg| > 1 döner (NAN yerine)
static bool hourAngle(double lat, double decl, double zenith, double &ha, double &arg) {
    double latR = rad(lat), dR = rad(decl);
    arg = cos(rad(zenith)) / (cos(latR) * cos(dR)) - tan(latR) * tan(dR);
    if (arg > 1.0 || arg < -1.0) return false;
    ha = acos(arg);
    return true;
}
// NOAA calcSunriseSetUTC: rise=true doğuş; dakika (UTC, jd gününün 00:00'ına göre)
static bool riseSetUtc(bool rise, double jd, double lat, double lon, double zenith, double &minutes, double &arg) {
    double t = jCent(jd);
    double eq = equationOfTime(t), decl = sunDeclination(t), ha;
    if (!hourAngle(lat, decl, zenith, ha, arg)) return false;
    if (!rise) ha = -ha;
    double delta = lon + deg(ha);
    minutes = 720.0 - 4.0 * delta - eq;
    return true;
}

SunTimes sunTimesUtc(int year, int month, int day, double lat, double lon, double zenith) {
    SunTimes st;
    st.status = SUN_OK;
    st.riseMin = st.setMin = 0;
    double jd = julianDay(year, month, day);
    double m, arg;
    for (int pass = 0; pass < 2; pass++) {
        bool rise = (pass == 0);
        // 1. tahmin, sonra o anki güneş konumuyla düzelt (NOAA ile aynı)
        if (!riseSetUtc(rise, jd, lat, lon, zenith, m, arg)) {
            st.status = arg > 1.0 ? SUN_ALWAYS_DOWN : SUN_ALWAYS_UP;
            return st;
        }
        double m2;
        if (!riseSetUtc(rise, jd + m / 1440.0, lat, lon, zenith, m2, arg)) {
            st.status = arg > 1.0 ? SUN_ALWAYS_DOWN : SUN_ALWAYS_UP;
            return st;
        }
        if (rise) st.riseMin = m2; else st.setMin = m2;
    }
    return st;
}

double sunElevationDeg(time_t utc, double lat, double lon) {
    double jd = (double)utc / 86400.0 + 2440587.5;
    double t = jCent(jd);
    double eq = equationOfTime(t), decl = sunDeclination(t);
    double minOfDay = fmod((double)utc, 86400.0) / 60.0;
    if (minOfDay < 0) minOfDay += 1440.0;
    double tst = fmod(minOfDay + eq + 4.0 * lon, 1440.0);
    if (tst < 0) tst += 1440.0;
    double ha = tst / 4.0 - 180.0;
    double latR = rad(lat), dR = rad(decl);
    double cz = sin(latR) * sin(dR) + cos(latR) * cos(dR) * cos(rad(ha));
    if (cz > 1) cz = 1;
    if (cz < -1) cz = -1;
    return 90.0 - deg(acos(cz));
}

GrayLine grayLineOf(double e) {
    if (e > 6.0) return GL_DAY;
    if (e < -6.0) return GL_NIGHT;
    return GL_GRAY;
}

void fmtHHMM(double minutes, int offsetMin, char *out, size_t n) {
    if (!out || !n) return;
    long m = (long)floor(minutes + 0.5) + offsetMin;
    m %= 1440;
    if (m < 0) m += 1440;
    snprintf(out, n, "%02ld:%02ld", m / 60, m % 60);
}

// ---------------------------------------------------------------------
//  Metinde lokatör
// ---------------------------------------------------------------------
bool findLocatorInText(const char *text, char *out) {
    if (!text || !out) return false;
    bool found = false;
    const char *p = text;
    while (*p) {
        while (*p && !isalnum((unsigned char)*p)) p++;
        const char *s = p;
        while (*p && isalnum((unsigned char)*p)) p++;
        size_t len = (size_t)(p - s);
        if (len != 4 && len != 6) continue;
        char tok[7];
        for (size_t i = 0; i < len; i++) tok[i] = (char)toupper((unsigned char)s[i]);
        tok[len] = '\0';
        if (!locValid(tok)) continue;
        if (!strcmp(tok, "RR73")) continue;          // FT8 "RR73" kapanışı
        strcpy(out, tok);
        found = true;                                // sonuncuyu tut
    }
    return found;
}
