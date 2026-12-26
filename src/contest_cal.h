// =====================================================================
//  contest_cal.h — DX yarışma takvimi (madde 44): veri deposu, flash
//                  önbelleği, yıldızlar ve hatırlatma. Mantık lib/contest.
//
//  Görevler:
//    "fetch" (PSRAM yığını): contestFetchDue / Begin / End. NVS/flash YOK.
//    LVGL (loop, dahili yığın): contestUiTick, contestStarToggle. NVS (yıldız)
//      ve flash önbelleği YALNIZ buradan yazılır.
//    setup() (dahili yığın): contestInit (önbellek + yıldızlar okunur).
// =====================================================================
#pragma once
#include <Arduino.h>
#include "contest.h"

extern volatile uint32_t g_contestVersion;    // tablo ya da çekim durumu değişince artar

struct ContestInfo {
    bool    haveData;
    int64_t fetchedAt;        // son başarılı çekim (0 = hiç)
    char    err[56];          // boş = son deneme başarılı ya da henüz denenmedi
};

void contestInit();
bool contestCopy(CtTable *out);               // kilitli kopya (yalnız dolu kayıtlar)
void contestInfo(ContestInfo *out);

// Çekim (net.cpp fetchTask)
bool      contestFetchDue(uint32_t nowMs);
CtParser *contestFetchBegin(char *url, size_t n);
void      contestFetchEnd(int httpCode, bool aborted);   // aborted: OTA başladı, hata sayılmaz

// LVGL görevi
void contestUiTick(time_t now);               // 250 ms'de bir: önbellek yazımı (adım adım) + hatırlatma
bool contestStarred(const char *id);
int  contestStarToggle(const char *id);       // 1 eklendi, 0 silindi, -1 liste dolu
int32_t contestLocalOff(int64_t t);           // CtTzOff: o andaki yerel kayma (sn)
