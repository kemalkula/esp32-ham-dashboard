// =====================================================================
//  battery_mon.h — IO6 (J6 "Sensor AD") üzerinden pil gerilimi ölçümü
//  (isteğe bağlı; AYARLAR "Pil ölçümü" kapalıyken IO6 hiç okunmaz)
//  Hesap lib/battery'de (saf, testli); burada yalnız ADC okuma ve zamanlama.
// =====================================================================
#pragma once
#include <Arduino.h>
#include "battery.h"

struct BatInfo {
    bool     enabled;    // ayar açık ve en az bir ölçüm alındı
    int      mv;         // yumuşatılmış pil gerilimi (mV)
    int      pct;        // gösterilen yüzde (histerezisli), -1 yok
    uint8_t  status;     // BatStatus
};

// LVGL görevinden (uiTick, 250 ms) çağrılır; 2 sn'de bir ölçer, dakikada
// bir eğilim örneği alır. enabled=false iken ölçüm yapmaz, durumu sıfırlar.
void    batMonTick(bool enabled);
BatInfo batMonGet();     // kilitli kopya (web görevi de okur)
