// =====================================================================
//  web.cpp — Web paneli: tek sayfa (web_page.h) + JSON uç noktaları
//
//  Neden Arduino WebServer (ESPAsyncWebServer değil): Arduino-ESP32 3.3.11
//  ile birlikte gelir (sürüm uyumsuzluğu riski yok), Basic Auth hazır, ek
//  AsyncTCP görevi/yığını istemez. İstekleri sırayla işler; bu panelin trafiği
//  (birkaç istemci, birkaç saniyede bir JSON) için yeterli. handleClient()
//  kendi görevinde döner; LVGL döngüsünü hiç bekletmez.
//
//  Kurallar: LVGL'e DOKUNULMAZ. Veriler kilitli kopya ile okunur
//  (settingsGet, spotRingCopy, g_solar + g_dataMutex). Ayar değişimi
//  settingsApply() -> g_settingsVersion: arayüz kendini LVGL görevinde tazeler.
// =====================================================================
#include "web.h"
#include "web_page.h"
#include "app_state.h"
#include "station.h"
#include "wifi_store.h"
#include "config.h"
#include "jsonw.h"
#include "dxfilter.h"
#include "spotgeo.h"
#include "bandplan.h"
#include "autonav.h"
#include "wxparse.h"
#include "opinfo.h"
#include "trkb.h"
#include "dispset.h"
#include "battery_mon.h"
#include "graymap.h"
#include "cat480.h"
#include "cat.h"
#include "satpass.h"
#include "aprs.h"
#include "sat.h"
#include "aprs_is.h"
#include "aprsmap.h"
#include "net.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <esp_heap_caps.h>

#ifndef WEB_PASS
#define WEB_PASS "telsiz73"
#endif
#ifndef LOCAL_TZ_SHORT
#define LOCAL_TZ_SHORT "Local"   // eski config.h'ler için
#endif
#ifndef WEB_HOSTNAME
#define WEB_HOSTNAME "telsiz-panosu"
#endif

static WebServer *s_srv = nullptr;
static char      *s_json = nullptr;            // PSRAM'de tek JSON tamponu (istekler sıralı)
static const size_t JSON_CAP = 24 * 1024;
static bool       s_mdnsUp = false;

static const char *WS_TXT[] = {"Bağlanıyor", "Bağlı", "Portal açık", "Bağlanamadı"};
static const char *CS_TXT[] = {"Boşta", "Bağlanıyor", "Giriş", "Çevrimiçi", "Hata / bekliyor", "LOGIN? (giriş doğrulanamadı)"};

// ---------------------------------------------------------------------
static void sendJson(JsonW &w, int code = 200) {
    if (w.overflow) {
        s_srv->send(500, "application/json", "{\"error\":\"json tamponu yetmedi\"}");
        return;
    }
    s_srv->sendHeader("Cache-Control", "no-store");
    s_srv->send_P(code, "application/json; charset=utf-8", w.buf, w.len);
}

static void sendErr(int code, const char *msg) {
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKStr(w, "error", msg);
    jwObjClose(w);
    sendJson(w, code);
}

// Ayar değiştiren istekler: HTTP Basic (kullanıcı "admin"). Tarayıcının kendi
// şifre kutusunu açmaması için WWW-Authenticate başlığı gönderilmez; sayfa
// şifreyi kendisi sorar.
static bool checkAuth() {
    Settings s = settingsGet();
    if (s_srv->authenticate("admin", s.webPass)) return true;
    sendErr(401, "şifre gerekli ya da yanlış");
    return false;
}

static String argStr(const char *name) { return s_srv->hasArg(name) ? s_srv->arg(name) : String(); }

// ---------------------------------------------------------------------
//  Büyük, flash'taki yanıtlar (sayfa ~37 KB, kıyı ~17 KB, kara maskesi ~4 KB)
//
//  Ekran titremesi (2026-12-07): bu kartta flash ile PSRAM aynı MSPI veri
//  yolunu paylaşır (Arduino ön derlemesinde kod/rodata flash'tan çalışır,
//  CONFIG_SPIRAM_FETCH_INSTRUCTIONS/RODATA kapalı). RGB panelin bounce ISR'ı
//  (çekirdek 1) her ~0,5 ms'de PSRAM'deki çerçeve tamponundan 16 KB okumak
//  zorunda; çekirdek 0'da onlarca KB'lık bir flash okuması bir hamlede
//  gönderilirse veri yolu ISR'ı geciktirir, tampon zamanında dolmaz ve ekran
//  bir kare kayar/titrer. Bu yüzden: (1) 1 KB'lık parçalar, aralarında 1 ms
//  bekleme (veri yolu ISR'a bırakılır); (2) ETag ile tarayıcı aynı veriyi
//  ikinci kez indirmez (304, gövde yok).
// ---------------------------------------------------------------------
static void sendPaced(const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    while (len) {
        if (!s_srv->client().connected()) return;   // tarayıcı koptu: kalan parçaları boşuna yazma
        size_t n = len < 1024 ? len : 1024;
        s_srv->sendContent((const char *)p, n);
        p += n;
        len -= n;
        if (len) vTaskDelay(pdMS_TO_TICKS(1));
    }
}

// İçerik özeti (FNV-1a, 32 bit) -> "\"xxxxxxxx\"". Açılışta bir kez hesaplanır.
static void makeEtag(char out[12], const void *a, size_t an, const void *b = nullptr, size_t bn = 0) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < an; i++) { h ^= ((const uint8_t *)a)[i]; h *= 16777619u; }
    for (size_t i = 0; i < bn; i++) { h ^= ((const uint8_t *)b)[i]; h *= 16777619u; }
    snprintf(out, 12, "\"%08lx\"", (unsigned long)h);
}

// Tarayıcının elindeki sürüm aynıysa 304 gönderir (gövde yok) ve true döner.
static bool notModified(const char *etag) {
    s_srv->sendHeader("ETag", etag);
    s_srv->sendHeader("Cache-Control", "no-cache");   // her seferinde doğrula: güncellemede eski kalmaz
    if (s_srv->header("If-None-Match") == etag) {
        s_srv->send(304);
        return true;
    }
    return false;
}

static char s_etagPage[12], s_etagMask[12], s_etagCoast[12];

// ---------------------------------------------------------------------
//  GET /api/state
// ---------------------------------------------------------------------
static void hState() {
    Settings s = settingsGet();
    char ip[16];
    getIpStr(ip, sizeof(ip));
    double lat = 0, lon = 0;
    stationLatLon(s, lat, lon);
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKStr(w, "call", s.callsign);
    jwKStr(w, "loc", s.locator);
    jwKNum(w, "lat", lat, 4);
    jwKNum(w, "lon", lon, 4);
    jwKInt(w, "epoch", (long)time(nullptr));
    jwKBool(w, "synced", g_timeSynced);
    jwKStr(w, "tzLabel", LOCAL_TZ_LABEL);
    jwKStr(w, "tzShort", LOCAL_TZ_SHORT);         // kısa etiket ("Local"); saat soneklerinde
    jwKInt(w, "tzOffsetMin", LOCAL_OFFSET_MIN);
    jwKey(w, "wifi");
    jwObjOpen(w);
    jwKInt(w, "state", g_wifiState);
    jwKStr(w, "stateText", WS_TXT[g_wifiState & 3]);
    jwKStr(w, "ssid", g_wifiState == WS_CONNECTED ? WiFi.SSID().c_str() : "");
    jwKStr(w, "ip", ip);
    jwKInt(w, "rssi", g_wifiState == WS_CONNECTED ? WiFi.RSSI() : 0);
    jwObjClose(w);
    jwKey(w, "cluster");
    jwObjOpen(w);
    jwKInt(w, "state", g_clusterState);
    jwKStr(w, "stateText", CS_TXT[g_clusterState < 6 ? g_clusterState : 0]);
    jwKStr(w, "host", s.clusterHost);
    jwKInt(w, "port", s.clusterPort);
    jwKStr(w, "login", s.clusterLogin);
    jwObjClose(w);
    jwKInt(w, "heapInt", (long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    jwKInt(w, "heapIntMin", (long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
    jwKInt(w, "psram", (long)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    jwKInt(w, "uptime", (long)(millis() / 1000));
    jwKBool(w, "screenOn", !g_screenOff);        // ekran koruyucu arka ışığı kapattı mı
    jwKInt(w, "clockView", s.clockView);         // SAAT: 0 iki saat, 1 yalnız UTC, 2 yalnız yerel (cihazla ortak)
    // Veri sürümleri: sayfa yalnız değişen veriyi yeniden çeker (titremeyi azaltmak için az istek)
    jwKey(w, "ver");
    jwObjOpen(w);
    jwKInt(w, "solar", (long)g_solarVersion);
    jwKInt(w, "wx", (long)g_wxVersion);
    jwKInt(w, "spot", (long)g_spotVersion);
    jwKInt(w, "nf", (long)g_notifyVersion);
    jwKInt(w, "sat", (long)g_satVersion);
    jwKInt(w, "aprs", (long)g_aprsVersion);
    jwKInt(w, "set", (long)g_settingsVersion);
    jwKInt(w, "cat", (long)g_catVersion);
    jwObjClose(w);
    // Pil (AYARLAR "Pil ölçümü" kapalıyken yalnız enabled:false)
    {
        BatInfo b = batMonGet();
        jwKey(w, "battery");
        jwObjOpen(w);
        jwKBool(w, "enabled", s.batOn && b.enabled);
        if (s.batOn && b.enabled) {
            jwKInt(w, "mv", b.mv);
            if (b.pct >= 0) jwKInt(w, "pct", b.pct); else { jwKey(w, "pct"); jwNull(w); }
            jwKInt(w, "status", b.status);
            jwKStr(w, "statusText", batStatusText((BatStatus)b.status));
        }
        jwObjClose(w);
    }
    jwObjClose(w);
    sendJson(w);
}

// ---------------------------------------------------------------------
//  GET /api/solar  (hamqsl + gün doğumu/batımı + gray line)
// ---------------------------------------------------------------------
static void putSunTime(JsonW &w, const char *key, double minutes) {
    char a[8], b[8];
    fmtHHMM(minutes, 0, a, sizeof(a));
    fmtHHMM(minutes, LOCAL_OFFSET_MIN, b, sizeof(b));
    jwKey(w, key);
    jwObjOpen(w);
    jwKStr(w, "utc", a);
    jwKStr(w, "local", b);
    jwObjClose(w);
}

static void hSolar() {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    SolarData sd = g_solar;
    xSemaphoreGive(g_dataMutex);
    Settings s = settingsGet();
    SunInfo si = sunInfoNow(s, time(nullptr), g_timeSynced);
    static const char *bands[SOLAR_BAND_COUNT] = {"80-40m", "30-20m", "17-15m", "12-10m"};

    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKBool(w, "valid", sd.valid);
    if (sd.sfiValid) jwKInt(w, "sfi", sd.sfi); else { jwKey(w, "sfi"); jwNull(w); }
    if (sd.ssnValid) jwKInt(w, "ssn", sd.ssn); else { jwKey(w, "ssn"); jwNull(w); }
    if (sd.aValid)   jwKInt(w, "a", sd.aIndex); else { jwKey(w, "a"); jwNull(w); }
    if (sd.kValid)   jwKInt(w, "k", sd.kIndex); else { jwKey(w, "k"); jwNull(w); }
    jwKStr(w, "xray", sd.xray);
    jwKStr(w, "updated", sd.updated);
    jwKInt(w, "fetchedAt", (long)sd.fetchedAt);
    jwKStr(w, "error", sd.lastError);
    jwKInt(w, "refreshMin", SOLAR_REFRESH_MIN);
    jwKey(w, "bands");
    jwArrOpen(w);
    for (int i = 0; i < SOLAR_BAND_COUNT; i++) {
        jwObjOpen(w);
        jwKStr(w, "name", bands[i]);
        jwKStr(w, "day", sd.valid ? sd.bandDay[i] : "");
        jwKStr(w, "night", sd.valid ? sd.bandNight[i] : "");
        jwObjClose(w);
    }
    jwArrClose(w);
    jwKey(w, "sun");
    jwObjOpen(w);
    jwKBool(w, "valid", si.valid);
    if (si.valid) {
        jwKStr(w, "status", si.official.status == SUN_OK ? "ok" : si.official.status == SUN_ALWAYS_UP ? "up" : "down");
        if (si.official.status == SUN_OK) {
            putSunTime(w, "rise", si.official.riseMin);
            putSunTime(w, "set", si.official.setMin);
        }
        if (si.civil.status == SUN_OK) {
            putSunTime(w, "dawn", si.civil.riseMin);
            putSunTime(w, "dusk", si.civil.setMin);
        }
        jwKNum(w, "elev", si.elev, 1);
        jwKStr(w, "gray", si.gl == GL_DAY ? "GÜNDÜZ" : si.gl == GL_GRAY ? "GRAY LINE" : "GECE");
    }
    jwObjClose(w);
    // Gray line haritası (web tarafı çizer; maske /api/landmask). Saat yoksa yok.
    double mlat, mlon;
    if (g_timeSynced && stationLatLon(s, mlat, mlon)) {
        GmSun sun;
        gmSunAt(time(nullptr), sun);
        jwKey(w, "map");
        jwObjOpen(w);
        jwKNum(w, "dec", sun.decDeg, 3);
        jwKNum(w, "subLon", sun.subLonDeg, 3);
        jwKNum(w, "lat", mlat, 3);
        jwKNum(w, "lon", mlon, 3);
        jwKInt(w, "gmMin", s.gmMin);
        jwObjClose(w);
    }
    jwObjClose(w);
    sendJson(w);
}

// ---------------------------------------------------------------------
//  GET /api/landmask  -> ikili: (GM_H+1) x uint16 LE satır ofseti + RLE baytları
//  (lib/graymap; Natural Earth 1:110m, kamu malı). Tarayıcı önbelleğe alır.
// ---------------------------------------------------------------------
static void hLandmask() {
    const size_t ofsLen = sizeof(gmMaskRowOfs);              // (GM_H+1) * 2
    const size_t rleLen = gmMaskRowOfs[GM_H];
    if (notModified(s_etagMask)) return;
    s_srv->setContentLength(ofsLen + rleLen);
    s_srv->send(200, "application/octet-stream", "");
    sendPaced(gmMaskRowOfs, ofsLen);                          // ESP32 little-endian
    sendPaced(gmMaskRle, rleLen);
}

// ---------------------------------------------------------------------
//  GET /api/coast  -> ikili (little-endian), APRS haritası kıyı verisi
//  (lib/aprsmap; Natural Earth 1:10m, kamu malı). Tarayıcı önbelleğe alır.
//  Başlık 44 B: "CST1", int32 enlemMin, enlemMax, boylamMin, boylamMax (1e-5°),
//  int32 q0Lat, q0Lon, unitE5, uint32 nLines, nPoints, streamLen;
//  ardından uint32 lineOfs[nLines+1] ve akış (biçim: aprsmap.h).
// ---------------------------------------------------------------------
static void hCoast() {
    const AmCoastSet &c = amCoast;
    uint8_t h[44];
    const uint32_t v[10] = {(uint32_t)c.latMinE5, (uint32_t)c.latMaxE5, (uint32_t)c.lonMinE5, (uint32_t)c.lonMaxE5,
                            (uint32_t)c.q0Lat, (uint32_t)c.q0Lon, (uint32_t)c.unitE5, c.nLines, c.nPoints, c.streamLen};
    memcpy(h, "CST1", 4);
    memcpy(h + 4, v, sizeof(v));                                // ESP32 little-endian
    const size_t ofsLen = ((size_t)c.nLines + 1) * 4;
    if (notModified(s_etagCoast)) return;
    s_srv->setContentLength(sizeof(h) + ofsLen + c.streamLen);
    s_srv->send(200, "application/octet-stream", "");
    s_srv->sendContent((const char *)h, sizeof(h));
    sendPaced(c.lineOfs, ofsLen);
    sendPaced(c.stream, c.streamLen);
}

// ---------------------------------------------------------------------
//  GET /api/weather  (Open-Meteo, lib/wxparse; veri CC BY 4.0 -> "attribution")
// ---------------------------------------------------------------------
static void hWeather() {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    WxState wx = g_wx;
    xSemaphoreGive(g_dataMutex);
    const WxData &d = wx.d;
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKBool(w, "valid", wx.haveData);
    jwKInt(w, "fetchedAt", (long)wx.fetchedAt);
    jwKInt(w, "lastTry", (long)wx.lastTry);
    jwKStr(w, "error", wx.lastError);
    jwKInt(w, "refreshMin", WEATHER_REFRESH_MIN);
    jwKStr(w, "source", "Open-Meteo");
    jwKStr(w, "attribution", "Weather data by Open-Meteo.com (CC BY 4.0)");
    jwKStr(w, "url", "https://open-meteo.com/");
    if (wx.haveData) {
        jwKStr(w, "time", d.time);
        jwKNum(w, "temp", d.temp, 1);
        jwKNum(w, "feels", d.feels, 1);
        jwKInt(w, "code", d.code);
        jwKStr(w, "text", wxCodeText(d.code));
        jwKInt(w, "cls", wxCodeClass(d.code));
        jwKBool(w, "isDay", d.isDay);
        jwKStr(w, "icon", wxIconName(wxIconFor(d.code, d.isDay)));     // ekrandaki ikonun adı
        jwKStr(w, "emoji", wxIconEmoji(wxIconFor(d.code, d.isDay)));
        if (d.humidity >= 0) jwKInt(w, "humidity", d.humidity); else { jwKey(w, "humidity"); jwNull(w); }
        if (d.windKmh >= 0) jwKNum(w, "windKmh", d.windKmh, 1); else { jwKey(w, "windKmh"); jwNull(w); }
        if (d.windDir >= 0) jwKInt(w, "windDir", d.windDir); else { jwKey(w, "windDir"); jwNull(w); }
        jwKStr(w, "windDirText", wxCompass8(d.windDir));
        if (d.pressure > 0) jwKNum(w, "pressure", d.pressure, 1); else { jwKey(w, "pressure"); jwNull(w); }
        if (d.dailyValid) { jwKNum(w, "tMin", d.tMin, 1); jwKNum(w, "tMax", d.tMax, 1); }
        else { jwKey(w, "tMin"); jwNull(w); jwKey(w, "tMax"); jwNull(w); }
        if (d.popMax >= 0) jwKInt(w, "popMax", d.popMax); else { jwKey(w, "popMax"); jwNull(w); }
        jwKey(w, "hours");
        jwArrOpen(w);
        for (int i = 0; i < d.nHours; i++) {
            const WxHour &h = d.hours[i];
            jwObjOpen(w);
            jwKStr(w, "t", h.hhmm);
            jwKNum(w, "temp", h.temp, 1);
            jwKInt(w, "code", h.code);
            jwKStr(w, "text", wxCodeText(h.code));
            jwKInt(w, "cls", wxCodeClass(h.code));
            jwKBool(w, "isDay", h.isDay);
            jwKStr(w, "icon", wxIconName(wxIconFor(h.code, h.isDay)));
            jwKStr(w, "emoji", wxIconEmoji(wxIconFor(h.code, h.isDay)));
            if (h.pop >= 0) jwKInt(w, "pop", h.pop); else { jwKey(w, "pop"); jwNull(w); }
            jwObjClose(w);
        }
        jwArrClose(w);
    }
    jwObjClose(w);
    sendJson(w);
}

// ---------------------------------------------------------------------
//  GET /api/spots?band=20&call=ja&mode=CW
// ---------------------------------------------------------------------
static void hSpots() {
    static Spot *buf = nullptr;
    if (!buf) buf = (Spot *)heap_caps_malloc(SPOT_RING * sizeof(Spot), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) { sendErr(500, "bellek yok"); return; }
    int n = spotRingCopy(buf, SPOT_RING);

    DxFilter f;
    dxFilterInit(f);
    String band = argStr("band"), call = argStr("call"), mode = argStr("mode");
    if (band.length()) strlcpy(f.band, band.c_str(), sizeof(f.band));
    if (call.length()) strlcpy(f.call, call.c_str(), sizeof(f.call));
    f.mode = dxModeFromCode(mode.c_str());

    Settings s = settingsGet();
    double myLat, myLon;
    stationLatLon(s, myLat, myLon);

    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKInt(w, "total", n);
    jwKey(w, "spots");
    jwArrOpen(w);
    int shown = 0;
    for (int i = 0; i < n; i++) {
        const Spot &sp = buf[i];
        if (!dxSpotPasses(sp, f)) continue;
        SpotGeo g;
        spotGeoOf(sp, myLat, myLon, g);
        jwObjOpen(w);
        jwKStr(w, "t", sp.timeZ);
        jwKNum(w, "f", sp.freqKHz, 1);
        jwKStr(w, "dx", sp.dx);
        jwKStr(w, "sp", sp.spotter);
        jwKStr(w, "cmt", sp.comment);
        jwKStr(w, "band", bandOfKHz(sp.freqKHz));
        jwKStr(w, "seg", bpTagOfKHz(sp.freqKHz));
        jwKStr(w, "mode", dxModeCode(dxModeOf(sp.freqKHz, sp.comment)));
        jwKStr(w, "cty", g.ctyPfx);
        jwKStr(w, "ctyName", g.ctyName);
        if (g.ok) {
            jwKInt(w, "brg", (long)(g.bearing + 0.5) % 360);
            jwKInt(w, "km", (long)(g.km + 0.5));
            jwKStr(w, "loc", g.loc);
        }
        jwObjClose(w);
        shown++;
    }
    jwArrClose(w);
    jwKInt(w, "count", shown);
    jwObjClose(w);
    sendJson(w);
}

// ---------------------------------------------------------------------
//  GET /api/bandplan            -> bant listesi
//  GET /api/bandplan?band=20m   -> segmentler (TR sütunu dahil)
// ---------------------------------------------------------------------
static void hBandplan() {
    String want = argStr("band");
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    if (!want.length()) {
        jwKey(w, "bands");
        jwArrOpen(w);
        for (size_t i = 0; i < bpBandCount(); i++) {
            const BpBand *b = bpBandAt(i);
            if (!b->tabVisible) continue;
            jwObjOpen(w);
            jwKStr(w, "name", b->name);
            jwKStr(w, "btn", b->btn);
            jwObjClose(w);
        }
        jwArrClose(w);
        jwObjClose(w);
        sendJson(w);
        return;
    }
    const BpBand *bd = nullptr;
    for (size_t i = 0; i < bpBandCount(); i++) {
        const BpBand *b = bpBandAt(i);
        if (want.equalsIgnoreCase(b->name) || want.equalsIgnoreCase(b->btn)) { bd = b; break; }
    }
    if (!bd) { sendErr(404, "bant yok"); return; }
    char a[16], b[16], bw[8];
    jwKStr(w, "name", bd->name);
    bpFmtMHz(bd->loHz, a, sizeof(a));
    bpFmtMHz(bd->hiHz, b, sizeof(b));
    jwKStr(w, "lo", a);
    jwKStr(w, "hi", b);
    { const char *sb = bpSsbSideband(bd); jwKStr(w, "ssb", sb ? sb : ""); }
    jwKey(w, "tr");
    jwArrOpen(w);
    for (size_t t = 0; t < bpTrCount(); t++) {
        const BpTrRange *r = bpTrAt(t);
        if (r->hiHz <= bd->loHz || r->loHz >= bd->hiHz) continue;
        char lo[16], hi[16], item[48];
        bpFmtMHz(r->loHz, lo, sizeof(lo));
        bpFmtMHz(r->hiHz, hi, sizeof(hi));
        snprintf(item, sizeof(item), "%s-%s%s", lo, hi, r->status == 'S' ? " (ikincil)" : "");
        jwStr(w, item);
    }
    jwArrClose(w);
    jwKey(w, "marks");
    jwArrOpen(w);
    for (size_t m = 0; m < bpMarkCount(); m++) {
        const BpMark *mk = bpMarkAt(m);
        if (mk->hz < bd->loHz || mk->hz > bd->hiHz) continue;
        char fz[16], item[48];
        bpFmtMHz(mk->hz, fz, sizeof(fz));
        snprintf(item, sizeof(item), "%s %s (%s, plan dışı)", mk->text, fz, mk->source);
        jwStr(w, item);
    }
    jwArrClose(w);
    jwKey(w, "segs");
    jwArrOpen(w);
    for (uint16_t k = 0; k < bd->segCount; k++) {
        const BpSegment *sg = bpSegmentAt(bd->firstSeg + k);
        char rng[40];
        bpFmtMHz(sg->loHz, a, sizeof(a));
        if (sg->loHz == sg->hiHz) snprintf(rng, sizeof(rng), "%s", a);
        else { bpFmtMHz(sg->hiHz, b, sizeof(b)); snprintf(rng, sizeof(rng), "%s-%s", a, b); }
        bpFmtBw(sg->bwHz, bw, sizeof(bw));
        jwObjOpen(w);
        jwKStr(w, "rng", rng);
        jwKStr(w, "bw", bw);
        jwKStr(w, "tag", sg->tag);
        jwKStr(w, "tr", bpTrLabel(sg->loHz, sg->hiHz));
        jwKStr(w, "usage", sg->usage);
        jwObjClose(w);
    }
    jwArrClose(w);
    jwObjClose(w);
    sendJson(w);
}

// ---------------------------------------------------------------------
//  /api/settings  GET (serbest) / POST (şifreli)
// ---------------------------------------------------------------------
static void putSettings(JsonW &w, const Settings &s) {
    jwKStr(w, "call", s.callsign);
    jwKStr(w, "loc", s.locator);
    jwKStr(w, "chost", s.clusterHost);
    jwKInt(w, "cport", s.clusterPort);
    jwKStr(w, "clog", s.clusterLogin);
    jwKBool(w, "anOn", s.autoNavOn);
    jwKInt(w, "anSec", s.autoNavSec);
    jwKInt(w, "anMin", AN_MIN_SEC);
    jwKInt(w, "anMax", AN_MAX_SEC);
    jwKStr(w, "opname", s.opName);      // açılış ekranı (UTF-8; jsonw kaçışlar)
    jwKStr(w, "opmail", s.opEmail);
    jwKInt(w, "opnameMax", OP_NAME_MAX);
    jwKInt(w, "opmailMax", OP_EMAIL_MAX);
    jwKInt(w, "bright", s.brightPct);   // yazılım parlaklığı (%), örtü ile; PWM değil
    jwKInt(w, "brightMin", DIM_MIN_PCT);
    char hm[6];
    jwKInt(w, "ssMin", s.ssMin);         // ekran koruyucu: 0 kapalı, 1..60 dk
    jwKInt(w, "ssMax", SS_MAX_MIN);
    jwKBool(w, "ntOn", s.ntOn);
    snprintf(hm, sizeof(hm), "%02u:%02u", (unsigned)(s.ntStart / 60), (unsigned)(s.ntStart % 60));
    jwKStr(w, "ntStart", hm);            // yerel saat "HH:MM"
    snprintf(hm, sizeof(hm), "%02u:%02u", (unsigned)(s.ntEnd / 60), (unsigned)(s.ntEnd % 60));
    jwKStr(w, "ntEnd", hm);
    jwKBool(w, "batOn", s.batOn);        // pil ölçümü (IO6), varsayılan kapalı
    jwKInt(w, "clockView", s.clockView); // SAAT görünümü (ekranda saate dokununca değişen ayar)
    // 2026-12-06: harita, uydu, APRS-IS, bildirim
    jwKInt(w, "gmMin", s.gmMin);
    jwKInt(w, "satGrp", s.satGrp);
    jwKInt(w, "satOn", (long)s.satOn);
    jwKInt(w, "satRem", (long)s.satRem);
    jwKInt(w, "satEl", s.satEl);
    jwKInt(w, "satRmin", s.satRmin);
    jwKBool(w, "aprsOn", s.aprsOn);
    jwKInt(w, "aprsRad", s.aprsRad);
    jwKInt(w, "aprsAl", s.aprsAl);
    jwKInt(w, "aprsCd", s.aprsCd);
    jwKInt(w, "aprsAge", s.aprsAge);
    jwKBool(w, "aprsMov", s.aprsMov);
    jwKBool(w, "aprsXs", s.aprsXs);
    jwKStr(w, "aprsWl", s.aprsWl);
    jwKBool(w, "nfQOn", s.nfQOn);
    snprintf(hm, sizeof(hm), "%02u:%02u", (unsigned)(s.nfQS / 60), (unsigned)(s.nfQS % 60));
    jwKStr(w, "nfQS", hm);
    snprintf(hm, sizeof(hm), "%02u:%02u", (unsigned)(s.nfQE / 60), (unsigned)(s.nfQE % 60));
    jwKStr(w, "nfQE", hm);
    jwKBool(w, "nfBlink", s.nfBlink);
    // 2026-12-06: CAT (TS-480). QSY web'den yapılmaz (yalnız ekranda, onaylı).
    jwKBool(w, "catOn", s.catOn);
    jwKInt(w, "catBaud", (long)s.catBaud);
    jwKBool(w, "catWarn", s.catWarn);
    CatView cv;
    if (catCopyView(&cv)) {
        jwKStr(w, "catState", CAT_STATE_TXT[cv.state < 4 ? cv.state : 0]);
        jwKInt(w, "catHz", cv.state == CATS_OK && cv.haveSt ? (long)cv.st.hz : 0);
        jwKStr(w, "catMode", cv.state == CATS_OK && cv.haveSt ? catModeName(cv.st.mode) : "");
        jwKInt(w, "catId", cv.id);
    }
}

// Tam sayı alanı: yalnız rakam (en çok 10), [lo, hi] aralığında
static bool parseUIntRange(String v, long long lo, long long hi, long long *out) {
    v.trim();
    if (v.length() == 0 || v.length() > 10) return false;
    for (size_t i = 0; i < v.length(); ++i) if (!isdigit((unsigned char)v[i])) return false;
    long long x = atoll(v.c_str());
    if (x < lo || x > hi) return false;
    *out = x;
    return true;
}

static void hSettingsGet() {
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    putSettings(w, settingsGet());
    jwObjClose(w);
    sendJson(w);
}

// Açık/kapalı alanı: yalnız 0/1/true/false/on/off (büyük-küçük harf duyarsız).
static bool parseOnOff(String v, bool *out) {
    v.trim(); v.toLowerCase();
    if (v == "1" || v == "true" || v == "on")   { *out = true;  return true; }
    if (v == "0" || v == "false" || v == "off") { *out = false; return true; }
    return false;
}

static void hSettingsPost() {
    if (!checkAuth()) return;
    Settings s = settingsGet();
    String v;
    if ((v = argStr("call")).length()) {
        v.trim(); v.toUpperCase();
        if (!callValid(v.c_str())) { sendErr(400, "çağrı işareti geçersiz (3-15 karakter: A-Z 0-9 / -; Türkçe harf olmaz)"); return; }
        strlcpy(s.callsign, v.c_str(), sizeof(s.callsign));
    }
    if ((v = argStr("loc")).length()) {
        v.trim(); v.toUpperCase();
        if (!locValid(v.c_str())) { sendErr(400, "lokatör geçersiz (4 ya da 6 karakter, ör. KN40GX)"); return; }
        strlcpy(s.locator, v.c_str(), sizeof(s.locator));
    }
    if ((v = argStr("chost")).length()) {
        v.trim();
        if (!hostValid(v.c_str())) { sendErr(400, "cluster sunucusu geçersiz (3-63 karakter: harf, rakam, . -)"); return; }
        strlcpy(s.clusterHost, v.c_str(), sizeof(s.clusterHost));
    }
    if ((v = argStr("cport")).length()) {
        long p = v.toInt();
        if (p < 1 || p > 65535) { sendErr(400, "port 1-65535 olmalı"); return; }
        s.clusterPort = (uint16_t)p;
    }
    if ((v = argStr("clog")).length()) {
        v.trim(); v.toUpperCase();
        if (!callValid(v.c_str())) { sendErr(400, "cluster girişi geçersiz (3-15 karakter: A-Z 0-9 / -)"); return; }
        strlcpy(s.clusterLogin, v.c_str(), sizeof(s.clusterLogin));
    }
    // Operatör bilgisi: alan gönderildiyse (boş = temizle) doğrula
    if (s_srv->hasArg("opname")) {
        char tmp[OP_NAME_MAX * 2 + 8];
        String raw = s_srv->arg("opname");
        if (raw.length() > OP_NAME_MAX * 2) { sendErr(400, "ad soyad en çok 40 bayt olmalı"); return; }
        opClean(raw.c_str(), tmp, sizeof(tmp));
        if (!opNameValid(tmp)) { sendErr(400, "ad soyad en çok 40 bayt olmalı (Türkçe harf 2 bayt)"); return; }
        strlcpy(s.opName, tmp, sizeof(s.opName));
    }
    if (s_srv->hasArg("opmail")) {
        char tmp[OP_EMAIL_MAX * 2 + 8];
        String raw = s_srv->arg("opmail");
        if (raw.length() > OP_EMAIL_MAX * 2) { sendErr(400, "e-posta en çok 64 bayt olmalı"); return; }
        opClean(raw.c_str(), tmp, sizeof(tmp));
        if (!opEmailValid(tmp)) { sendErr(400, "e-posta geçersiz (içinde @ olmalı, boşluk olmamalı, en çok 64 bayt)"); return; }
        strlcpy(s.opEmail, tmp, sizeof(s.opEmail));
    }
    if ((v = argStr("anOn")).length()) s.autoNavOn = (v == "1" || v == "true" || v == "on");
    if ((v = argStr("anSec")).length()) s.autoNavSec = anClampSec((int)v.toInt());
    if ((v = argStr("bright")).length()) {
        bool num = v.length() <= 3;
        for (size_t i = 0; num && i < v.length(); ++i) num = isdigit((unsigned char)v[i]);
        if (!num) { sendErr(400, "parlaklık 30-100 arası bir sayı olmalı"); return; }
        s.brightPct = dimClampPct((int)v.toInt());
    }
    if ((v = argStr("ssMin")).length()) {
        bool num = v.length() <= 3;
        for (size_t i = 0; num && i < v.length(); ++i) num = isdigit((unsigned char)v[i]);
        if (!num || v.toInt() > SS_MAX_MIN) { sendErr(400, "ekran koruyucu süresi 0-60 dk olmalı"); return; }
        s.ssMin = ssClampMin((int)v.toInt());
    }
    if ((v = argStr("batOn")).length()) {
        if (!parseOnOff(v, &s.batOn)) { sendErr(400, "batOn 0/1, true/false ya da on/off olmalı"); return; }
    }
    if ((v = argStr("ntOn")).length()) {
        if (!parseOnOff(v, &s.ntOn)) { sendErr(400, "ntOn 0/1, true/false ya da on/off olmalı"); return; }
    }
    if ((v = argStr("ntStart")).length()) {
        int m = ssParseHHMM(v.c_str());
        if (m < 0) { sendErr(400, "gece başlangıcı SS:DD olmalı (ör. 23:00)"); return; }
        s.ntStart = (uint16_t)m;
    }
    if ((v = argStr("ntEnd")).length()) {
        int m = ssParseHHMM(v.c_str());
        if (m < 0) { sendErr(400, "gece bitişi SS:DD olmalı (ör. 07:00)"); return; }
        s.ntEnd = (uint16_t)m;
    }
    // ---- harita / uydu / APRS / bildirim ----
    long long n;
    const long long satAll = SAT_COUNT >= 32 ? 0xFFFFFFFFLL : ((1LL << SAT_COUNT) - 1);
    if ((v = argStr("gmMin")).length()) {
        if (!parseUIntRange(v, GM_MIN_MIN, GM_MAX_MIN, &n)) { sendErr(400, "harita yenileme 1-30 dk olmalı"); return; }
        s.gmMin = (uint8_t)n;
    }
    if ((v = argStr("satGrp")).length()) {
        if (!parseUIntRange(v, 0, 15, &n)) { sendErr(400, "satGrp 0-15 (grup bit maskesi) olmalı"); return; }
        s.satGrp = (uint8_t)n;
    }
    if ((v = argStr("satOn")).length()) {
        if (!parseUIntRange(v, 0, satAll, &n)) { sendErr(400, "satOn uydu bit maskesi (katalog sırası) olmalı"); return; }
        s.satOn = (uint32_t)n;
    }
    if ((v = argStr("satRem")).length()) {
        if (!parseUIntRange(v, 0, satAll, &n)) { sendErr(400, "satRem uydu bit maskesi olmalı"); return; }
        s.satRem = (uint32_t)n;
    }
    if ((v = argStr("satEl")).length()) {
        if (!parseUIntRange(v, SP_EL_MIN, SP_EL_MAX, &n)) { sendErr(400, "en düşük tepe açısı 0-60° olmalı"); return; }
        s.satEl = (uint8_t)n;
    }
    if ((v = argStr("satRmin")).length()) {
        if (!parseUIntRange(v, SP_REM_MIN, SP_REM_MAX, &n)) { sendErr(400, "hatırlatma 1-60 dk önce olmalı"); return; }
        s.satRmin = (uint8_t)n;
    }
    if ((v = argStr("aprsOn")).length()) {
        if (!parseOnOff(v, &s.aprsOn)) { sendErr(400, "aprsOn 0/1, true/false ya da on/off olmalı"); return; }
    }
    if ((v = argStr("aprsRad")).length()) {
        if (!parseUIntRange(v, APRS_RAD_MIN, APRS_RAD_MAX, &n)) { sendErr(400, "APRS yarıçapı 5-500 km olmalı"); return; }
        s.aprsRad = (uint16_t)n;
    }
    if ((v = argStr("aprsAl")).length()) {
        if (!parseUIntRange(v, 0, APRS_AL_MAX, &n)) { sendErr(400, "yaklaşma alarmı 0 (kapalı)-100 km olmalı"); return; }
        s.aprsAl = (uint16_t)n;
    }
    if ((v = argStr("aprsCd")).length()) {
        if (!parseUIntRange(v, APRS_CD_MIN, APRS_CD_MAX, &n)) { sendErr(400, "alarm tekrar bekleme 1-240 dk olmalı"); return; }
        s.aprsCd = (uint16_t)n;
    }
    if ((v = argStr("aprsAge")).length()) {
        if (!parseUIntRange(v, APRS_AGE_MIN, APRS_AGE_MAX, &n)) { sendErr(400, "listeden düşme 10-180 dk olmalı"); return; }
        s.aprsAge = (uint8_t)n;
    }
    if ((v = argStr("aprsMov")).length()) {
        if (!parseOnOff(v, &s.aprsMov)) { sendErr(400, "aprsMov 0/1 olmalı"); return; }
    }
    if ((v = argStr("aprsXs")).length()) {
        if (!parseOnOff(v, &s.aprsXs)) { sendErr(400, "aprsXs 0/1 olmalı"); return; }
    }
    if (s_srv->hasArg("aprsWl")) {             // boş = izleme listesi yok (hepsi)
        String raw = s_srv->arg("aprsWl");
        raw.trim(); raw.toUpperCase();
        if (!aprsWatchListValid(raw.c_str())) { sendErr(400, "izleme listesi en çok 63 karakter: A-Z 0-9 - / , boşluk"); return; }
        strlcpy(s.aprsWl, raw.c_str(), sizeof(s.aprsWl));
    }
    if ((v = argStr("nfQOn")).length()) {
        if (!parseOnOff(v, &s.nfQOn)) { sendErr(400, "nfQOn 0/1 olmalı"); return; }
    }
    if ((v = argStr("nfQS")).length()) {
        int m = ssParseHHMM(v.c_str());
        if (m < 0) { sendErr(400, "sessiz başlangıcı SS:DD olmalı (ör. 23:00)"); return; }
        s.nfQS = (uint16_t)m;
    }
    if ((v = argStr("nfQE")).length()) {
        int m = ssParseHHMM(v.c_str());
        if (m < 0) { sendErr(400, "sessiz bitişi SS:DD olmalı (ör. 07:00)"); return; }
        s.nfQE = (uint16_t)m;
    }
    if ((v = argStr("nfBlink")).length()) {
        if (!parseOnOff(v, &s.nfBlink)) { sendErr(400, "nfBlink 0/1 olmalı"); return; }
    }
    if ((v = argStr("catOn")).length()) {
        if (!parseOnOff(v, &s.catOn)) { sendErr(400, "catOn 0/1 olmalı"); return; }
    }
    if ((v = argStr("catBaud")).length()) {
        long long b;
        if (!parseUIntRange(v, 1, 1000000, &b) || !catBaudValid((uint32_t)b)) {
            sendErr(400, "catBaud 4800, 9600, 19200, 38400, 57600 ya da 115200 olmalı");
            return;
        }
        s.catBaud = (uint32_t)b;
    }
    if ((v = argStr("catWarn")).length()) {   // kapatma onayı sayfada (confirm)
        if (!parseOnOff(v, &s.catWarn)) { sendErr(400, "catWarn 0/1 olmalı"); return; }
    }
    if ((v = argStr("clockView")).length()) {   // SAAT sekmesinde saate tıklama (cihazdaki dokunmayla aynı ayar)
        long long cv;
        if (!parseUIntRange(v, 0, 2, &cv)) { sendErr(400, "clockView 0, 1 ya da 2 olmalı"); return; }
        s.clockView = clkViewSanitize((int)cv);
    }
    if ((v = argStr("newpass")).length()) {
        if (v.length() < 4 || v.length() >= sizeof(s.webPass)) { sendErr(400, "yeni şifre 4-32 karakter olmalı"); return; }
        if (!asciiPrintable(v.c_str())) { sendErr(400, "şifre yalnız ASCII olmalı (Türkçe harf olmaz)"); return; }
        strlcpy(s.webPass, v.c_str(), sizeof(s.webPass));
    }
    settingsApply(s);
    Serial.println("[WEB] Ayarlar kaydedildi");
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKBool(w, "ok", true);
    putSettings(w, s);
    jwObjClose(w);
    sendJson(w);
}

// ---------------------------------------------------------------------
//  /api/wifi  GET liste, POST /api/wifi/add, POST /api/wifi/delete
// ---------------------------------------------------------------------
// Kayıtlı liste kopyası PSRAM'de (WL_MAX 10: ~1 KB; web görevi yığını 6 KB, dahili).
// Kopyada şifreler de olduğu için bırakırken sıfırlanır.
static WlList *wlCopyPs() {
    WlList *l = (WlList *)heap_caps_malloc(sizeof(WlList), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (l) wifiStoreGet(*l);
    return l;
}
static void wlFreePs(WlList *l) {
    if (!l) return;
    memset(l, 0, sizeof(*l));
    heap_caps_free(l);
}

static void hWifiGet() {
    WlList *lp = wlCopyPs();
    if (!lp) { sendErr(500, "bellek yetmedi"); return; }
    const WlList &l = *lp;
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKStr(w, "connected", g_wifiState == WS_CONNECTED ? WiFi.SSID().c_str() : "");
    jwKInt(w, "max", WL_MAX);
    jwKey(w, "nets");
    jwArrOpen(w);
    for (int i = 0; i < l.count; i++) {
        jwObjOpen(w);
        jwKStr(w, "ssid", l.e[i].ssid);          // şifre ASLA gönderilmez
        int r = wifiStoreRssiOf(l.e[i].ssid);
        if (r != WL_RSSI_NONE) jwKInt(w, "rssi", r); else { jwKey(w, "rssi"); jwNull(w); }
        jwKBool(w, "open", l.e[i].pass[0] == 0);
        jwObjClose(w);
    }
    jwArrClose(w);
    jwObjClose(w);
    wlFreePs(lp);
    sendJson(w);
}

static void hWifiAdd() {
    if (!checkAuth()) return;
    String ssid = argStr("ssid"), pass = argStr("pass");
    if (!wlValid(ssid.c_str(), pass.c_str())) { sendErr(400, "SSID 1-32 bayt, şifre boş ya da 8-63 karakter olmalı"); return; }
    if (!wifiStoreAdd(ssid.c_str(), pass.c_str())) { sendErr(500, "kaydedilemedi"); return; }
    g_wifiRetryNow = true;           // bağlı değilse hemen dene
    hWifiGet();
}

static void hWifiDelete() {
    if (!checkAuth()) return;
    String ssid = argStr("ssid");
    if (!wifiStoreRemoveSsid(ssid.c_str())) { sendErr(404, "bu adda kayıtlı ağ yok"); return; }
    hWifiGet();
}

// POST /api/wifi/scan  (yetkili). start=1: tarama başlat (Wi-Fi görevinde
// asenkron; bu handler beklemez). Her çağrı son durumu ve listeyi döndürür;
// sayfa "running" bitene kadar ~1 sn'de bir yoklar. Şifre/BSSID gönderilmez.
static void hWifiScan() {
    if (!checkAuth()) return;
    bool startReq = argStr("start") == "1";
    bool started = false;
    if (startReq) {
        if (g_wifiState != WS_CONNECTED) { sendErr(409, "Wi-Fi bağlı değil"); return; }
        started = wifiScanRequest();
    }
    WlScanItem *items = (WlScanItem *)heap_caps_malloc(sizeof(WlScanItem) * WIFI_SCAN_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!items) { sendErr(500, "bellek yetmedi"); return; }
    uint8_t st = WSCAN_IDLE;
    uint32_t age = 0;
    int n = wifiScanGet(items, WIFI_SCAN_MAX, &st, &age);
    WlList *saved = wlCopyPs();
    if (!saved) { heap_caps_free(items); sendErr(500, "bellek yetmedi"); return; }
    static const char *ST_TXT[] = {"idle", "running", "done", "failed"};
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKStr(w, "state", ST_TXT[st & 3]);
    jwKBool(w, "started", started);
    jwKInt(w, "ageSec", (long)(age / 1000));
    jwKey(w, "nets");
    jwArrOpen(w);
    for (int i = 0; st == WSCAN_DONE && i < n; i++) {
        jwObjOpen(w);
        jwKStr(w, "ssid", items[i].ssid);
        jwKInt(w, "rssi", items[i].rssi);
        jwKBool(w, "open", items[i].open);
        jwKBool(w, "saved", wlFind(*saved, items[i].ssid) >= 0);
        jwObjClose(w);
    }
    jwArrClose(w);
    jwObjClose(w);
    wlFreePs(saved);                    // kayıtlı şifrelerin kopyası sıfırlanıp bırakılır
    heap_caps_free(items);
    sendJson(w);
}

static void hPortal() {
    if (!checkAuth()) return;
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKBool(w, "ok", true);
    jwKStr(w, "info", "Portal açılıyor: web paneli portal kapanana kadar durur. AP: " PORTAL_AP_NAME);
    jwObjClose(w);
    sendJson(w);
    g_portalRequested = true;        // yanıt gittikten sonra Wi-Fi görevi web'i durdurur
}

static void hClusterReconnect() {
    if (!checkAuth()) return;
    g_clusterReconnectRequested = true;
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKBool(w, "ok", true);
    jwObjClose(w);
    sendJson(w);
}

// POST /api/screen/wake: ekran koruyucuyu kapat (arka ışığı aç). I2C'ye bu
// görevden dokunulmaz: bayrak LVGL görevinde (ui.cpp scrTick) uygulanır.
// POST /api/clockview  (ŞİFRESİZ, kullanıcı isteği 2026-12-07): yalnız SAAT görünümü
// (clockView 0 iki saat, 1 yalnız UTC, 2 yalnız yerel). Cihazda saate dokunmakla aynı
// ayar. Ekran hemen değişir (RAM + g_settingsVersion); NVS'e yalnız son tıklamadan
// CLKV_SAVE_MS sonra ve değer kayıtlıdan farklıysa yazılır (flash aşınmasın; LAN'dan
// art arda istek gelse de en çok bir yazma). Yazma web görevinde (dahili yığın),
// mevcut settingsSave() yoluyla: webTask -> clkvFlush().
static const uint32_t CLKV_SAVE_MS = 3000;
static DeferSave s_clkv;
static bool      s_clkvInit = false;

static void hClockView() {
    long long v;
    if (!parseUIntRange(argStr("clockView"), 0, 2, &v)) { sendErr(400, "clockView 0, 1 ya da 2 olmalı"); return; }
    Settings s = settingsGet();
    if (!s_clkvInit) { dsInit(s_clkv, s.clockView); s_clkvInit = true; }
    if (s_clkv.cur != s.clockView) dsSaved(s_clkv, s.clockView);   // cihazda dokunuldu (o yol kaydetti)
    if (dsChange(s_clkv, clkViewSanitize((int)v), millis())) {
        s.clockView = s_clkv.cur;
        settingsApply(s, false);                 // yalnız RAM: arayüz hemen değişir
    }
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKBool(w, "ok", true);
    jwKInt(w, "clockView", s_clkv.cur);
    jwObjClose(w);
    sendJson(w);
}

static void clkvFlush() {
    if (!s_clkvInit || !dsDue(s_clkv, millis(), CLKV_SAVE_MS)) return;
    if (settingsGet().clockView != s_clkv.saved) return;   // bu arada başka yol değiştirdi ve kaydetti
    settingsSave();
    Serial.printf("[WEB] Saat gorunumu kaydedildi (%u)\n", (unsigned)s_clkv.saved);
}

static void hScreenWake() {
    if (!checkAuth()) return;
    g_screenWakeRequest = true;
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKBool(w, "ok", true);
    jwObjClose(w);
    sendJson(w);
}

// ---------------------------------------------------------------------
//  GET /api/sat — uydu kataloğu, TLE durumu, 24 sa geçişler, GEO az/el
// ---------------------------------------------------------------------
static void hSat() {
    static SatView *v = nullptr;                    // ~2.5 KB: web yığınında DEĞİL (PSRAM)
    if (!v) v = (SatView *)heap_caps_malloc(sizeof(SatView), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!v || !satCopyView(v)) { sendErr(503, "uydu modülü hazır değil"); return; }
    Settings s = settingsGet();
    time_t now = time(nullptr);
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKInt(w, "now", (long)now);
    jwKInt(w, "tleOk", v->nTleOk);
    jwKInt(w, "tleFetchedAt", (long)v->tleFetchedAt);
    jwKInt(w, "computedAt", (long)v->computedAt);
    jwKBool(w, "computing", v->computing);
    jwKStr(w, "error", v->err);
    jwKInt(w, "satEl", s.satEl);
    jwKInt(w, "satRmin", s.satRmin);
    jwKey(w, "groups");
    jwArrOpen(w);
    for (int g = 0; g < SG_COUNT; g++) jwStr(w, SAT_GROUP_NAMES[g]);
    jwArrClose(w);
    jwKey(w, "cat");
    jwArrOpen(w);
    for (int i = 0; i < SAT_COUNT; i++) {
        const SatInfo &si = SAT_CATALOG[i];
        jwObjOpen(w);
        jwKInt(w, "i", i);
        jwKInt(w, "norad", (long)si.norad);
        jwKStr(w, "name", si.name);
        jwKInt(w, "grp", si.group);
        jwKStr(w, "freq", si.freq);
        jwKBool(w, "unc", si.uncertain);
        jwKBool(w, "on", (s.satOn >> i) & 1);
        jwKBool(w, "rem", (s.satRem >> i) & 1);
        jwKBool(w, "active", spSatEnabled(i, s.satGrp, s.satOn));
        static const char *TS[] = {"yok", "tamam", "yörüngede değil", "hata"};
        jwKStr(w, "tle", TS[v->tleSt[i] & 3]);
        if (v->tleEpoch[i]) jwKNum(w, "tleAgeD", (double)(now - v->tleEpoch[i]) / 86400.0, 1);
        if (si.group == SG_GEO) jwKNum(w, "geoLon", si.geoLon, 1);
        if (v->lookOk[i]) {
            jwKNum(w, "az", v->az[i], 0);
            jwKNum(w, "el", v->el[i], 0);
            jwKBool(w, "approx", v->geoApprox[i]);
        }
        jwObjClose(w);
    }
    jwArrClose(w);
    jwKey(w, "passes");
    jwArrOpen(w);
    for (int k = 0; k < v->nPass; k++) {
        const SatPassRow &r = v->pass[k];
        if (r.p.los < (int64_t)now || !spSatEnabled(r.idx, s.satGrp, s.satOn)) continue;
        jwObjOpen(w);
        jwKInt(w, "i", r.idx);
        jwKStr(w, "name", SAT_CATALOG[r.idx].name);
        jwKInt(w, "aos", (long)r.p.aos);
        jwKInt(w, "los", (long)r.p.los);
        jwKInt(w, "tmax", (long)r.p.tmax);
        jwKNum(w, "maxEl", r.p.maxEl, 0);
        jwKStr(w, "dAos", spCompass8(r.p.azAos));
        jwKStr(w, "dMax", spCompass8(r.p.azMax));
        jwKStr(w, "dLos", spCompass8(r.p.azLos));
        jwKNum(w, "azAos", r.p.azAos, 0);
        jwKNum(w, "azLos", r.p.azLos, 0);
        jwKBool(w, "live", r.p.inProgress || r.p.aos <= (int64_t)now);
        jwObjClose(w);
    }
    jwArrClose(w);
    jwObjClose(w);
    sendJson(w);
}

// GET /api/aprs — APRS-IS durumu + yakındaki istasyonlar (mesafeye göre)
static void hAprs() {
    static AprsView *v = nullptr;                   // ~7.5 KB: PSRAM
    if (!v) v = (AprsView *)heap_caps_malloc(sizeof(AprsView), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!v || !aprsCopyView(v)) { sendErr(503, "APRS modülü hazır değil"); return; }
    Settings s = settingsGet();
    int64_t now = (int64_t)time(nullptr);
    static uint8_t idx[APRS_MAX_ST];
    int n = aprsSorted(v->tab, idx, APRS_MAX_ST, true);
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKBool(w, "on", s.aprsOn);
    jwKInt(w, "state", v->state);
    jwKStr(w, "stateText", AIS_STATE_TXT[v->state < 6 ? v->state : 5]);
    jwKStr(w, "server", v->server);
    jwKStr(w, "error", v->err);
    jwKInt(w, "lines", (long)v->lines);
    jwKInt(w, "parsed", (long)v->parsed);
    jwKInt(w, "rad", s.aprsRad);
    jwKInt(w, "al", s.aprsAl);
    jwKInt(w, "maxAge", (long)s.aprsAge * 60);
    {
        double mlat = 0, mlon = 0;
        bool ok = stationLatLon(s, mlat, mlon);
        jwKBool(w, "posOk", ok);
        jwKNum(w, "myLat", mlat, 4);
        jwKNum(w, "myLon", mlon, 4);
        jwKStr(w, "loc", s.locator);
    }
    jwKInt(w, "count", n);
    jwKey(w, "st");
    jwArrOpen(w);
    for (int k = 0; k < n; k++) {
        const AprsStation &a = v->tab.st[idx[k]];
        jwObjOpen(w);
        jwKStr(w, "call", a.call);
        jwKStr(w, "sym", aprsSymbolName(a.symTable, a.symCode));
        jwKNum(w, "km", a.km, 1);
        jwKNum(w, "brg", a.brg, 0);
        jwKStr(w, "dir", spCompass8(a.brg));
        jwKInt(w, "spd", a.speedKmh);
        jwKInt(w, "crs", a.course);
        jwKInt(w, "age", (long)(now - a.lastHeard));
        jwKBool(w, "mov", a.moving);
        jwKBool(w, "in", a.inside);
        jwKNum(w, "lat", a.lat, 4);
        jwKNum(w, "lon", a.lon, 4);
        jwKStr(w, "cmt", a.comment);
        jwObjClose(w);
    }
    jwArrClose(w);
    jwObjClose(w);
    sendJson(w);
}

// GET /api/notify — son bildirimler (en yeni üstte)
static void hNotify() {
    static NfItem *it = nullptr;                    // 20 x ~112 B: PSRAM
    if (!it) it = (NfItem *)heap_caps_malloc(NF_MAX * sizeof(NfItem), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!it) { sendErr(503, "bellek yok"); return; }
    int n = notifyCopy(it, NF_MAX);
    Settings s = settingsGet();
    JsonW w;
    jwInit(w, s_json, JSON_CAP);
    jwObjOpen(w);
    jwKBool(w, "quietOn", s.nfQOn);
    jwKey(w, "items");
    jwArrOpen(w);
    static const char *KN[] = {"sistem", "uydu", "aprs"};
    for (int i = 0; i < n; i++) {
        jwObjOpen(w);
        jwKInt(w, "id", (long)it[i].id);
        jwKInt(w, "t", (long)it[i].t);
        jwKStr(w, "kind", KN[it[i].kind < 3 ? it[i].kind : 0]);
        jwKBool(w, "quiet", it[i].quiet);
        jwKStr(w, "text", it[i].text);
        jwObjClose(w);
    }
    jwArrClose(w);
    jwObjClose(w);
    sendJson(w);
}

static void hRoot() {
    if (notModified(s_etagPage)) return;
    const size_t n = strlen_P(WEB_PAGE_HTML);
    s_srv->setContentLength(n);
    s_srv->send(200, "text/html; charset=utf-8", "");
    sendPaced(WEB_PAGE_HTML, n);
}

static void hNotFound() { sendErr(404, "bulunamadı"); }

// ---------------------------------------------------------------------
static void setupRoutes() {
    s_srv->on("/", HTTP_GET, hRoot);
    s_srv->on("/api/state", HTTP_GET, hState);
    s_srv->on("/api/solar", HTTP_GET, hSolar);
    s_srv->on("/api/landmask", HTTP_GET, hLandmask);
    s_srv->on("/api/coast", HTTP_GET, hCoast);
    s_srv->on("/api/weather", HTTP_GET, hWeather);
    s_srv->on("/api/spots", HTTP_GET, hSpots);
    s_srv->on("/api/bandplan", HTTP_GET, hBandplan);
    s_srv->on("/api/settings", HTTP_GET, hSettingsGet);
    s_srv->on("/api/settings", HTTP_POST, hSettingsPost);
    s_srv->on("/api/wifi", HTTP_GET, hWifiGet);
    s_srv->on("/api/wifi/add", HTTP_POST, hWifiAdd);
    s_srv->on("/api/wifi/delete", HTTP_POST, hWifiDelete);
    s_srv->on("/api/wifi/scan", HTTP_POST, hWifiScan);
    s_srv->on("/api/portal", HTTP_POST, hPortal);
    s_srv->on("/api/cluster/reconnect", HTTP_POST, hClusterReconnect);
    s_srv->on("/api/screen/wake", HTTP_POST, hScreenWake);
    s_srv->on("/api/clockview", HTTP_POST, hClockView);   // şifresiz (yalnız saat görünümü)
    s_srv->on("/api/sat", HTTP_GET, hSat);
    s_srv->on("/api/notify", HTTP_GET, hNotify);
    s_srv->on("/api/aprs", HTTP_GET, hAprs);
    s_srv->onNotFound(hNotFound);
    static const char *hdrs[] = {"Authorization", "If-None-Match"};
    s_srv->collectHeaders(hdrs, 2);
}

static void webTask(void *) {
    bool running = false;
    for (;;) {
        // Portal istedi (ya da açık): sunucuyu kapat, onayla, bekle
        if (g_webStopRequest || g_wifiState == WS_PORTAL) {
            if (running) {
                s_srv->stop();
                running = false;
                Serial.println("[WEB] Durduruldu (kurulum portali port 80'i kullanacak)");
            }
            g_webStopped = true;
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }
        if (!running) {
            if (g_wifiState != WS_CONNECTED) {
                g_webStopped = true;
                vTaskDelay(pdMS_TO_TICKS(500));
                continue;
            }
            s_srv->begin();
            running = true;
            g_webStopped = false;
            if (!s_mdnsUp) {
                s_mdnsUp = MDNS.begin(WEB_HOSTNAME);
                if (s_mdnsUp) MDNS.addService("http", "tcp", 80);
            }
            char ip[16];
            getIpStr(ip, sizeof(ip));
            Serial.printf("[WEB] Web paneli: http://%s/  http://%s.local/%s\n", ip, WEB_HOSTNAME, s_mdnsUp ? "" : " (mDNS baslatilamadi)");
        }
        s_srv->handleClient();
        clkvFlush();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

void webStart() {
    s_json = (char *)heap_caps_malloc(JSON_CAP, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_json) { Serial.println("[WEB] JSON tamponu ayrilamadi, web paneli kapali"); return; }
    makeEtag(s_etagPage, WEB_PAGE_HTML, strlen_P(WEB_PAGE_HTML));
    makeEtag(s_etagMask, gmMaskRowOfs, sizeof(gmMaskRowOfs), gmMaskRle, gmMaskRowOfs[GM_H]);
    makeEtag(s_etagCoast, amCoast.lineOfs, ((size_t)amCoast.nLines + 1) * 4, amCoast.stream, amCoast.streamLen);
    s_srv = new WebServer(80);
    setupRoutes();
    // Çekirdek 0, düşük öncelik: Wi-Fi/cluster'ı ve LVGL'i (çekirdek 1) bekletmez
    xTaskCreatePinnedToCore(webTask, "web", 6144, nullptr, 1, nullptr, 0);
}
