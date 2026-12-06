// =====================================================================
//  hamcalc.h — Donanımdan bağımsız amatör telsiz hesapları
//
//  - Maidenhead lokatör doğrulama ve -> enlem/boylam (karenin merkezi)
//  - Büyük daire mesafesi (km) ve başlangıç kerterizi (°)
//  - Gün doğumu / batımı ve sivil alacakaranlık (NOAA algoritması, UTC)
//  - Anlık güneş yüksekliği ve gray line durumu
//  - Serbest metinde (spot yorumu) lokatör bulma
//
//  Arduino/LVGL'e bağımlı DEĞİLDİR (test/test_hamcalc). Boylam doğu (+),
//  batı (-); enlem kuzey (+).
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <time.h>

// "KN41", "kn41gx" (büyük/küçük harf duyarsız). 4 veya 6 karakter.
bool locValid(const char *loc);
// Geçerli lokatörün merkez koordinatı. Geçersizse false.
bool locToLatLon(const char *loc, double &lat, double &lon);
// Koordinat -> 6 karakterli lokatör ("KN41gx" değil "KN41GX"), out en az 7 bayt
void latLonToLoc(double lat, double lon, char *out);

double gcDistanceKm(double lat1, double lon1, double lat2, double lon2);   // R = 6371 km
double gcBearingDeg(double lat1, double lon1, double lat2, double lon2);   // 0..360, kuzeyden saat yönü

// "37° 2150km" (UTF-8 derece işareti); n >= 16 önerilir
void fmtBearingDist(double bearing, double km, char *out, size_t n);

// ---- Güneş (NOAA Solar Calculator, Spreadsheet/JS sürümü) ----
enum SunEvent : uint8_t {
    SUN_OK = 0,          // olay var
    SUN_ALWAYS_UP,       // o gün güneş batmıyor (kutup gündüzü)
    SUN_ALWAYS_DOWN,     // o gün güneş doğmuyor (kutup gecesi)
};
#define SUN_ZENITH_OFFICIAL 90.833   // gün doğumu/batımı (kırılma + güneş yarıçapı)
#define SUN_ZENITH_CIVIL    96.0     // sivil alacakaranlık (-6°)

struct SunTimes {
    SunEvent status;
    // UTC dakikası, verilen tarihin 00:00 UTC'sine göre (doğu boylamlarda
    // gün doğumu negatif olabilir; ör. -30 = önceki gün 23:30 UTC)
    double riseMin;
    double setMin;
};
// year/month/day: UTC takvim günü
SunTimes sunTimesUtc(int year, int month, int day, double lat, double lon,
                     double zenithDeg = SUN_ZENITH_OFFICIAL);

// Verilen anda güneşin yüksekliği (°, kırılma düzeltmesiz)
double sunElevationDeg(time_t utc, double lat, double lon);

enum GrayLine : uint8_t { GL_DAY = 0, GL_GRAY, GL_NIGHT };
// Gray line bandı: güneş yüksekliği -6° .. +6° arası (sivil alacakaranlık +
// gün doğumu/batımına yakın ~30-40 dk). Üstü gündüz, altı gece.
GrayLine grayLineOf(double elevDeg);

// Dakika (UTC, 00:00'a göre; negatif veya >=1440 olabilir) -> "HH:MM",
// offsetMin eklenerek (yerel saat için +180). Gün taşması sarılır.
void fmtHHMM(double minutes, int offsetMin, char *out, size_t n);

// Serbest metinde (spot yorumu) 4 veya 6 karakterlik lokatör arar. Birden
// fazla varsa SONUNCUSUNU döndürür (VHF alışkanlığı "JO31<ES>KN41GX":
// önce spotter, sonra DX). "RR73" (FT8 kapanışı) lokatör sayılmaz.
// out en az 7 bayt, büyük harfe çevrilir.
bool findLocatorInText(const char *text, char *out);
