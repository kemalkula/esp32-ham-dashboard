// =====================================================================
//  splash.h — Açılış ekranı: Türk bayrağı (2893 sayılı Kanun oranları)
//
//  splashShow(): bayrağı PSRAM'deki bir lv_canvas'a çizer, ekrana yükler ve
//  hemen gösterir. splashFinish(next, ms): ms sonra ana ekrana geçer; bayrak
//  ekranı ve canvas tamponu silinir. Ağ görevleri bu sırada arka planda
//  başlamaya devam eder (açılışı uzatmaz). LVGL kilidi altında çağrılır.
// =====================================================================
#pragma once
#include <lvgl.h>

void splashShow();
void splashFinish(lv_obj_t *nextScreen, uint32_t delayMs);
