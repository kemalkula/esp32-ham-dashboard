// =====================================================================
//  rstlog.h — Yeniden başlama nedeni metni + son 5 açılışın halka listesi
//             Saf C++ (Arduino'suz), host testli: test/test_webcfg
//
//  Neden kodları ESP-IDF esp_reset_reason_t ile AYNI sayılardır (esp_system.h):
//    0 UNKNOWN, 1 POWERON, 2 EXT, 3 SW, 4 PANIC, 5 INT_WDT, 6 TASK_WDT,
//    7 WDT, 8 DEEPSLEEP, 9 BROWNOUT, 10 SDIO, 11 USB, 12 JTAG, 13 EFUSE,
//    14 PWR_GLITCH, 15 CPU_LOCKUP
//  Liste NVS'te blob olarak durur (src/reset_log.cpp); yazma yalnız
//  açılışta, setup() içinde (dahili yığınlı görev) bir kez.
// =====================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

#define RR_MAX 5
#define RR_VER 1
// Bu tarihten (2024-01-01 UTC) eski saat "saat yok" sayılır (epoch 0)
#define RR_MIN_EPOCH 1704067200LL

struct RrEntry {
    uint8_t  reason;      // esp_reset_reason_t sayısı
    uint8_t  pad[3];
    uint32_t epoch;       // açılış anı (UTC sn); 0 = saat yok (henüz senkron değildi)
};

struct RrLog {
    uint8_t ver;          // RR_VER
    uint8_t n;            // 0..RR_MAX
    uint8_t pad[2];
    RrEntry e[RR_MAX];    // e[0] en yeni
};

void rrInit(RrLog &l);
// NVS'ten okunan blob'u denetle: sürüm/uzunluk bozuksa sıfırla. Dönen: blob geçerliydi.
bool rrSanitize(RrLog &l);
// Yeni açılışı başa ekle (en eski düşer)
void rrPush(RrLog &l, uint8_t reason, int64_t now);
// Açılış saati: geçerli değilse 0
uint32_t rrEpoch(int64_t now);
// Türkçe kısa metin (ekran fontlarında olan harflerle)
const char *rrText(int reason);
// Çökme/bekçi/güç sorunu mu (ekranda uyarı rengi için)
bool rrIsFault(int reason);
