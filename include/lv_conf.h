/**
 * lv_conf.h — LVGL v8.3 yapılandırması (Telsiz Panosu)
 * Yalnızca varsayılandan farklı olan ayarlar yazıldı; geri kalanlar
 * lv_conf_internal.h tarafından varsayılan değerle doldurulur.
 */
#if 1 /* Etkin */
#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

/* ---- Renk ---- */
#define LV_COLOR_DEPTH          16      /* RGB565, panel 16 bit veri yolu */
#define LV_COLOR_16_SWAP        0

/* ---- Bellek: LVGL_OBJ_IN_PSRAM 1 ise lv_psram_alloc.h (PSRAM önce,
 *      yer yoksa dahili RAM); 0 ise stdlib malloc. ---- */
#define LV_MEM_CUSTOM           1
/* LVGL_OBJ_IN_PSRAM 1: LVGL'in TÜM ayırmaları (nesneler, stiller, etiket
 * metinleri) PSRAM'e; PSRAM doluysa dahili RAM'e düşer. 2026-12-06'da UYDU,
 * APRS sekmeleri ve yeni ayar bölümleri ~80 küçük nesne ekledi (tahmini
 * ~10-15 KB dahili RAM). Kartta "en düşük dahili boş" 47 KB'ın altına
 * düşerse 1 yapın (README test listesi O, madde 103). Varsayılan 0: kartta
 * denenmeden çizim hızını etkileyebilecek değişiklik açılmadı. */
#ifndef LVGL_OBJ_IN_PSRAM
#define LVGL_OBJ_IN_PSRAM       1
#endif
#if LVGL_OBJ_IN_PSRAM
#define LV_MEM_CUSTOM_INCLUDE   "lv_psram_alloc.h"
#define LV_MEM_CUSTOM_ALLOC     lvPsramMalloc
#define LV_MEM_CUSTOM_FREE      lvPsramFree
#define LV_MEM_CUSTOM_REALLOC   lvPsramRealloc
#else
#define LV_MEM_CUSTOM_INCLUDE   <stdlib.h>
#define LV_MEM_CUSTOM_ALLOC     malloc
#define LV_MEM_CUSTOM_FREE      free
#define LV_MEM_CUSTOM_REALLOC   realloc
#endif

/* ---- Zaman tabanı: esp_timer (mikrosaniye -> milisaniye) ---- */
#define LV_TICK_CUSTOM          1
#define LV_TICK_CUSTOM_INCLUDE  "esp_timer.h"
#define LV_TICK_CUSTOM_SYS_TIME_EXPR ((uint32_t)(esp_timer_get_time() / 1000))

#define LV_DISP_DEF_REFR_PERIOD 40   // 30 ms: kaydirirken PSRAM yetismedi, ekran titredi
#define LV_INDEV_DEF_READ_PERIOD 30
#define LV_DPI_DEF              130

#define LV_USE_LOG              0
#define LV_USE_ASSERT_NULL      1
#define LV_USE_ASSERT_MALLOC    1
#define LV_USE_PERF_MONITOR     0

/* ---- Fontlar ----
 * Yerleşik Montserrat'larda Türkçe glif yok; hepsi KAPALI. Yerine
 * src/fonts/ altındaki Türkçe glifli fontlar (tools/gen_fonts.ps1) kullanılır:
 * font_tr_16/20/24/28 (ASCII + ° ± · + ÇçĞğİıÖöŞşÜü; 16/20'de LV_SYMBOL_*),
 * font_tr_48 yalnız rakam/saat. */
#define LV_FONT_MONTSERRAT_8    0
#define LV_FONT_MONTSERRAT_10   0
#define LV_FONT_MONTSERRAT_12   0
#define LV_FONT_MONTSERRAT_14   0
#define LV_FONT_MONTSERRAT_16   0
#define LV_FONT_MONTSERRAT_18   0
#define LV_FONT_MONTSERRAT_20   0
#define LV_FONT_MONTSERRAT_22   0
#define LV_FONT_MONTSERRAT_24   0
#define LV_FONT_MONTSERRAT_26   0
#define LV_FONT_MONTSERRAT_28   0
#define LV_FONT_MONTSERRAT_30   0
#define LV_FONT_MONTSERRAT_32   0
#define LV_FONT_MONTSERRAT_34   0
#define LV_FONT_MONTSERRAT_36   0
#define LV_FONT_MONTSERRAT_38   0
#define LV_FONT_MONTSERRAT_40   0
#define LV_FONT_MONTSERRAT_42   0
#define LV_FONT_MONTSERRAT_44   0
#define LV_FONT_MONTSERRAT_46   0
#define LV_FONT_MONTSERRAT_48   0
#define LV_FONT_CUSTOM_DECLARE  LV_FONT_DECLARE(font_tr_16) LV_FONT_DECLARE(font_tr_20) \
                                LV_FONT_DECLARE(font_tr_24) LV_FONT_DECLARE(font_tr_28) \
                                LV_FONT_DECLARE(font_tr_48)
#define LV_FONT_DEFAULT         &font_tr_20

/* Ekran klavyesi (ayar düzenleme) ve kaydırıcı/anahtar (otomatik gezinme) */
#define LV_USE_KEYBOARD         1
#define LV_USE_TEXTAREA         1
#define LV_USE_SWITCH           1
#define LV_USE_SLIDER           1
#define LV_USE_DROPDOWN         1
#define LV_USE_QRCODE           1   /* telefondan konum (madde 48) */
#define LV_USE_CANVAS           1   /* açılış bayrağı */

/* ---- Tema ---- */
#define LV_USE_THEME_DEFAULT    1
#define LV_THEME_DEFAULT_DARK   1

/* ---- Kullanılan widget'lar (çoğu varsayılan olarak açık) ---- */
#define LV_USE_TABLE            1
#define LV_USE_BTNMATRIX        1
#define LV_USE_TABVIEW          1
#define LV_USE_MSGBOX           1   /* Yeniden baslat onayi */

#define LV_BUILD_EXAMPLES       0

#endif /* LV_CONF_H */
#endif /* Etkin */
