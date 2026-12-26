// =====================================================================
//  autonav.h — Sekmeler arası otomatik gezinme kararı (saf mantık)
//
//  Döngü: SAAT(0) -> YAYILIM(1) -> DX(2) -> BANT(3) -> UYDU(4) -> APRS(5) ->
//         TAKVİM(6) -> SAAT
//  AYARLAR (7) döngüde yoktur: kullanıcı oradayken gezinme bekler.
//  (2026-12-06: UYDU ve APRS sekmeleri eklendi; önce 4 sekmeydi.
//   2026-12-26: TAKVİM eklendi.)
//  Test: test/test_autonav
// =====================================================================
#pragma once
#include <stdint.h>

#define AN_CYCLE_TABS     7        // döngüdeki sekme sayısı (0..6)
#define AN_MIN_SEC        5
#define AN_MAX_SEC        300
#define AN_DEFAULT_SEC    20
#define AN_TOUCH_PAUSE_MS 60000UL  // dokunmadan sonra bekleme

// Sonraki sekme; cur döngü dışındaysa (AYARLAR) -1 = yerinde kal
int anNextTab(int cur);

// Süre sınırla (5..300 sn)
uint16_t anClampSec(int sec);

// Şimdi geçilmeli mi?
//  sinceSwitchMs : son otomatik/elle sekme değişiminden beri geçen süre
//  sinceTouchMs  : son dokunmadan beri geçen süre (LVGL inactive time)
bool anShouldAdvance(uint32_t sinceSwitchMs, uint32_t sinceTouchMs, uint16_t periodSec, int curTab);
