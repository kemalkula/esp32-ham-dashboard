// autonav.cpp — bkz. autonav.h
#include "autonav.h"

int anNextTab(int cur) {
    if (cur < 0 || cur >= AN_CYCLE_TABS) return -1;
    return (cur + 1) % AN_CYCLE_TABS;
}

uint16_t anClampSec(int sec) {
    if (sec < AN_MIN_SEC) return AN_MIN_SEC;
    if (sec > AN_MAX_SEC) return AN_MAX_SEC;
    return (uint16_t)sec;
}

bool anShouldAdvance(uint32_t sinceSwitchMs, uint32_t sinceTouchMs, uint16_t periodSec, int curTab) {
    if (anNextTab(curTab) < 0) return false;                 // AYARLAR: bekle
    if (sinceTouchMs < AN_TOUCH_PAUSE_MS) return false;      // dokunuldu: 60 sn duraklat
    return sinceSwitchMs >= (uint32_t)anClampSec(periodSec) * 1000UL;
}
