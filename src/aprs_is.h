// =====================================================================
//  aprs_is.h — APRS-IS dinleme (README "Sonraki adımlar" 19)
//
//  Varsayılan YALNIZ DİNLEME: "pass -1" ile giriş (doğrulanmamış), sunucuya
//  konum ya da paket GÖNDERİLMEZ. Sunucu filtresi "r/enlem/boylam/yarıçap"
//  + "g/TEMEL*" (çağrımıza gelen mesajlar, madde 32).
//  Madde 32: kullanıcı passcode girdiyse onunla giriş; sunucu "verified"
//  derse YALNIZ numaralı mesajlara ack gönderilir. Gönderilen her satır
//  lib/aprsmsg amsgTxAllowed() kalıbından geçer (konum/mesaj/başka paket YOK).
//  Ayrıştırma lib/aprs (saf, testli). İstasyon tablosu PSRAM'de; görev
//  yığını PSRAM'de; NVS/flash yazımı YOK. Varsayılan KAPALI (Ayarlar).
// =====================================================================
#pragma once
#include <stdint.h>
#include <time.h>
#include "aprs.h"
#include "aprsmsg.h"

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
    bool      passSet;         // passcode girilmiş (giriş onunla)
    int8_t    verified;        // logresp: -1 bilinmiyor, 0 doğrulanmadı, 1 doğrulandı
    uint32_t  acksSent;        // açılıştan beri gönderilen ack
    AprsTable tab;
};

extern volatile uint32_t g_aprsVersion;      // tablo ya da durum değişince
extern volatile bool     g_aprsReconnect;    // ayar değişti: yeniden bağlan

void aprsStart();                            // PSRAM ayırır + görev (netStart)
bool aprsCopyView(AprsView *out);            // ~7.5 KB: çağıran PSRAM'de tutar

// ---- Mesajlar (madde 32): son AMSG_LIST_N, PSRAM, g_dataMutex ----
extern volatile uint32_t g_aprsMsgVersion;   // yeni mesaj / ack durumu değişince
int aprsCopyMsgs(AmsgItem *out, int max);    // en yeni önce; dönen: adet
// Ucuz durum okuma (tüm görünümü kopyalamadan): verified -1/0/1
void aprsLinkInfo(int *verified, uint32_t *acks);
