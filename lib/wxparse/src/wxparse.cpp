// wxparse.cpp — Open-Meteo yanıtı için küçük, tahsissiz JSON okuyucu
// (yalnız gereken anahtarlar; tam bir JSON kütüphanesi gerekmez)
#include "wxparse.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

// ---------------------------------------------------------------------
//  Mini JSON gezgini: işaretçiler girdi metninin içini gösterir
// ---------------------------------------------------------------------
static const char *ws(const char *p) {
    while (p && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    return p;
}

// p '"' üzerinde; kapanış tırnağından sonrasını döndürür
static const char *skipString(const char *p) {
    p++;
    while (*p) {
        if (*p == '\\') {
            if (!p[1]) return nullptr;
            p += 2;
            continue;
        }
        if (*p == '"') return p + 1;
        p++;
    }
    return nullptr;
}

static const char *skipValue(const char *p) {
    p = ws(p);
    if (!p || !*p) return nullptr;
    if (*p == '"') return skipString(p);
    if (*p == '{' || *p == '[') {
        int depth = 0;
        while (*p) {
            if (*p == '"') {
                p = skipString(p);
                if (!p) return nullptr;
                continue;
            }
            if (*p == '{' || *p == '[') depth++;
            else if (*p == '}' || *p == ']') {
                if (--depth == 0) return p + 1;
            }
            p++;
        }
        return nullptr;
    }
    const char *s = p;
    while (*p && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\n' && *p != '\r' && *p != '\t') p++;
    return p == s ? nullptr : p;
}

// obj '{' üzerinde; üst seviyedeki key'in değerinin başını döndürür
static const char *objGet(const char *obj, const char *key) {
    obj = ws(obj);
    if (!obj || *obj != '{') return nullptr;
    const size_t kl = strlen(key);
    const char *p = ws(obj + 1);
    while (*p && *p != '}') {
        if (*p != '"') return nullptr;
        const char *ks = p + 1;
        const char *ke = skipString(p);
        if (!ke) return nullptr;
        bool match = (size_t)(ke - 1 - ks) == kl && memcmp(ks, key, kl) == 0;
        p = ws(ke);
        if (*p != ':') return nullptr;
        p = ws(p + 1);
        if (match) return p;
        p = skipValue(p);
        if (!p) return nullptr;
        p = ws(p);
        if (*p == ',') p = ws(p + 1);
    }
    return nullptr;
}

static const char *arrAt(const char *arr, int idx) {
    arr = ws(arr);
    if (!arr || *arr != '[' || idx < 0) return nullptr;
    const char *p = ws(arr + 1);
    for (int k = 0; *p && *p != ']'; k++) {
        if (k == idx) return p;
        p = skipValue(p);
        if (!p) return nullptr;
        p = ws(p);
        if (*p == ',') p = ws(p + 1);
    }
    return nullptr;
}

static bool numAt(const char *v, double &d) {
    if (!v || *v == '"' || *v == 'n' || *v == 't' || *v == 'f' || *v == '{' || *v == '[') return false;
    char *e = nullptr;
    d = strtod(v, &e);
    return e != v && isfinite(d);
}

static bool numKey(const char *obj, const char *key, double &d) { return numAt(objGet(obj, key), d); }

// Kaçışsız basit dize kopyası ("\x" -> x); sığmazsa kesilir
static bool strAt(const char *v, char *out, size_t n) {
    if (!v || *v != '"' || n == 0) return false;
    size_t k = 0;
    for (const char *p = v + 1; *p && *p != '"'; p++) {
        if (*p == '\\' && p[1]) p++;
        if (k + 1 < n) out[k++] = *p;
    }
    out[k] = 0;
    return true;
}

// ---------------------------------------------------------------------
size_t wxBuildUrl(char *out, size_t n, const char *base, double lat, double lon) {
    if (!out || n == 0) return 0;
    int r = snprintf(out, n,
        "%s?latitude=%.2f&longitude=%.2f"
        "&current=temperature_2m,relative_humidity_2m,apparent_temperature,is_day,weather_code,"
        "pressure_msl,wind_speed_10m,wind_direction_10m"
        "&hourly=temperature_2m,weather_code,precipitation_probability,is_day"
        "&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max"
        "&timezone=Europe%%2FIstanbul&forecast_days=1&forecast_hours=%d",
        base ? base : "", lat, lon, WX_FORECAST_HOURS);
    if (r < 0 || (size_t)r >= n) {
        out[0] = 0;
        return 0;
    }
    return (size_t)r;
}

bool wxParseError(const char *json, char *out, size_t n) {
    if (!json) return false;
    const char *e = objGet(json, "error");
    if (!e || strncmp(e, "true", 4) != 0) return false;
    if (!strAt(objGet(json, "reason"), out, n)) {
        if (n) strncpy(out, "API hatasi", n - 1), out[n - 1] = 0;
    }
    return true;
}

bool wxParseOpenMeteo(const char *json, WxData &o) {
    memset(&o, 0, sizeof(o));
    o.humidity = -1;
    o.code = -1;
    o.windKmh = -1;
    o.windDir = -1;
    o.pressure = -1;
    o.popMax = -1;
    if (!json) return false;
    const char *root = ws(json);
    if (*root != '{') return false;
    const char *err = objGet(root, "error");
    if (err && strncmp(err, "true", 4) == 0) return false;

    const char *cur = objGet(root, "current");
    double d;
    if (!cur || !numKey(cur, "temperature_2m", d)) return false;
    o.temp = (float)d;
    if (!numKey(cur, "weather_code", d)) return false;
    o.code = (int)d;
    o.feels = numKey(cur, "apparent_temperature", d) ? (float)d : o.temp;
    if (numKey(cur, "relative_humidity_2m", d)) o.humidity = (int)lround(d);
    if (numKey(cur, "is_day", d)) o.isDay = d != 0;
    else o.isDay = true;
    if (numKey(cur, "wind_speed_10m", d) && d >= 0) o.windKmh = (float)d;
    if (numKey(cur, "wind_direction_10m", d) && d >= 0) o.windDir = (int)lround(d) % 360;
    if (numKey(cur, "pressure_msl", d) && d > 0) o.pressure = (float)d;
    strAt(objGet(cur, "time"), o.time, sizeof(o.time));
    o.valid = true;

    // Bugün: daily dizilerinin ilk öğesi (forecast_days=1, yerel gün)
    const char *daily = objGet(root, "daily");
    if (daily) {
        double mn, mx;
        if (numAt(arrAt(objGet(daily, "temperature_2m_min"), 0), mn) &&
            numAt(arrAt(objGet(daily, "temperature_2m_max"), 0), mx)) {
            o.tMin = (float)mn;
            o.tMax = (float)mx;
            o.dailyValid = true;
        }
        if (numAt(arrAt(objGet(daily, "precipitation_probability_max"), 0), d)) o.popMax = (int)lround(d);
    }

    // Saatlik: o anki saatin indeksini bul (current.time "YYYY-MM-DDTHH"),
    // sonra +3, +6, +9, +12 sa. forecast_hours yoksayılırsa (dizi 00:00'dan
    // başlarsa) da doğru saati bulur.
    const char *hourly = objGet(root, "hourly");
    if (hourly) {
        const char *times = objGet(hourly, "time");
        const char *temps = objGet(hourly, "temperature_2m");
        const char *codes = objGet(hourly, "weather_code");
        const char *pops  = objGet(hourly, "precipitation_probability");
        const char *days  = objGet(hourly, "is_day");     // yoksa gündüz sayılır
        int i0 = 0;
        if (o.time[0]) {
            char t[20];
            for (int i = 0; strAt(arrAt(times, i), t, sizeof(t)); i++) {
                if (strncmp(t, o.time, 13) == 0) { i0 = i; break; }
            }
        }
        for (int k = 1; k <= WX_HOURS; k++) {
            int idx = i0 + k * WX_HOUR_STEP;
            char t[20];
            double tv;
            if (!strAt(arrAt(times, idx), t, sizeof(t)) || strlen(t) < 16) break;
            if (!numAt(arrAt(temps, idx), tv)) break;
            WxHour &h = o.hours[o.nHours];
            memcpy(h.hhmm, t + 11, 5);
            h.hhmm[5] = 0;
            h.temp = (float)tv;
            h.code = numAt(arrAt(codes, idx), d) ? (int)d : -1;
            h.pop  = numAt(arrAt(pops, idx), d) ? (int)lround(d) : -1;
            h.isDay = numAt(arrAt(days, idx), d) ? d != 0 : true;
            o.nHours++;
        }
    }
    return true;
}

// ---------------------------------------------------------------------
WxClass wxCodeClass(int c) {
    if (c == 0) return WXC_CLEAR;
    if (c == 1 || c == 2) return WXC_PARTLY;
    if (c == 3) return WXC_CLOUDY;
    if (c == 45 || c == 48) return WXC_FOG;
    if (c >= 51 && c <= 57) return WXC_DRIZZLE;
    if ((c >= 61 && c <= 67) || (c >= 80 && c <= 82)) return WXC_RAIN;
    if ((c >= 71 && c <= 77) || c == 85 || c == 86) return WXC_SNOW;
    if (c >= 95 && c <= 99) return WXC_STORM;
    return WXC_UNKNOWN;
}

const char *wxCodeText(int c) {
    switch (c) {
        case 0:  return "Açık";
        case 1:  return "Az bulutlu";
        case 2:  return "Parçalı bulutlu";
        case 3:  return "Kapalı";
        case 45: return "Sis";
        case 48: return "Kırağılı sis";
        case 51: return "Hafif çisenti";
        case 53: return "Çisenti";
        case 55: return "Yoğun çisenti";
        case 56: case 57: return "Donan çisenti";
        case 61: return "Hafif yağmur";
        case 63: return "Yağmur";
        case 65: return "Kuvvetli yağmur";
        case 66: case 67: return "Donan yağmur";
        case 71: return "Hafif kar";
        case 73: return "Kar";
        case 75: return "Yoğun kar";
        case 77: return "Kar taneleri";
        case 80: return "Hafif sağanak";
        case 81: return "Sağanak";
        case 82: return "Şiddetli sağanak";
        case 85: return "Hafif kar sağanağı";
        case 86: return "Kar sağanağı";
        case 95: return "Gök gürültülü";
        case 96: case 99: return "Gök gürültülü, dolu";
        default: return "Bilinmiyor";
    }
}

uint32_t wxClassColor(WxClass c) {
    switch (c) {
        case WXC_CLEAR:   return 0xF2C94C;   // güneş sarısı
        case WXC_PARTLY:  return 0xC9D6A3;
        case WXC_CLOUDY:  return 0x9AA7B4;
        case WXC_FOG:     return 0xB0A999;
        case WXC_DRIZZLE: return 0x81D4FA;
        case WXC_RAIN:    return 0x4FA3F7;
        case WXC_SNOW:    return 0xE6EDF3;
        case WXC_STORM:   return 0xB388FF;
        default:          return 0x8B98A5;
    }
}

// ---------------------------------------------------------------------
//  İkon eşlemesi
// ---------------------------------------------------------------------
WxIcon wxIconFor(int c, bool day) {
    switch (c) {
        case 0:  return day ? WXI_CLEAR_DAY : WXI_CLEAR_NIGHT;
        case 1:  return day ? WXI_FEW_DAY : WXI_FEW_NIGHT;
        case 2:  return day ? WXI_PARTLY_DAY : WXI_PARTLY_NIGHT;
        case 3:  return WXI_OVERCAST;
        case 45: case 48: return WXI_FOG;
        case 51: case 53: case 55: return WXI_DRIZZLE;
        case 56: case 57: case 66: case 67: return WXI_SLEET;
        case 61: case 63: case 65: return WXI_RAIN;
        case 80: case 81: case 82: return day ? WXI_SHOWERS_DAY : WXI_SHOWERS_NIGHT;
        case 71: case 73: case 75: case 77: return WXI_SNOW;
        case 85: case 86: return day ? WXI_SNOW_SHOWERS_DAY : WXI_SNOW_SHOWERS_NIGHT;
        case 95: return WXI_THUNDER;
        case 96: case 99: return WXI_HAIL;
        default: return WXI_UNKNOWN;
    }
}

WxIconParts wxIconParts(WxIcon ic) {
    WxIconParts p = {WXB_NONE, WXCL_NONE, WXP_NONE, false, false, false};
    switch (ic) {
        case WXI_CLEAR_DAY:   p.body = WXB_SUN; break;
        case WXI_CLEAR_NIGHT: p.body = WXB_MOON; break;
        case WXI_FEW_DAY:     p.body = WXB_SUN;  p.cloud = WXCL_SMALL; break;
        case WXI_FEW_NIGHT:   p.body = WXB_MOON; p.cloud = WXCL_SMALL; break;
        case WXI_PARTLY_DAY:  p.body = WXB_SUN;  p.cloud = WXCL_HALF; break;
        case WXI_PARTLY_NIGHT:p.body = WXB_MOON; p.cloud = WXCL_HALF; break;
        case WXI_OVERCAST:    p.cloud = WXCL_DOUBLE; break;
        case WXI_FOG:         p.cloud = WXCL_FULL; p.fog = true; break;
        case WXI_DRIZZLE:     p.cloud = WXCL_FULL; p.precip = WXP_DRIZZLE; break;
        case WXI_SLEET:       p.cloud = WXCL_FULL; p.precip = WXP_SLEET; break;
        case WXI_RAIN:        p.cloud = WXCL_FULL; p.precip = WXP_RAIN; break;
        case WXI_SHOWERS_DAY:   p.body = WXB_SUN;  p.cloud = WXCL_FULL; p.precip = WXP_RAIN; break;
        case WXI_SHOWERS_NIGHT: p.body = WXB_MOON; p.cloud = WXCL_FULL; p.precip = WXP_RAIN; break;
        case WXI_SNOW:        p.cloud = WXCL_FULL; p.precip = WXP_SNOW; break;
        case WXI_SNOW_SHOWERS_DAY:   p.body = WXB_SUN;  p.cloud = WXCL_FULL; p.precip = WXP_SNOW; break;
        case WXI_SNOW_SHOWERS_NIGHT: p.body = WXB_MOON; p.cloud = WXCL_FULL; p.precip = WXP_SNOW; break;
        case WXI_THUNDER:     p.cloud = WXCL_FULL; p.bolt = true; break;
        case WXI_HAIL:        p.cloud = WXCL_FULL; p.bolt = true; p.precip = WXP_HAIL; break;
        default:              p.unknown = true; break;
    }
    return p;
}

const char *wxIconName(WxIcon ic) {
    static const char *const n[WXI_COUNT] = {
        "unknown", "clear-day", "clear-night", "few-day", "few-night", "partly-day", "partly-night",
        "overcast", "fog", "drizzle", "sleet", "rain", "showers-day", "showers-night", "snow",
        "snow-showers-day", "snow-showers-night", "thunder", "hail"};
    return (unsigned)ic < WXI_COUNT ? n[ic] : n[0];
}

const char *wxIconEmoji(WxIcon ic) {
    // Gece sürümlerinde güneş yerine ay; kar/sağanak için en yakın emoji
    static const char *const e[WXI_COUNT] = {
        "\xE2\x9D\x93",                                   // ❓
        "\xE2\x98\x80\xEF\xB8\x8F",                       // ☀️
        "\xF0\x9F\x8C\x99",                               // 🌙
        "\xF0\x9F\x8C\xA4\xEF\xB8\x8F",                   // 🌤️
        "\xF0\x9F\x8C\x99",                               // 🌙
        "\xE2\x9B\x85",                                   // ⛅
        "\xE2\x98\x81\xEF\xB8\x8F\xF0\x9F\x8C\x99",       // ☁️🌙
        "\xE2\x98\x81\xEF\xB8\x8F",                       // ☁️
        "\xF0\x9F\x8C\xAB\xEF\xB8\x8F",                   // 🌫️
        "\xF0\x9F\x8C\xA6\xEF\xB8\x8F",                   // 🌦️ (çisenti)
        "\xF0\x9F\x8C\xA8\xEF\xB8\x8F",                   // 🌨️ (donan)
        "\xF0\x9F\x8C\xA7\xEF\xB8\x8F",                   // 🌧️
        "\xF0\x9F\x8C\xA6\xEF\xB8\x8F",                   // 🌦️
        "\xF0\x9F\x8C\xA7\xEF\xB8\x8F",                   // 🌧️
        "\xE2\x9D\x84\xEF\xB8\x8F",                       // ❄️
        "\xF0\x9F\x8C\xA8\xEF\xB8\x8F",                   // 🌨️
        "\xF0\x9F\x8C\xA8\xEF\xB8\x8F",                   // 🌨️
        "\xE2\x9B\x88\xEF\xB8\x8F",                       // ⛈️
        "\xE2\x9B\x88\xEF\xB8\x8F"};                      // ⛈️ (+dolu)
    return (unsigned)ic < WXI_COUNT ? e[ic] : e[0];
}

const char *wxCompass8(double deg) {
    static const char *N[8] = {"K", "KD", "D", "GD", "G", "GB", "B", "KB"};
    if (!(deg >= 0) || !isfinite(deg)) return "-";
    double d = fmod(deg, 360.0);
    int i = (int)floor((d + 22.5) / 45.0) % 8;
    return N[i];
}

int wxRoundTemp(float t) {
    int r = (int)lround((double)t);   // yarım sıfırdan uzağa
    return r == 0 ? 0 : r;            // -0 yok (int'te zaten yok)
}
