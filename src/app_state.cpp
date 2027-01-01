// app_state.cpp — paylaşılan verinin tanımı ve NVS (Preferences) kaydı
#include "app_state.h"
#include "hamcalc.h"
#include "qth.h"
#include <Preferences.h>
#include <esp_heap_caps.h>
#include "config.h"
#include "autonav.h"
#include "dispset.h"
#include "graymap.h"
#include "satpass.h"
#include "aprs.h"
#include "cat480.h"
#include "contest.h"

SemaphoreHandle_t g_dataMutex = nullptr;
SemaphoreHandle_t g_lvglMutex = nullptr;

Settings  g_settings;
SolarData g_solar;
volatile uint32_t g_uiBusyMs = 0;
volatile uint32_t g_solarVersion = 0;
volatile uint32_t g_settingsVersion = 0;
volatile uint32_t g_spotVersion = 0;
WxState           g_wx;
volatile uint32_t g_wxVersion = 0;

volatile WifiState    g_wifiState = WS_CONNECTING;
volatile ClusterState g_clusterState = CL_IDLE;
volatile bool         g_timeSynced = false;
volatile bool         g_portalRequested = false;
volatile bool         g_clusterReconnectRequested = false;
volatile bool         g_wifiRetryNow = false;
volatile bool         g_webStopRequest = false;
volatile bool         g_webStopped = true;          // web görevi başlayınca false olur
volatile bool         g_screenWakeRequest = false;
volatile bool         g_screenOff = false;
volatile uint32_t     g_notifyVersion = 0;
static NfRing        *s_nf = nullptr;              // PSRAM (~2.3 KB)
static char           s_ipStr[16] = "-";   // g_dataMutex altında

// Spot halkası: 60 x 80 B, PSRAM'de (dahili RAM'i TLS/Wi-Fi'ye bırak)
static Spot *s_ring = nullptr;
static int   s_ringHead = 0;     // bir sonraki yazılacak indeks
static int   s_ringCount = 0;

static const char *NVS_NS = "pano";
static volatile int s_aprsPass = -1;   // madde 32: -1 = passcode yok

void appStateInit() {
    g_dataMutex = xSemaphoreCreateMutex();
    g_lvglMutex = xSemaphoreCreateRecursiveMutex();
    s_ring = (Spot *)heap_caps_calloc(SPOT_RING, sizeof(Spot), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_ring) s_ring = (Spot *)calloc(SPOT_RING, sizeof(Spot));
    s_nf = (NfRing *)heap_caps_calloc(1, sizeof(NfRing), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (s_nf) nfInit(*s_nf);
    memset(&g_solar, 0, sizeof(g_solar));
    strlcpy(g_solar.lastError, "Bekleniyor...", sizeof(g_solar.lastError));
    memset(&g_wx, 0, sizeof(g_wx));
    strlcpy(g_wx.lastError, "Bekleniyor...", sizeof(g_wx.lastError));
}

void settingsLoad() {
    Preferences p;
    p.begin(NVS_NS, true);   // salt okunur
    Settings s;
    memset(&s, 0, sizeof(s));
    strlcpy(s.callsign,    p.getString("call",  STATION_CALLSIGN).c_str(), sizeof(s.callsign));
    strlcpy(s.locator,     p.getString("loc",   STATION_LOCATOR).c_str(),  sizeof(s.locator));
    strlcpy(s.homeLoc, s.locator, sizeof(s.homeLoc));       // "loc" = ev (eski sürümlerle aynı anahtar)
    {
        String f = p.getString("floc", "");                 // saha lokatörü; boş = evde
        if (f.length() && locValid(f.c_str())) qthSetActive(s.locator, s.homeLoc, f.c_str());
    }
    strlcpy(s.clusterHost, p.getString("chost", CLUSTER_HOST).c_str(),     sizeof(s.clusterHost));
    s.clusterPort = p.getUShort("cport", CLUSTER_PORT);
    strlcpy(s.clusterLogin, p.getString("clog", CLUSTER_LOGIN).c_str(),    sizeof(s.clusterLogin));
    s.autoNavOn  = p.getBool("anOn", false);                 // varsayılan KAPALI
    s.autoNavSec = anClampSec(p.getUShort("anSec", AN_DEFAULT_SEC));
    // Web şifresi (madde 42): NVS'te KAYIT YOKSA config.h WEB_PASS; kullanıcı
    // açıkça boş kaydettiyse kayıt vardır ve boş geçerlidir (= şifre sorulmaz).
    if (p.isKey("wpass")) strlcpy(s.webPass, p.getString("wpass", "").c_str(), sizeof(s.webPass));
    else                  strlcpy(s.webPass, WEB_PASS, sizeof(s.webPass));
    // Operatör bilgisi: NVS'te yoksa config.h varsayılanı; bozuk/uzun değer temizlenir
    opClean(p.getString("opname", OPERATOR_NAME).c_str(), s.opName, sizeof(s.opName));
    opClean(p.getString("opmail", OPERATOR_EMAIL).c_str(), s.opEmail, sizeof(s.opEmail));
    if (!opEmailValid(s.opEmail)) s.opEmail[0] = 0;
    s.brightPct = dimClampPct(p.getUChar("bright", DIM_DEFAULT_PCT));
    s.clockView = clkViewSanitize(p.getUChar("clkview", CLK_BOTH));
    s.ssMin   = ssClampMin(p.getUChar("ssMin", 0));                // varsayılan KAPALI
    s.ntOn    = p.getBool("ntOn", false);                          // varsayılan KAPALI
    s.ntStart = ssClampMinOfDay(p.getUShort("ntS", SS_DEF_NIGHT_START));
    s.ntEnd   = ssClampMinOfDay(p.getUShort("ntE", SS_DEF_NIGHT_END));
    s.batOn   = p.getBool("batOn", false);                         // varsayılan KAPALI
    // 2026-12-06: harita / uydu / APRS / bildirim (anahtarlar <= 15 karakter)
    s.gmMin   = gmClampMin(p.getUChar("gmMin", GM_DEFAULT_MIN));
    s.satGrp  = p.getUChar("satGrp", 0x0F) & 0x0F;
    if (p.isKey("satOn"))   // katalog sonradan büyüdüyse yeni uydular varsayılanıyla gelsin
        s.satOn = spMigrateOnMask(p.getULong("satOn", 0), p.getUChar("satCnt", SP_LEGACY_COUNT));
    else
        s.satOn = spDefaultOnMask();
    s.satRem  = p.getULong("satRem", spDefaultRemMask());
    s.satEl   = spClampEl(p.getUChar("satEl", SP_EL_DEFAULT));
    s.satRmin = spClampRemMin(p.getUChar("satRmin", SP_REM_DEFAULT));
    s.aprsOn  = p.getBool("aprsOn", false);                        // varsayılan KAPALI
    s.aprsRad = aprsClampRad(p.getUShort("aprsRad", APRS_RAD_DEF));
    s.aprsAl  = aprsClampAl(p.getUShort("aprsAl", APRS_AL_DEF));
    s.aprsCd  = aprsClampCd(p.getUShort("aprsCd", APRS_CD_DEF));
    s.aprsAge = aprsClampAge(p.getUChar("aprsAge", APRS_AGE_DEF));
    s.aprsMov = p.getBool("aprsMov", false);
    s.aprsXs  = p.getBool("aprsXs", true);
    strlcpy(s.aprsWl, p.getString("aprsWl", "").c_str(), sizeof(s.aprsWl));
    if (!aprsWatchListValid(s.aprsWl)) s.aprsWl[0] = 0;
    s.nfQOn   = p.getBool("nfQOn", true);
    s.nfQS    = ssClampMinOfDay(p.getUShort("nfQS", SS_DEF_NIGHT_START));
    s.nfQE    = ssClampMinOfDay(p.getUShort("nfQE", SS_DEF_NIGHT_END));
    s.nfBlink = p.getBool("nfBlink", true);
    s.catOn   = p.getBool("catOn", false);                         // varsayılan KAPALI
    s.catBaud = catBaudClamp(p.getULong("catBaud", CAT_BAUD_DEFAULT));
    s.catWarn = p.getBool("catWarn", true);                        // varsayılan AÇIK
    s.ctDays  = p.getUChar("ctDays", CT_DAYS_DEF);
    if (ctDaysIdx(s.ctDays) < 0) s.ctDays = CT_DAYS_DEF;
    s.ctView  = p.getUChar("ctView", 0) ? 1 : 0;
    s.ctRem   = p.getUShort("ctRem", CT_REM_DEF);
    if (ctRemIdx(s.ctRem) < 0) s.ctRem = CT_REM_DEF;
    // Madde 32: APRS-IS passcode (Settings dışında; geçersiz kayıt yok sayılır)
    int pc = p.getInt("aprsPc", -1);
    s_aprsPass = (pc >= 0 && pc <= 32767) ? pc : -1;
    p.end();

    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    g_settings = s;
    xSemaphoreGive(g_dataMutex);
}

void settingsSave() {
    Settings s = settingsGet();
    Preferences p;
    p.begin(NVS_NS, false);
    p.putString("call",  s.callsign);
    p.putString("loc",   s.homeLoc);
    p.putString("floc",  qthFieldToSave(s.locator, s.homeLoc));
    p.putString("chost", s.clusterHost);
    p.putUShort("cport", s.clusterPort);
    p.putString("clog",  s.clusterLogin);
    p.putBool("anOn",    s.autoNavOn);
    p.putUShort("anSec", s.autoNavSec);
    p.putString("wpass", s.webPass);
    p.putString("opname", s.opName);
    p.putString("opmail", s.opEmail);
    p.putUChar("bright", s.brightPct);
    p.putUChar("clkview", s.clockView);
    p.putUChar("ssMin", s.ssMin);
    p.putBool("ntOn", s.ntOn);
    p.putUShort("ntS", s.ntStart);
    p.putUShort("ntE", s.ntEnd);
    p.putBool("batOn", s.batOn);
    p.putUChar("gmMin", s.gmMin);
    p.putUChar("satGrp", s.satGrp);
    p.putULong("satOn", s.satOn);
    p.putUChar("satCnt", (uint8_t)SAT_COUNT);
    p.putULong("satRem", s.satRem);
    p.putUChar("satEl", s.satEl);
    p.putUChar("satRmin", s.satRmin);
    p.putBool("aprsOn", s.aprsOn);
    p.putUShort("aprsRad", s.aprsRad);
    p.putUShort("aprsAl", s.aprsAl);
    p.putUShort("aprsCd", s.aprsCd);
    p.putUChar("aprsAge", s.aprsAge);
    p.putBool("aprsMov", s.aprsMov);
    p.putBool("aprsXs", s.aprsXs);
    p.putString("aprsWl", s.aprsWl);
    p.putBool("nfQOn", s.nfQOn);
    p.putUShort("nfQS", s.nfQS);
    p.putUShort("nfQE", s.nfQE);
    p.putBool("nfBlink", s.nfBlink);
    p.putBool("catOn", s.catOn);
    p.putULong("catBaud", s.catBaud);
    p.putBool("catWarn", s.catWarn);
    p.putUChar("ctDays", s.ctDays);
    p.putUChar("ctView", s.ctView);
    p.putUShort("ctRem", s.ctRem);
    p.end();
}

Settings settingsGet() {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    Settings s = g_settings;
    xSemaphoreGive(g_dataMutex);
    return s;
}

void settingsApply(const Settings &ns, bool save) {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    Settings old = g_settings;
    g_settings = ns;
    xSemaphoreGive(g_dataMutex);
    if (save) settingsSave();
    g_settingsVersion = g_settingsVersion + 1;
    if (strcmp(old.clusterHost, ns.clusterHost) || old.clusterPort != ns.clusterPort ||
        strcmp(old.clusterLogin, ns.clusterLogin)) {
        g_clusterReconnectRequested = true;
        Serial.println("[SET] Cluster ayari degisti, yeniden baglaniliyor");
    }
}

// Madde 33: yalnız clockView alanı kilit altında değişir; arada başka
// yoldan (cihaz/web formu) yapılmış kayıt ezilmez. NVS'e settingsSave() o anki
// TAM g_settings'i yazar (eski bir kopyayı değil).
void settingsSetClockView(uint8_t v, bool save) {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    g_settings.clockView = v;
    xSemaphoreGive(g_dataMutex);
    if (save) settingsSave();
    g_settingsVersion = g_settingsVersion + 1;
}

// Madde 48: yalnız etkin lokatör kilit altında değişir; aynıysa NVS'e yazılmaz.
void settingsSetActiveLoc(const char *loc) {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    char old[sizeof(g_settings.locator)];
    strlcpy(old, g_settings.locator, sizeof(old));
    qthSetActive(g_settings.locator, g_settings.homeLoc, loc);
    bool changed = strcmp(old, g_settings.locator) != 0;
    xSemaphoreGive(g_dataMutex);
    if (!changed) return;
    settingsSave();
    g_settingsVersion = g_settingsVersion + 1;
    Serial.println("[SET] Etkin lokator degisti");
}

// ---- APRS-IS passcode (madde 32) ----
int aprsPassGet() { return s_aprsPass; }

void aprsPassSet(int v) {
    if (v < -1 || v > 32767) return;
    Preferences p;
    p.begin(NVS_NS, false);
    if (v < 0) p.remove("aprsPc");
    else p.putInt("aprsPc", v);
    p.end();
    s_aprsPass = v;              // APRS görevi bağlantı anahtarında görür, yeniden bağlanır
    g_settingsVersion = g_settingsVersion + 1;
}

// ---- APRS harita görünümü (madde 34) ----
bool amViewLoadNvs(float out[4]) {
    Preferences p;
    p.begin(NVS_NS, true);
    size_t n = p.isKey("amView") ? p.getBytes("amView", out, sizeof(float) * 4) : 0;
    p.end();
    return n == sizeof(float) * 4;
}

void amViewSaveNvs(const float v[4]) {
    Preferences p;
    p.begin(NVS_NS, false);
    p.putBytes("amView", v, sizeof(float) * 4);
    p.end();
}

// Madde 47: harita tam genişlik mi (1) panelli mi (0)
bool amWideLoadNvs() {
    Preferences p;
    p.begin(NVS_NS, true);
    bool w = p.getBool("amWide", false);
    p.end();
    return w;
}

void amWideSaveNvs(bool wide) {
    Preferences p;
    p.begin(NVS_NS, false);
    p.putBool("amWide", wide);
    p.end();
}

void setIpStr(const char *ip) {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    strlcpy(s_ipStr, ip ? ip : "-", sizeof(s_ipStr));
    xSemaphoreGive(g_dataMutex);
}

void getIpStr(char *out, size_t n) {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    strlcpy(out, s_ipStr, n);
    xSemaphoreGive(g_dataMutex);
}

void spotRingPush(const Spot &s) {
    if (!s_ring) return;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    s_ring[s_ringHead] = s;
    s_ringHead = (s_ringHead + 1) % SPOT_RING;
    if (s_ringCount < SPOT_RING) s_ringCount++;
    g_spotVersion = g_spotVersion + 1;
    xSemaphoreGive(g_dataMutex);
}

int spotRingCopy(Spot *out, int max) {
    if (!s_ring || !out || max <= 0) return 0;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    int n = s_ringCount < max ? s_ringCount : max;
    for (int i = 0; i < n; i++) out[i] = s_ring[(s_ringHead - 1 - i + SPOT_RING) % SPOT_RING];
    xSemaphoreGive(g_dataMutex);
    return n;
}

// ---------------------------------------------------------------------
//  Ortak bildirimler (lib/notify). Her görevden çağrılabilir; yalnız RAM.
// ---------------------------------------------------------------------
void notifyPost(uint8_t kind, const char *text) {
    if (!s_nf) return;
    Settings s = settingsGet();
    time_t now = time(nullptr);
    int lm = -1;
    if (g_timeSynced) {
        struct tm l;
        localtime_r(&now, &l);
        lm = l.tm_hour * 60 + l.tm_min;
    }
    bool quiet = nfQuietNow(s.nfQOn, s.nfQS, s.nfQE, lm);
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    nfPush(*s_nf, (int64_t)now, kind, quiet, text);
    g_notifyVersion = g_notifyVersion + 1;
    xSemaphoreGive(g_dataMutex);
    Serial.printf("[BILDIRIM]%s %s\n", quiet ? " (sessiz)" : "", text);
}

int notifyCopy(NfItem *out, int max) {
    if (!s_nf) return 0;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    int n = nfCopy(*s_nf, out, max);
    xSemaphoreGive(g_dataMutex);
    return n;
}

bool notifyNextLoud(uint32_t afterId, NfItem *out) {
    if (!s_nf) return false;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    bool r = nfNextLoud(*s_nf, afterId, out);
    xSemaphoreGive(g_dataMutex);
    return r;
}
