// ui.h — LVGL arayüzü (başlık çubuğu + 5 sekme)
#pragma once
#include <lvgl.h>

// LVGL başlatıldıktan sonra, LVGL kilidi altında bir kez çağrılır.
// Ana arayüzü AYRI bir ekranda kurar (yüklemez) ve döndürür; açılış bayrağı
// bittikten sonra splashFinish() o ekrana geçer. İçeride 250 ms'lik bir
// lv_timer kurar; paylaşılan veriyi o okur.
lv_obj_t *uiCreate();
#if defined(SCROLL_BENCH) && SCROLL_BENCH
void scrollBenchHandler(uint32_t us);   // yalnız ölçüm derlemesi
#endif
