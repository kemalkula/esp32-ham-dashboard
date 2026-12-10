// rstlog.cpp — yeniden başlama nedeni metinleri ve halka liste (bkz. rstlog.h)
#include "rstlog.h"
#include <string.h>

void rrInit(RrLog &l) {
    memset(&l, 0, sizeof(l));
    l.ver = RR_VER;
}

bool rrSanitize(RrLog &l) {
    if (l.ver != RR_VER || l.n > RR_MAX) { rrInit(l); return false; }
    for (int i = l.n; i < RR_MAX; i++) memset(&l.e[i], 0, sizeof(l.e[i]));
    return true;
}

uint32_t rrEpoch(int64_t now) {
    if (now < RR_MIN_EPOCH || now > 0xFFFFFFFFLL) return 0;
    return (uint32_t)now;
}

void rrPush(RrLog &l, uint8_t reason, int64_t now) {
    rrSanitize(l);
    for (int i = RR_MAX - 1; i > 0; i--) l.e[i] = l.e[i - 1];
    memset(&l.e[0], 0, sizeof(l.e[0]));
    l.e[0].reason = reason;
    l.e[0].epoch = rrEpoch(now);
    if (l.n < RR_MAX) l.n++;
}

const char *rrText(int reason) {
    switch (reason) {
        case 1:  return "Güç verildi";
        case 2:  return "Reset düğmesi / dış reset";
        case 3:  return "Yazılımla yeniden başlatma";
        case 4:  return "Çökme (panik)";
        case 5:  return "Bekçi zamanlayıcı (kesme)";
        case 6:  return "Bekçi zamanlayıcı (görev)";
        case 7:  return "Bekçi zamanlayıcı";
        case 8:  return "Derin uykudan uyanma";
        case 9:  return "Güç düşmesi (brownout)";
        case 10: return "SDIO reset";
        case 11: return "USB reset";
        case 12: return "JTAG reset";
        case 13: return "eFuse hatası";
        case 14: return "Güç dalgalanması";
        case 15: return "İşlemci kilitlendi";
        default: return "Bilinmiyor";
    }
}

bool rrIsFault(int reason) {
    return reason == 4 || reason == 5 || reason == 6 || reason == 7 || reason == 9 ||
           reason == 13 || reason == 14 || reason == 15;
}
