// wifi_store.cpp — bkz. wifi_store.h
#include "wifi_store.h"
#include <Arduino.h>
#include <Preferences.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

volatile uint32_t g_wifiListVersion = 0;

static SemaphoreHandle_t s_mx = nullptr;
static WlList s_list;
static struct { char ssid[WL_SSID_MAX + 1]; int rssi; } s_rssi[WL_MAX];

static const char *NS = "wifinet";      // ayrı isim alanı ("pano" ayarlarından bağımsız)
// NVS anahtarları. 2026-12-07: liste 5 -> 10 kayda çıktı (WL_MAX). Yeni biçim ayrı
// anahtarda ("list10"); eski 5'lik blob ("list") SİLİNMEZ ve değiştirilmez:
//  - ilk açılışta yeni anahtar yoksa eski blob wlFromV1 ile okunur, yeni anahtara yazılır;
//  - eski yazılıma geri dönülürse o da kendi "list" kaydını (geçiş anındaki hâli) bulur.
static const char *KEY_LIST_V1 = "list";     // WlListV1 ikili blob (5 kayıt, eski)
static const char *KEY_LIST    = "list10";   // WlList ikili blob (WL_MAX = 10)
static const char *KEY_MIG  = "mig";    // IDF kaydı taşındı mı

static void lock()   { xSemaphoreTake(s_mx, portMAX_DELAY); }
static void unlock() { xSemaphoreGive(s_mx); }

static void saveLocked() {
    Preferences p;
    p.begin(NS, false);
    p.putBytes(KEY_LIST, &s_list, sizeof(s_list));
    p.end();
}

void wifiStoreInit() {
    if (!s_mx) s_mx = xSemaphoreCreateMutex();
    wlInit(s_list);
    Preferences p;
    p.begin(NS, true);
    size_t n = p.getBytesLength(KEY_LIST);
    bool migrate = false;
    if (n == sizeof(s_list)) {
        p.getBytes(KEY_LIST, &s_list, sizeof(s_list));
    } else {
        if (n != 0) Serial.printf("[WiFi] Kayitli ag listesi boyutu uyumsuz (%u), yok sayildi\n", (unsigned)n);
        size_t n1 = p.getBytesLength(KEY_LIST_V1);
        if (n1 == sizeof(WlListV1)) {
            // setup() görevinde, kısa ömürlü kopya; şifreler içerdiği için silinerek bırakılır
            WlListV1 *old = (WlListV1 *)malloc(sizeof(WlListV1));
            if (old && p.getBytes(KEY_LIST_V1, old, sizeof(WlListV1)) == sizeof(WlListV1))
                migrate = wlFromV1(old, sizeof(WlListV1), s_list);
            if (old) { memset(old, 0, sizeof(WlListV1)); free(old); }
        } else if (n1 != 0) {
            Serial.printf("[WiFi] Eski ag listesi boyutu uyumsuz (%u), yok sayildi\n", (unsigned)n1);
        }
    }
    p.end();
    if (migrate) {
        // wifiStoreInit setup()'tan (dahili yığınlı ana görev) Wi-Fi görevi başlamadan çağrılır:
        // NVS yazımı için güvenli yol. Eski "list" anahtarı olduğu gibi kalır.
        Preferences w;
        w.begin(NS, false);
        size_t wr = w.putBytes(KEY_LIST, &s_list, sizeof(s_list));
        w.end();
        Serial.printf("[WiFi] Eski 5'lik ag listesi yeni bicime tasindi (%u ag)%s\n",
                      (unsigned)s_list.count,
                      wr == sizeof(s_list) ? "" : " - YAZILAMADI, sonraki acilista yeniden denenir");
    }
    if (wlSanitize(s_list)) Serial.println("[WiFi] Kayitli ag listesi duzeltildi");
    for (int i = 0; i < WL_MAX; i++) { s_rssi[i].ssid[0] = 0; s_rssi[i].rssi = WL_RSSI_NONE; }
    Serial.printf("[WiFi] Kayitli ag: %u\n", (unsigned)s_list.count);
    for (int i = 0; i < s_list.count; i++) Serial.printf("[WiFi]   %d: %s\n", i + 1, s_list.e[i].ssid);
}

int wifiStoreCount() {
    lock();
    int n = s_list.count;
    unlock();
    return n;
}

void wifiStoreGet(WlList &out) {
    lock();
    out = s_list;
    unlock();
}

bool wifiStoreAdd(const char *ssid, const char *pass) {
    lock();
    int i = wlAddOrUpdate(s_list, ssid, pass);
    if (i >= 0) saveLocked();
    unlock();
    if (i < 0) return false;
    g_wifiListVersion = g_wifiListVersion + 1;
    Serial.printf("[WiFi] Ag kaydedildi: %s\n", ssid);
    return true;
}

bool wifiStoreHas(const char *ssid) {
    lock();
    bool r = wlFind(s_list, ssid) >= 0;
    unlock();
    return r;
}

bool wifiStoreFullFor(const char *ssid) {
    lock();
    bool r = wlWouldEvict(s_list, ssid);
    unlock();
    return r;
}

bool wifiStoreRemove(int idx) {
    lock();
    char name[WL_SSID_MAX + 1] = "";
    if (idx >= 0 && idx < s_list.count) strlcpy(name, s_list.e[idx].ssid, sizeof(name));
    bool ok = wlRemove(s_list, idx);
    if (ok) saveLocked();
    unlock();
    if (ok) {
        g_wifiListVersion = g_wifiListVersion + 1;
        Serial.printf("[WiFi] Ag silindi: %s\n", name);
    }
    return ok;
}

bool wifiStoreRemoveSsid(const char *ssid) {
    lock();
    int i = wlFind(s_list, ssid);
    unlock();
    return i >= 0 && wifiStoreRemove(i);
}

void wifiStoreMigrateIdf() {
    Preferences p;
    p.begin(NS, true);
    bool done = p.getBool(KEY_MIG, false);
    p.end();
    if (done) return;
    wifi_config_t cfg = {};
    if (esp_wifi_get_config(WIFI_IF_STA, &cfg) == ESP_OK && cfg.sta.ssid[0]) {
        char ssid[WL_SSID_MAX + 1], pass[WL_PASS_MAX + 1];
        memcpy(ssid, cfg.sta.ssid, WL_SSID_MAX);
        ssid[WL_SSID_MAX] = 0;
        memcpy(pass, cfg.sta.password, WL_PASS_MAX);
        pass[WL_PASS_MAX] = 0;
        if (wifiStoreAdd(ssid, pass))
            Serial.printf("[WiFi] ESP-IDF kaydindaki ag listeye tasindi: %s\n", ssid);
        else
            Serial.printf("[WiFi] ESP-IDF kaydi tasinamadi (gecersiz): %s\n", ssid);
    } else {
        Serial.println("[WiFi] ESP-IDF'de kayitli ag yok (tasinacak bir sey yok)");
    }
    p.begin(NS, false);
    p.putBool(KEY_MIG, true);
    p.end();
}

void wifiStoreSetScan(const WlScan *scan, size_t n) {
    lock();
    for (int i = 0; i < WL_MAX; i++) {
        s_rssi[i].ssid[0] = 0;
        s_rssi[i].rssi = WL_RSSI_NONE;
        if (i >= s_list.count) continue;
        strlcpy(s_rssi[i].ssid, s_list.e[i].ssid, sizeof(s_rssi[i].ssid));
        for (size_t k = 0; k < n; k++)
            if (scan[k].ssid && !strcmp(scan[k].ssid, s_list.e[i].ssid) && scan[k].rssi > s_rssi[i].rssi)
                s_rssi[i].rssi = scan[k].rssi;
    }
    unlock();
    g_wifiListVersion = g_wifiListVersion + 1;
}

int wifiStoreRssiOf(const char *ssid) {
    int r = WL_RSSI_NONE;
    lock();
    for (int i = 0; i < WL_MAX; i++)
        if (s_rssi[i].ssid[0] && !strcmp(s_rssi[i].ssid, ssid)) { r = s_rssi[i].rssi; break; }
    unlock();
    return r;
}
