// =====================================================================
//  wxparse.h — Open-Meteo hava durumu: istek adresi, JSON ayrıştırma,
//  WMO kodu -> kısa Türkçe metin, derece -> Türkçe pusula (saf C++)
//
//  Kaynak: https://api.open-meteo.com/v1/forecast (API anahtarı yok,
//  ticari olmayan kullanımda ücretsiz: < 10 000 çağrı/gün; veri CC BY 4.0,
//  "Open-Meteo" atfı gerekir). Panel 15 dk'da bir = 96 çağrı/gün.
//
//  Arduino/LVGL'e bağımlı DEĞİLDİR (test/test_weather, gerçek yanıt
//  fixture'ı test/fixtures/openmeteo_2026-12-05.json).
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

#define WX_HOURS      4     // ekranda/web'de gösterilen sonraki saat sütunu
#define WX_HOUR_STEP  3     // sütunlar arası saat (şimdi+3, +6, +9, +12)
// İstekte forecast_hours: saatlik dizi o anki saatten başlar (şimdi + 12 sa)
#define WX_FORECAST_HOURS (WX_HOURS * WX_HOUR_STEP + 1)

struct WxHour {
    char  hhmm[6];      // "15:00" (yerel saat, timezone=Europe/Istanbul)
    float temp;         // °C
    int   code;         // WMO; -1 bilinmiyor
    int   pop;          // yağış olasılığı %; -1 bilinmiyor
    bool  isDay;        // hourly.is_day (yoksa true)
};

struct WxData {
    bool  valid;          // "current" bloğu okundu (en az sıcaklık + kod)
    char  time[17];       // "2026-12-05T09:45" (yerel)
    float temp;           // °C
    float feels;          // hissedilen °C
    int   humidity;       // %; -1 yok
    int   code;           // WMO
    bool  isDay;
    float windKmh;        // km/s; < 0 yok
    int   windDir;        // derece; -1 yok
    float pressure;       // hPa (deniz seviyesi); < 0 yok
    bool  dailyValid;     // bugünün min/max okundu
    float tMin, tMax;     // °C
    int   popMax;         // bugünün en yüksek yağış olasılığı %; -1 yok
    int   nHours;         // geçerli WxHour sayısı (0..WX_HOURS)
    WxHour hours[WX_HOURS];
};

// İstek adresi: base ör. "https://api.open-meteo.com/v1/forecast".
// Koordinat 2 ondalık (~1 km; model ızgarası zaten daha kaba). Dönen: yazılan
// uzunluk; sığmazsa 0 ve out boş.
size_t wxBuildUrl(char *out, size_t n, const char *base, double lat, double lon);

// Open-Meteo JSON yanıtını ayrıştırır. out sıfırlanıp doldurulur.
// Dönen: out.valid (current.temperature_2m ve current.weather_code var).
// "error":true yanıtı ya da bozuk JSON -> false.
bool wxParseOpenMeteo(const char *json, WxData &out);

// Hata yanıtındaki "reason" metni (varsa) -> out; yoksa false
bool wxParseError(const char *json, char *out, size_t n);

// Hava sınıfı (ekranda renk/simge için)
enum WxClass : uint8_t {
    WXC_UNKNOWN = 0, WXC_CLEAR, WXC_PARTLY, WXC_CLOUDY, WXC_FOG,
    WXC_DRIZZLE, WXC_RAIN, WXC_SNOW, WXC_STORM
};
WxClass wxCodeClass(int code);
// WMO -> kısa Türkçe (UTF-8, en çok ~20 karakter): "Açık", "Parçalı bulutlu",
// "Kapalı", "Sis", "Çisenti", "Yağmur", "Sağanak", "Kar", "Gök gürültülü" ...
const char *wxCodeText(int code);
// RGB (0xRRGGBB) sınıf rengi
uint32_t wxClassColor(WxClass c);

// ---- Hava durumu ikonu (README "Sonraki adımlar" 12) ----
// WMO kodu + is_day -> ikon. Gündüz/gece sürümü yalnız güneş/ay görünen
// ikonlarda vardır. Ekran ikonu kendi çizer (src/ui.cpp, LVGL canvas: harici
// görüntü/font dosyası ve lisansı gerekmez); web emoji gösterir.
enum WxIcon : uint8_t {
    WXI_UNKNOWN = 0,
    WXI_CLEAR_DAY, WXI_CLEAR_NIGHT,          // 0 açık
    WXI_FEW_DAY, WXI_FEW_NIGHT,              // 1 az bulutlu
    WXI_PARTLY_DAY, WXI_PARTLY_NIGHT,        // 2 parçalı bulutlu
    WXI_OVERCAST,                            // 3 kapalı
    WXI_FOG,                                 // 45, 48
    WXI_DRIZZLE,                             // 51-55
    WXI_SLEET,                               // 56, 57, 66, 67 donan çisenti/yağmur
    WXI_RAIN,                                // 61-65
    WXI_SHOWERS_DAY, WXI_SHOWERS_NIGHT,      // 80-82 sağanak
    WXI_SNOW,                                // 71-77
    WXI_SNOW_SHOWERS_DAY, WXI_SNOW_SHOWERS_NIGHT,   // 85, 86
    WXI_THUNDER,                             // 95
    WXI_HAIL,                                // 96, 99 gök gürültülü + dolu
    WXI_COUNT
};
WxIcon wxIconFor(int code, bool isDay);

// İkonun parçaları (çizim için; saf veri, testli)
enum WxBody   : uint8_t { WXB_NONE = 0, WXB_SUN, WXB_MOON };
enum WxCloud  : uint8_t { WXCL_NONE = 0, WXCL_SMALL, WXCL_HALF, WXCL_FULL, WXCL_DOUBLE };
enum WxPrecip : uint8_t { WXP_NONE = 0, WXP_DRIZZLE, WXP_RAIN, WXP_SNOW, WXP_SLEET, WXP_HAIL };
struct WxIconParts {
    uint8_t body;     // WxBody: güneş / ay (bulut varsa sol üstte küçük)
    uint8_t cloud;    // WxCloud: SMALL az bulutlu, HALF parçalı, FULL tek, DOUBLE kapalı
    uint8_t precip;   // WxPrecip: bulutun altında
    bool    bolt;     // şimşek
    bool    fog;      // sis çizgileri
    bool    unknown;  // "?"
};
WxIconParts wxIconParts(WxIcon ic);
// Kısa ASCII ad (web/JSON): "clear-day", "rain", "unknown" ...
const char *wxIconName(WxIcon ic);
// Web paneli için emoji (UTF-8)
const char *wxIconEmoji(WxIcon ic);

// Derece -> 8 yönlü Türkçe pusula: K, KD, D, GD, G, GB, B, KB
// (rüzgârın GELDİĞİ yön, Open-Meteo wind_direction_10m gibi). Negatifse "-".
const char *wxCompass8(double deg);

// Ekranda tam sayı sıcaklık: yarım sıfırdan uzağa yuvarlar (-2.5 -> -3);
// "-0" yazılmaz.
int wxRoundTemp(float t);
