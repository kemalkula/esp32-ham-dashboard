// =====================================================================
//  reset_log.cpp — açılış nedeni + son 5 açılış (NVS "rstlog"/"log" blob)
//
//  NVS'e yalnız açılışta, setup() içinden (loopTask, dahili yığın) bir kez
//  yazılır. Saat henüz senkron değilse kayıt "saat yok" (epoch 0) olur;
//  yazılımla yeniden başlatmada ESP32'nin RTC saati sürdüğü için saat
//  genellikle bilinir. Sonradan güncelleme yapılmaz (sade).
// =====================================================================
#include "reset_log.h"
#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>
#include <time.h>

static RrLog s_log;
static int   s_reason = 0;

void resetLogBoot() {
    s_reason = (int)esp_reset_reason();
    Serial.printf("[RST] Acilis nedeni: %d (%s)\n", s_reason, rrText(s_reason));
    if (rrIsFault(s_reason))
        Serial.println("[RST] UYARI: onceki calisma cokme / bekci / guc sorunuyla bitti");
    rrInit(s_log);
    Preferences p;
    if (!p.begin("rstlog", false)) {
        rrPush(s_log, (uint8_t)s_reason, (int64_t)time(nullptr));
        return;
    }
    if (p.isKey("log") && p.getBytesLength("log") == sizeof(RrLog)) p.getBytes("log", &s_log, sizeof(RrLog));
    rrSanitize(s_log);
    rrPush(s_log, (uint8_t)s_reason, (int64_t)time(nullptr));
    p.putBytes("log", &s_log, sizeof(RrLog));
    p.end();
}

int resetReasonNow() { return s_reason; }

void resetLogCopy(RrLog &out) { out = s_log; }   // açılıştan sonra değişmez: kilit gerekmez
