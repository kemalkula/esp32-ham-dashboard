// =====================================================================
//  aprs_is.cpp — APRS-IS dinleme görevi. Bkz. aprs_is.h
// =====================================================================
#include "aprs_is.h"
#include "app_state.h"
#include "station.h"
#include "satpass.h"          // spCompass8
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <esp_heap_caps.h>

#define PS_CAPS (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define LINE_MAX_B   512
#define IDLE_TIMEOUT_MS 120000UL   // sunucu ~20 sn'de bir "#" gönderir; 2 dk sessizlik = kopuk

const char *AIS_STATE_TXT[6] = {"Kapalı", "Wi-Fi bekleniyor", "Bağlanıyor", "Giriş", "Çevrimiçi", "Hata / bekliyor"};
volatile uint32_t g_aprsVersion = 0;
volatile bool     g_aprsReconnect = false;

static AprsView *s_view = nullptr;   // PSRAM, g_dataMutex
static char     *s_line = nullptr;   // PSRAM satır tamponu

static void setState(uint8_t st, const char *err = nullptr) {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    bool changed = s_view->state != st || (err && strcmp(s_view->err, err) != 0);
    if (s_view->state != st) s_view->since = time(nullptr);
    s_view->state = st;
    if (err) strlcpy(s_view->err, err, sizeof(s_view->err));
    if (changed) g_aprsVersion = g_aprsVersion + 1;   // aynı durum tekrarında boş yere yeniden çizme
    xSemaphoreGive(g_dataMutex);
}

bool aprsCopyView(AprsView *out) {
    if (!s_view || !out) return false;
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    memcpy(out, s_view, sizeof(AprsView));
    xSemaphoreGive(g_dataMutex);
    return true;
}

// Bağlantıyı etkileyen ayarlar (değişince yeniden giriş)
struct ConnKey {
    bool     on;
    char     call[16];
    char     loc[8];
    uint16_t rad;
};
static void connKeyOf(const Settings &s, ConnKey &k) {
    memset(&k, 0, sizeof(k));
    k.on = s.aprsOn;
    strlcpy(k.call, s.callsign, sizeof(k.call));
    strlcpy(k.loc, s.locator, sizeof(k.loc));
    k.rad = s.aprsRad;
}

static void handlePacket(const AprsPacket &p, const Settings &s, double myLat, double myLon) {
    int64_t now = (int64_t)time(nullptr);
    const char *key = p.isObject ? p.name : p.src;
    AprsAlarmCfg cfg = {s.aprsAl, (uint32_t)s.aprsCd * 60, s.aprsMov, s.aprsXs, s.callsign, s.aprsWl};
    bool alarm = false;
    char txt[NF_TEXT];
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    AprsTable &t = s_view->tab;
    bool fresh = true;
    for (int i = 0; i < t.n; i++)
        if (!strcmp(t.st[i].call, key)) { fresh = false; break; }
    int idx = aprsUpsert(t, p, myLat, myLon, now);
    AprsStation &st = t.st[idx];
    alarm = aprsAlarmCheck(st, fresh, cfg, now);
    if (alarm) {
        if (st.speedKmh > 0)
            snprintf(txt, sizeof(txt), "APRS: %s (%s) %.1f km %s, %d km/s", st.call, aprsSymbolName(st.symTable, st.symCode),
                     (double)st.km, spCompass8(st.brg), st.speedKmh);
        else
            snprintf(txt, sizeof(txt), "APRS: %s (%s) %.1f km %s", st.call, aprsSymbolName(st.symTable, st.symCode),
                     (double)st.km, spCompass8(st.brg));
    }
    s_view->parsed++;
    g_aprsVersion = g_aprsVersion + 1;
    xSemaphoreGive(g_dataMutex);
    if (alarm) notifyPost(NF_APRS, txt);     // g_dataMutex dışında (notifyPost kendisi alır)
}

static void aprsTask(void *) {
    WiFiClient c;
    uint32_t backoff = 10000;
    for (;;) {
        Settings s = settingsGet();
        if (!s.aprsOn) {
            if (s_view->state != AIS_OFF) setState(AIS_OFF, "");
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        if (g_wifiState != WS_CONNECTED || WiFi.status() != WL_CONNECTED) {
            setState(AIS_WAIT_WIFI);
            vTaskDelay(pdMS_TO_TICKS(2000));
            continue;
        }
        double lat, lon;
        if (!stationLatLon(s, lat, lon)) { setState(AIS_ERROR, "Lokatör geçersiz"); vTaskDelay(pdMS_TO_TICKS(10000)); continue; }
        ConnKey key;
        connKeyOf(s, key);
        g_aprsReconnect = false;

        setState(AIS_CONNECTING);
        Serial.printf("[APRS] %s:%d baglaniliyor\n", APRSIS_HOST, APRSIS_PORT);
        if (!c.connect(APRSIS_HOST, APRSIS_PORT, 10000)) {
            char e[48];
            snprintf(e, sizeof(e), "Bağlanılamadı, %u sn sonra", (unsigned)(backoff / 1000));
            setState(AIS_ERROR, e);
            Serial.printf("[APRS] baglanti HATA, %u sn sonra\n", (unsigned)(backoff / 1000));
            for (uint32_t w = 0; w < backoff && settingsGet().aprsOn; w += 1000) vTaskDelay(pdMS_TO_TICKS(1000));
            backoff = backoff * 2 > 300000 ? 300000 : backoff * 2;
            continue;
        }
        char login[160];
        aprsLoginLine(login, sizeof(login), s.callsign, lat, lon, s.aprsRad);
        c.print(login);                         // yalnız dinleme: pass -1
        setState(AIS_LOGIN, "");
        Serial.printf("[APRS] giris: %s", login);

        size_t len = 0;
        bool tooLong = false;
        uint32_t lastRx = millis(), lastExpire = millis(), lastCfg = millis();
        bool online = false;
        while (c.connected()) {
            int n = 0;
            while (c.available() && n < 2048) {
                int ch = c.read();
                if (ch < 0) break;
                n++;
                lastRx = millis();
                if (ch == '\r') continue;
                if (ch != '\n') {
                    if (len + 1 < LINE_MAX_B) s_line[len++] = (char)ch;
                    else tooLong = true;
                    continue;
                }
                s_line[len] = 0;
                len = 0;
                if (tooLong) { tooLong = false; continue; }   // kesik satır çözülmez (yanlış konum/yorum)
                xSemaphoreTake(g_dataMutex, portMAX_DELAY);
                s_view->lines++;
                xSemaphoreGive(g_dataMutex);
                if (s_line[0] == '#') {
                    // "# logresp TA1KE unverified, server T2XXX"
                    if (strstr(s_line, "logresp")) {
                        const char *sv = strstr(s_line, "server ");
                        xSemaphoreTake(g_dataMutex, portMAX_DELAY);
                        if (sv) strlcpy(s_view->server, sv + 7, sizeof(s_view->server));
                        xSemaphoreGive(g_dataMutex);
                        online = true;
                        backoff = 10000;
                        setState(AIS_ONLINE, "");
                        Serial.printf("[APRS] %s\n", s_line);
                    }
                    continue;
                }
                static AprsPacket p;            // görev yığınında değil
                if (aprsParseLine(s_line, p)) handlePacket(p, s, lat, lon);
            }
            if (millis() - lastRx > IDLE_TIMEOUT_MS) { setState(AIS_ERROR, "Sunucu sessiz, yeniden"); break; }
            if (millis() - lastExpire > 30000) {
                lastExpire = millis();
                xSemaphoreTake(g_dataMutex, portMAX_DELAY);
                if (aprsExpire(s_view->tab, (int64_t)time(nullptr), (uint32_t)s.aprsAge * 60)) g_aprsVersion = g_aprsVersion + 1;
                xSemaphoreGive(g_dataMutex);
            }
            if (millis() - lastCfg > 1000) {
                lastCfg = millis();
                s = settingsGet();              // alarm ayarları canlı; bağlantı anahtarı değişirse yeniden
                ConnKey k2;
                connKeyOf(s, k2);
                if (memcmp(&key, &k2, sizeof(key)) != 0 || g_aprsReconnect || g_wifiState != WS_CONNECTED) break;
                stationLatLon(s, lat, lon);
            }
            if (!n) vTaskDelay(pdMS_TO_TICKS(50));
        }
        c.stop();
        Serial.println("[APRS] baglanti kapandi");
        if (!online) {
            setState(AIS_ERROR, "Giriş doğrulanamadı");
            // 1 sn dilimlerle bekle: bu sırada APRS kapatılırsa hemen çık
            for (uint32_t w = 0; w < backoff && settingsGet().aprsOn; w += 1000) vTaskDelay(pdMS_TO_TICKS(1000));
            backoff = backoff * 2 > 300000 ? 300000 : backoff * 2;
        } else {
            vTaskDelay(pdMS_TO_TICKS(2000));
        }
        // Konum/yarıçap değiştiyse eski tablo yeni merkeze göre yanlış olur
        Settings ns = settingsGet();
        ConnKey k3;
        connKeyOf(ns, k3);
        if (strcmp(k3.loc, key.loc) != 0 || !k3.on) {
            xSemaphoreTake(g_dataMutex, portMAX_DELAY);
            aprsTableInit(s_view->tab);
            g_aprsVersion = g_aprsVersion + 1;
            xSemaphoreGive(g_dataMutex);
        }
    }
}

void aprsStart() {
    s_view = (AprsView *)heap_caps_calloc(1, sizeof(AprsView), PS_CAPS);
    s_line = (char *)heap_caps_malloc(LINE_MAX_B, PS_CAPS);
    if (!s_view || !s_line) {
        Serial.println("[APRS] HATA: PSRAM ayrilamadi, APRS-IS kapali");
        heap_caps_free(s_view); heap_caps_free(s_line);
        s_view = nullptr;
        return;
    }
    aprsTableInit(s_view->tab);
    // Yığın PSRAM'de: bu görev NVS/flash'a YAZMAZ.
    BaseType_t r = xTaskCreatePinnedToCoreWithCaps(aprsTask, "aprs", 6144, nullptr, 2, nullptr, 0, PS_CAPS);
    if (r != pdPASS) Serial.println("[APRS] HATA: gorev baslatilamadi");
}
