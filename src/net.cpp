// =====================================================================
//  net.cpp — Ağ görevleri. Burada HİÇBİR LVGL fonksiyonu çağrılmaz;
//  sonuçlar app_state.h'deki yapılara / kuyruğa yazılır.
// =====================================================================
#include "net.h"
#include "app_state.h"
#include "qth.h"
#include "config.h"
#include "pano_parse.h"
#include "wifi_store.h"

#include <WiFi.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WiFiManager.h>
#include <time.h>
#include <esp_wifi.h>
#include <esp_heap_caps.h>
#include <mbedtls/platform.h>
#include "hamcalc.h"
#include "trkb.h"
#include "station.h"
#include "wxparse.h"
#include "satpass.h"
#include "sat.h"
#include "ota.h"
#include "aprs_is.h"
#include "contest_cal.h"
#include "netguard.h"

#ifndef WEATHER_URL
#define WEATHER_URL "https://api.open-meteo.com/v1/forecast"
#endif
#ifndef WEATHER_REFRESH_MIN
#define WEATHER_REFRESH_MIN 15
#endif
#ifndef TLS_BUFFERS_IN_PSRAM
#define TLS_BUFFERS_IN_PSRAM 1
#endif
// Çekim görevinin (hamqsl + Open-Meteo) 12 KB yığını PSRAM'de. Bu görev flash'a
// YAZMAZ (NVS yok), bu yüzden PSRAM yığını güvenli (CONFIG_SPIRAM_ALLOW_STACK_EXTERNAL_MEMORY=y).
// Sorun görülürse 0 yapın: yığın dahili RAM'e döner.
#define FETCH_STACK_IN_PSRAM 1

static const char *TAG_PLACEHOLDER_SSID = "WIFI_ADINIZ";

// ---------------------------------------------------------------------
//  Yardımcılar
// ---------------------------------------------------------------------
static bool wifiUp() { return WiFi.status() == WL_CONNECTED; }

static void waitForWifi() {
    while (!wifiUp() || g_wifiState != WS_CONNECTED) vTaskDelay(pdMS_TO_TICKS(1000));
}

static volatile bool s_scanReq = false;      // "Ağları tara" isteği (web ya da ekran; bkz. scanService)
static void scanServe(int n);                // biten taramayı isteğe yanıt olarak yayımlar
static void scanFail(const char *why);

static bool waitConnected(uint32_t timeoutMs) {
    uint32_t t0 = millis();
    while (millis() - t0 < timeoutMs) {
        if (wifiUp()) return true;
        if (s_scanReq) return false;         // kullanıcı tarama istedi: bağlanırken tarama yapılamaz, denemeyi bırak
        vTaskDelay(pdMS_TO_TICKS(250));
    }
    return false;
}

static void onConnected() {
    setIpStr(WiFi.localIP().toString().c_str());
    g_wifiState = WS_CONNECTED;
    // NTP + saat dilimi. Senkron arka planda (SNTP) sürer.
    configTzTime(LOCAL_TZ, NTP_SERVER1, NTP_SERVER2);
    Serial.printf("[WiFi] Baglandi, IP %s\n", WiFi.localIP().toString().c_str());
}

// ---------------------------------------------------------------------
//  WiFiManager kurulum portalı (bloklayıcı; ama ayrı görevde çalıştığı
//  için arayüzü dondurmaz)
// ---------------------------------------------------------------------
// Web paneli de port 80'de: portal açılmadan önce durdurulur (web.cpp)
static void stopWebForPortal() {
    g_webStopRequest = true;
    for (int i = 0; i < 50 && !g_webStopped; i++) vTaskDelay(pdMS_TO_TICKS(100));   // en çok 5 sn
    if (!g_webStopped) Serial.println("[WiFi] UYARI: web paneli durdurulamadi, portal yine de aciliyor");
}

static void runPortal() {
    stopWebForPortal();
    g_wifiState = WS_PORTAL;
    // Web durdurulurken (en çok 5 sn) gelen tarama isteği portal kapanana kadar askıda kalmasın
    if (s_scanReq) { s_scanReq = false; scanFail("portal acildi"); }
    setIpStr("192.168.4.1");

    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    Settings s = g_settings;
    xSemaphoreGive(g_dataMutex);
    char portStr[8];
    snprintf(portStr, sizeof(portStr), "%u", s.clusterPort);

    WiFiManager wm;
    WiFiManagerParameter pCall ("call",  "Çağrı işareti",       s.callsign,     sizeof(s.callsign) - 1);
    WiFiManagerParameter pLoc  ("loc",   "Ev lokatörü",  s.homeLoc,      sizeof(s.homeLoc) - 1);
    WiFiManagerParameter pHost ("chost", "DX cluster sunucusu", s.clusterHost,  sizeof(s.clusterHost) - 1);
    WiFiManagerParameter pPort ("cport", "DX cluster portu",    portStr,        6);
    WiFiManagerParameter pLogin("clog",  "Cluster girişi (çağrı)", s.clusterLogin, sizeof(s.clusterLogin) - 1);
    wm.addParameter(&pCall);
    wm.addParameter(&pLoc);
    wm.addParameter(&pHost);
    wm.addParameter(&pPort);
    wm.addParameter(&pLogin);
    wm.setConfigPortalTimeout(PORTAL_TIMEOUT_S);
    wm.setBreakAfterConfig(true);   // Wi-Fi bağlanamasa da parametreleri kaydet
    // Yalnız kullanıcı portalda "Kaydet"e bastıysa ağı listeye ekle (zaman aşımında
    // getWiFiSSID() o anki STA ayarını döndürür; eskiden yanlışlıkla eklenirdi)
    static volatile bool s_portalSaved;
    s_portalSaved = false;
    wm.setSaveConfigCallback([]() { s_portalSaved = true; });

    Serial.printf("[WiFi] Kurulum portali: AP '%s'\n", PORTAL_AP_NAME);
    bool ok = wm.startConfigPortal(PORTAL_AP_NAME, PORTAL_AP_PASS);

    WiFi.persistent(false);   // WiFiManager kalıcılığı geri açar; listeyi biz tutuyoruz

    // Parametreleri her durumda oku (kullanıcı kaydettiyse değerler değişmiştir)
    // Geçersiz değer (ör. Türkçe harfli çağrı, boşluklu sunucu) yok sayılır, eskisi kalır
    Settings ns = settingsGet();
    char up[16];
    strlcpy(up, pCall.getValue(), sizeof(up));
    for (char *c = up; *c; ++c) *c = toupper((unsigned char)*c);
    if (callValid(up))             strlcpy(ns.callsign,    up,                sizeof(ns.callsign));
    if (locValid(pLoc.getValue())) {
        char hl[QTH_LEN];
        strlcpy(hl, pLoc.getValue(), sizeof(hl));
        for (char *c = hl; *c; ++c) *c = toupper((unsigned char)*c);
        qthSetHome(ns.locator, ns.homeLoc, hl);
    }
    if (hostValid(pHost.getValue())) strlcpy(ns.clusterHost, pHost.getValue(), sizeof(ns.clusterHost));
    int port = atoi(pPort.getValue());
    if (port > 0 && port < 65536)  ns.clusterPort = (uint16_t)port;
    strlcpy(up, pLogin.getValue(), sizeof(up));
    for (char *c = up; *c; ++c) *c = toupper((unsigned char)*c);
    if (callValid(up))             strlcpy(ns.clusterLogin, up,               sizeof(ns.clusterLogin));
    settingsApply(ns);
    g_clusterReconnectRequested = true;

    // Portalda girilen ağ (bağlanılamasa da) kayıtlı listeye eklenir
    if (s_portalSaved) {
        String pSsid = wm.getWiFiSSID(true), pPass = wm.getWiFiPass(true);
        if (pSsid.length()) wifiStoreAdd(pSsid.c_str(), pPass.c_str());
    } else {
        Serial.println("[WiFi] Portal kaydedilmeden kapandi, ag listesi degismedi");
    }

    if (ok && wifiUp()) {
        onConnected();
    } else {
        g_wifiState = WS_FAILED;
        setIpStr("-");   // portal kapandı: 192.168.4.1 artık geçersiz
    }
    g_webStopRequest = false;   // web paneli yeniden başlayabilir
}

// ---------------------------------------------------------------------
//  Wi-Fi görevi — çoklu ağ: tara, kayıtlılardan en güçlüsüne bağlan
// ---------------------------------------------------------------------
static bool haveConfigNet() {
    return strlen(WIFI_SSID) && strcmp(WIFI_SSID, TAG_PLACEHOLDER_SSID) != 0;
}

static bool haveAnyNet() {
    return wifiStoreCount() > 0 || haveConfigNet();   // liste kopyalanmaz (1 KB yığın)
}

// Bir tur: tara, aday sırasını çıkar (lib/wifilist wlPlan), sırayla dene.
#define SCAN_MAX 24
static bool connectRound(uint32_t attempt) {
    static char    names[SCAN_MAX][WL_SSID_MAX + 1];   // görev yığınında değil
    static WlScan  scan[SCAN_MAX];
    // WL_MAX 10 olunca liste kopyası ~1 KB, aday dizisi ~1,1 KB: ikisi de PSRAM'de, bir kez
    // ayrılır (yalnız Wi-Fi görevi kullanır). Ayrılamazsa dahili yığına düşülmez, tur atlanır.
    static WlList *lp = nullptr;
    static WlCand *cand = nullptr;
    if (!lp)   lp   = (WlList *)heap_caps_malloc(sizeof(WlList), MALLOC_CAP_SPIRAM);
    if (!cand) cand = (WlCand *)heap_caps_malloc(sizeof(WlCand) * (WL_MAX + 1), MALLOC_CAP_SPIRAM);
    if (!lp || !cand) { Serial.println("[WiFi] PSRAM ayrilamadi, tur atlandi"); vTaskDelay(pdMS_TO_TICKS(1000)); return false; }
    WlList &l = *lp;
    wifiStoreGet(l);

    WiFi.disconnect(false);
    vTaskDelay(pdMS_TO_TICKS(200));
    int n = WiFi.scanNetworks(false, false);          // bloklayıcı, ~2-4 sn
    size_t ns = 0;
    for (int i = 0; i < n && ns < SCAN_MAX; i++) {
        strlcpy(names[ns], WiFi.SSID(i).c_str(), sizeof(names[ns]));
        scan[ns].ssid = names[ns];
        scan[ns].rssi = WiFi.RSSI(i);
        ns++;
    }
    if (s_scanReq) scanServe(n);                      // ekrandan istenen tarama da bu sonuçla yanıtlanır
    WiFi.scanDelete();
    wifiStoreSetScan(scan, ns);
    size_t nc = wlPlan(l, haveConfigNet() ? WIFI_SSID : nullptr, WIFI_PASS, scan, ns, cand, WL_MAX + 1);
    memset(lp, 0, sizeof(WlList));                     // şifre kopyası PSRAM'de kalmasın (adaylar yeterli)
    Serial.printf("[WiFi] Tur %u: taramada %d ag, %u aday\n", (unsigned)attempt, n, (unsigned)nc);
    bool ok = false;
    for (size_t i = 0; i < nc; i++) {
        if (g_portalRequested || s_scanReq) break;
        if (cand[i].rssi != WL_RSSI_NONE)
            Serial.printf("[WiFi] '%s' deneniyor (RSSI %d)%s\n", cand[i].ssid, cand[i].rssi, cand[i].fromConfig ? " [config.h]" : "");
        else
            Serial.printf("[WiFi] '%s' deneniyor (taramada yok)%s\n", cand[i].ssid, cand[i].fromConfig ? " [config.h]" : "");
        WiFi.begin(cand[i].ssid, cand[i].pass);         // sürücü kendi kopyasını alır
        if (waitConnected(20000)) { ok = true; break; }
        WiFi.disconnect(false);
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    memset(cand, 0, sizeof(WlCand) * (WL_MAX + 1));   // aday şifreleri de sıfırlanır
    return ok;
}

// ---------------------------------------------------------------------
//  "Ağları tara" (web paneli ve cihaz ekranı): istek bayrağı web ya da LVGL
//  görevinden gelir, tarama bu (Wi-Fi) görevde ASENKRON başlatılır ve yoklanır.
//  Böylece WiFi tarama durumuna tek görev dokunur, iki taraf aynı anda isterse
//  tek tarama yapılır, isteyen hiç beklemez. Sonuç PSRAM'de (~0,9 KB).
//  Wi-Fi bağlı değilken isteği connectRound'un kendi taraması yanıtlar.
// ---------------------------------------------------------------------
static bool          s_scanRunning = false;
static uint32_t      s_scanStartMs = 0;
static volatile uint8_t  s_scanState = WSCAN_IDLE;
static volatile uint32_t s_scanDoneMs = 0;
static WlScanItem   *s_scanRes = nullptr;          // PSRAM, WIFI_SCAN_MAX öğe
static volatile int  s_scanCount = 0;
static portMUX_TYPE  s_scanMux = portMUX_INITIALIZER_UNLOCKED;

bool wifiScanRequest() {
    // Durum ÖNCE "sürüyor" yapılır, bayrak SONRA: Wi-Fi görevi (öncelik 3) araya
    // girip isteği hemen başarısız bitirirse (scanFail -> FAILED) bu yazım onu
    // ezmesin; aksi hâlde durum kalıcı RUNNING kalır ve tarama bir daha başlamaz.
    bool ok = false;
    portENTER_CRITICAL(&s_scanMux);
    if (s_scanState != WSCAN_RUNNING && !s_scanReq) {
        s_scanState = WSCAN_RUNNING;  // isteyen hemen "sürüyor" görsün
        s_scanReq = true;
        ok = true;
    }
    portEXIT_CRITICAL(&s_scanMux);
    return ok;
}

int wifiScanGet(WlScanItem *out, int maxOut, uint8_t *state, uint32_t *ageMs) {
    int n = 0;
    portENTER_CRITICAL(&s_scanMux);
    if (s_scanRes && out) {
        n = s_scanCount < maxOut ? s_scanCount : maxOut;
        memcpy(out, s_scanRes, sizeof(WlScanItem) * (size_t)n);
    }
    if (state) *state = s_scanState;
    if (ageMs) *ageMs = s_scanDoneMs ? millis() - s_scanDoneMs : 0;
    portEXIT_CRITICAL(&s_scanMux);
    return n;
}

// Ara tamponlar (~3 KB): dahili RAM'i şişirmesin diye PSRAM'de, ilk taramada ayrılır
struct ScanWork {
    char       names[WIFI_SCAN_RAW_MAX][WL_SSID_MAX + 1];
    WlScanRaw  raw[WIFI_SCAN_RAW_MAX];
    WlScan     known[WIFI_SCAN_RAW_MAX];
    WlScanItem tmp[WIFI_SCAN_MAX];
};
static ScanWork *s_scanWork = nullptr;

static void scanFinish(int n) {
    char (*names)[WL_SSID_MAX + 1] = s_scanWork->names;
    WlScanRaw  *raw = s_scanWork->raw;
    WlScan     *known = s_scanWork->known;
    WlScanItem *tmp = s_scanWork->tmp;
    size_t nr = 0;
    for (int i = 0; i < n && nr < WIFI_SCAN_RAW_MAX; i++) {
        String s = WiFi.SSID(i);
        if (s.length() == 0 || s.length() > WL_SSID_MAX) continue;
        strlcpy(names[nr], s.c_str(), sizeof(names[nr]));
        raw[nr].ssid = names[nr];
        raw[nr].rssi = WiFi.RSSI(i);
        raw[nr].open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
        known[nr].ssid = names[nr];
        known[nr].rssi = raw[nr].rssi;
        nr++;
    }
    WiFi.scanDelete();
    size_t m = wlScanMerge(raw, nr, tmp, WIFI_SCAN_MAX);
    wifiStoreSetScan(known, nr);                    // kayıtlı ağların "Son RSSI"si de tazelensin
    portENTER_CRITICAL(&s_scanMux);
    if (s_scanRes) memcpy(s_scanRes, tmp, sizeof(WlScanItem) * m);
    s_scanCount = s_scanRes ? (int)m : 0;
    s_scanDoneMs = millis();
    s_scanState = WSCAN_DONE;
    portEXIT_CRITICAL(&s_scanMux);
    Serial.printf("[WiFi] Ag taramasi: %d kayit, %u ag\n", n, (unsigned)m);
}

static void scanFail(const char *why) {
    WiFi.scanDelete();
    portENTER_CRITICAL(&s_scanMux);
    s_scanCount = 0;
    s_scanDoneMs = millis();
    s_scanState = WSCAN_FAILED;
    portEXIT_CRITICAL(&s_scanMux);
    Serial.printf("[WiFi] Ag taramasi basarisiz: %s\n", why);
}

static bool scanAlloc() {
    if (!s_scanRes)
        s_scanRes = (WlScanItem *)heap_caps_calloc(WIFI_SCAN_MAX, sizeof(WlScanItem), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_scanWork)
        s_scanWork = (ScanWork *)heap_caps_calloc(1, sizeof(ScanWork), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return s_scanRes && s_scanWork;
}

static void scanServe(int n) {
    s_scanReq = false;
    if (n < 0) scanFail("tarama hatasi");
    else if (!scanAlloc()) scanFail("bellek");
    else scanFinish(n);
}

// Wi-Fi görevi döngüsünden çağrılır. Dönen: tarama sürüyor mu.
static bool scanService() {
    if (s_scanReq && !s_scanRunning) {
        if (!wifiUp()) return false;                      // istek bekler: döngü connectRound'u hemen çalıştırır
        s_scanReq = false;
        if (!scanAlloc()) { scanFail("bellek"); return false; }
        int16_t r = WiFi.scanNetworks(true, false);       // asenkron: hemen döner
        if (r == WIFI_SCAN_FAILED) { scanFail("baslatilamadi"); return false; }
        s_scanRunning = true;
        s_scanStartMs = millis();
    }
    if (!s_scanRunning) return false;
    int16_t n = WiFi.scanComplete();
    if (n >= 0) {
        s_scanRunning = false;
        scanFinish(n);
        return false;
    }
    if (n == WIFI_SCAN_FAILED || millis() - s_scanStartMs > 20000) {
        s_scanRunning = false;
        scanFail(n == WIFI_SCAN_FAILED ? "tarama hatasi" : "zaman asimi");
        return false;
    }
    return true;                                       // WIFI_SCAN_RUNNING
}

static void wifiTask(void *) {
    WiFi.persistent(false);             // WiFi.begin() IDF NVS'ine yazmasın (liste bizde, flash yazımı ekranı kaydırır)
    WiFi.setHostname(WEB_HOSTNAME);      // Arduino 3.x: mode()'dan ÖNCE verilmeli
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);      // aynı SSID'li birden çok AP varsa
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);  // en güçlü AP'ye bağlan
    wifiStoreMigrateIdf();               // ilk açılış: IDF'deki eski kayıt -> liste

    bool connected = false;
    if (!haveAnyNet()) {
        runPortal();                                   // hiç ağ bilgisi yok
    } else {
        // Ağ bilgisi varken portala DÜŞME, bağlanana kadar dene.
        // Kartta görüldü: kart deauth göndermeden yeniden başlayınca PMF'li
        // modemler eski oturum için "Association refused temporarily,
        // comeback time ..." ile birkaç dakika reddediyor. Eskiden 15 sn
        // sonra portal açılıyor ve saat/veri hiç gelmiyordu.
        g_wifiState = WS_CONNECTING;
        for (uint32_t attempt = 1; !connected; attempt++) {
            if (g_portalRequested) break;              // kullanıcı Ayarlar'dan portal istedi
            connected = connectRound(attempt);
            if (!connected) {
                uint32_t waitMs = attempt < 6 ? 5000 : 30000;
                for (uint32_t t = 0; t < waitMs && !g_portalRequested && !g_wifiRetryNow && !s_scanReq; t += 250)
                    vTaskDelay(pdMS_TO_TICKS(250));
                g_wifiRetryNow = false;
            }
        }
        if (connected) onConnected();
    }

    uint32_t lostSince = 0;
    uint32_t round = 0;
    for (;;) {
        if (g_portalRequested) {
            g_portalRequested = false;
            if (s_scanRunning || s_scanReq) { s_scanReq = false; s_scanRunning = false; scanFail("portal acildi"); }
            runPortal();
        }
        if (wifiUp()) {
            lostSince = 0;
            g_wifiRetryNow = false;
            if (g_wifiState != WS_CONNECTED) onConnected();
        } else {
            if (g_wifiState == WS_CONNECTED) {
                g_wifiState = WS_CONNECTING;
                setIpStr("-");
            }
            if (!lostSince) lostSince = millis();
            // 30 s kopuksa (ya da yeni ağ eklendiyse) tarayıp kayıtlı ağları sırayla dene
            // (istenen tarama sürüyorsa önce o bitsin: iki tarama çakışmasın). Tarama
            // isteği beklemeden, kayıtlı ağ olmasa da bir tur başlatır (yeni ağ seçilebilsin).
            if (!s_scanRunning && (s_scanReq || ((millis() - lostSince > 30000 || g_wifiRetryNow) && haveAnyNet()))) {
                g_wifiRetryNow = false;
                Serial.println("[WiFi] Yeniden baglaniliyor (tarama)");
                if (g_wifiState != WS_FAILED) g_wifiState = WS_CONNECTING;
                if (connectRound(++round)) onConnected();
                lostSince = millis();
            }
        }
        // NTP durumu: 2023 sonrası bir epoch geldiyse saat geçerli say
        if (!g_timeSynced && time(nullptr) > 1700000000) {
            g_timeSynced = true;
            Serial.println("[NTP] Saat senkron");
        }
        // İstenen ağ taraması: sürerken 250 ms'de bir yokla
        vTaskDelay(pdMS_TO_TICKS(scanService() || s_scanReq ? 250 : 1000));
    }
}

// ---------------------------------------------------------------------
//  Bellek: mbedTLS tamponları PSRAM'e, [MEM] günlüğü
// ---------------------------------------------------------------------
#if TLS_BUFFERS_IN_PSRAM
// 1 KB ve üstü (16 KB giriş/çıkış kayıt tamponları, sertifika ayrıştırma)
// PSRAM'e; küçük, sık ayrılan parçalar (bignum) hız için dahili RAM'de.
// Biri doluysa diğerine düşer. heap_caps_free her iki yığını da serbest
// bırakır; bu yüzden değişimden önce ayrılmış bloklar da güvenle silinir.
static void *tlsCalloc(size_t n, size_t sz) {
    size_t total = n * sz;
    if (sz && total / sz != n) return nullptr;
    const uint32_t capPs = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, capIn = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    void *p = heap_caps_calloc(n, sz, total >= 1024 ? capPs : capIn);
    if (!p) p = heap_caps_calloc(n, sz, total >= 1024 ? capIn : capPs);
    return p;
}
static void tlsFree(void *p) { heap_caps_free(p); }
#endif

static TaskHandle_t s_fetchTask = nullptr;

static void logMem(const char *tag) {
    Serial.printf("[MEM] %s: dahili bos %u B, en dusuk %u B, en buyuk blok %u B; cekim yigini kalan %u B\n",
                  tag,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                  (unsigned)(s_fetchTask ? uxTaskGetStackHighWaterMark(s_fetchTask) : 0));
}

// ---------------------------------------------------------------------
//  Gövde indirme koruması (madde 45): bütün çekimler bu Stream üzerinden iner.
//  Veri beklenirken HTTPClient write()'ı n = 0 ile BEKLEMEDEN art arda çağırır:
//  uyunmazsa çekirdek 0'ın IDLE görevi aç kalır (5 sn'de watchdog yeniden
//  başlatır), sunucu susarsa da döngü hiç bitmez. Sınırlar lib/netguard'da.
// ---------------------------------------------------------------------
#define HTTP_TIMEOUT_MS 15000

class GuardSink : public Stream {
public:
    size_t write(uint8_t ch) override { return write(&ch, 1); }
    size_t write(const uint8_t *b, size_t n) override {
        if (stopForOta && g_otaState == OTAS_RUN) { aborted = true; setWriteError(); return 0; }
        const bool alive = ngAlive(guard, millis(), n);
        if (!n) vTaskDelay(pdMS_TO_TICKS(5));
        if (!alive) { stalled = true; setWriteError(); return 0; }
        return n ? take((const char *)b, n) : 0;
    }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
    void flush() override {}
    NetGuard guard;
    bool stopForOta = false;             // uzun indirme: güncelleme başlayınca TLS'i bırak
    bool aborted = false;                // OTA yüzünden bırakıldı
    bool stalled = false;                // sessizlik ya da toplam süre sınırı aşıldı
protected:
    virtual size_t take(const char *b, size_t n) = 0;   // n'den az dönerse yazma hatası
};

class BodyHttp : public HTTPClient {
public:
    bool bodyToClose() const { return _transferEncoding == HTTPC_TE_IDENTITY && _size < 0; }   // uzunluk bildirilmedi
};

// http.GET()'ten sonra gövdeyi sink'e indirir; dönen: bayt sayısı ya da < 0 hata
static int httpBodyTo(BodyHttp &http, GuardSink &sink) {
    http.setTimeout(4000);               // parça başlığı beklenirken Stream uyumadan döner: 5 sn'lik watchdog'un altında
    ngStart(sink.guard, millis());       // süre gövdeden başlar (TLS el sıkışması sayılmaz)
    int r;
    NetworkClient *c = http.bodyToClose() ? http.getStreamPtr() : nullptr;
    if (c) {
        r = ngPumpToClose(http, *c, sink);
        if (r < 0) { r = HTTPC_ERROR_STREAM_WRITE; c->stop(); }
    } else {
        r = http.writeToStream(&sink);
    }
    http.setTimeout(HTTP_TIMEOUT_MS);    // aynı bağlantıdaki sonraki istek (TLE) eski süresiyle
    return r;
}

// Yanıtı PSRAM tamponuna yazar (String/dahili RAM kullanmaz)
class PsramSink : public GuardSink {
public:
    PsramSink(char *b, size_t c) : buf(b), cap(c) { if (cap) buf[0] = 0; }
    char  *buf;
    size_t cap;
    size_t len = 0;
    bool   overflow = false;
protected:
    size_t take(const char *b, size_t n) override {
        if (len + n + 1 > cap) { overflow = true; return 0; }
        memcpy(buf + len, b, n);
        len += n;
        buf[len] = 0;
        return n;
    }
};

// ---------------------------------------------------------------------
//  hamqsl.com solar XML
// ---------------------------------------------------------------------
// XML ayrıştırma: lib/pano_parse (parseSolarXml, solarXmlLooksValid)

static bool fetchSolar() {
    static const size_t CAP = 16 * 1024;    // gerçek yanıt ~1.6 KB
    static char *body = nullptr;
    if (!body) body = (char *)heap_caps_malloc(CAP, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    WiFiClientSecure client;
    client.setInsecure();   // Sertifika doğrulanmıyor (bkz. README "Bilinen sınırlamalar")
    BodyHttp http;
    http.setTimeout(HTTP_TIMEOUT_MS);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setUserAgent("TelsizPanosu/1.0 (ESP32)");

    char err[48] = "";
    bool ok = false;
    if (!body) {
        strlcpy(err, "Bellek yok", sizeof(err));
    } else if (!http.begin(client, SOLAR_URL)) {
        strlcpy(err, "HTTP baslatilamadi", sizeof(err));
    } else {
        int code = http.GET();
        if (code == HTTP_CODE_OK) {
            PsramSink sink(body, CAP);
            httpBodyTo(http, sink);         // hata kodu eskisi gibi önemsenmez, içerik denetlenir
            ok = !sink.stalled && !sink.overflow && solarXmlLooksValid(body);
            if (!ok) strlcpy(err, sink.stalled ? "Yanit yarida kaldi" : sink.overflow ? "Yanit cok buyuk" : "XML bicimi beklenmedik", sizeof(err));
        } else {
            snprintf(err, sizeof(err), "HTTP hata %d", code);
        }
        http.end();
    }

    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    if (ok) {
        parseSolarXml(body, g_solar);
        g_solar.valid = true;
        g_solar.lastError[0] = '\0';
        g_solar.fetchedAt = time(nullptr);
    } else {
        strlcpy(g_solar.lastError, err, sizeof(g_solar.lastError));
    }
    g_solarVersion = g_solarVersion + 1;   // C++20: volatile ++ uyarısı vermesin
    xSemaphoreGive(g_dataMutex);

    Serial.printf("[SOLAR] %s %s\n", ok ? "OK" : "HATA", err);
    return ok;
}

// ---------------------------------------------------------------------
//  Open-Meteo hava durumu (lib/wxparse: adres, JSON, WMO/pusula)
// ---------------------------------------------------------------------
static int httpGetTo(WiFiClient &client, const char *url, PsramSink &sink) {
    BodyHttp http;
    http.setTimeout(HTTP_TIMEOUT_MS);
    http.setUserAgent("TelsizPanosu/1.0 (ESP32)");
    if (!http.begin(client, url)) return HTTPC_ERROR_CONNECTION_REFUSED;
    int code = http.GET();
    if (code > 0) {                         // 200 ya da hata gövdesi ("reason")
        int r = httpBodyTo(http, sink);
        if (r < 0 && code == HTTP_CODE_OK) code = r;
    }
    http.end();
    return code;
}

static char s_wxLoc[8] = "";               // son çekimdeki lokatör (değişirse hemen yenile)

static bool fetchWeather() {
    static const size_t CAP = 6 * 1024;     // gerçek yanıt ~1.5 KB
    static char *body = nullptr;
    static char  url[512];
    if (!body) body = (char *)heap_caps_malloc(CAP, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

    Settings s = settingsGet();
    strlcpy(s_wxLoc, s.locator, sizeof(s_wxLoc));
    double lat = 0, lon = 0;
    char err[48] = "";
    WxData d;
    bool ok = false;
    if (!body) {
        strlcpy(err, "Bellek yok", sizeof(err));
    } else if (!stationLatLon(s, lat, lon) || !wxBuildUrl(url, sizeof(url), WEATHER_URL, lat, lon)) {
        strlcpy(err, "Konum/adres geçersiz", sizeof(err));
    } else {
        PsramSink sink(body, CAP);
        int code;
        if (strncmp(url, "https://", 8) == 0) {
            WiFiClientSecure c;
            c.setInsecure();                // bkz. README "Bilinen sınırlamalar"
            code = httpGetTo(c, url, sink);
        } else {
            WiFiClient c;
            code = httpGetTo(c, url, sink);
        }
        char reason[36];
        if (sink.overflow) {
            strlcpy(err, "Yanıt çok büyük", sizeof(err));
        } else if (code == HTTP_CODE_OK) {
            ok = wxParseOpenMeteo(body, d);
            if (!ok) strlcpy(err, wxParseError(body, reason, sizeof(reason)) ? reason : "JSON biçimi beklenmedik", sizeof(err));
        } else if (code > 0) {
            if (wxParseError(body, reason, sizeof(reason))) snprintf(err, sizeof(err), "HTTP %d: %s", code, reason);
            else snprintf(err, sizeof(err), "HTTP hata %d", code);
        } else {
            snprintf(err, sizeof(err), "Bağlantı hatası (%d)", code);
        }
    }

    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    g_wx.lastTry = time(nullptr);
    if (ok) {
        g_wx.d = d;
        g_wx.haveData = true;
        g_wx.fetchedAt = g_wx.lastTry;
        g_wx.lastError[0] = '\0';
    } else {
        strlcpy(g_wx.lastError, err, sizeof(g_wx.lastError));   // eski veri korunur
    }
    g_wxVersion = g_wxVersion + 1;
    xSemaphoreGive(g_dataMutex);

    if (ok) Serial.printf("[WX] OK %.1f C kod %d, %d saat (%s)\n", d.temp, d.code, d.nHours, d.time);
    else    Serial.printf("[WX] HATA %s\n", err);
    return ok;
}

// ---------------------------------------------------------------------
//  Celestrak TLE (README 18): katalogdaki her uydu için ayrı istek, TEK TLS
//  oturumu (setReuse, keep-alive). Yanıt ~170 B, PSRAM tamponuna. Sonuç
//  yalnız RAM'e (sat.cpp deposu); NVS'e yazılmaz.
// ---------------------------------------------------------------------
static void fetchTles() {
    static const size_t CAP = 1024;
    static char *body = nullptr;
    static char  l1[72], l2[72], url[96];
    if (!body) body = (char *)heap_caps_malloc(CAP, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!body) { satTleFetchDone(0, "Bellek yok", millis()); return; }
    WiFiClientSecure c;
    c.setInsecure();                        // bkz. README "Bilinen sınırlamalar"
    BodyHttp http;
    http.setReuse(true);
    http.setTimeout(HTTP_TIMEOUT_MS);
    http.setUserAgent("TelsizPanosu/1.0 (ESP32)");
    int ok = 0;
    char err[48] = "";
    for (int i = 0; i < SAT_COUNT && wifiUp(); i++) {
        snprintf(url, sizeof(url), "https://celestrak.org/NORAD/elements/gp.php?CATNR=%u&FORMAT=TLE",
                 (unsigned)SAT_CATALOG[i].norad);
        PsramSink sink(body, CAP);
        int code = HTTPC_ERROR_CONNECTION_REFUSED;
        if (http.begin(c, url)) {
            code = http.GET();
            if (code > 0) {
                int r = httpBodyTo(http, sink);
                if (r < 0 && code == HTTP_CODE_OK) code = r;
            }
            http.end();
        }
        uint8_t st = TLE_ERR;
        if (code == HTTP_CODE_OK && !sink.overflow) {
            int r = tleParseResponse(body, SAT_CATALOG[i].norad, l1, l2);
            st = r == 1 ? TLE_OK : r == 0 ? TLE_NODATA : TLE_ERR;
            if (r < 0) snprintf(err, sizeof(err), "%u: biçim beklenmedik", (unsigned)SAT_CATALOG[i].norad);
        } else {
            snprintf(err, sizeof(err), "%u: HTTP %d", (unsigned)SAT_CATALOG[i].norad, code);
        }
        satTleStore(i, st, l1, l2);
        if (st == TLE_OK) ok++;
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    if (ok == SAT_COUNT) err[0] = 0;   // hepsi geldiyse ara hatayı 12 saat göstermeyelim
    satTleFetchDone(ok, err, millis());
}

// ---------------------------------------------------------------------
//  Yarışma takvimi (madde 44): yanıt (1 ay ~140 KB, 3 ay ~400 KB) belleğe
//  ALINMAZ; gelen her parça doğrudan lib/contest akış ayrıştırıcısına verilir.
// ---------------------------------------------------------------------
class ContestSink : public GuardSink {
public:
    explicit ContestSink(CtParser &parser) : p(parser) { stopForOta = true; }
    CtParser &p;
protected:
    size_t take(const char *b, size_t n) override { return ctParseFeed(p, b, n) ? n : 0; }
};

static void fetchContests() {
    char url[160];
    CtParser *p = contestFetchBegin(url, sizeof(url));
    if (!p) { contestFetchEnd(HTTPC_ERROR_CONNECTION_REFUSED, false); return; }
    WiFiClientSecure c;
    c.setInsecure();                        // bkz. README "Bilinen sınırlamalar"
    BodyHttp http;
    http.setTimeout(HTTP_TIMEOUT_MS);
    http.setUserAgent("TelsizPanosu/1.0 (ESP32)");   // kişisel bilgi yok
    ContestSink sink(*p);
    int code = HTTPC_ERROR_CONNECTION_REFUSED;
    if (http.begin(c, url)) {
        code = http.GET();
        if (code == HTTP_CODE_OK) {
            int r = httpBodyTo(http, sink);
            // Ayrıştırma hatası da yazma hatası görünür: onu "bozuk yanıt" diye bildir
            if (r < 0 && !p->err) code = r;
        }
        http.end();
    }
    contestFetchEnd(code, sink.aborted);
}

// ---------------------------------------------------------------------
//  Tek çekim görevi: hamqsl (HTTPS) ve Open-Meteo SIRAYLA, asla aynı anda.
//  İki TLS oturumu birlikte açılsaydı dahili RAM'in en düşük değeri ~35 KB
//  daha inerdi.
// ---------------------------------------------------------------------
static void fetchTask(void *) {
    uint32_t nextSolar = millis(), nextWx = millis();
    for (;;) {
        waitForWifi();
        // İlk çekimde "son güncelleme" saati 1970 görünmesin: NTP'yi en çok 20 s bekle
        for (int i = 0; i < 20 && !g_timeSynced; ++i) vTaskDelay(pdMS_TO_TICKS(1000));
        // Madde 38: Wi-Fi ile güncelleme sürerken TLS çekimleri (dahili RAM ~40 KB) bekler
        if (g_otaState == OTAS_RUN) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
        if ((int32_t)(millis() - nextSolar) >= 0) {
            bool ok = fetchSolar();
            // Başarılıysa SOLAR_REFRESH_MIN dk, değilse 2 dk sonra tekrar
            nextSolar = millis() + (ok ? (uint32_t)SOLAR_REFRESH_MIN * 60000UL : 120000UL);
            logMem("solar");
        }
        // Lokatör değiştiyse hava durumunu hemen yenile
        Settings s = settingsGet();
        if (s_wxLoc[0] && strcmp(s_wxLoc, s.locator) != 0) nextWx = millis();
        if ((int32_t)(millis() - nextWx) >= 0) {
            bool ok = fetchWeather();
            nextWx = millis() + (ok ? (uint32_t)WEATHER_REFRESH_MIN * 60000UL : 120000UL);
            logMem("hava");
        }
        if (satTleFetchDue(millis())) {   // 12 sa'te bir (hata: 30 dk)
            fetchTles();
            logMem("tle");
        }
        if (contestFetchDue(millis())) {  // günde bir (hata: artan aralıkla)
            fetchContests();
            logMem("takvim");
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// ---------------------------------------------------------------------
//  DX cluster (telnet)
// ---------------------------------------------------------------------
static void pushSpot(const Spot &s) {
    spotRingPush(s);          // g_dataMutex altında halkaya; UI ve web sürüm sayacına bakar
}

// "DX de ..." satır ayrıştırma: lib/pano_parse (parseSpotLine)

static void sendLogin(WiFiClient &c, const char *call) {
    c.print(call);
    c.print("\r\n");
}

static void clusterTask(void *) {
    uint32_t backoff = 5000;
    static TelnetReader tr;            // 256 B satır tamponu: görev yığınında değil

    for (;;) {
        waitForWifi();
        g_clusterReconnectRequested = false;

        xSemaphoreTake(g_dataMutex, portMAX_DELAY);
        Settings s = g_settings;
        xSemaphoreGive(g_dataMutex);

        g_clusterState = CL_CONNECTING;
        Serial.printf("[DXC] %s:%u baglaniliyor\n", s.clusterHost, s.clusterPort);
        WiFiClient c;
        if (!c.connect(s.clusterHost, s.clusterPort, 10000)) {
            g_clusterState = CL_ERROR;
            Serial.println("[DXC] Baglanti basarisiz");
            vTaskDelay(pdMS_TO_TICKS(backoff));
            backoff = min<uint32_t>(backoff * 2, 120000);
            continue;
        }
        g_clusterState = CL_LOGGING_IN;
        bool loginSent = false;
        bool loginConfirmed = false;   // spot, istem ya da karşılama görüldü mü
        uint32_t tConnect = millis();
        uint32_t tLoginSent = 0;
        uint32_t tLastRx = millis();
        telnetReset(tr);

        while (c.connected() && wifiUp() && !g_clusterReconnectRequested) {
            while (c.available()) {
                int ch = c.read();
                if (ch < 0) break;
                tLastRx = millis();
                int res = telnetFeed(tr, (uint8_t)ch);   // IAC/SB atlama, taşma koruması
                if (res == TELNET_NONE) continue;

                if (res == TELNET_LINE) {
                    if (tr.overflow) Serial.println("[DXC] Uzun satir kesildi");
                    Spot sp;
                    if (parseSpotLine(tr.line, sp)) {
                        pushSpot(sp);
                        loginConfirmed = true;
                        g_clusterState = CL_ONLINE;
                    } else if (loginSent && !loginConfirmed &&
                               clusterLineConfirmsLogin(tr.line, s.clusterLogin)) {
                        loginConfirmed = true;
                        g_clusterState = CL_ONLINE;
                        Serial.println("[DXC] Oturum dogrulandi");
                    }
                    continue;
                }

                // TELNET_CHAR: satır sonu beklemeden istemleri yakala
                char last = tr.line[tr.len - 1];
                if (!loginSent && tr.len >= 5 && (last == ':' || last == ' ') &&
                    looksLikeLoginPrompt(tr.line)) {
                    sendLogin(c, s.clusterLogin);
                    loginSent = true;
                    tLoginSent = millis();
                    Serial.println("[DXC] Giris gonderildi");
                } else if (loginSent && !loginConfirmed &&
                           (last == '>' || (last == ' ' && tr.len >= 2 && tr.line[tr.len - 2] == '>')) &&
                           clusterLineConfirmsLogin(tr.line, s.clusterLogin)) {
                    // DXSpider istemi satır sonu olmadan gelir: "TA1KE de GB7DJK ... >"
                    // Yalnız '>' / "> " ile biten yarım satır denenir; "Hello TA1KE, " gibi bir
                    // ön ek, arkasından gelebilecek ret ifadesi görülmeden doğrulamaz.
                    loginConfirmed = true;
                    g_clusterState = CL_ONLINE;
                    Serial.println("[DXC] Oturum dogrulandi (istem)");
                }
            }
            // İstem görülmediyse 8 sn sonra yine de çağrı işaretini gönder
            if (!loginSent && millis() - tConnect > 8000) {
                sendLogin(c, s.clusterLogin);
                loginSent = true;
                tLoginSent = millis();
                Serial.println("[DXC] Istem yok, giris yine de gonderildi");
            }
            // Giriş gönderildi ama 15 sn içinde spot/istem/karşılama yok -> "LOGIN?"
            // (doğrulama daha sonra gelirse yukarıda CL_ONLINE'a geçer)
            if (loginSent && !loginConfirmed && g_clusterState == CL_LOGGING_IN &&
                millis() - tLoginSent > 15000) {
                g_clusterState = CL_LOGIN_UNCONFIRMED;
                Serial.println("[DXC] Giris dogrulanamadi (cagri isaretini kontrol edin)");
            }
            // 15 dk hiç veri yoksa bağlantıyı tazele
            if (millis() - tLastRx > 15UL * 60UL * 1000UL) {
                Serial.println("[DXC] Uzun sessizlik, yeniden baglaniliyor");
                break;
            }
            vTaskDelay(pdMS_TO_TICKS(20));
        }
        c.stop();
        g_clusterState = CL_ERROR;
        // Bağlantı bir süre sağlıklı kaldıysa geri çekilmeyi sıfırla
        backoff = (millis() - tConnect > 60000) ? 5000 : min<uint32_t>(backoff * 2, 120000);
        if (g_clusterReconnectRequested) backoff = 1000;
        Serial.println("[DXC] Baglanti koptu");
        vTaskDelay(pdMS_TO_TICKS(backoff));
    }
}

// ---------------------------------------------------------------------
void netStart() {
#if TLS_BUFFERS_IN_PSRAM
    // Herhangi bir TLS/Wi-Fi şifrelemesi başlamadan önce (Wi-Fi görevi henüz yok)
    if (mbedtls_platform_set_calloc_free(tlsCalloc, tlsFree) == 0)
        Serial.println("[MEM] mbedTLS tamponlari PSRAM'de (>= 1 KB)");
#endif
    // Çekirdek 0: Wi-Fi yığını da burada; LVGL (loop) çekirdek 1'de.
    xTaskCreatePinnedToCore(wifiTask,    "wifi",    8192, nullptr, 3, nullptr, 0);   // statik tarama tamponları
    // hamqsl + Open-Meteo tek görevde, sırayla (TLS için 12 KB yığın)
    BaseType_t r = pdFAIL;
#if FETCH_STACK_IN_PSRAM
    r = xTaskCreatePinnedToCoreWithCaps(fetchTask, "fetch", 12288, nullptr, 2, &s_fetchTask, 0,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (r == pdPASS) Serial.println("[MEM] fetch gorevi yigini PSRAM'de");
#endif
    if (r != pdPASS) xTaskCreatePinnedToCore(fetchTask, "fetch", 12288, nullptr, 2, &s_fetchTask, 0);
    xTaskCreatePinnedToCore(clusterTask, "cluster", 6144, nullptr, 2, nullptr, 0);
    satStart();                          // uydu geçişleri: PSRAM yığınlı "sat" görevi (README 18)
    aprsStart();                         // APRS-IS dinleme: PSRAM yığınlı "aprs" görevi (README 19)
}
