// battery_mon.cpp — pil gerilimi: analogReadMilliVolts ortalaması x BAT_DIV_RATIO
//
// IO6 = ADC1_CH5 (ESP32-S3: ADC1 = GPIO1..10, ADC2 = GPIO11..20). ADC2 Wi-Fi
// açıkken kullanılamaz; ADC1 Wi-Fi ile çakışmaz. analogReadMilliVolts,
// yongadaki eFuse kalibrasyonuyla mV döndürür (ham ADC değeri kullanılmaz).
// Zayıflatma 11 dB (~0..3.1 V): 4.2 V / 2 = 2.1 V aralıkta.
#include "battery_mon.h"
#include "app_state.h"
#include "config.h"

#ifndef BAT_ADC_PIN
#define BAT_ADC_PIN 6
#endif
#ifndef BAT_DIV_RATIO
#define BAT_DIV_RATIO 2.0f
#endif

#define BAT_SAMPLES        16       // tek ölçümde ortalama alınan okuma
#define BAT_PERIOD_MS    2000       // ölçüm aralığı
#define BAT_TREND_MS    60000       // eğilim örneği aralığı (pencere 6 dk)
#define BAT_EMA_ALPHA    0.15f      // yumuşatma (2 sn'de bir; ~15 sn zaman sabiti)

static BatInfo   s_info = {false, 0, -1, BAT_ST_NONE};   // g_dataMutex altında
static BatFilter s_filt;
static BatTrend  s_trend;
static bool      s_active = false;
static uint32_t  s_lastRead = 0, s_lastTrend = 0;

static void publish(const BatInfo &b) {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    s_info = b;
    xSemaphoreGive(g_dataMutex);
}

BatInfo batMonGet() {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    BatInfo b = s_info;
    xSemaphoreGive(g_dataMutex);
    return b;
}

void batMonTick(bool enabled) {
    if (!enabled) {
        if (s_active) {                          // kapatıldı: hiçbir şey gösterme
            s_active = false;
            publish({false, 0, -1, BAT_ST_NONE});
            Serial.println("[BAT] Pil olcumu KAPALI");
        }
        return;                                  // IO6 okunmaz
    }
    uint32_t now = millis();
    if (!s_active) {
        s_active = true;
        batFilterReset(s_filt);
        batTrendReset(s_trend);
        // Önce bir okuma: pin ADC'ye bağlanır (analogSetPinAttenuation bağlı
        // olmayan pinde "[E] Pin is not configured" yazar). Varsayılan zaten
        // 11 dB; yine de açıkça ayarlanır. İlk okuma atılır.
        (void)analogReadMilliVolts(BAT_ADC_PIN);
        analogSetPinAttenuation(BAT_ADC_PIN, ADC_11db);
        s_lastRead = now - BAT_PERIOD_MS;        // hemen ölç
        s_lastTrend = now - BAT_TREND_MS;
        Serial.printf("[BAT] Pil olcumu ACIK: IO%d, bolucu x%.2f\n", BAT_ADC_PIN, (double)BAT_DIV_RATIO);
    }
    if (now - s_lastRead < BAT_PERIOD_MS) return;
    s_lastRead = now;

    uint32_t sum = 0;
    for (int i = 0; i < BAT_SAMPLES; i++) sum += analogReadMilliVolts(BAT_ADC_PIN);
    int adcMv = (int)(sum / BAT_SAMPLES);
    int mvRaw = batMvFromAdc(adcMv, BAT_DIV_RATIO);
    int mv = (int)lroundf(batFilterAdd(s_filt, (float)mvRaw, BAT_EMA_ALPHA));
    if (now - s_lastTrend >= BAT_TREND_MS) {
        s_lastTrend = now;
        batTrendPush(s_trend, mv);
    }
    BatInfo prev = batMonGet();
    BatStatus st = batStatus(mv, s_trend);
    BatInfo b;
    b.enabled = true;
    b.mv = mv;
    b.status = st;
    b.pct = st == BAT_ST_ABSENT ? -1 : batPctHyst(prev.enabled ? prev.pct : -1, batPctFromMv(mv));
    publish(b);
}
