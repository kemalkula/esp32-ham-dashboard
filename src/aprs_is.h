// =====================================================================
//  aprs_is.h — APRS-IS dinleme (README "Sonraki adımlar" 19)
//
//  YALNIZ DİNLEME: "pass -1" ile giriş (doğrulanmamış), sunucuya konum ya
//  da paket GÖNDERİLMEZ. Sunucu filtresi "r/enlem/boylam/yarıçap".
//  Ayrıştırma lib/aprs (saf, testli). İstasyon tablosu PSRAM'de; görev
//  yığını PSRAM'de; NVS/flash yazımı YOK. Varsayılan KAPALI (Ayarlar).
// =====================================================================
#pragma once
#include <stdint.h>
#include <time.h>
#include "aprs.h"

#define APRSIS_HOST "rotate.aprs2.net"
#define APRSIS_PORT 14580

enum AprsIsState : uint8_t { AIS_OFF = 0, AIS_WAIT_WIFI, AIS_CONNECTING, AIS_LOGIN, AIS_ONLINE, AIS_ERROR };
extern const char *AIS_STATE_TXT[6];

struct AprsView {
    uint8_t   state;           // AprsIsState
    char      server[40];      // logresp'teki sunucu adı
    uint32_t  lines, parsed;   // alınan satır / konum çözülen
    time_t    since;           // durum değişim zamanı
    char      err[48];
    AprsTable tab;
};

extern volatile uint32_t g_aprsVersion;      // tablo ya da durum değişince
extern volatile bool     g_aprsReconnect;    // ayar değişti: yeniden bağlan

void aprsStart();                            // PSRAM ayırır + görev (netStart)
bool aprsCopyView(AprsView *out);            // ~7.5 KB: çağıran PSRAM'de tutar
