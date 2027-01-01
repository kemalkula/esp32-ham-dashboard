// =====================================================================
//  Telsiz İstasyonu Panosu — Waveshare ESP32-S3-Touch-LCD-4.3
//  PlatformIO (pioarduino) + Arduino-ESP32 3.x / ESP-IDF 5.5 + LVGL 8.3 + esp_lcd RGB (bounce buffer)
//
//  Görev yerleşimi:
//    Çekirdek 1 : Arduino loop() -> LVGL (lv_timer_handler) + arayüz
//    Çekirdek 0 : wifi / solar / cluster görevleri (net.cpp)
//  Ağ görevleri LVGL'e dokunmaz; veri app_state.h üzerinden akar.
// =====================================================================
#include <Arduino.h>
#include <lvgl.h>
#include <esp_heap_caps.h>
#include "config.h"
#include "board.h"
#include "app_state.h"
#include "ui.h"
#include "net.h"
#include "wifi_store.h"
#include "splash.h"
#include "web.h"
#include "cat.h"
#include "contest_cal.h"
#include "reset_log.h"

#define SPLASH_MS 2500   // açılış bayrağı süresi (ağ görevleri bu sırada başlar)

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n=== Telsiz Panosu basliyor ===");
    Serial.printf("PSRAM: %u KB bos\n", (unsigned)(ESP.getFreePsram() / 1024));

    appStateInit();
    settingsLoad();
    resetLogBoot();                       // açılış nedeni: seri log + NVS son 5 açılış (yalnız burada yazılır)
    wifiStoreInit();                     // kayıtlı Wi-Fi listesi (NVS "wifinet")
    contestInit();                       // yarışma takvimi: flash önbelleği + yıldızlar (dahili yığın gerekir)

    if (!boardInit()) Serial.println("[BOARD] Donanim baslatmada hata (log'a bakin)");

    if (!boardLvglInit()) {
        // Çizim tamponu yok: LVGL'i çalıştırmak bellek bozulmasına yol açar.
        // Ağ görevleri başlatılmadan güvenli şekilde dur, logu tekrarla.
        boardSetBacklight(false);
        for (;;) {
            Serial.println("[BOARD] LVGL baslatilamadi, durduruldu. PSRAM ayarini kontrol edin.");
            delay(5000);
        }
    }
    uint32_t t0 = millis();
    lvglLock();
    splashShow();                         // bayrak hemen ekranda
    lvglUnlock();

    netStart();                           // Wi-Fi/NTP/solar/cluster arka planda başlar
    webStart();                           // web görevi Wi-Fi bağlanınca dinlemeye başlar
    catStart();                           // CAT (TS-480): ayarda kapalıysa UART açılmaz

    lvglLock();
    lv_obj_t *mainScr = uiCreate();       // ana arayüz arka planda (ayrı ekran) kurulur
    uint32_t el = millis() - t0;
    splashFinish(mainScr, el >= SPLASH_MS ? 1 : SPLASH_MS - el);
    lvglUnlock();
    Serial.printf("[MEM] Arayuz sonrasi dahili bos %u B, en buyuk blok %u B, PSRAM bos %u KB\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                  (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
}

void loop() {
    lvglLock();
#if defined(SCROLL_BENCH) && SCROLL_BENCH
    const uint32_t t0 = micros();
    uint32_t next = lv_timer_handler();
    scrollBenchHandler(micros() - t0);    // kaydırma ölçümü (ui.cpp, madde 46)
#else
    uint32_t next = lv_timer_handler();   // bir sonraki işe kadar ms
#endif
    if (lv_disp_get_inactive_time(nullptr) < 1000) g_uiBusyMs = millis();   // sat.cpp bekler (madde 46)
    lvglUnlock();
    if (next > 20) next = 20;
    if (next < 2)  next = 2;
    delay(next);
}
