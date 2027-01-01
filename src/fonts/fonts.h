// fonts.h — Türkçe glifli Montserrat Medium fontları (lv_font_conv, 4 bpp)
// Üretim: tools/gen_fonts.ps1 (README "Font üretimi"). Lisans: OFL-Montserrat.txt
//   font_tr_16/20 : ASCII + ° ± · + Türkçe + LVGL simgeleri (LV_SYMBOL_*)
//   font_tr_14    : ASCII + ° ± · © + Türkçe (APRS haritası yer adları)
//   font_tr_24/28 : ASCII + ° ± · + Türkçe
//   font_tr_48    : yalnız 0-9 : - . / ? A-Z ° (YAYILIM, hava sıcaklığı)
// Montserrat BOLD (kalın), yalnız gereken glifler:
//   font_trb_48/28: - . / 0-9 : A-Z (açılış çağrı işareti; SAAT iki saatli görünüm rakamları = 48)
//   font_trb_140  : - 0-9 :         (SAAT tek saat görünümü)
#pragma once
#include <lvgl.h>
LV_FONT_DECLARE(font_tr_14)
LV_FONT_DECLARE(font_tr_16)
LV_FONT_DECLARE(font_tr_20)
LV_FONT_DECLARE(font_tr_24)
LV_FONT_DECLARE(font_tr_28)
LV_FONT_DECLARE(font_tr_48)
LV_FONT_DECLARE(font_trb_28)
LV_FONT_DECLARE(font_trb_48)
LV_FONT_DECLARE(font_trb_140)
