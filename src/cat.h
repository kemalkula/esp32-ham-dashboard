// =====================================================================
//  cat.h — Kenwood TS-480 CAT bağlantısı (README "Sonraki adımlar" 1)
//
//  Ayrı FreeRTOS görevi ("cat", yığını PSRAM'de, çekirdek 0). Kurallar:
//   - Varsayılan KAPALI: AYARLAR/web "CAT (TS-480)" açılmadıkça UART hiç
//     açılmaz; kapatılınca UART kapatılır (uart sürücüsü silinir).
//   - Telsize giden her bayt catSendCmd() -> lib/cat480 catCmdAllowed()
//     izin listesinden geçer: yalnız FA; MD; IF; ID; + FA<11 hane>; MD<n>;
//     Yayına geçirme (TX), güç, anten, menü komutu HİÇBİR koşulda gönderilmez.
//   - Bu görev NVS/flash'a YAZMAZ (yığın PSRAM'de), LVGL'e ve I2C'ye
//     dokunmaz; paylaşılan veri g_dataMutex altında, g_catVersion ile duyurulur.
//   - Telsiz yanıt vermezse durum "Telsiz yanıt vermiyor" olur, görev
//     3 sn'de bir sessizce yeniden dener; arayüz beklemez.
// =====================================================================
#pragma once
#include <stdint.h>
#include "cat480.h"

enum CatLinkState : uint8_t {
    CATS_OFF = 0,      // kapalı (UART kapalı)
    CATS_WAIT,         // UART açık, ilk yanıt bekleniyor
    CATS_OK,           // telsiz yanıt veriyor
    CATS_NOREPLY,      // art arda 3 sorgu yanıtsız
};
extern const char *CAT_STATE_TXT[4];

struct CatView {
    uint8_t   state;       // CatLinkState
    bool      haveSt;      // st geçerli (en az bir IF yanıtı)
    CatStatus st;          // son IF
    uint16_t  id;          // son ID yanıtı (0 = yok); TS-480 = 20
    uint32_t  baud;        // açık hız
    uint32_t  okAtMs;      // son geçerli yanıt (millis)
    uint32_t  polls, replies, errors;
    char      msg[96];     // son olay (QSY sonucu, hata yanıtı ...)
};

extern volatile uint32_t g_catVersion;       // durum/frekans değişince artar

void catStart();                             // netStart'tan sonra (main.cpp)
bool catCopyView(CatView *out);
// Onaylanmış QSY isteği (UI ya da web). mode 0 = modu değiştirme.
// CAT kapalıysa ya da frekans cihaz aralığı dışındaysa false.
// Bant planı denetimi BURADA YAPILMAZ: uyarı onay penceresinde gösterilir
// (kullanıcı kararı 2026-12-06, README "CAT kontrolü").
bool catRequestQsy(uint32_t hz, uint8_t mode);
