// =====================================================================
//  ui.cpp — LVGL v8.3 arayüzü: başlık çubuğu + SAAT (+ hava durumu) / YAYILIM /
//           DX CLUSTER / BANT PLANI / AYARLAR sekmeleri. Karanlık tema.
//
//  Metinler UTF-8 Türkçe; fontlar src/fonts (Türkçe glifli Montserrat,
//  tools/gen_fonts.ps1). Bu dosyadaki her şey LVGL görevinde (Arduino loop,
//  çekirdek 1) çalışır. Ağ/web görevleri buraya dokunmaz; değişiklikleri
//  sürüm sayaçlarıyla (g_settingsVersion, g_spotVersion, g_wifiListVersion,
//  g_solarVersion) bildirir, uiTick() bunlara bakıp ekranı tazeler.
// =====================================================================
#include "ui.h"
#include "app_state.h"
#include "station.h"
#include "wifi_store.h"
#include "config.h"
#include "pano_parse.h"
#include "bandplan.h"
#include "dxfilter.h"
#include "spotgeo.h"
#include "autonav.h"
#include "wxparse.h"
#include "opinfo.h"
#include "trkb.h"
#include "dispset.h"
#include "fonts/fonts.h"
#include "board.h"
#include "battery_mon.h"
#include "graymap.h"
#include "satpass.h"
#include "sat.h"
#include "aprs_is.h"
#include "aprsmap.h"
#include "vmap.h"
#include "phone_loc.h"
#include "qth.h"
#include "contest_cal.h"
#include "cat.h"
#include "reset_log.h"
#include "webcfg.h"
#include "ota.h"
#include "otachk.h"
#include "net.h"
#include <lvgl.h>
#include <WiFi.h>
#include <time.h>
#include <esp_heap_caps.h>

#ifndef LOCAL_TZ_SHORT
#define LOCAL_TZ_SHORT "Local"   // eski config.h'ler için (2026-12-07: "TA" -> "Local")
#endif

// AYARLAR ölçümü (madde 46): yalnız -DSCROLL_BENCH ile; normal derlemede kod üretmez
#ifndef SCROLL_BENCH
#define SCROLL_BENCH 0
#endif
#if SCROLL_BENCH
static bool s_benchRun = false;
#endif

// ---- Renkler ----
#define COL_BG       lv_color_hex(0x0B0F14)
#define COL_PANEL    lv_color_hex(0x161C24)
#define COL_TEXT     lv_color_hex(0xE6EDF3)
#define COL_DIM      lv_color_hex(0x8B98A5)
#define COL_ACCENT   lv_color_hex(0x4FC3F7)
#define COL_GOOD     lv_color_hex(0x2E9E44)
#define COL_FAIR     lv_color_hex(0xC99A06)
#define COL_POOR     lv_color_hex(0xC62828)
#define COL_UNKNOWN  lv_color_hex(0x37474F)
#define COL_MENU_ON  lv_color_hex(0x1565C0)

#define TAB_SAAT  0
#define TAB_YAY   1
#define TAB_DX    2
#define TAB_BP    3
#define TAB_SAT   4
#define TAB_APRS  5
#define TAB_CAL   6        // yarışma takvimi (madde 44)
#define TAB_SET   7        // lib/autonav AN_CYCLE_TABS = 7 (AYARLAR gezinmeye girmez)

// ---------------------------------------------------------------------
//  Nesneler
// ---------------------------------------------------------------------
static lv_obj_t *s_main;                 // ana ekran (açılış bayrağından sonra yüklenir)
static lv_obj_t *hdrCall, *hdrLoc, *hdrUtc, *hdrStatus;
static lv_obj_t *clkUtcTime, *clkUtcDate, *clkLocTime, *clkLocDate, *clkInfo, *clkSun;
static lv_obj_t *solVal[5];          // SFI, SSN, A, K, X-ray
static lv_obj_t *solBandDay[SOLAR_BAND_COUNT], *solBandNight[SOLAR_BAND_COUNT];
static lv_obj_t *solInfo;
static void extShowControls(const Settings &s);   // harita/uydu/APRS/bildirim ayarları
static lv_obj_t *dxFilter, *dxMode, *dxCallTa, *dxTable, *dxCount;
static lv_obj_t *dxCat;                  // CAT açıkken: telsiz frekansı/mod + segment satırı
static lv_obj_t *setInfo, *setInfo2, *setTab;
static lv_obj_t *wlBox;                  // AYARLAR > Wi-Fi: kaydırılabilir ağ listesi
static lv_obj_t *s_tabview;
static lv_obj_t *bpBtns, *bpTable, *bpInfo;
static lv_obj_t *s_kb;                   // ortak ekran klavyesi (üst katmanda)
#define KB_H 230                         // klavye yüksekliği (ekranın altı)

// AYARLAR: solda menü, sağda yalnız seçili bölüm. Sekme içeriği 800 x 374 (480 -
// başlık 56 - sekme çubuğu 50); iç boşlukla 792 x 366. Sayfa kaymaz.
#define SET_PAD     4
#define SET_MENU_W  158                                     // 8 düğme x 43 px, 46 px arayla
#define SET_X       (SET_MENU_W + 6)
#define SET_W       (800 - 2 * SET_PAD - SET_X)             // 628
#define SET_H       (480 - 56 - 50 - 2 * SET_PAD)           // 366
#define SET_IN_W    (SET_W - 2 * 8)                         // kart iç genişliği 612 (mkPanel pad 8)
#define SET_KB_VIS  (SET_H + SET_PAD - KB_H)                // klavye açıkken görünen yükseklik 140
enum { SEC_STATION = 0, SEC_SCREEN, SEC_PROP, SEC_WIFI, SEC_APRS, SEC_NOTIFY, SEC_CAT, SEC_SYS, SEC_COUNT };
static lv_obj_t *s_setBtn[SEC_COUNT], *s_setSecObj[SEC_COUNT];
static uint8_t   s_setSec = SEC_STATION; // son seçilen bölüm: yalnız RAM'de

// İstasyon konumu (yön/mesafe için), ayar değişince yenilenir
static double s_myLat = 0, s_myLon = 0;

// ---------------------------------------------------------------------
//  Yardımcılar
// ---------------------------------------------------------------------
static lv_obj_t *mkLabel(lv_obj_t *parent, const lv_font_t *font, lv_color_t col, const char *txt) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, col, 0);
    lv_label_set_text(l, txt);
    return l;
}

static lv_obj_t *mkPanel(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h) {
    lv_obj_t *p = lv_obj_create(parent);
    lv_obj_set_pos(p, x, y);
    lv_obj_set_size(p, w, h);
    lv_obj_set_style_bg_color(p, COL_PANEL, 0);
    lv_obj_set_style_border_width(p, 0, 0);
    lv_obj_set_style_radius(p, 10, 0);
    lv_obj_set_style_pad_all(p, 8, 0);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    return p;
}

static lv_obj_t *mkBtn(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                       const char *txt, lv_event_cb_t cb, lv_color_t col, void *ud = nullptr) {
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, col, 0);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
    lv_obj_t *l = mkLabel(b, &font_tr_20, COL_TEXT, txt);
    lv_obj_center(l);
    return b;
}

static lv_color_t condColor(const char *c) {
    if (!strcasecmp(c, "Good")) return COL_GOOD;
    if (!strcasecmp(c, "Fair")) return COL_FAIR;
    if (!strcasecmp(c, "Poor")) return COL_POOR;
    return COL_UNKNOWN;
}
// hamqsl'in İngilizce koşul adı -> ekranda Türkçe
static const char *condText(const char *c) {
    if (!strcasecmp(c, "Good")) return "İyi";
    if (!strcasecmp(c, "Fair")) return "Orta";
    if (!strcasecmp(c, "Poor")) return "Zayıf";
    return c[0] ? c : "-";
}

static void refreshStationPos() {
    Settings s = settingsGet();
    stationLatLon(s, s_myLat, s_myLon);
}

// ---------------------------------------------------------------------
//  Kaydırma sürüyor mu (madde 46): AYARLAR > Wi-Fi'deki ağ listesi ve tarama
//  penceresi. Parmak, fırlatma ve animasyon hepsi LV_EVENT_SCROLL üretir.
//  Sürerken uiTick'in ağır işleri (DX tablosu, etiketler, flash önbelleği) bekler.
// ---------------------------------------------------------------------
static ScrollHold s_scrollHold;
static void onSetScroll(lv_event_t *) { shMark(s_scrollHold, lv_tick_get()); }
static bool setScrolling() {
    return shActive(s_scrollHold, lv_tick_get(), wlBox && lv_obj_is_scrolling(wlBox));
}

// ---------------------------------------------------------------------
//  Ortak ekran klavyesi (Türkçe Q, lib/trkb)
// ---------------------------------------------------------------------
// lib/trkb simge baytları LVGL ile aynı mı (derleme anında)
static constexpr bool cstrEq(const char *a, const char *b) { return *a == *b && (*a == 0 || cstrEq(a + 1, b + 1)); }
static_assert(cstrEq(TRKB_SYM_BACKSPACE, LV_SYMBOL_BACKSPACE), "trkb simge");
static_assert(cstrEq(TRKB_SYM_NEW_LINE, LV_SYMBOL_NEW_LINE), "trkb simge");
static_assert(cstrEq(TRKB_SYM_KEYBOARD, LV_SYMBOL_KEYBOARD), "trkb simge");
static_assert(cstrEq(TRKB_SYM_LEFT, LV_SYMBOL_LEFT), "trkb simge");
static_assert(cstrEq(TRKB_SYM_RIGHT, LV_SYMBOL_RIGHT), "trkb simge");
static_assert(cstrEq(TRKB_SYM_OK, LV_SYMBOL_OK), "trkb simge");

// Düğme genişlik/bayrakları (LVGL varsayılan klavyesiyle aynı mantık); küçük ve
// büyük harf haritası aynı yapıda olduğundan tek tablo. Satırlar: 14 / 13 / 14 / 5.
#define KB_F   LV_KEYBOARD_CTRL_BTN_FLAGS
#define KB_C   LV_BTNMATRIX_CTRL_CHECKED
#define KB_B(w) (LV_BTNMATRIX_CTRL_POPOVER | (w))
static const lv_btnmatrix_ctrl_t kbCtrlTr[TRKB_BTN_COUNT] = {
    KB_F | 5, KB_B(4), KB_B(4), KB_B(4), KB_B(4), KB_B(4), KB_B(4), KB_B(4), KB_B(4), KB_B(4), KB_B(4), KB_B(4), KB_B(4), KB_C | 7,
    KB_F | 6, KB_B(3), KB_B(3), KB_B(3), KB_B(3), KB_B(3), KB_B(3), KB_B(3), KB_B(3), KB_B(3), KB_B(3), KB_B(3), KB_C | 7,
    KB_C | KB_B(1), KB_C | KB_B(1), KB_B(1), KB_B(1), KB_B(1), KB_B(1), KB_B(1), KB_B(1), KB_B(1), KB_B(1), KB_B(1),
    KB_C | KB_B(1), KB_C | KB_B(1), KB_C | KB_B(1),
    KB_F | 2, KB_C | 2, 6, KB_C | 2, KB_F | 2
};

static void kbHide() {
    if (!s_kb) return;
    lv_keyboard_set_textarea(s_kb, nullptr);
    lv_obj_add_flag(s_kb, LV_OBJ_FLAG_HIDDEN);
    if (setTab) lv_obj_set_y(s_setSecObj[s_setSec], 0);      // yukarı kaydırılan bölüm yerine döner
}

static void kbEvent(lv_event_t *e) {
    lv_event_code_t c = lv_event_get_code(e);
    if (c == LV_EVENT_READY || c == LV_EVENT_CANCEL) kbHide();
}

// Metin kutusuna dokunulunca klavyeyi aç; mod: user_data (lv_keyboard_mode_t)
static void taFocus(lv_event_t *e) {
    lv_obj_t *ta = lv_event_get_target(e);
    lv_keyboard_mode_t mode = (lv_keyboard_mode_t)(uintptr_t)lv_event_get_user_data(e);
    lv_keyboard_set_mode(s_kb, mode);
    lv_keyboard_set_textarea(s_kb, ta);
    lv_obj_clear_flag(s_kb, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_kb);
    // AYARLAR'da klavye (alt 230 px) kutuyu örtecekse bölüm yukarı kaydırılır
    // (lib/dispset setKbShift); kutu zaten görünüyorsa yerinde kalır. Menü kaymaz.
    for (lv_obj_t *o = lv_obj_get_parent(ta); o; o = lv_obj_get_parent(o)) {
        if (o != setTab) continue;
        lv_obj_t *sec = s_setSecObj[s_setSec];
        lv_obj_set_y(sec, -setKbShift(ta->coords.y1 - sec->coords.y1, lv_obj_get_height(ta), SET_KB_VIS));
        break;
    }
}

static lv_obj_t *mkTa(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, const char *title,
                      size_t maxLen, lv_keyboard_mode_t mode) {
    if (title) {
        lv_obj_t *l = mkLabel(parent, &font_tr_16, COL_DIM, title);
        lv_obj_set_pos(l, x, y);
    }
    lv_obj_t *ta = lv_textarea_create(parent);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_max_length(ta, maxLen);
    lv_obj_set_style_text_font(ta, &font_tr_20, 0);
    lv_obj_set_pos(ta, x, y + (title ? 20 : 0));
    lv_obj_set_size(ta, w, 44);
    lv_obj_add_event_cb(ta, taFocus, LV_EVENT_FOCUSED, (void *)(uintptr_t)mode);
    lv_obj_add_event_cb(ta, taFocus, LV_EVENT_CLICKED, (void *)(uintptr_t)mode);
    return ta;
}

// ---------------------------------------------------------------------
//  Başlık çubuğu
// ---------------------------------------------------------------------
// Lokatörü çağrının sağına, taban çizgileri hizalı koy. Etiketin alt kenarı
// ile taban çizgisi arası = font->base_line; alt kenarlar hizalanıp fark kadar
// kaydırılır (font_tr_28: 6, font_tr_20: 5 -> 1 px aşağı).
static void hdrAlignLoc() {
    const lv_font_t *fc = lv_obj_get_style_text_font(hdrCall, 0);
    const lv_font_t *fl = lv_obj_get_style_text_font(hdrLoc, 0);
    lv_obj_update_layout(hdrCall);
    lv_obj_align_to(hdrLoc, hdrCall, LV_ALIGN_OUT_RIGHT_BOTTOM, 10, fl->base_line - fc->base_line);
}

// Üst çubuk yerleşimi (iç alan 776 px): saat iç alan ortası + 40'ta ortalı.
// Sol grup (çağrı + lokatör) saatin en geniş hâlinin solunda, sağ grup
// (durum) sağında kalmalı; aksi hâlde metinler üst üste biner.
static const lv_coord_t HDR_W = 800 - 2 * 12;
static const lv_coord_t HDR_GAP = 12;
static lv_coord_t s_hdrClockHalf = 0;   // "00:00 UTC" genişliğinin yarısı (+pay)

static lv_coord_t hdrTextW(const char *txt, const lv_font_t *f, lv_text_flag_t fl = LV_TEXT_FLAG_NONE) {
    lv_point_t sz;
    lv_txt_get_size(&sz, txt, f, 0, 0, LV_COORD_MAX, fl);
    return sz.x;
}
static lv_coord_t hdrLeftBudget()  { return HDR_W / 2 + 40 - s_hdrClockHalf - HDR_GAP; }
static lv_coord_t hdrRightBudget() { return HDR_W - (HDR_W / 2 + 40 + s_hdrClockHalf + HDR_GAP); }

// Sığmazsa önce lokatör gizlenir, yine sığmazsa çağrı "…" ile kısaltılır.
static void hdrSetCallLoc(const char *call, const char *loc) {
    if (strcmp(lv_label_get_text(hdrCall), call) == 0 && strcmp(lv_label_get_text(hdrLoc), loc) == 0) return;
    lv_label_set_text(hdrCall, call);
    lv_label_set_text(hdrLoc, loc);
    const lv_coord_t budget = hdrLeftBudget();
    const lv_coord_t cw = hdrTextW(call, &font_tr_28);
    const lv_coord_t lw = loc[0] ? hdrTextW(loc, &font_tr_20) : 0;
    if (cw + (lw ? 10 + lw : 0) <= budget) {
        lv_obj_set_width(hdrCall, LV_SIZE_CONTENT);
        if (lw) lv_obj_clear_flag(hdrLoc, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(hdrLoc, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(hdrLoc, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_width(hdrCall, cw <= budget ? LV_SIZE_CONTENT : budget);
    }
    hdrAlignLoc();
}

static void buildHeader(lv_obj_t *scr) {
    lv_obj_t *h = lv_obj_create(scr);
    lv_obj_set_pos(h, 0, 0);
    lv_obj_set_size(h, 800, 56);
    lv_obj_set_style_radius(h, 0, 0);
    lv_obj_set_style_border_width(h, 0, 0);
    lv_obj_set_style_bg_color(h, lv_color_hex(0x10161D), 0);
    lv_obj_set_style_pad_hor(h, 12, 0);
    lv_obj_clear_flag(h, LV_OBJ_FLAG_SCROLLABLE);

    // Saat alanı UTC ve yerel kısa etiketin ("Local") genişi kadar ayrılır: taşma olmasın
    lv_coord_t hw = hdrTextW("00:00 UTC", &font_tr_28), lw = hdrTextW("00:00 " LOCAL_TZ_SHORT, &font_tr_28);
    s_hdrClockHalf = ((hw > lw ? hw : lw) + 1) / 2 + 4;

    hdrCall = mkLabel(h, &font_tr_28, COL_ACCENT, "");
    lv_label_set_long_mode(hdrCall, LV_LABEL_LONG_DOT);   // yalnız genişlik sınırlanınca etkili
    lv_obj_align(hdrCall, LV_ALIGN_LEFT_MID, 0, 0);
    // Lokatör çağrının ~3/4'ü (28 -> 20 px, mevcut fontlardan en yakını),
    // aynı taban çizgisinde: hdrAlignLoc()
    hdrLoc = mkLabel(h, &font_tr_20, COL_ACCENT, "");

    hdrUtc = mkLabel(h, &font_tr_28, COL_TEXT, "--:-- UTC");
    lv_obj_align(hdrUtc, LV_ALIGN_CENTER, 40, 0);

    hdrStatus = mkLabel(h, &font_tr_20, COL_DIM, "");
    lv_label_set_recolor(hdrStatus, true);
    // Saatin sağındaki alanla sınırlı, sağa hizalı; taşarsa soldan kırpılır
    // (en önemli DXC durumu sağda görünür kalır).
    lv_label_set_long_mode(hdrStatus, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(hdrStatus, hdrRightBudget());
    lv_obj_set_style_text_align(hdrStatus, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(hdrStatus, LV_ALIGN_RIGHT_MID, 0, 0);
}

// ---------------------------------------------------------------------
//  SAAT sekmesi
// ---------------------------------------------------------------------
static lv_obj_t *mkClockBlock(lv_obj_t *tab, lv_coord_t x, const char *title, lv_obj_t **timeLbl, lv_obj_t **dateLbl) {
    lv_obj_t *p = mkPanel(tab, x, 0, 375, 168);
    lv_obj_t *t = mkLabel(p, &font_tr_28, COL_DIM, title);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 0);

    *timeLbl = mkLabel(p, &font_trb_48, COL_TEXT, "--:--:--");   // kalın (Montserrat Bold)
    lv_obj_set_width(*timeLbl, 340);
    lv_obj_set_style_text_align(*timeLbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(*timeLbl, LV_ALIGN_CENTER, 0, 0);

    *dateLbl = mkLabel(p, &font_tr_24, COL_DIM, "");
    lv_obj_align(*dateLbl, LV_ALIGN_BOTTOM_MID, 0, 0);
    return p;
}

// ---- Hava durumu paneli (eski bant planı şeridinin yeri) ----
// Open-Meteo verisi net.cpp'de çekilir (g_wx); burada yalnız g_wxVersion
// değişince ya da dakikada bir (yaş/eskime bilgisi için) metinler yazılır.
// Yerleşim (panel içi 744 x 108 px, tümü sabit konum: kırpılma yok):
//   sol  : büyük sıcaklık, durum (renkli), hissedilen
//   orta : en düşük/en yüksek, yağış olasılığı, rüzgar, nem + basınç
//   sağ  : sonraki 4 x 3 saat (saat, sıcaklık, yağış %, renk çubuğu)
//   alt  : son güncelleme / hata + "Open-Meteo" atfı (CC BY 4.0)
#define WX_PANEL_Y   224
#define WX_PANEL_H   124
static lv_obj_t *wxTemp, *wxCond, *wxFeels, *wxRow[4], *wxFoot;
static lv_obj_t *wxHh[WX_HOURS], *wxHt[WX_HOURS], *wxHp[WX_HOURS];

// ---- Hava durumu ikonları (README "Sonraki adımlar" 12) ----
// WMO kodu + is_day -> ikon eşlemesi ve ikonun parçaları lib/wxparse'ta
// (wxIconFor / wxIconParts, testli). Burada parçalar küçük bir LVGL canvas'a
// basit şekillerle (daire, yuvarlak dikdörtgen, çizgi) kenar yumuşatmalı
// çizilir: harici görüntü/font dosyası ve lisansı gerekmez, flash maliyeti
// yalnız bu kod. Canvas tamponu PSRAM'de (44x44 + 4 x 24x24 = ~8.5 KB);
// yalnız ikon değişince yeniden çizilir. Arka plan panel rengiyle doldurulur.
#define WXI_BIG   44
#define WXI_SMALL 24
struct WxIconSlot { lv_obj_t *cv; int size; int shown; };
static WxIconSlot s_icoNow = {nullptr, WXI_BIG, -1};
static WxIconSlot s_icoH[WX_HOURS];

static int icoPx(float u, int S) { return (int)lroundf(u * S); }

static void icoCircle(lv_obj_t *cv, int S, float cx, float cy, float r, lv_color_t c) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c;
    d.radius = LV_RADIUS_CIRCLE;
    float R = r * S;
    if (R < 1.0f) R = 1.0f;
    int x0 = (int)lroundf(cx * S - R), y0 = (int)lroundf(cy * S - R), w = (int)lroundf(2 * R);
    lv_canvas_draw_rect(cv, x0, y0, w, w, &d);
}

static void icoRRect(lv_obj_t *cv, int S, float x0, float y0, float x1, float y1, lv_color_t c) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = c;
    d.radius = LV_RADIUS_CIRCLE;
    lv_canvas_draw_rect(cv, icoPx(x0, S), icoPx(y0, S), icoPx(x1 - x0, S), icoPx(y1 - y0, S), &d);
}

static void icoLine(lv_obj_t *cv, int S, const float *xy, int n, float w, lv_color_t c) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = c;
    d.width = (lv_coord_t)(w * S < 1.5f ? 2 : lroundf(w * S));
    d.round_start = d.round_end = 1;
    lv_point_t p[4];
    for (int i = 0; i < n && i < 4; i++) { p[i].x = icoPx(xy[2 * i], S); p[i].y = icoPx(xy[2 * i + 1], S); }
    lv_canvas_draw_line(cv, p, n, &d);
}

// Bulut: birim genişlikte 3 daire + yuvarlak taban (yükseklik ~0.62 w).
// halo > 0 ise önce aynı şekil arka plan renginde biraz büyük çizilir: arkadaki
// güneş/ay/bulutla arasında ince bir boşluk kalır.
static void icoCloud(lv_obj_t *cv, int S, float ox, float oy, float w, lv_color_t c, float halo) {
    const float A[4][3] = {{0.30f, 0.36f, 0.20f}, {0.58f, 0.28f, 0.26f}, {0.80f, 0.42f, 0.17f}, {0, 0, 0}};
    for (int pass = (halo > 0 ? 0 : 1); pass < 2; pass++) {
        lv_color_t col = pass == 0 ? COL_PANEL : c;
        float h = pass == 0 ? halo : 0;
        for (int i = 0; i < 3; i++)
            icoCircle(cv, S, ox + A[i][0] * w, oy + A[i][1] * w, A[i][2] * w + h, col);
        icoRRect(cv, S, ox + 0.06f * w - h, oy + 0.36f * w - h, ox + 0.96f * w + h, oy + 0.62f * w + h, col);
    }
}

static void icoSun(lv_obj_t *cv, int S, float cx, float cy, float r) {
    const lv_color_t y = lv_color_hex(0xF2C94C);
    for (int i = 0; i < 8; i++) {                      // 8 ışın
        float a = i * 3.14159265f / 4;
        float ca = cosf(a), sa = sinf(a);
        float xy[4] = {cx + ca * r * 1.40f, cy + sa * r * 1.40f, cx + ca * r * 1.85f, cy + sa * r * 1.85f};
        icoLine(cv, S, xy, 2, r * 0.28f, y);
    }
    icoCircle(cv, S, cx, cy, r, y);
}

static void icoMoon(lv_obj_t *cv, int S, float cx, float cy, float r) {
    icoCircle(cv, S, cx, cy, r, lv_color_hex(0xE8E2C8));
    icoCircle(cv, S, cx + 0.45f * r, cy - 0.30f * r, 0.82f * r, COL_PANEL);   // hilal
}

// Bulutun altına yağış (py0: başlangıç y, cx: bulut ortası)
static void icoPrecip(lv_obj_t *cv, int S, uint8_t kind, float cx, float py0) {
    const lv_color_t rain = lv_color_hex(0x4FA3F7), driz = lv_color_hex(0x81D4FA), snow = lv_color_hex(0xF0F4F8);
    const float xs[3] = {cx - 0.18f, cx, cx + 0.18f};
    for (int i = 0; i < 3; i++) {
        float x = xs[i], y = py0 + (i == 1 ? 0.06f : 0.0f);
        bool line = kind == WXP_RAIN || kind == WXP_DRIZZLE || (kind == WXP_SLEET && i != 1);
        if (line) {
            float len = kind == WXP_DRIZZLE ? 0.10f : 0.20f;
            float xy[4] = {x + 0.03f, y, x - 0.03f, y + len};
            icoLine(cv, S, xy, 2, kind == WXP_DRIZZLE ? 0.055f : 0.065f, kind == WXP_DRIZZLE ? driz : rain);
        } else if (kind == WXP_HAIL) {
            if (i == 1) continue;                      // ortada şimşek
            icoCircle(cv, S, x, y + 0.10f, 0.055f, snow);
        } else {                                       // kar (ve karla karışık ortası)
            icoCircle(cv, S, x, y + 0.08f, 0.050f, snow);
        }
    }
}

static void wxIconDraw(WxIconSlot &sl, WxIcon ic) {
    if (!sl.cv || sl.shown == (int)ic) return;
    sl.shown = ic;
    lv_obj_t *cv = sl.cv;
    const int S = sl.size;
    lv_canvas_fill_bg(cv, COL_PANEL, LV_OPA_COVER);
    WxIconParts p = wxIconParts(ic);
    if (p.unknown) {
        lv_draw_label_dsc_t d;
        lv_draw_label_dsc_init(&d);
        d.color = COL_DIM;
        d.font = S >= 40 ? &font_tr_28 : &font_tr_20;
        d.align = LV_TEXT_ALIGN_CENTER;
        lv_canvas_draw_text(cv, 0, (S - lv_font_get_line_height(d.font)) / 2, S, &d, "?");
        return;
    }
    const lv_color_t cloudCol = lv_color_hex(0xC5CED8), cloudDark = lv_color_hex(0x7D8894);
    const bool below = p.precip != WXP_NONE || p.bolt;   // altında yağış/şimşek var
    float cOx = 0.08f, cOy = 0.10f, cW = 0.84f;           // tek bulut, altında yağış yeri
    // Gövde (güneş / ay)
    if (p.body != WXB_NONE) {
        float bx = 0.5f, by = 0.5f, br = 0.25f;
        if (p.cloud == WXCL_SMALL)      { bx = 0.42f; by = 0.40f; br = 0.24f; }
        else if (p.cloud == WXCL_HALF)  { bx = 0.36f; by = 0.34f; br = 0.20f; }
        else if (p.cloud != WXCL_NONE)  { bx = 0.30f; by = 0.26f; br = 0.15f; cOx = 0.18f; cOy = 0.20f; cW = 0.78f; }
        if (p.body == WXB_SUN) icoSun(cv, S, bx, by, br);
        else icoMoon(cv, S, bx, by, p.cloud == WXCL_NONE ? 0.34f : br * 1.2f);
    }
    switch (p.cloud) {
        case WXCL_SMALL:  icoCloud(cv, S, 0.40f, 0.52f, 0.56f, cloudCol, 0.05f); break;
        case WXCL_HALF:   icoCloud(cv, S, 0.18f, 0.38f, 0.78f, cloudCol, 0.05f); break;
        case WXCL_DOUBLE:
            icoCloud(cv, S, 0.02f, 0.14f, 0.70f, cloudDark, 0.0f);
            icoCloud(cv, S, 0.24f, 0.32f, 0.74f, cloudCol, 0.05f);
            break;
        case WXCL_FULL:
            if (p.fog) icoCloud(cv, S, 0.14f, 0.04f, 0.72f, cloudCol, 0.0f);
            else if (!below) icoCloud(cv, S, 0.08f, 0.20f, 0.84f, cloudCol, 0.05f);
            else icoCloud(cv, S, cOx, cOy, cW, cloudCol, p.body != WXB_NONE ? 0.05f : 0.0f);
            break;
        default: break;
    }
    if (p.fog) {
        const lv_color_t f = lv_color_hex(0xB0A999);
        const float L[3][3] = {{0.14f, 0.86f, 0.62f}, {0.22f, 0.94f, 0.76f}, {0.10f, 0.78f, 0.90f}};
        for (int i = 0; i < 3; i++) {
            float xy[4] = {L[i][0], L[i][2], L[i][1], L[i][2]};
            icoLine(cv, S, xy, 2, 0.07f, f);
        }
    }
    float cx = cOx + cW * 0.52f, py0 = cOy + cW * 0.62f + 0.04f;   // bulut alt kenarı
    if (p.precip != WXP_NONE) icoPrecip(cv, S, p.precip, cx, py0);
    if (p.bolt) {
        float xy[8] = {cx + 0.06f, py0 - 0.08f, cx - 0.06f, py0 + 0.10f, cx + 0.05f, py0 + 0.10f, cx - 0.05f, py0 + 0.28f};
        icoLine(cv, S, xy, 4, 0.07f, lv_color_hex(0xFFD54F));
    }
}

static void wxIconCreate(WxIconSlot &sl, lv_obj_t *parent, int size, lv_coord_t x, lv_coord_t y) {
    sl.size = size;
    sl.shown = -1;
    sl.cv = nullptr;
    void *buf = heap_caps_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(size, size), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) buf = malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(size, size));
    if (!buf) return;                                 // ikon yok, panel yine çalışır
    sl.cv = lv_canvas_create(parent);
    lv_canvas_set_buffer(sl.cv, buf, size, size, LV_IMG_CF_TRUE_COLOR);
    lv_obj_set_pos(sl.cv, x, y);
    lv_obj_add_flag(sl.cv, LV_OBJ_FLAG_HIDDEN);       // veri gelince görünür
}

static void wxIconShow(WxIconSlot &sl, bool on, int code = -1, bool day = true) {
    if (!sl.cv) return;
    if (!on) { lv_obj_add_flag(sl.cv, LV_OBJ_FLAG_HIDDEN); return; }
    wxIconDraw(sl, wxIconFor(code, day));
    lv_obj_clear_flag(sl.cv, LV_OBJ_FLAG_HIDDEN);
}

static void buildWeather(lv_obj_t *tab) {
    lv_obj_t *p = mkPanel(tab, 0, WX_PANEL_Y, 760, WX_PANEL_H);   // iç alan 744 x 108

    // Şimdiki durum ikonu (44 px) solda, sıcaklık sağında (y -2..42; durum
    // satırı y 42'de başlar, çakışmaz)
    wxIconCreate(s_icoNow, p, WXI_BIG, 0, -2);
    // font_tr_48 satırı 48 px, rakamlar üstten ~7..41 px: etiket 2 px yukarıda
    // "-12°" ~95 px: x 52..147 < ayraç 218
    wxTemp = mkLabel(p, &font_tr_48, COL_TEXT, "--");
    lv_obj_set_pos(wxTemp, 52, -2);
    wxCond = mkLabel(p, &font_tr_20, COL_DIM, "Bekleniyor...");
    lv_label_set_long_mode(wxCond, LV_LABEL_LONG_DOT);
    lv_obj_set_width(wxCond, 212);
    lv_obj_set_pos(wxCond, 0, 42);
    wxFeels = mkLabel(p, &font_tr_16, COL_DIM, "");
    lv_label_set_long_mode(wxFeels, LV_LABEL_LONG_DOT);
    lv_obj_set_width(wxFeels, 212);
    lv_obj_set_pos(wxFeels, 0, 68);

    for (int i = 0; i < 2; i++) {               // ince ayraçlar
        lv_obj_t *d = lv_obj_create(p);
        lv_obj_remove_style_all(d);
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(d, COL_UNKNOWN, 0);
        lv_obj_set_size(d, 1, 84);
        lv_obj_set_pos(d, i == 0 ? 218 : 478, 0);
    }

    for (int i = 0; i < 4; i++) {
        wxRow[i] = mkLabel(p, &font_tr_16, COL_TEXT, "");
        lv_label_set_long_mode(wxRow[i], LV_LABEL_LONG_DOT);
        lv_obj_set_width(wxRow[i], 248);
        lv_obj_set_pos(wxRow[i], 228, i * 22);
    }

    const lv_coord_t cx = 486, cw = 64;          // 4 x 64 = 256 (486..742)
    for (int i = 0; i < WX_HOURS; i++) {
        wxHh[i] = mkLabel(p, &font_tr_16, COL_DIM, "--:--");
        lv_obj_set_width(wxHh[i], cw);
        lv_obj_set_style_text_align(wxHh[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(wxHh[i], cx + i * cw, 0);
        wxHt[i] = mkLabel(p, &font_tr_20, COL_TEXT, "");
        lv_obj_set_width(wxHt[i], cw);
        lv_obj_set_style_text_align(wxHt[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(wxHt[i], cx + i * cw, 20);
        wxHp[i] = mkLabel(p, &font_tr_16, COL_DIM, "");
        lv_obj_set_width(wxHp[i], cw);
        lv_obj_set_style_text_align(wxHp[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(wxHp[i], cx + i * cw, 46);
        // Küçük ikon (24 px), eski renk çubuğunun yerinde: y 65..89 (alt satır 90'da)
        wxIconCreate(s_icoH[i], p, WXI_SMALL, cx + i * cw + (cw - WXI_SMALL) / 2, 65);
    }

    wxFoot = mkLabel(p, &font_tr_16, COL_DIM, "Hava durumu: Wi-Fi bekleniyor · Open-Meteo");
    lv_label_set_recolor(wxFoot, true);
    lv_label_set_long_mode(wxFoot, LV_LABEL_LONG_DOT);
    lv_obj_set_width(wxFoot, 744);
    lv_obj_set_pos(wxFoot, 0, 90);
}

static void fmtLocalHM(time_t t, char *out, size_t n) {
    struct tm l;
    localtime_r(&t, &l);
    snprintf(out, n, "%02d:%02d", l.tm_hour, l.tm_min);
}

static void updateWeather() {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    WxState w = g_wx;
    xSemaphoreGive(g_dataMutex);
    char buf[128];

    if (w.haveData) {
        const WxData &d = w.d;
        lv_color_t cc = lv_color_hex(wxClassColor(wxCodeClass(d.code)));
        snprintf(buf, sizeof(buf), "%d°", wxRoundTemp(d.temp));
        lv_label_set_text(wxTemp, buf);
        lv_label_set_text(wxCond, wxCodeText(d.code));
        lv_obj_set_style_text_color(wxCond, cc, 0);
        wxIconShow(s_icoNow, true, d.code, d.isDay);
        snprintf(buf, sizeof(buf), "Hissedilen %d°", wxRoundTemp(d.feels));
        lv_label_set_text(wxFeels, buf);

        if (d.dailyValid) snprintf(buf, sizeof(buf), "En düşük %d°  ·  En yüksek %d°", wxRoundTemp(d.tMin), wxRoundTemp(d.tMax));
        else snprintf(buf, sizeof(buf), "En düşük / en yüksek: -");
        lv_label_set_text(wxRow[0], buf);
        if (d.popMax >= 0) snprintf(buf, sizeof(buf), "Yağış olasılığı (bugün) %%%d", d.popMax);
        else snprintf(buf, sizeof(buf), "Yağış olasılığı: -");
        lv_label_set_text(wxRow[1], buf);
        if (d.windKmh >= 0) snprintf(buf, sizeof(buf), "Rüzgar %ld km/s %s", lround(d.windKmh), wxCompass8(d.windDir));
        else snprintf(buf, sizeof(buf), "Rüzgar: -");
        lv_label_set_text(wxRow[2], buf);
        char hum[12] = "-", pr[16] = "-";
        if (d.humidity >= 0) snprintf(hum, sizeof(hum), "%%%d", d.humidity);
        if (d.pressure > 0) snprintf(pr, sizeof(pr), "%ld hPa", lround(d.pressure));
        snprintf(buf, sizeof(buf), "Nem %s  ·  %s", hum, pr);
        lv_label_set_text(wxRow[3], buf);

        for (int i = 0; i < WX_HOURS; i++) {
            if (i >= d.nHours) {
                lv_label_set_text(wxHh[i], "");
                lv_label_set_text(wxHt[i], "");
                lv_label_set_text(wxHp[i], "");
                wxIconShow(s_icoH[i], false);
                continue;
            }
            const WxHour &h = d.hours[i];
            lv_label_set_text(wxHh[i], h.hhmm);
            snprintf(buf, sizeof(buf), "%d°", wxRoundTemp(h.temp));
            lv_label_set_text(wxHt[i], buf);
            if (h.pop >= 0) snprintf(buf, sizeof(buf), "%%%d", h.pop);
            else snprintf(buf, sizeof(buf), "-");
            lv_label_set_text(wxHp[i], buf);
            lv_obj_set_style_text_color(wxHp[i], h.pop >= 50 ? lv_color_hex(0x4FA3F7) : COL_DIM, 0);
            wxIconShow(s_icoH[i], true, h.code, h.isDay);
        }
    }

    // Alt satır: son güncelleme ya da hata; her durumda Open-Meteo atfı
    char err[48];
    strlcpy(err, w.lastError, sizeof(err));
    for (char *c = err; *c; ++c) if (*c == '#') *c = ' ';    // recolor işaretini bozmasın
    char at[8] = "--:--";
    if (w.fetchedAt > 0) fmtLocalHM(w.fetchedAt, at, sizeof(at));
    time_t now = time(nullptr);
    bool stale = w.haveData && g_timeSynced && now - w.fetchedAt > 3600;
    if (!w.lastError[0]) {
        snprintf(buf, sizeof(buf), "Son güncelleme %s%s  ·  Kaynak: Open-Meteo (CC BY 4.0)", at, stale ? " (eski)" : "");
    } else if (w.haveData) {
        snprintf(buf, sizeof(buf), "#C62828 Güncellenemedi: %s#  ·  son veri %s  ·  Open-Meteo", err, at);
    } else if (w.lastTry == 0) {
        snprintf(buf, sizeof(buf), "Hava durumu %s  ·  Open-Meteo",
                 g_wifiState == WS_CONNECTED ? "alınıyor..." : "için Wi-Fi bekleniyor");
    } else {
        snprintf(buf, sizeof(buf), "#C62828 Hava durumu alınamadı: %s#  ·  Open-Meteo", err);
    }
    lv_label_set_text(wxFoot, buf);
}

// ---- Tek saat görünümü (dokununca) ----
// İki saatli görünümde bir bloğa dokununca yalnız o saat 760 x 168'lik panelde
// büyük (font_trb_140, kalın) gösterilir; tekrar dokununca iki saate dönülür.
// Seçim NVS'te (Settings.clockView). Panel iç alanı 744 x 152:
//   başlık  font_tr_20, y -4..20     (üst dolguya 4 px taşar)
//   saat    font_trb_140, satır 103 px, rakam mürekkebi ~0..103 -> y 24..127
//   tarih   font_tr_20, y 132..156   (alt dolguya 4 px taşar)
// "00:00:00" genişliği ~644 px (rakam ~95, ':' ~37 px) < 744.
static lv_obj_t *clkPanUtc, *clkPanLoc, *clkPanBig, *clkBigTitle, *clkBigTime, *clkBigDate;
static uint8_t   s_clkView = CLK_BOTH;
static void updateClock(time_t now);
static void updateHdrClock(time_t now);

static void clkShowView(uint8_t v) {
    s_clkView = clkViewSanitize(v);
    if (s_clkView == CLK_BOTH) {
        lv_obj_add_flag(clkPanBig, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(clkPanUtc, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(clkPanLoc, LV_OBJ_FLAG_HIDDEN);
    } else {
        bool utc = s_clkView == CLK_UTC;
        lv_label_set_text(clkBigTitle, utc ? "UTC" : LOCAL_TZ_LABEL);
        lv_obj_set_style_text_color(clkBigTime, utc ? COL_ACCENT : COL_TEXT, 0);
        lv_obj_add_flag(clkPanUtc, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(clkPanLoc, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(clkPanBig, LV_OBJ_FLAG_HIDDEN);
    }
    updateHdrClock(time(nullptr));               // üst çubuk saati görünüme göre
}

static void onClockTap(lv_event_t *e) {
    uint8_t tapped = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    uint8_t nv = clkViewOnTap(s_clkView, tapped);
    clkShowView(nv);
    updateClock(time(nullptr));                  // yeni panel hemen dolsun
    // Yalnız clockView alanı (madde 33): web'den eşzamanlı kayıt ezilmez
    if (settingsGet().clockView != nv) settingsSetClockView(nv, true);   // NVS: LVGL görevi (dahili yığın)
}

static void buildClockTab(lv_obj_t *tab) {
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
    // Alt dolguyu daralt: hava paneli (y 224..348) sekme içine tam sığsın
    lv_obj_set_style_pad_bottom(tab, 6, 0);
    clkPanUtc = mkClockBlock(tab, 0,   "UTC",          &clkUtcTime, &clkUtcDate);
    clkPanLoc = mkClockBlock(tab, 385, LOCAL_TZ_LABEL, &clkLocTime, &clkLocDate);
    lv_obj_set_style_text_color(clkUtcTime, COL_ACCENT, 0);   // UTC vurgulu renkte
    // Tek saat paneli (başta gizli)
    clkPanBig = mkPanel(tab, 0, 0, 760, 168);
    clkBigTitle = mkLabel(clkPanBig, &font_tr_20, COL_DIM, "UTC");
    lv_obj_align(clkBigTitle, LV_ALIGN_TOP_MID, 0, -4);
    clkBigTime = mkLabel(clkPanBig, &font_trb_140, COL_TEXT, "--:--:--");
    lv_obj_set_width(clkBigTime, 744);
    lv_obj_set_style_text_align(clkBigTime, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(clkBigTime, 0, 20 + (112 - lv_font_get_line_height(&font_trb_140)) / 2);
    clkBigDate = mkLabel(clkPanBig, &font_tr_20, COL_DIM, "");
    lv_obj_align(clkBigDate, LV_ALIGN_BOTTOM_MID, 0, 4);
    lv_obj_add_flag(clkPanBig, LV_OBJ_FLAG_HIDDEN);
    // Dokunma: paneller tıklanabilir (etiketler değil -> olay panele gelir)
    lv_obj_add_flag(clkPanUtc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(clkPanLoc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(clkPanBig, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(clkPanUtc, onClockTap, LV_EVENT_CLICKED, (void *)(uintptr_t)CLK_UTC);
    lv_obj_add_event_cb(clkPanLoc, onClockTap, LV_EVENT_CLICKED, (void *)(uintptr_t)CLK_LOCAL);
    lv_obj_add_event_cb(clkPanBig, onClockTap, LV_EVENT_CLICKED, (void *)(uintptr_t)CLK_BOTH);
    clkInfo = mkLabel(tab, &font_tr_16, COL_DIM, "NTP bekleniyor...");
    lv_obj_align(clkInfo, LV_ALIGN_TOP_MID, 0, 172);
    // Gün doğumu/batımı + gray line (KN40GX ya da ayardaki lokatör)
    clkSun = mkLabel(tab, &font_tr_20, COL_TEXT, "");
    lv_label_set_recolor(clkSun, true);
    lv_label_set_long_mode(clkSun, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(clkSun, 760);
    lv_obj_set_style_text_align(clkSun, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(clkSun, 0, 194);
    buildWeather(tab);
}

static void updateSun(time_t now) {
    Settings s = settingsGet();
    SunInfo si = sunInfoNow(s, now, g_timeSynced);
    if (!si.valid) {
        lv_label_set_text(clkSun, "Gün doğumu/batımı: saat senkron bekleniyor");
        return;
    }
    char buf[200];
    if (si.official.status != SUN_OK) {
        snprintf(buf, sizeof(buf), "%s", si.official.status == SUN_ALWAYS_UP ? "Güneş bugün batmıyor" : "Güneş bugün doğmuyor");
    } else {
        char rl[8], ru[8], sl[8], su[8];
        fmtHHMM(si.official.riseMin, LOCAL_OFFSET_MIN, rl, sizeof(rl));
        fmtHHMM(si.official.riseMin, 0, ru, sizeof(ru));
        fmtHHMM(si.official.setMin, LOCAL_OFFSET_MIN, sl, sizeof(sl));
        fmtHHMM(si.official.setMin, 0, su, sizeof(su));
        const char *gl = si.gl == GL_DAY ? "#2E9E44 GÜNDÜZ#" : si.gl == GL_GRAY ? "#C99A06 GRAY LINE#" : "#4FC3F7 GECE#";
        // Sondaki açı güneşin ufka göre yüksekliğidir (sıcaklık değil): "GECE · Güneş -70°"
        // Genişlik: en kötü durum 760 px'e sığar (test_font_klavye: test_gunes_satiri_genisligi)
        // Yerel etiket ("Local") bir kez başta: iki kez yazılınca 760 px'i aşıyordu (805 px)
        snprintf(buf, sizeof(buf), LOCAL_TZ_SHORT ": Doğuş %s (%sZ) · Batış %s (%sZ) · %s · Güneş %+.0f°",
                 rl, ru, sl, su, gl, si.elev);
    }
    lv_label_set_text(clkSun, buf);
}

// Üst çubuk saati (lib/dispset hdrClockMode): SAAT sekmesinde iki saatli
// görünümde gizli; tek saat görünümünde ekranda olmayan diğer saat (kısa
// etiketli); diğer sekmelerde UTC. Her saniye, sekme değişince (elle ya da
// otomatik gezinme) ve görünüm değişince çağrılır.
static void updateHdrClock(time_t now) {
    if (!hdrUtc || !s_tabview) return;
    bool onClock = lv_tabview_get_tab_act(s_tabview) == TAB_SAAT;
    uint8_t m = hdrClockMode(onClock, s_clkView);
    if (m == HDR_CLK_HIDDEN) {
        lv_obj_add_flag(hdrUtc, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(hdrUtc, LV_OBJ_FLAG_HIDDEN);
    char buf[24];
    const bool loc = m == HDR_CLK_LOCAL;
    if (!g_timeSynced) {
        snprintf(buf, sizeof(buf), "--:-- %s", loc ? LOCAL_TZ_SHORT : "UTC");
    } else {
        struct tm t;
        if (loc) localtime_r(&now, &t); else gmtime_r(&now, &t);
        snprintf(buf, sizeof(buf), "%02d:%02d %s", t.tm_hour, t.tm_min, loc ? LOCAL_TZ_SHORT : "UTC");
    }
    if (strcmp(lv_label_get_text(hdrUtc), buf) != 0) lv_label_set_text(hdrUtc, buf);
}

static void updateClock(time_t now) {
    static const char *days[] = {"Paz", "Pzt", "Sal", "Çar", "Per", "Cum", "Cmt"};
    static time_t lastSun = 0;
    char buf[64];
    if (!g_timeSynced) {
        lv_label_set_text(clkUtcTime, "--:--:--");
        lv_label_set_text(clkLocTime, "--:--:--");
        lv_label_set_text(clkBigTime, "--:--:--");
        lv_label_set_text(clkBigDate, "");
        updateHdrClock(now);
        lv_label_set_text(clkInfo, g_wifiState == WS_CONNECTED ? "NTP bekleniyor..."
                                 : g_wifiState == WS_PORTAL    ? "Wi-Fi kurulumu bekleniyor (portal açık)"
                                                               : "Wi-Fi bağlantısı bekleniyor, saat NTP'den gelecek");
        lv_label_set_text(clkSun, "");
        return;
    }
    struct tm u, l;
    gmtime_r(&now, &u);
    localtime_r(&now, &l);   // TZ: configTzTime(LOCAL_TZ)

    strftime(buf, sizeof(buf), "%H:%M:%S", &u);
    lv_label_set_text(clkUtcTime, buf);
    snprintf(buf, sizeof(buf), "%s %02d.%02d.%04d", days[u.tm_wday], u.tm_mday, u.tm_mon + 1, u.tm_year + 1900);
    lv_label_set_text(clkUtcDate, buf);

    strftime(buf, sizeof(buf), "%H:%M:%S", &l);
    lv_label_set_text(clkLocTime, buf);
    snprintf(buf, sizeof(buf), "%s %02d.%02d.%04d", days[l.tm_wday], l.tm_mday, l.tm_mon + 1, l.tm_year + 1900);
    lv_label_set_text(clkLocDate, buf);

    if (s_clkView != CLK_BOTH) {                 // tek saat paneli
        bool utc = s_clkView == CLK_UTC;
        lv_label_set_text(clkBigTime, lv_label_get_text(utc ? clkUtcTime : clkLocTime));
        lv_label_set_text(clkBigDate, lv_label_get_text(utc ? clkUtcDate : clkLocDate));
    }

    updateHdrClock(now);

    snprintf(buf, sizeof(buf), "Yılın %d. günü  ·  NTP senkron", u.tm_yday + 1);
    lv_label_set_text(clkInfo, buf);

    // Güneş: dakikada bir yeterli (ya da ilk kez)
    if (now - lastSun >= 60 || now < lastSun) {
        lastSun = now;
        updateSun(now);
    }
}

// ---------------------------------------------------------------------
//  YAYILIM sekmesi
// ---------------------------------------------------------------------
// Yerleşim (içerik 776 x ~346):
//   gray line haritası 640x240 (0,0)  |  5 kutucuk x648 w128 h44
//   bant tablosu (0,248) w448 h94     |  bilgi paneli (456,248) w320 h94
// Harita tamponu PSRAM'de (640x240x2 = 300 KB); çizim lib/graymap ile parça
// parça (uiTick başına GM_ROWS_PER_TICK satır), yalnız sekme görünür ve
// ekran açıkken, gmMin dakikada bir.
#define GM_ROWS_PER_TICK 24
static lv_obj_t *gmCanvas, *gmMe, *gmSunDot, *gmInfo;
static uint16_t *s_gmBuf = nullptr;
static GmCtx    *s_gmCtx = nullptr;
static int       s_gmRow = -1;           // sıradaki çizilecek satır; -1 = çizim yok
static uint32_t  s_gmLastMs = 0;
static bool      s_gmEver = false;
static uint8_t   s_gmMin = GM_DEFAULT_MIN;
static time_t    s_gmPending = 0, s_gmDrawnAt = 0;

static lv_obj_t *mkDot(lv_obj_t *parent, int d, lv_color_t fill, lv_color_t border) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, d, d);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(o, fill, 0);
    lv_obj_set_style_border_width(o, 2, 0);
    lv_obj_set_style_border_color(o, border, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    return o;
}

static void gmPlaceDot(lv_obj_t *o, double lat, double lon) {
    int y = gmLatToY(lat), x = gmLonToX(lon);
    if (y < 0 || x < 0) { lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); return; }
    lv_coord_t d = lv_obj_get_width(o);
    lv_obj_set_pos(o, x - d / 2, y - d / 2);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static void gmShowInfo() {
    char b[96];
    if (!s_gmBuf) snprintf(b, sizeof(b), "Harita: PSRAM ayrılamadı");
    else if (!s_gmEver) snprintf(b, sizeof(b), g_timeSynced ? "Harita çiziliyor..." : "Harita: saat bekleniyor");
    else {
        struct tm u;
        gmtime_r(&s_gmDrawnAt, &u);
        snprintf(b, sizeof(b), "Harita %02d:%02d UTC · her %u dk", u.tm_hour, u.tm_min, (unsigned)s_gmMin);
    }
    if (strcmp(lv_label_get_text(gmInfo), b) != 0) lv_label_set_text(gmInfo, b);
}

static void buildSolarTab(lv_obj_t *tab) {
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);

    // --- Gray line haritası ---
    s_gmBuf = (uint16_t *)heap_caps_malloc((size_t)GM_W * GM_H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_gmCtx = (GmCtx *)heap_caps_malloc(sizeof(GmCtx), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (s_gmBuf && s_gmCtx) {
        const uint16_t bg = COL_PANEL.full;
        for (size_t i = 0; i < (size_t)GM_W * GM_H; i++) s_gmBuf[i] = bg;
        gmCanvas = lv_canvas_create(tab);
        lv_canvas_set_buffer(gmCanvas, s_gmBuf, GM_W, GM_H, LV_IMG_CF_TRUE_COLOR);
        lv_obj_set_pos(gmCanvas, 0, 0);
    } else {
        heap_caps_free(s_gmBuf); s_gmBuf = nullptr;
        heap_caps_free(s_gmCtx); s_gmCtx = nullptr;
        gmCanvas = mkPanel(tab, 0, 0, GM_W, GM_H);
        Serial.println("[UI] HATA: harita icin PSRAM ayrilamadi");
    }
    gmSunDot = mkDot(tab, 12, lv_color_hex(0xFFD54F), lv_color_hex(0x5D4037));   // güneşin tepede olduğu nokta
    gmMe     = mkDot(tab, 10, lv_color_hex(0xFF1744), lv_color_white());          // istasyon

    // --- Sağ sütun: 5 kutucuk ---
    static const char *names[5] = {"SFI", "SN", "A", "K", "X-RAY"};
    for (int i = 0; i < 5; i++) {
        lv_obj_t *p = mkPanel(tab, 648, i * 49, 128, 44);
        lv_obj_set_style_pad_hor(p, 8, 0);
        lv_obj_set_style_pad_ver(p, 0, 0);
        lv_obj_t *n = mkLabel(p, &font_tr_16, COL_DIM, names[i]);
        lv_obj_align(n, LV_ALIGN_LEFT_MID, 0, 0);
        solVal[i] = mkLabel(p, &font_tr_28, COL_TEXT, "--");
        lv_obj_align(solVal[i], LV_ALIGN_RIGHT_MID, 0, 0);
    }

    // --- Bant tablosu: sütun = bant, satır = gündüz / gece ---
    static const char *bands[SOLAR_BAND_COUNT] = {"80-40m", "30-20m", "17-15m", "12-10m"};
    const lv_coord_t y0 = 248, lw = 92, cw = 84, gap = 4, rh = 34;
    for (int c = 0; c < SOLAR_BAND_COUNT; c++) {
        lv_obj_t *l = mkLabel(tab, &font_tr_16, COL_DIM, bands[c]);
        lv_obj_set_width(l, cw);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(l, lw + c * (cw + gap), y0);
    }
    static const char *rows[2] = {"GÜNDÜZ", "GECE"};
    for (int r = 0; r < 2; r++) {
        lv_coord_t y = y0 + 22 + r * (rh + gap);
        lv_obj_t *rl = mkLabel(tab, &font_tr_16, COL_DIM, rows[r]);
        lv_obj_set_pos(rl, 0, y + 8);
        for (int c = 0; c < SOLAR_BAND_COUNT; c++) {
            lv_obj_t *cell = mkPanel(tab, lw + c * (cw + gap), y, cw, rh);
            lv_obj_set_style_pad_all(cell, 0, 0);
            lv_obj_set_style_radius(cell, 6, 0);
            lv_obj_t *v = mkLabel(cell, &font_tr_20, COL_TEXT, "-");
            lv_obj_center(v);
            if (r == 0) solBandDay[c] = v; else solBandNight[c] = v;
        }
    }

    // --- Bilgi paneli ---
    lv_obj_t *ip = mkPanel(tab, 456, 248, 320, 94);
    lv_obj_set_style_pad_all(ip, 6, 0);
    solInfo = mkLabel(ip, &font_tr_16, COL_DIM, "Veri bekleniyor...");
    lv_label_set_long_mode(solInfo, LV_LABEL_LONG_CLIP);
    lv_obj_set_size(solInfo, 308, 60);
    gmInfo = mkLabel(ip, &font_tr_16, COL_ACCENT, "");
    lv_obj_align(gmInfo, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    gmShowInfo();
}

// uiTick'ten (250 ms). Yalnız YAYILIM görünür ve ekran açıkken çizer.
static bool s_scrOffGm = false;          // scrSetOff yazar (tanım aşağıda)
static void gmTick() {
    if (!s_gmBuf || !s_gmCtx) return;
    if (lv_scr_act() != s_main || s_scrOffGm || lv_tabview_get_tab_act(s_tabview) != TAB_YAY) return;
    if (s_gmRow < 0) {
        if (!g_timeSynced) { gmShowInfo(); return; }
        uint32_t nowMs = lv_tick_get();
        if (!gmDue(nowMs, s_gmLastMs, s_gmEver, s_gmMin)) return;
        s_gmPending = time(nullptr);
        gmPrepare(*s_gmCtx, s_gmPending);
        s_gmLastMs = nowMs;
        s_gmRow = 0;
    }
    int y1 = s_gmRow + GM_ROWS_PER_TICK;
    if (y1 > GM_H) y1 = GM_H;
    gmRenderRows(*s_gmCtx, s_gmRow, y1, s_gmBuf + (size_t)s_gmRow * GM_W);
    s_gmRow = y1;
    if (s_gmRow >= GM_H) {               // bitti: tek seferde ekrana
        s_gmRow = -1;
        s_gmEver = true;
        s_gmDrawnAt = s_gmPending;
        lv_obj_invalidate(gmCanvas);
        gmPlaceDot(gmSunDot, s_gmCtx->sun.decDeg, s_gmCtx->sun.subLonDeg);
        gmPlaceDot(gmMe, s_myLat, s_myLon);
        gmShowInfo();
    }
}
static void setTile(int i, const char *txt, lv_color_t col) {
    lv_label_set_text(solVal[i], txt);
    lv_obj_set_style_text_color(solVal[i], col, 0);
}

static void updateSolar() {
    xSemaphoreTake(g_dataMutex, portMAX_DELAY);
    SolarData s = g_solar;
    xSemaphoreGive(g_dataMutex);

    char buf[200];
    if (s.valid) {
        if (s.sfiValid) {
            snprintf(buf, sizeof(buf), "%d", s.sfi);
            setTile(0, buf, s.sfi >= 120 ? COL_GOOD : (s.sfi >= 90 ? COL_FAIR : COL_POOR));
        } else setTile(0, "--", COL_DIM);
        if (s.ssnValid) {
            snprintf(buf, sizeof(buf), "%d", s.ssn);
            setTile(1, buf, COL_TEXT);
        } else setTile(1, "--", COL_DIM);
        if (s.aValid) {
            snprintf(buf, sizeof(buf), "%d", s.aIndex);
            setTile(2, buf, s.aIndex < 10 ? COL_GOOD : (s.aIndex < 30 ? COL_FAIR : COL_POOR));
        } else setTile(2, "--", COL_DIM);
        if (s.kValid) {
            snprintf(buf, sizeof(buf), "%d", s.kIndex);
            setTile(3, buf, s.kIndex <= 3 ? COL_GOOD : (s.kIndex == 4 ? COL_FAIR : COL_POOR));
        } else setTile(3, "--", COL_DIM);
        char x = s.xray[0];
        // 48 px font yalnız rakam, '.', '-', '?', A B C M X içerir (X-ray sınıfları)
        setTile(4, s.xray[0] ? s.xray : "--", (x == 'X' || x == 'M') ? COL_POOR : (x == 'C' ? COL_FAIR : COL_GOOD));

        for (int r = 0; r < SOLAR_BAND_COUNT; r++) {
            lv_label_set_text(solBandDay[r], condText(s.bandDay[r]));
            lv_obj_set_style_bg_color(lv_obj_get_parent(solBandDay[r]), condColor(s.bandDay[r]), 0);
            lv_label_set_text(solBandNight[r], condText(s.bandNight[r]));
            lv_obj_set_style_bg_color(lv_obj_get_parent(solBandNight[r]), condColor(s.bandNight[r]), 0);
        }
    }
    char fetched[24] = "-";
    if (s.fetchedAt) {
        struct tm u;
        gmtime_r(&s.fetchedAt, &u);
        strftime(fetched, sizeof(fetched), "%H:%M UTC", &u);
    }
    snprintf(buf, sizeof(buf), "Veri: %s\nhamqsl.com · çekim %s · %d dk\n%s%s",
             s.updated[0] ? s.updated : "-", fetched, SOLAR_REFRESH_MIN,
             s.lastError[0] ? "Durum: " : "Durum: OK", s.lastError);
    lv_label_set_text(solInfo, buf);
}

// ---------------------------------------------------------------------
//  DX CLUSTER sekmesi
// ---------------------------------------------------------------------
static DxFilter s_dxf;
static const char *filterMap[] = {"HEPSİ", "160", "80", "60", "40", "30", "20", "17", "15", "12", "10",
                                  "6", "4", "2", "70cm", ""};
static const char *modeMap[] = {"HEPSİ", "CW", "SSB", "DİJİTAL", "FT8", ""};   // DxMode sırasıyla
#define DX_COLS 8
#define DX_REFRESH_MS 1000              // tablo en çok saniyede bir yeniden kurulur
static bool     s_dxDirty = true;
static uint32_t s_dxLastBuild = 0;
static uint32_t s_spotVerSeen = 0xFFFFFFFF;
static Spot    *s_dxBuf = nullptr;      // halkanın kopyası (PSRAM)
static int16_t  s_dxRowIdx[SPOT_RING];  // tablo satırı-1 -> s_dxBuf indeksi (QSY dokunuşu)
static int      s_dxRows = 0;

// Önce eşleşen satırları say, satır sayısını BİR kez ayarla, sonra doldur.
static void rebuildSpotTable() {
    if (!s_dxBuf) s_dxBuf = (Spot *)heap_caps_malloc(SPOT_RING * sizeof(Spot), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_dxBuf) return;
    int n = spotRingCopy(s_dxBuf, SPOT_RING);           // en yeni üstte
    static uint8_t pass[SPOT_RING];
    int matches = 0;
    for (int i = 0; i < n; i++) {
        pass[i] = dxSpotPasses(s_dxBuf[i], s_dxf) ? 1 : 0;
        matches += pass[i];
    }
    lv_table_set_row_cnt(dxTable, matches + 1);

    char buf[24];
    int row = 1;
    for (int i = 0; i < n && row <= matches; i++) {
        if (!pass[i]) continue;
        const Spot &s = s_dxBuf[i];
        SpotGeo g;
        spotGeoOf(s, s_myLat, s_myLon, g);
        lv_table_set_cell_value(dxTable, row, 0, s.timeZ);
        snprintf(buf, sizeof(buf), "%.1f", s.freqKHz);
        lv_table_set_cell_value(dxTable, row, 1, buf);
        lv_table_set_cell_value(dxTable, row, 2, s.dx);
        lv_table_set_cell_value(dxTable, row, 3, g.ctyPfx);
        if (g.ok) fmtBearingDist(g.bearing, g.km, buf, sizeof(buf));
        else strcpy(buf, "-");
        lv_table_set_cell_value(dxTable, row, 4, buf);
        lv_table_set_cell_value(dxTable, row, 5, bpTagOfKHz(s.freqKHz));   // R1 segment etiketi
        lv_table_set_cell_value(dxTable, row, 6, s.spotter);
        lv_table_set_cell_value(dxTable, row, 7, s.comment);
        s_dxRowIdx[row - 1] = (int16_t)i;
        row++;
    }
    char cnt[48];
    s_dxRows = row - 1;
    snprintf(cnt, sizeof(cnt), "%d / %d spot", matches, n);
    lv_label_set_text(dxCount, cnt);
    s_dxDirty = false;
    s_dxLastBuild = lv_tick_get();
}

static void onFilter(lv_event_t *e) {
    lv_obj_t *bm = lv_event_get_target(e);
    uint16_t id = lv_btnmatrix_get_selected_btn(bm);
    if (id == LV_BTNMATRIX_BTN_NONE) return;
    // "HEPSİ" düğmesi dahili olarak "ALL" (bandOfKHz ile karşılaştırma)
    if (id == 0) strcpy(s_dxf.band, "ALL");
    else strlcpy(s_dxf.band, lv_btnmatrix_get_btn_text(bm, id), sizeof(s_dxf.band));
    rebuildSpotTable();
    lv_obj_scroll_to_y(dxTable, 0, LV_ANIM_OFF);
}

static void onModeFilter(lv_event_t *e) {
    lv_obj_t *bm = lv_event_get_target(e);
    uint16_t id = lv_btnmatrix_get_selected_btn(bm);
    if (id == LV_BTNMATRIX_BTN_NONE || id >= DXM_COUNT) return;
    s_dxf.mode = (DxMode)id;
    rebuildSpotTable();
    lv_obj_scroll_to_y(dxTable, 0, LV_ANIM_OFF);
}

static void onCallFilter(lv_event_t *e) {
    lv_obj_t *ta = lv_event_get_target(e);
    strlcpy(s_dxf.call, lv_textarea_get_text(ta), sizeof(s_dxf.call));
    rebuildSpotTable();
}

static void onCallClear(lv_event_t *) {
    lv_textarea_set_text(dxCallTa, "");          // VALUE_CHANGED -> onCallFilter
    kbHide();
}

// ---------------------------------------------------------------------
//  CAT (Kenwood TS-480): DX spotuna dokun -> onaylı QSY (README "CAT kontrolü")
//  Kullanıcı kararı (2026-12-06): FA/MD hiçbir frekans için ENGELLENMEZ;
//  onay penceresi her QSY'de gelir, kurala uymayan hedefte (AYARLAR "Bant dışı
//  QSY uyarısı" açıksa) ek uyarı satırı gösterilir. Yayına geçirme komutu yok.
// ---------------------------------------------------------------------
static uint32_t s_qsyHz = 0;
static uint8_t  s_qsyMode = 0;

// Dış kaynaklı metni (cluster/APRS çağrı adı) recolor etiketine güvenle koy
static void copyNoRecolor(char *dst, size_t n, const char *src) {
    strlcpy(dst, src, n);
    for (char *c = dst; *c; ++c) if (*c == '#') *c = ' ';
}

static void onQsyConfirm(lv_event_t *e) {
    lv_obj_t *mbox = lv_event_get_current_target(e);
    if (lv_msgbox_get_active_btn(mbox) == 0 && s_qsyHz) {    // "Evet"
        if (!catRequestQsy(s_qsyHz, s_qsyMode))
            notifyPost(NF_SYS, "QSY gönderilemedi: CAT kapalı");
    }
    s_qsyHz = 0;
    lv_msgbox_close_async(mbox);
}

static void onInfoClose(lv_event_t *e) { lv_msgbox_close_async(lv_event_get_current_target(e)); }

static lv_obj_t *mkMsgbox(const char *title, const char *txt, const char **btns, lv_event_cb_t cb, lv_coord_t w) {
    lv_obj_t *mbox = lv_msgbox_create(nullptr, title, txt, btns, false);
    lv_obj_set_width(mbox, w);
    lv_obj_set_style_text_font(mbox, &font_tr_20, 0);
    lv_label_set_recolor(lv_msgbox_get_text(mbox), true);
    lv_obj_set_height(lv_msgbox_get_btns(mbox), 60);
    lv_obj_add_event_cb(mbox, cb, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_center(mbox);
    return mbox;
}

static void onDxTableClick(lv_event_t *e) {
    uint16_t row, col;
    lv_table_get_selected_cell(lv_event_get_target(e), &row, &col);
    if (row == LV_TABLE_CELL_NONE || row == 0 || row > s_dxRows || !s_dxBuf) return;
    Settings cs = settingsGet();
    if (!cs.catOn) return;                     // CAT kapalı: dokunuş eskisi gibi hiçbir şey yapmaz
    int idx = s_dxRowIdx[row - 1];
    if (idx < 0 || idx >= SPOT_RING) return;
    const Spot sp = s_dxBuf[idx];              // kopya: tablo arada yeniden kurulabilir
    uint32_t hz = (uint32_t)llround((double)sp.freqKHz * 100.0) * 10u;   // 10 Hz'e yuvarla
    char f[16], txt[400], dx[sizeof(sp.dx)];
    catFmtFreq(hz, f, sizeof(f));
    copyNoRecolor(dx, sizeof(dx), sp.dx);
    static const char *okBtn[] = {"Tamam", ""};
    if (!catRigCanTune(hz)) {
        snprintf(txt, sizeof(txt), "%s  %s MHz\n\nTS-480 bu frekansı ayarlayamaz\n(cihaz aralığı 0,03-60 MHz).", dx, f);
        mkMsgbox("QSY", txt, okBtn, onInfoClose, 520);
        return;
    }
    uint8_t mode = catModeForSpot(hz, (uint8_t)dxModeOf(sp.freqKHz, sp.comment));
    CatView v;
    catCopyView(&v);
    size_t k = snprintf(txt, sizeof(txt), "DX: %s\nFrekans: %s MHz\nMod: %s\n\nTelsiz bu frekansa ayarlansın mı?",
                        dx, f, catModeName(mode));
    CatQsyWarn w = catQsyCheck(hz);
    if (cs.catWarn && w != CAT_QSY_OK && k < sizeof(txt))
        k += snprintf(txt + k, sizeof(txt) - k, "\n\n#FFB300 %s#", catQsyWarnText(w));
    if (v.state != CATS_OK && k < sizeof(txt))
        snprintf(txt + k, sizeof(txt) - k, "\n\n#8B98A5 Not: %s.#", v.state == CATS_NOREPLY ? "telsiz şu an yanıt vermiyor" : "telsiz bağlantısı kuruluyor");
    s_qsyHz = hz;
    s_qsyMode = mode;
    static const char *btns[] = {"Evet", "Hayır", ""};
    mkMsgbox("QSY (TS-480)", txt, btns, onQsyConfirm, 600);
}

static void buildDxTab(lv_obj_t *tab) {
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(tab, 6, 0);
    dxFilterInit(s_dxf);

    dxFilter = lv_btnmatrix_create(tab);
    lv_btnmatrix_set_map(dxFilter, filterMap);
    lv_btnmatrix_set_btn_ctrl_all(dxFilter, LV_BTNMATRIX_CTRL_CHECKABLE);
    lv_btnmatrix_set_one_checked(dxFilter, true);
    lv_btnmatrix_set_btn_ctrl(dxFilter, 0, LV_BTNMATRIX_CTRL_CHECKED);
    lv_btnmatrix_set_btn_width(dxFilter, 0, 2);     // "HEPSİ"
    lv_btnmatrix_set_btn_width(dxFilter, 14, 2);    // "70cm"
    lv_obj_set_size(dxFilter, 680, 50);
    lv_obj_set_pos(dxFilter, 0, 0);
    lv_obj_set_style_text_font(dxFilter, &font_tr_16, 0);
    lv_obj_set_style_pad_all(dxFilter, 4, 0);
    lv_obj_set_style_pad_gap(dxFilter, 4, 0);
    lv_obj_add_event_cb(dxFilter, onFilter, LV_EVENT_VALUE_CHANGED, nullptr);

    dxCount = mkLabel(tab, &font_tr_16, COL_DIM, "0 spot");
    lv_obj_set_pos(dxCount, 688, 14);

    // 2. satır: çağrı işareti filtresi (alt dize) + mod filtresi
    lv_obj_t *cl = mkLabel(tab, &font_tr_16, COL_DIM, "Çağrı:");
    lv_obj_set_pos(cl, 2, 68);
    dxCallTa = mkTa(tab, 56, 56, 170, nullptr, 15, LV_KEYBOARD_MODE_TEXT_UPPER);
    lv_textarea_set_placeholder_text(dxCallTa, "ör. JA");
    lv_textarea_set_accepted_chars(dxCallTa, TRKB_ACCEPT_CALL);   // Türkçe harf çağrıda olmaz
    lv_obj_add_event_cb(dxCallTa, onCallFilter, LV_EVENT_VALUE_CHANGED, nullptr);
    mkBtn(tab, 232, 56, 50, 44, LV_SYMBOL_CLOSE, onCallClear, lv_color_hex(0x37474F));

    lv_obj_t *ml = mkLabel(tab, &font_tr_16, COL_DIM, "Mod:");
    lv_obj_set_pos(ml, 292, 68);
    dxMode = lv_btnmatrix_create(tab);
    lv_btnmatrix_set_map(dxMode, modeMap);
    lv_btnmatrix_set_btn_ctrl_all(dxMode, LV_BTNMATRIX_CTRL_CHECKABLE);
    lv_btnmatrix_set_one_checked(dxMode, true);
    lv_btnmatrix_set_btn_ctrl(dxMode, 0, LV_BTNMATRIX_CTRL_CHECKED);
    lv_btnmatrix_set_btn_width(dxMode, 3, 2);       // "DİJİTAL"
    lv_obj_set_size(dxMode, 430, 48);
    lv_obj_set_pos(dxMode, 340, 54);
    lv_obj_set_style_text_font(dxMode, &font_tr_16, 0);
    lv_obj_set_style_pad_all(dxMode, 4, 0);
    lv_obj_set_style_pad_gap(dxMode, 4, 0);
    lv_obj_add_event_cb(dxMode, onModeFilter, LV_EVENT_VALUE_CHANGED, nullptr);

    dxTable = lv_table_create(tab);
    lv_obj_set_pos(dxTable, 0, 106);
    lv_obj_set_size(dxTable, 776, 254);
    lv_table_set_col_cnt(dxTable, DX_COLS);
    // ÜLKE: cty.dat birincil öneki; YÖN/MESAFE: istasyon lokatöründen büyük daire
    // (spot yorumunda lokatör varsa o kullanılır); SEG: IARU R1 segmenti
    static const lv_coord_t widths[DX_COLS] = {58, 88, 120, 58, 116, 50, 104, 182};
    static const char *heads[DX_COLS] = {"UTC", "kHz", "DX", "ÜLKE", "YÖN/MESAFE", "SEG", "SPOTTER", "YORUM"};
    for (int c = 0; c < DX_COLS; c++) {
        lv_table_set_col_width(dxTable, c, widths[c]);
        lv_table_set_cell_value(dxTable, 0, c, heads[c]);
    }
    lv_obj_set_style_text_font(dxTable, &font_tr_16, LV_PART_ITEMS);
    lv_obj_set_style_pad_ver(dxTable, 6, LV_PART_ITEMS);
    lv_obj_set_style_pad_hor(dxTable, 4, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(dxTable, COL_PANEL, LV_PART_ITEMS);
    lv_obj_set_style_border_color(dxTable, lv_color_hex(0x263039), LV_PART_ITEMS);
    lv_obj_add_event_cb(dxTable, onDxTableClick, LV_EVENT_VALUE_CHANGED, nullptr);

    // CAT satırı (yalnız CAT açıkken görünür; tablo 30 px aşağı kayar)
    dxCat = mkLabel(tab, &font_tr_16, COL_TEXT, "");
    lv_label_set_recolor(dxCat, true);
    lv_label_set_long_mode(dxCat, LV_LABEL_LONG_DOT);
    lv_obj_set_width(dxCat, 776);
    lv_obj_set_pos(dxCat, 2, 110);
    lv_obj_add_flag(dxCat, LV_OBJ_FLAG_HIDDEN);
}

static CatView  s_catView;               // LVGL görevindeki kopya (~150 B)
static uint32_t s_catVerSeen = 0xFFFFFFFF;
static bool     s_catShown = false;

static void dxShowCat(bool on) {
    if (on == s_catShown) return;
    s_catShown = on;
    if (on) { lv_obj_clear_flag(dxCat, LV_OBJ_FLAG_HIDDEN); lv_obj_set_pos(dxTable, 0, 136); lv_obj_set_size(dxTable, 776, 224); }
    else    { lv_obj_add_flag(dxCat, LV_OBJ_FLAG_HIDDEN);   lv_obj_set_pos(dxTable, 0, 106); lv_obj_set_size(dxTable, 776, 254); }
}

// Başlık çubuğu için kısa CAT metni (recolor); kapalıyken boş
static void catHeaderText(char *out, size_t n) {
    out[0] = 0;
    if (s_catView.state == CATS_OFF) return;
    if (s_catView.state == CATS_OK && s_catView.haveSt) {
        uint32_t hz = s_catView.st.hz;
        snprintf(out, n, "#%s %lu.%03lu %s#  ", s_catView.st.tx ? "FF5252" : "4FC3F7",
                 (unsigned long)(hz / 1000000UL), (unsigned long)(hz / 1000UL % 1000UL), catModeName(s_catView.st.mode));
    } else {
        snprintf(out, n, "#%s CAT#  ", s_catView.state == CATS_NOREPLY ? "C62828" : "C99A06");
    }
}

static void catTick() {
    if (g_catVersion == s_catVerSeen) return;
    s_catVerSeen = g_catVersion;
    if (!catCopyView(&s_catView)) return;
    dxShowCat(s_catView.state != CATS_OFF);
    if (s_catView.state == CATS_OFF) return;
    char b[256];
    if (s_catView.state == CATS_OK && s_catView.haveSt) {
        char f[16];
        catFmtFreq(s_catView.st.hz, f, sizeof(f));
        const BpBand *bd = nullptr;
        const BpSegment *sg = bpFind(s_catView.st.hz / 1000.0, &bd);
        char seg[140];
        if (sg) snprintf(seg, sizeof(seg), "%s %s: %s  ·  TR: %s", bd->name, sg->tag, sg->usage, bpTrLabel(sg->loHz, sg->hiHz));
        else if (bd) snprintf(seg, sizeof(seg), "%s (planda tanımsız aralık)", bd->name);
        else snprintf(seg, sizeof(seg), "#FFB300 bant planı dışı#");
        snprintf(b, sizeof(b), "#4FC3F7 TS-480: %s MHz %s#%s  ·  %s", f, catModeName(s_catView.st.mode),
                 s_catView.st.tx ? "  #FF5252 YAYINDA#" : "", seg);
    } else if (s_catView.state == CATS_NOREPLY) {
        snprintf(b, sizeof(b), "#C62828 TS-480: Telsiz yanıt vermiyor# (%lu baud) · yeniden deneniyor",
                 (unsigned long)s_catView.baud);
    } else {
        snprintf(b, sizeof(b), "#C99A06 TS-480: bağlanıyor (%lu baud)...#", (unsigned long)s_catView.baud);
    }
    if (strcmp(lv_label_get_text(dxCat), b) != 0) lv_label_set_text(dxCat, b);
}

static void pollSpots() {
    if (g_spotVersion != s_spotVerSeen) {
        s_spotVerSeen = g_spotVersion;
        s_dxDirty = true;
    }
    // Yoğun akışta (ör. RBN) her spotta değil, en çok DX_REFRESH_MS'de bir kur
    if (s_dxDirty && lv_tick_elaps(s_dxLastBuild) >= DX_REFRESH_MS) rebuildSpotTable();
}

// ---------------------------------------------------------------------
//  BANT PLANI sekmesi (IARU Region 1; veri: lib/bandplan)
// ---------------------------------------------------------------------
#define BP_MAX_TAB_BANDS 16
static const char *bpBtnMap[BP_MAX_TAB_BANDS + 1];
static uint8_t     bpBtnBand[BP_MAX_TAB_BANDS];     // düğme -> bpBandAt indeksi

static void showBand(size_t bi) {
    const BpBand *bd = bpBandAt(bi);
    if (!bd) return;
    char a[16], b[16], info[300];
    char tr[160] = "";
    size_t trLen = 0;
    for (size_t t = 0; t < bpTrCount(); t++) {
        const BpTrRange *r = bpTrAt(t);
        if (r->hiHz <= bd->loHz || r->loHz >= bd->hiHz) continue;
        bpFmtMHz(r->loHz, a, sizeof(a));
        bpFmtMHz(r->hiHz, b, sizeof(b));
        int w = snprintf(tr + trLen, sizeof(tr) - trLen, "%s%s-%s%s",
                         trLen ? ", " : "", a, b, r->status == 'S' ? "(S)" : "");
        if (w < 0 || (size_t)w >= sizeof(tr) - trLen) break;
        trLen += (size_t)w;
    }
    if (!trLen) snprintf(tr, sizeof(tr), "tahsis yok");
    bpFmtMHz(bd->loHz, a, sizeof(a));
    bpFmtMHz(bd->hiHz, b, sizeof(b));
    char marks[64] = "";
    for (size_t m = 0; m < bpMarkCount(); m++) {
        const BpMark *mk = bpMarkAt(m);
        if (mk->hz < bd->loHz || mk->hz > bd->hiHz) continue;
        char f[16];
        bpFmtMHz(mk->hz, f, sizeof(f));
        snprintf(marks, sizeof(marks), "   %s %s (%s, plan dışı)", mk->text, f, mk->source);
    }
    const char *sb = bpSsbSideband(bd);
    snprintf(info, sizeof(info), "%s R1 %s-%s  SSB: %s  TR: %s%s", bd->name, a, b,
             sb ? sb : "yok", tr, marks);
    lv_label_set_text(bpInfo, info);

    lv_table_set_row_cnt(bpTable, bd->segCount + 1);       // bir kez
    char bw[8], rng[40];
    for (uint16_t k = 0; k < bd->segCount; k++) {
        const BpSegment *sg = bpSegmentAt(bd->firstSeg + k);
        bpFmtMHz(sg->loHz, a, sizeof(a));
        if (sg->loHz == sg->hiHz) snprintf(rng, sizeof(rng), "%s", a);
        else { bpFmtMHz(sg->hiHz, b, sizeof(b)); snprintf(rng, sizeof(rng), "%s-%s", a, b); }
        bpFmtBw(sg->bwHz, bw, sizeof(bw));
        lv_table_set_cell_value(bpTable, k + 1, 0, rng);
        lv_table_set_cell_value(bpTable, k + 1, 1, bw);
        lv_table_set_cell_value(bpTable, k + 1, 2, sg->tag);
        lv_table_set_cell_value(bpTable, k + 1, 3, bpTrLabel(sg->loHz, sg->hiHz));
        lv_table_set_cell_value(bpTable, k + 1, 4, sg->usage);
    }
    lv_obj_scroll_to_y(bpTable, 0, LV_ANIM_OFF);
}

static void onBandBtn(lv_event_t *e) {
    lv_obj_t *bm = lv_event_get_target(e);
    uint16_t id = lv_btnmatrix_get_selected_btn(bm);
    if (id == LV_BTNMATRIX_BTN_NONE || id >= BP_MAX_TAB_BANDS) return;
    showBand(bpBtnBand[id]);
}

static void buildBandPlanTab(lv_obj_t *tab) {
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(tab, 6, 0);

    size_t n = 0;
    for (size_t i = 0; i < bpBandCount() && n < BP_MAX_TAB_BANDS; i++) {
        const BpBand *bd = bpBandAt(i);
        if (!bd->tabVisible) continue;
        bpBtnMap[n] = bd->btn;
        bpBtnBand[n] = (uint8_t)i;
        n++;
    }
    bpBtnMap[n] = "";

    bpBtns = lv_btnmatrix_create(tab);
    lv_btnmatrix_set_map(bpBtns, bpBtnMap);
    lv_btnmatrix_set_btn_ctrl_all(bpBtns, LV_BTNMATRIX_CTRL_CHECKABLE);
    lv_btnmatrix_set_one_checked(bpBtns, true);
    if (n > 0) lv_btnmatrix_set_btn_width(bpBtns, n - 1, 2);   // "70cm" daha geniş
    lv_obj_set_size(bpBtns, 776, 50);
    lv_obj_set_pos(bpBtns, 0, 0);
    lv_obj_set_style_text_font(bpBtns, &font_tr_16, 0);
    lv_obj_set_style_pad_all(bpBtns, 4, 0);
    lv_obj_set_style_pad_gap(bpBtns, 4, 0);
    lv_obj_add_event_cb(bpBtns, onBandBtn, LV_EVENT_VALUE_CHANGED, nullptr);

    bpInfo = mkLabel(tab, &font_tr_16, COL_DIM, "");
    lv_label_set_long_mode(bpInfo, LV_LABEL_LONG_SCROLL_CIRCULAR);   // 70cm TR listesi uzun
    lv_obj_set_width(bpInfo, 776);
    lv_obj_set_pos(bpInfo, 4, 54);

    bpTable = lv_table_create(tab);
    lv_obj_set_pos(bpTable, 0, 76);
    lv_obj_set_size(bpTable, 776, 280);
    lv_table_set_col_cnt(bpTable, 5);
    static const lv_coord_t widths[5] = {186, 62, 58, 86, 384};
    static const char *heads[5] = {"MHz", "BW", "TÜR", "TR", "KULLANIM"};
    for (int c = 0; c < 5; c++) {
        lv_table_set_col_width(bpTable, c, widths[c]);
        lv_table_set_cell_value(bpTable, 0, c, heads[c]);
    }
    lv_obj_set_style_text_font(bpTable, &font_tr_16, LV_PART_ITEMS);
    lv_obj_set_style_pad_ver(bpTable, 5, LV_PART_ITEMS);
    lv_obj_set_style_pad_hor(bpTable, 5, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(bpTable, COL_PANEL, LV_PART_ITEMS);
    lv_obj_set_style_border_color(bpTable, lv_color_hex(0x263039), LV_PART_ITEMS);

    for (size_t k = 0; k < n; k++) {
        if (!strcmp(bpBtnMap[k], "20")) {
            lv_btnmatrix_set_btn_ctrl(bpBtns, k, LV_BTNMATRIX_CTRL_CHECKED);
            showBand(bpBtnBand[k]);
            break;
        }
    }
}

// ---------------------------------------------------------------------
//  UYDU sekmesi (README 18)
// ---------------------------------------------------------------------
// Yerleşim: durum satırı (y0) | başlık (y26) | geçiş listesi (0,48) 520x298,
// GEO paneli (528,26) 248x190, bilgi paneli (528,224) 248x122.
// Liste lv_table değil: sütun başına TEK etiket, metin PSRAM'de
// (lv_label_set_text_static) -> LVGL yığınından (dahili RAM) hücre ayrılmaz.
#define SAT_ROW_H  28
#define SAT_COLS   6
#define SAT_TXT_CAP 2048
static const lv_coord_t SAT_COLW[SAT_COLS] = {128, 92, 52, 56, 150, 32};
static lv_obj_t *satStatus, *satList, *satCol[SAT_COLS], *satGeoName, *satGeoVal, *satInfo;
static char     *s_satTxt[SAT_COLS + 3];          // sütunlar + GEO ad/değer + bilgi (PSRAM)
static SatView  *s_satView = nullptr;             // PSRAM kopya
static uint8_t   s_satRowIdx[SAT_PASS_MAX];
static int       s_satRows = 0;
static bool      s_satDirty = true;

static void onSatListClick(lv_event_t *) {
    lv_indev_t *in = lv_indev_get_act();
    if (!in) return;
    lv_point_t pt;
    lv_indev_get_point(in, &pt);
    lv_area_t a;
    lv_obj_get_content_coords(satList, &a);
    int row = (pt.y - a.y1 + lv_obj_get_scroll_y(satList)) / SAT_ROW_H;
    if (row < 0 || row >= s_satRows) return;
    Settings s = settingsGet();
    s.satRem ^= (1UL << s_satRowIdx[row]);         // hatırlatma aç/kapa (uydu başına)
    settingsApply(s);                               // LVGL görevi (dahili yığın): NVS güvenli
    s_satDirty = true;
}

static void buildSatTab(lv_obj_t *tab) {
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
    s_satView = (SatView *)heap_caps_calloc(1, sizeof(SatView), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    for (int i = 0; i < SAT_COLS + 3; i++) {
        s_satTxt[i] = (char *)heap_caps_calloc(1, SAT_TXT_CAP, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_satTxt[i]) s_satView = nullptr;      // biri bile yoksa sekme boş kalır
    }
    satStatus = mkLabel(tab, &font_tr_16, COL_DIM, "");
    lv_label_set_long_mode(satStatus, LV_LABEL_LONG_DOT);
    lv_obj_set_width(satStatus, 776);
    static const char *heads[SAT_COLS] = {"UYDU", "AOS " LOCAL_TZ_SHORT, "SÜRE", "TEPE", "YÖN (AOS>TEPE>LOS)", LV_SYMBOL_BELL};
    lv_coord_t x = 8;
    for (int c = 0; c < SAT_COLS; c++) {
        lv_obj_t *h = mkLabel(tab, &font_tr_16, COL_DIM, heads[c]);
        lv_obj_set_pos(h, x, 26);
        x += SAT_COLW[c];
    }
    satList = mkPanel(tab, 0, 48, 520, 298);
    lv_obj_set_style_pad_all(satList, 4, 0);
    lv_obj_set_style_pad_left(satList, 8, 0);
    lv_obj_add_flag(satList, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(satList, LV_DIR_VER);
    lv_obj_add_event_cb(satList, onSatListClick, LV_EVENT_CLICKED, nullptr);
    x = 0;
    for (int c = 0; c < SAT_COLS; c++) {
        satCol[c] = mkLabel(satList, &font_tr_16, c == 0 ? COL_TEXT : COL_TEXT, "");
        lv_obj_set_style_text_line_space(satCol[c], SAT_ROW_H - font_tr_16.line_height, 0);
        lv_label_set_long_mode(satCol[c], LV_LABEL_LONG_CLIP);
        lv_obj_set_width(satCol[c], SAT_COLW[c] - 4);
        lv_obj_set_pos(satCol[c], x, 2);
        x += SAT_COLW[c];
    }
    lv_label_set_recolor(satCol[1], true);
    lv_obj_set_style_text_color(satCol[5], COL_FAIR, 0);

    lv_obj_t *gp = mkPanel(tab, 528, 26, 248, 190);
    lv_obj_t *gt = mkLabel(gp, &font_tr_16, COL_ACCENT, "Yerli GEO: azimut / yükseklik");
    lv_obj_set_pos(gt, 0, 0);
    satGeoName = mkLabel(gp, &font_tr_16, COL_TEXT, "");
    lv_obj_set_style_text_line_space(satGeoName, 8, 0);
    lv_obj_set_pos(satGeoName, 0, 26);
    satGeoVal = mkLabel(gp, &font_tr_16, COL_TEXT, "");
    lv_obj_set_style_text_line_space(satGeoVal, 8, 0);
    lv_obj_set_style_text_align(satGeoVal, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_width(satGeoVal, 120);
    lv_obj_set_pos(satGeoVal, 112, 26);

    lv_obj_t *ip = mkPanel(tab, 528, 224, 248, 122);
    satInfo = mkLabel(ip, &font_tr_16, COL_DIM, "");
    lv_label_set_long_mode(satInfo, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(satInfo, 232);
}

static void fmtHM(char *b, size_t n, int64_t t, const struct tm &today) {
    time_t tt = (time_t)t;
    struct tm l;
    localtime_r(&tt, &l);
    snprintf(b, n, "%02d:%02d%s", l.tm_hour, l.tm_min, l.tm_yday != today.tm_yday ? " +1" : "");
}

static void updateSatTab() {
    if (!s_satView || !satCopyView(s_satView)) {
        lv_label_set_text(satStatus, "Uydu geçişleri: PSRAM ayrılamadı");
        return;
    }
    const SatView &v = *s_satView;
    Settings s = settingsGet();
    time_t now = time(nullptr);
    struct tm today;
    localtime_r(&now, &today);

    char *t[SAT_COLS];
    size_t k[SAT_COLS] = {0};
    for (int c = 0; c < SAT_COLS; c++) { t[c] = s_satTxt[c]; t[c][0] = 0; }
    s_satRows = 0;
    for (int i = 0; i < v.nPass && s_satRows < SAT_PASS_MAX; i++) {
        const SatPassRow &r = v.pass[i];
        if (r.p.los < (int64_t)now || !spSatEnabled(r.idx, s.satGrp, s.satOn)) continue;
        const SatInfo &si = SAT_CATALOG[r.idx];
        const char *nl = s_satRows ? "\n" : "";
        char a[32];
        bool live = r.p.inProgress || r.p.aos <= (int64_t)now;
        if (live) snprintf(a, sizeof(a), "#2E9E44 ŞİMDİ#");
        else fmtHM(a, sizeof(a), r.p.aos, today);
        k[0] += snprintf(t[0] + k[0], SAT_TXT_CAP - k[0], "%s%s%s", nl, si.name, si.uncertain ? " ?" : "");
        k[1] += snprintf(t[1] + k[1], SAT_TXT_CAP - k[1], "%s%s", nl, a);
        k[2] += snprintf(t[2] + k[2], SAT_TXT_CAP - k[2], "%s%d dk", nl, (int)((r.p.los - r.p.aos + 30) / 60));
        k[3] += snprintf(t[3] + k[3], SAT_TXT_CAP - k[3], "%s%.0f°", nl, (double)r.p.maxEl);
        k[4] += snprintf(t[4] + k[4], SAT_TXT_CAP - k[4], "%s%s > %s > %s", nl, spCompass8(r.p.azAos),
                         spCompass8(r.p.azMax), spCompass8(r.p.azLos));
        k[5] += snprintf(t[5] + k[5], SAT_TXT_CAP - k[5], "%s%s", nl, (s.satRem & (1UL << r.idx)) ? LV_SYMBOL_BELL : " ");
        s_satRowIdx[s_satRows++] = r.idx;
        for (int c = 0; c < SAT_COLS; c++) if (k[c] >= SAT_TXT_CAP) k[c] = SAT_TXT_CAP - 1;
    }
    if (!s_satRows) {
        snprintf(t[0], SAT_TXT_CAP, "%s", v.nTleOk == 0 ? "TLE bekleniyor (Celestrak)..."
                                          : v.computing ? "Hesaplanıyor..."
                                          : "24 saatte uygun geçiş yok");
        lv_label_set_long_mode(satCol[0], LV_LABEL_LONG_WRAP);
        lv_obj_set_width(satCol[0], 480);
    } else {
        lv_label_set_long_mode(satCol[0], LV_LABEL_LONG_CLIP);
        lv_obj_set_width(satCol[0], SAT_COLW[0] - 4);
    }
    for (int c = 0; c < SAT_COLS; c++) lv_label_set_text_static(satCol[c], t[c]);

    // GEO (çanak yönü) ve şu an yukarıda olan LEO
    char *gn = s_satTxt[SAT_COLS], *gv = s_satTxt[SAT_COLS + 1], *inf = s_satTxt[SAT_COLS + 2];
    size_t a = 0, b = 0, c = 0;
    gn[0] = gv[0] = inf[0] = 0;
    for (int i = 0; i < SAT_COUNT; i++) {
        const SatInfo &si = SAT_CATALOG[i];
        if (si.group != SG_GEO || !spSatEnabled(i, s.satGrp, s.satOn)) continue;
        const char *nl = a ? "\n" : "";
        a += snprintf(gn + a, SAT_TXT_CAP - a, "%s%s", nl, si.name);
        if (v.lookOk[i]) b += snprintf(gv + b, SAT_TXT_CAP - b, "%s%s%.0f° / %.0f°", nl, v.geoApprox[i] ? "~" : "",
                                       (double)v.az[i], (double)v.el[i]);
        else b += snprintf(gv + b, SAT_TXT_CAP - b, "%s-", nl);
    }
    if (!a) snprintf(gn, SAT_TXT_CAP, "(grup kapalı)");
    lv_label_set_text_static(satGeoName, gn);
    lv_label_set_text_static(satGeoVal, gv);
    c += snprintf(inf + c, SAT_TXT_CAP - c, "Şimdi yukarıda:");
    int up = 0;
    for (int i = 0; i < SAT_COUNT; i++) {
        if (SAT_CATALOG[i].group == SG_GEO || !v.lookOk[i] || v.el[i] <= 0 || !spSatEnabled(i, s.satGrp, s.satOn)) continue;
        c += snprintf(inf + c, SAT_TXT_CAP - c, "%s %s %.0f° %s", up ? "," : "", SAT_CATALOG[i].name, (double)v.el[i],
                      spCompass8(v.az[i]));
        up++;
        if (c > 200) break;
    }
    if (!up) c += snprintf(inf + c, SAT_TXT_CAP - c, " yok");
    snprintf(inf + c, SAT_TXT_CAP - c, "\nSatıra dokun: " LV_SYMBOL_BELL " hatırlatma\n(%u dk önce, bildirim şeridi)", (unsigned)s.satRmin);
    lv_label_set_text_static(satInfo, inf);

    char st[160];
    char ft[16] = "-";
    if (v.tleFetchedAt) {
        struct tm u;
        gmtime_r(&v.tleFetchedAt, &u);
        snprintf(ft, sizeof(ft), "%02d:%02d UTC", u.tm_hour, u.tm_min);
    }
    snprintf(st, sizeof(st), "TLE %u/%d (Celestrak %s) · en düşük tepe %u° · 24 saat%s%s%s", (unsigned)v.nTleOk,
             SAT_COUNT, ft, (unsigned)s.satEl, v.computing ? " · hesaplanıyor..." : "", v.err[0] ? " · son hata: " : "",
             v.err);
    if (strcmp(lv_label_get_text(satStatus), st) != 0) lv_label_set_text(satStatus, st);
    s_satDirty = false;
}

// uiTick'ten: yalnız UYDU sekmesi açıkken; veri, ayar ya da dakika değişince
static void satTick(time_t now) {
    static uint32_t verSeen = 0xFFFFFFFF, setSeen = 0xFFFFFFFF;
    static time_t   minSeen = 0;
    if (lv_tabview_get_tab_act(s_tabview) != TAB_SAT) { s_satDirty = true; return; }
    if (g_satVersion != verSeen || g_settingsVersion != setSeen || now / 60 != minSeen) s_satDirty = true;
    if (!s_satDirty) return;
    verSeen = g_satVersion;
    setSeen = g_settingsVersion;
    minSeen = now / 60;
    updateSatTab();
}

// ---------------------------------------------------------------------
//  APRS sekmesi (README 19)
// ---------------------------------------------------------------------
// Yerleşim: durum (y0, w 640) + sıralama düğmesi (656,0) | başlık (y26) |
// liste (0,48) 776x298. Sütun başına tek etiket, metin PSRAM'de.
#define APRS_COLS 7
#define APRS_TXT_CAP 4096
static const lv_coord_t APRS_COLW[APRS_COLS] = {124, 112, 84, 84, 78, 58, 220};
static lv_obj_t *aprsStatus, *aprsList, *aprsCol[APRS_COLS], *aprsSortLbl;
static lv_obj_t *aprsSortBtn, *aprsViewLbl, *aprsHead[APRS_COLS];
static char     *s_aprsTxt[APRS_COLS];
static AprsView *s_aprsView = nullptr;
static bool      s_aprsByDist = true, s_aprsDirty = true;
static bool      s_aprsMapMode = false;      // liste / harita (RAM'de; açılışta liste)
// Madde 32: mesajlar görünümü (liste/harita yerine; "Geri" ile dönülür)
#define AMSG_TXT_CAP 6144
static bool      s_aprsMsgMode = false;
static lv_obj_t *aprsMsgBtnLbl, *aprsViewBtn, *aprsMsgPanel, *aprsMsgHead, *aprsMsgLbl;
static char     *s_amsgTxt = nullptr;         // PSRAM
static AmsgItem *s_amsgItems = nullptr;       // PSRAM (AMSG_LIST_N)
static uint32_t  s_amsgSeen = 0xFFFFFFFF;
static void updateAprsMsgs();
static void amShowMode();                    // APRS haritası (aşağıda)
static void amBuild(lv_obj_t *tab);
static void showObj(lv_obj_t *o, bool on);

static void onAprsSort(lv_event_t *) {
    s_aprsByDist = !s_aprsByDist;
    lv_label_set_text(aprsSortLbl, s_aprsByDist ? "Mesafe" : "Son duyulan");
    s_aprsDirty = true;
}

static void onAprsView(lv_event_t *) {
    s_aprsMapMode = !s_aprsMapMode;
    amShowMode();
    s_aprsDirty = true;
}

static void onAprsMsgs(lv_event_t *) {
    s_aprsMsgMode = !s_aprsMsgMode;
    amShowMode();
    s_amsgSeen = 0xFFFFFFFF;                 // görünür olunca hemen yenile
    s_aprsDirty = true;
}

static void buildAprsTab(lv_obj_t *tab) {
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
    s_aprsView = (AprsView *)heap_caps_calloc(1, sizeof(AprsView), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    for (int i = 0; i < APRS_COLS; i++) {
        s_aprsTxt[i] = (char *)heap_caps_calloc(1, APRS_TXT_CAP, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!s_aprsTxt[i]) s_aprsView = nullptr;
    }
    aprsStatus = mkLabel(tab, &font_tr_16, COL_DIM, "");
    lv_label_set_long_mode(aprsStatus, LV_LABEL_LONG_DOT);
    lv_obj_set_width(aprsStatus, 386);
    lv_obj_t *mb = mkBtn(tab, 396, -4, 120, 28, "", onAprsMsgs, lv_color_hex(0x00695C));
    aprsMsgBtnLbl = lv_obj_get_child(mb, 0);
    lv_obj_set_style_text_font(aprsMsgBtnLbl, &font_tr_16, 0);
    lv_label_set_text(aprsMsgBtnLbl, "Mesajlar");
    lv_obj_t *vb = mkBtn(tab, 526, -4, 120, 28, "", onAprsView, lv_color_hex(0x1565C0));
    aprsViewBtn = vb;
    aprsViewLbl = lv_obj_get_child(vb, 0);
    lv_obj_set_style_text_font(aprsViewLbl, &font_tr_16, 0);
    lv_label_set_text(aprsViewLbl, "Harita");
    aprsSortBtn = mkBtn(tab, 656, -4, 120, 28, "", onAprsSort, lv_color_hex(0x37474F));
    aprsSortLbl = lv_obj_get_child(aprsSortBtn, 0);
    lv_obj_set_style_text_font(aprsSortLbl, &font_tr_16, 0);
    lv_label_set_text(aprsSortLbl, "Mesafe");
    static const char *heads[APRS_COLS] = {"ÇAĞRI", "TÜR", "MESAFE", "YÖN", "HIZ", "SON", "YORUM"};
    lv_coord_t x = 8;
    for (int c = 0; c < APRS_COLS; c++) {
        aprsHead[c] = mkLabel(tab, &font_tr_16, COL_DIM, heads[c]);
        lv_obj_set_pos(aprsHead[c], x, 26);
        x += APRS_COLW[c];
    }
    aprsList = mkPanel(tab, 0, 48, 776, 298);
    lv_obj_set_style_pad_all(aprsList, 4, 0);
    lv_obj_set_style_pad_left(aprsList, 8, 0);
    lv_obj_add_flag(aprsList, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(aprsList, LV_DIR_VER);
    x = 0;
    for (int c = 0; c < APRS_COLS; c++) {
        aprsCol[c] = mkLabel(aprsList, &font_tr_16, c == 6 ? COL_DIM : COL_TEXT, "");
        lv_obj_set_style_text_line_space(aprsCol[c], SAT_ROW_H - font_tr_16.line_height, 0);
        lv_label_set_long_mode(aprsCol[c], LV_LABEL_LONG_CLIP);
        lv_obj_set_width(aprsCol[c], APRS_COLW[c] - 4);
        lv_obj_set_pos(aprsCol[c], x, 2);
        x += APRS_COLW[c];
    }
    lv_label_set_recolor(aprsCol[0], true);
    // Mesajlar paneli (madde 32): başta gizli; metin PSRAM'de, recolor KAPALI
    s_amsgTxt = (char *)heap_caps_calloc(1, AMSG_TXT_CAP, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_amsgItems = (AmsgItem *)heap_caps_calloc(AMSG_LIST_N, sizeof(AmsgItem), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    aprsMsgPanel = mkPanel(tab, 0, 30, 776, 316);
    lv_obj_set_style_pad_all(aprsMsgPanel, 8, 0);
    lv_obj_add_flag(aprsMsgPanel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(aprsMsgPanel, LV_DIR_VER);
    aprsMsgHead = mkLabel(aprsMsgPanel, &font_tr_16, COL_DIM, "");
    lv_label_set_long_mode(aprsMsgHead, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(aprsMsgHead, 750);
    aprsMsgLbl = mkLabel(aprsMsgPanel, &font_tr_20, COL_TEXT, "");
    lv_label_set_long_mode(aprsMsgLbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(aprsMsgLbl, 750);
    lv_obj_set_pos(aprsMsgLbl, 0, 44);
    lv_obj_add_flag(aprsMsgPanel, LV_OBJ_FLAG_HIDDEN);
    amBuild(tab);                            // harita görünümünün sağ paneli (başta gizli)
}

// Mesaj listesi (madde 32): en yeni üstte. Metin lib/aprsmsg'de süzüldü
// (font dışı -> '?'); etikette recolor kapalı olduğundan '#' güvenli.
static void updateAprsMsgs() {
    if (!s_amsgTxt || !s_amsgItems) { lv_label_set_text(aprsMsgHead, "Mesajlar: PSRAM ayrılamadı"); return; }
    s_amsgSeen = g_aprsMsgVersion;
    Settings s = settingsGet();
    int ver;
    uint32_t acks;
    aprsLinkInfo(&ver, &acks);
    char head[200];
    snprintf(head, sizeof(head), "Çağrınıza (%s, tüm SSID'ler) gelen APRS mesajları · %s · %u ack", s.callsign,
             !s.aprsOn ? "APRS-IS kapalı" : amsgModeText(aprsPassGet() >= 0, ver), (unsigned)acks);
    lv_label_set_text(aprsMsgHead, head);
    int n = aprsCopyMsgs(s_amsgItems, AMSG_LIST_N);
    size_t k = 0;
    s_amsgTxt[0] = 0;
    for (int i = 0; i < n && k < AMSG_TXT_CAP - 1; i++) {
        const AmsgItem &m = s_amsgItems[i];
        char ts[24];
        if (m.t > 0) {
            time_t tt = (time_t)m.t;
            struct tm l;
            localtime_r(&tt, &l);
            snprintf(ts, sizeof(ts), "%02d.%02d %02d:%02d", l.tm_mday, l.tm_mon + 1, l.tm_hour, l.tm_min);
        } else strlcpy(ts, "saat yok", sizeof(ts));
        const char *ack = !m.msgno[0] ? "" : m.ack == AMSG_ACK_SENT ? " · ack gönderildi" : " · ack gönderilmedi";
        k += snprintf(s_amsgTxt + k, AMSG_TXT_CAP - k, "%s%s  %s > %s%s\n    %s", i ? "\n" : "", ts, m.from, m.to, ack, m.text);
        if (k >= AMSG_TXT_CAP) k = AMSG_TXT_CAP - 1;
    }
    if (!n) strlcpy(s_amsgTxt, "Henüz mesaj yok. Kart kapalıyken gelen mesajlar görünmez.", AMSG_TXT_CAP);
    lv_label_set_text_static(aprsMsgLbl, s_amsgTxt);
}

static void updateAprsTab() {
    if (!s_aprsView || !aprsCopyView(s_aprsView)) {
        lv_label_set_text(aprsStatus, "APRS: PSRAM ayrılamadı");
        return;
    }
    const AprsView &v = *s_aprsView;
    Settings s = settingsGet();
    int64_t now = (int64_t)time(nullptr);
    static uint8_t idx[APRS_MAX_ST];
    int n = aprsSorted(v.tab, idx, APRS_MAX_ST, s_aprsByDist);
    char *t[APRS_COLS];
    size_t k[APRS_COLS] = {0};
    for (int c = 0; c < APRS_COLS; c++) { t[c] = s_aprsTxt[c]; t[c][0] = 0; }
    for (int r = 0; r < n; r++) {
        const AprsStation &a = v.tab.st[idx[r]];
        const char *nl = r ? "\n" : "";
        if (a.inside) k[0] += snprintf(t[0] + k[0], APRS_TXT_CAP - k[0], "%s#C99A06 %s#", nl, a.call);
        else          k[0] += snprintf(t[0] + k[0], APRS_TXT_CAP - k[0], "%s%s", nl, a.call);
        k[1] += snprintf(t[1] + k[1], APRS_TXT_CAP - k[1], "%s%s", nl, aprsSymbolName(a.symTable, a.symCode));
        k[2] += snprintf(t[2] + k[2], APRS_TXT_CAP - k[2], "%s%.1f km", nl, (double)a.km);
        k[3] += snprintf(t[3] + k[3], APRS_TXT_CAP - k[3], "%s%.0f° %s", nl, (double)a.brg, spCompass8(a.brg));
        if (a.speedKmh > 0) k[4] += snprintf(t[4] + k[4], APRS_TXT_CAP - k[4], "%s%d km/s", nl, a.speedKmh);
        else                k[4] += snprintf(t[4] + k[4], APRS_TXT_CAP - k[4], "%s-", nl);
        k[5] += snprintf(t[5] + k[5], APRS_TXT_CAP - k[5], "%s%d dk", nl, (int)((now - a.lastHeard) / 60));
        k[6] += snprintf(t[6] + k[6], APRS_TXT_CAP - k[6], "%s%s", nl, a.comment[0] ? a.comment : " ");
        for (int c = 0; c < APRS_COLS; c++) if (k[c] >= APRS_TXT_CAP) k[c] = APRS_TXT_CAP - 1;
    }
    if (!n) {
        snprintf(t[0], APRS_TXT_CAP, "%s", !s.aprsOn ? "APRS-IS kapalı: AYARLAR > APRS (yalnız dinleme, paket gönderilmez)"
                                         : v.state == AIS_ONLINE ? "Çevrimiçi, henüz istasyon duyulmadı"
                                         : "Bağlanıyor...");
        lv_label_set_long_mode(aprsCol[0], LV_LABEL_LONG_WRAP);
        lv_obj_set_width(aprsCol[0], 740);
    } else {
        lv_label_set_long_mode(aprsCol[0], LV_LABEL_LONG_CLIP);
        lv_obj_set_width(aprsCol[0], APRS_COLW[0] - 4);
    }
    for (int c = 0; c < APRS_COLS; c++) lv_label_set_text_static(aprsCol[c], t[c]);

    char st[192], al[16];
    if (s.aprsAl) snprintf(al, sizeof(al), "%u km", (unsigned)s.aprsAl);
    else strlcpy(al, "kapalı", sizeof(al));
    if (!s.aprsOn) snprintf(st, sizeof(st), "APRS-IS kapalı");
    else snprintf(st, sizeof(st), "%s%s%s · %u km · %d ist. · alarm %s%s%s%s",
                  AIS_STATE_TXT[v.state < 6 ? v.state : 5], v.server[0] ? " · " : "", v.server, (unsigned)s.aprsRad, n,
                  al, v.passSet ? (v.verified == 1 ? " · ack açık" : "") : " · yalnız dinleme", v.err[0] ? " · " : "", v.err);
    if (strcmp(lv_label_get_text(aprsStatus), st) != 0) lv_label_set_text(aprsStatus, st);
    s_aprsDirty = false;
}

// uiTick'ten: yalnız APRS sekmesi açıkken; en çok 2 sn'de bir
static void aprsTick(time_t now) {
    static uint32_t verSeen = 0xFFFFFFFF, setSeen = 0xFFFFFFFF, lastMs = 0;
    static time_t   minSeen = 0;
    if (lv_tabview_get_tab_act(s_tabview) != TAB_APRS) { s_aprsDirty = true; return; }
    if (g_aprsVersion != verSeen || g_settingsVersion != setSeen || now / 60 != minSeen) s_aprsDirty = true;
    if (s_aprsMsgMode && g_aprsMsgVersion != s_amsgSeen) s_aprsDirty = true;
    if (!s_aprsDirty || (lastMs && lv_tick_elaps(lastMs) < 2000)) return;
    verSeen = g_aprsVersion;
    setSeen = g_settingsVersion;
    minSeen = now / 60;
    lastMs = lv_tick_get();
    updateAprsTab();
    if (s_aprsMsgMode) updateAprsMsgs();
}

// ---------------------------------------------------------------------
//  APRS haritası (README 20, madde 34 ve 47): lib/aprsmap (saf, testli)
// ---------------------------------------------------------------------
// Yerleşim: tuval (0,30) 440x316 + sağ panel (448,30) 328x316, ya da tam
// genişlik 776x316 (panel gizli). Konum her iki görünümde x=220'de durur.
// Altlık (lib/aprsmap/vmap): data/harita.bin, firmware'e gömülü vektör veri.
// PSRAM'de üç tampon (ilk harita görünümünde ayrılır, 3 x 490 KB): altlık;
// hazırlanan kare; gösterilen kare. Altlık yalnız görünüm ya da konum
// değişince çizilir; yeni pakette altlık kopyalanıp istasyonlar ve yazılar
// eklenir. Kare bitince tamponlar değişir, yarım çizim hiç görünmez.
// İş LVGL görevinde, ayrı bir zamanlayıcıda AM_SLICE_MS'lik dilimlerle.
// Yalnız APRS sekmesi + harita görünümü açık ve ekran açıkken; en çok
// 15 sn'de bir (yeni paket), veri yoksa dakikada bir (soluklaşma).
#define AM_W 440                              // panelli genişlik (ölçek ve merkez hep buna göre)
#define AM_WIDE 776
#define AM_H 316
#define AM_X 0
#define AM_Y 30
#define AM_MARGIN 8
#define AM_SLICE_MS 16
#define AM_TIMER_MS 8
#define AM_TAP_PX 8                           // bundan az kayma = dokunma
#define AM_BOX_TOP 0x0F2536
#define AM_ATTR "© OpenStreetMap"

extern const uint8_t harita_bin_start[] asm("_binary_data_harita_bin_start");
extern const uint8_t harita_bin_end[] asm("_binary_data_harita_bin_end");

struct AmHit {                               // karedeki istasyonlar (dokunma için, kareyle birlikte değişir)
    int     n;
    int16_t ax[APRS_MAX_ST], ay[APRS_MAX_ST];
    int64_t heard[APRS_MAX_ST];
    float   km[APRS_MAX_ST], brg[APRS_MAX_ST];
    char    call[APRS_MAX_ST][APRS_CALL_MAX];
};
struct AmWork {                              // PSRAM (dahili RAM'e yük yok)
    uint8_t    idx[APRS_MAX_ST];
    AmHit      hit[3];                       // s_amBuf ile aynı sıra (0 kullanılmaz)
    VmBoxes    occ;
    VmDraw     draw;
    VmPlaceCur place;
    char       legend[720];
};
static lv_obj_t *s_aprsTabObj, *amCanvas, *amPanel, *amLegend, *amWarn, *amWideBtn, *amWideLbl, *amCard;
static uint16_t *s_amBuf[3] = {nullptr, nullptr, nullptr};     // 0 altlık, 1-2 kareler
static uint8_t  *s_amBits = nullptr;
static int       s_amFront = 1;              // gösterilen kare
static AmWork   *s_amWork = nullptr;
static VmMap     s_amMap;
static VmFont    s_amF16, s_amF14;
enum { AMS_IDLE = 0, AMS_PREVIEW, AMS_BASE, AMS_COPY, AMS_STATIONS, AMS_LABELS, AMS_FRAME, AMS_PLACES, AMS_SHOW };
static uint8_t  s_amStage = AMS_IDLE;
static AmView   s_amView;
static AmProj   s_amProj;
static AmSurf   s_amSurf;
struct AmKey { double lat, lon; float ppk; int cx, cy, w; bool ok; };      // bir tamponun gösterdiği görünüm
static AmKey    s_amBase = {0, 0, 0, 0, 0, 0, false}, s_amShown = {0, 0, 0, 0, 0, 0, false};
static int      s_amRow = 0, s_amNear = 0, s_amPlaced = 0, s_amOutside = 0;
static uint32_t s_amLastMs = 0, s_amVerSeen = 0xFFFFFFFF, s_amSetSeen = 0xFFFFFFFF, s_amAliveMs = 0;
static uint32_t s_amT0 = 0, s_amBusy = 0, s_amMaxSlice = 0;
static bool     s_amEver = false, s_amForce = true, s_amAllocFail = false;
static char     s_amSel[APRS_CALL_MAX] = "";  // dokunulan istasyon
static lv_timer_t *s_amTimer = nullptr;
// Madde 34: yakınlaştırma / kaydırma. Görünüm RAM'de; NVS'e yalnız değişince,
// 10 sn hareketsizlikten sonra, en sık 60 sn'de bir ve YALNIZ bu (LVGL) görevden.
static AmZoom   s_amZoom = {1.0f, 0.0f, 0.0f}, s_amZoomSaved = {1.0f, 0.0f, 0.0f};
static float    s_amZoomR = 0;               // görünümün ait olduğu filtre yarıçapı (km)
static bool     s_amZoomLoaded = false, s_amZoomDirty = false, s_amZoomSavedEver = false, s_amNow = false;
static bool     s_amWide = false, s_amWideSaved = false;       // madde 47: tam genişlik
static uint32_t s_amZoomChgMs = 0, s_amZoomSaveMs = 0;
static lv_obj_t *amBox, *amZoomLbl, *amZoomCtl[4];
static int32_t  s_amDragX = 0, s_amDragY = 0;  // sürüklerken tuvalin geçici kayması (px)
static int32_t  s_amHoldX = 0, s_amHoldY = 0;  // bırakıldı, yeni kare henüz hazır değil
static int32_t  s_amMoved = 0;
static bool     s_amDown = false;

static uint16_t c565(uint32_t rgb) { return amRgb565(rgb); }
#define AMC_HALO   c565(0x0B1119)
#define AMC_RING   c565(0xA0BECD)
#define AMC_ALARM  c565(0xFFC107)
#define AMC_CROSS  c565(0xFF1744)

static void amZoomUi();
static void amZoomChanged();
static int  amWidth() { return s_amWide ? AM_WIDE : AM_W; }

static bool amGlyph(void *font, uint32_t cp, uint32_t next, VmGlyph &g) {
    const lv_font_t *f = (const lv_font_t *)font;
    lv_font_glyph_dsc_t d;
    if (!f->get_glyph_dsc(f, &d, cp, next)) return false;
    g.adv = (int16_t)d.adv_w;
    g.w = (int16_t)d.box_w;
    g.h = (int16_t)d.box_h;
    g.x = (int16_t)d.ofs_x;
    g.y = (int16_t)(f->line_height - f->base_line - d.box_h - d.ofs_y);
    g.bmp = d.bpp == 4 && d.box_w && d.box_h ? f->get_glyph_bitmap(f, cp) : nullptr;
    return true;
}

// ×1 görünümün px/km değeri (yakınlaştırma matematiği bunu temel alır)
static float amBaseS0(float R) {
    AmView b;
    amViewInit(b, AM_W, AM_H, AM_MARGIN, R);
    return b.pxPerKm;
}

static void onAmZoomBtn(lv_event_t *e) {
    int k = (int)(intptr_t)lv_event_get_user_data(e);       // -1 uzaklaş, +1 yakınlaş, 0 sıfırla
    float R = (float)settingsGet().aprsRad;
    if (k == 0) amZoomReset(s_amZoom);
    else amZoomAt(s_amZoom, k > 0 ? 1.5f : 1.0f / 1.5f, AM_W / 2.0f, AM_H / 2.0f, AM_W / 2.0f, AM_H / 2.0f,
                  amBaseS0(R), R);
    amZoomChanged();
}

static void amMoveCanvas() {
    if (amCanvas) lv_obj_set_pos(amCanvas, (lv_coord_t)(s_amHoldX + s_amDragX), (lv_coord_t)(s_amHoldY + s_amDragY));
}

// Dokunulan istasyonun ayrıntı satırı (sol alt); istasyon kaybolduysa gizlenir
static void amCardUpdate() {
    const AprsStation *a = nullptr;
    if (s_amSel[0] && s_aprsView)
        for (int i = 0; i < s_aprsView->tab.n && !a; i++)
            if (!strcmp(s_aprsView->tab.st[i].call, s_amSel)) a = &s_aprsView->tab.st[i];
    const bool on = a && s_aprsMapMode && !s_aprsMsgMode;
    if (on) {
        char b[200], sp[20] = "";
        if (a->speedKmh > 0) snprintf(sp, sizeof(sp), " · %d km/s", a->speedKmh);
        int64_t ago = ((int64_t)time(nullptr) - a->lastHeard) / 60;
        snprintf(b, sizeof(b), "%s · %s · %.1f km %s%s · %d dk önce%s%s", a->call, aprsSymbolName(a->symTable, a->symCode),
                 (double)a->km, spCompass8(a->brg), sp, (int)(ago < 0 ? 0 : ago), a->comment[0] ? "\n" : "", a->comment);
        lv_label_set_text(amCard, b);
        lv_obj_set_width(amCard, amWidth() - 16);
        lv_obj_update_layout(amCard);
        lv_obj_set_pos(amCard, AM_X + 8, AM_Y + AM_H - 24 - lv_obj_get_height(amCard));
    }
    showObj(amCard, on);
}

static void amTap(const lv_point_t &pt) {
    lv_area_t o;
    lv_obj_get_coords(amBox, &o);
    const int x = pt.x - o.x1 - s_amHoldX, y = pt.y - o.y1 - s_amHoldY;      // tuval kaymış olabilir
    const AmHit &h = s_amWork->hit[s_amFront];
    int best = 26 * 26, bi = -1;                            // parmak payı
    for (int i = 0; i < h.n; i++) {
        const int dx = h.ax[i] - x, dy = h.ay[i] - y, d = dx * dx + dy * dy;
        if (d < best) { best = d; bi = i; }
    }
    const char *c = bi >= 0 ? h.call[bi] : "";
    if (!strcmp(c, s_amSel)) c = "";                        // aynı istasyona ikinci dokunuş kapatır
    strlcpy(s_amSel, c, sizeof(s_amSel));
    amCardUpdate();
    s_amNow = true;                                         // seçim halkası için yeni kare
}

// Parmakla sürükleme: basılıyken tuval kutu içinde kayar (anında görsel geri
// bildirim), bırakınca görünüm kaydırılır ve harita yeniden çizilir.
static void onAmDrag(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) { s_amDragX = s_amDragY = s_amMoved = 0; s_amDown = true; return; }
    if (code == LV_EVENT_PRESSING) {
        lv_point_t v;
        lv_indev_get_vect(lv_indev_get_act(), &v);
        if (!v.x && !v.y) return;
        s_amMoved += LV_ABS(v.x) + LV_ABS(v.y);
        if (s_amZoom.z <= 1.0f) return;                    // ×1'de kaydırma yok
        s_amDragX += v.x;
        s_amDragY += v.y;
        if (s_amMoved >= AM_TAP_PX) amMoveCanvas();
        return;
    }
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        s_amDown = false;
        if (s_amMoved < AM_TAP_PX) {
            s_amDragX = s_amDragY = 0;
            lv_point_t p;
            lv_indev_get_point(lv_indev_get_act(), &p);
            if (code == LV_EVENT_RELEASED && s_amWork) amTap(p);
            return;
        }
        if (!s_amDragX && !s_amDragY) return;
        float R = (float)settingsGet().aprsRad;
        amZoomPanBy(s_amZoom, (float)s_amDragX, (float)s_amDragY, amBaseS0(R), R);
        s_amHoldX += s_amDragX;                            // yeni kare gelene kadar orada kalsın
        s_amHoldY += s_amDragY;
        s_amDragX = s_amDragY = 0;
        amZoomChanged();
    }
}

static void onAmWide(lv_event_t *) {
    s_amWide = !s_amWide;
    s_amZoomChgMs = lv_tick_get();                         // kayıt amZoomSaveTick'te
    s_amStage = AMS_IDLE;
    s_amNow = true;
    amShowMode();
}

static void amBuild(lv_obj_t *tab) {
    s_aprsTabObj = tab;
    // Tuvalin kabı: kaydırırken tuval bunun içinde kayar (taşan kısım kırpılır)
    amBox = lv_obj_create(tab);
    lv_obj_remove_style_all(amBox);
    lv_obj_set_pos(amBox, AM_X, AM_Y);
    lv_obj_set_size(amBox, AM_W, AM_H);
    lv_obj_set_style_bg_color(amBox, lv_color_hex(AM_BOX_TOP), 0);
    lv_obj_set_style_bg_opa(amBox, LV_OPA_COVER, 0);
    lv_obj_clear_flag(amBox, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(amBox, LV_OBJ_FLAG_HIDDEN);
    static const char *zt[3] = {LV_SYMBOL_MINUS, LV_SYMBOL_PLUS, "x1"};
    static const int zk[3] = {-1, 1, 0};
    static const lv_coord_t zx[3] = {6, 110, 164};
    for (int i = 0; i < 3; i++) {
        amZoomCtl[i] = mkBtn(tab, AM_X + zx[i], AM_Y + 6, i == 2 ? 56 : 48, 40, zt[i], onAmZoomBtn, lv_color_hex(0x37474F),
                             (void *)(intptr_t)zk[i]);
        lv_obj_add_flag(amZoomCtl[i], LV_OBJ_FLAG_HIDDEN);
    }
    amZoomLbl = mkLabel(tab, &font_tr_20, COL_TEXT, "x1");
    lv_obj_set_style_bg_color(amZoomLbl, lv_color_hex(0x161C24), 0);
    lv_obj_set_style_bg_opa(amZoomLbl, LV_OPA_70, 0);
    lv_obj_set_pos(amZoomLbl, AM_X + 58, AM_Y + 14);
    amZoomCtl[3] = amZoomLbl;
    lv_obj_add_flag(amZoomLbl, LV_OBJ_FLAG_HIDDEN);
    amWideBtn = mkBtn(tab, 656, -4, 120, 28, "", onAmWide, lv_color_hex(0x37474F));
    amWideLbl = lv_obj_get_child(amWideBtn, 0);
    lv_obj_set_style_text_font(amWideLbl, &font_tr_16, 0);
    lv_obj_add_flag(amWideBtn, LV_OBJ_FLAG_HIDDEN);
    amCard = mkLabel(tab, &font_tr_16, COL_TEXT, "");
    lv_obj_set_style_bg_color(amCard, lv_color_hex(0x10151B), 0);
    lv_obj_set_style_bg_opa(amCard, LV_OPA_90, 0);
    lv_obj_set_style_radius(amCard, 6, 0);
    lv_obj_set_style_pad_all(amCard, 6, 0);
    lv_obj_add_flag(amCard, LV_OBJ_FLAG_HIDDEN);
    amPanel = mkPanel(tab, 448, AM_Y, 328, AM_H);
    lv_obj_set_style_pad_all(amPanel, 8, 0);
    amLegend = mkLabel(amPanel, &font_tr_16, COL_TEXT, "");
    lv_label_set_long_mode(amLegend, LV_LABEL_LONG_CLIP);
    lv_obj_set_size(amLegend, 312, 250);
    lv_label_set_recolor(amLegend, true);
    amWarn = mkLabel(amPanel, &font_tr_16, COL_FAIR, "");
    lv_label_set_long_mode(amWarn, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(amWarn, 312);
    lv_obj_align(amWarn, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_obj_add_flag(amPanel, LV_OBJ_FLAG_HIDDEN);
}

static void amPump(lv_timer_t *);

// Tamponlar + tuval: ilk harita görünümünde (PSRAM yoksa harita yok, liste çalışır)
static bool amEnsureCanvas() {
    if (amCanvas) return true;
    if (s_amAllocFail) return false;
    const size_t n = (size_t)AM_WIDE * AM_H;
    bool ok = true;
    for (int i = 0; i < 3; i++) ok = (s_amBuf[i] = (uint16_t *)heap_caps_malloc(n * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)) && ok;
    s_amBits = (uint8_t *)heap_caps_malloc(vmBitsSize(AM_WIDE, AM_H), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_amWork = (AmWork *)heap_caps_calloc(1, sizeof(AmWork), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!ok || !s_amBits || !s_amWork) {
        for (int i = 0; i < 3; i++) { heap_caps_free(s_amBuf[i]); s_amBuf[i] = nullptr; }
        heap_caps_free(s_amBits); s_amBits = nullptr;
        heap_caps_free(s_amWork); s_amWork = nullptr;
        s_amAllocFail = true;
        Serial.println("[UI] HATA: APRS haritasi icin PSRAM ayrilamadi");
        return false;
    }
    const bool mapOk = vmOpen(s_amMap, harita_bin_start, (uint32_t)(harita_bin_end - harita_bin_start));
    s_amF16 = {amGlyph, (void *)&font_tr_16, (int16_t)font_tr_16.line_height};
    s_amF14 = {amGlyph, (void *)&font_tr_14, (int16_t)font_tr_14.line_height};
    s_amWide = s_amWideSaved = amWideLoadNvs();
    for (size_t i = 0; i < n; i++) s_amBuf[s_amFront][i] = c565(AM_BOX_TOP);
    amCanvas = lv_canvas_create(amBox);
    lv_canvas_set_buffer(amCanvas, s_amBuf[s_amFront], amWidth(), AM_H, LV_IMG_CF_TRUE_COLOR);
    lv_obj_set_pos(amCanvas, 0, 0);
    // Madde 34: parmakla sürükleme. Sekme/üst nesneye kaydırma zinciri ve jest
    // aktarımı kapalı; parmak tuvalden çıksa da sürükleme sürer (PRESS_LOCK).
    lv_obj_add_flag(amCanvas, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_clear_flag(amCanvas, LV_OBJ_FLAG_SCROLL_CHAIN | LV_OBJ_FLAG_GESTURE_BUBBLE | LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_add_event_cb(amCanvas, onAmDrag, LV_EVENT_ALL, nullptr);
    s_amTimer = lv_timer_create(amPump, AM_TIMER_MS, nullptr);
    Serial.printf("[UI] APRS haritasi: %u B PSRAM, harita verisi %s (%u B)\n", (unsigned)(n * 6 + vmBitsSize(AM_WIDE, AM_H) + sizeof(AmWork)),
                  mapOk ? "tamam" : "BOZUK", (unsigned)(harita_bin_end - harita_bin_start));
    return true;
}

static void showObj(lv_obj_t *o, bool on) {
    if (!o) return;
    if (on) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static void amShowMode() {
    bool msg = s_aprsMsgMode;
    bool map = s_aprsMapMode && !msg;
    lv_label_set_text(aprsViewLbl, s_aprsMapMode ? "Liste" : "Harita");
    lv_label_set_text(aprsMsgBtnLbl, msg ? "Geri" : "Mesajlar");
    showObj(aprsViewBtn, !msg);
    showObj(aprsMsgPanel, msg);
    showObj(aprsList, !map && !msg);
    showObj(aprsSortBtn, !map && !msg);
    for (int c = 0; c < APRS_COLS; c++) showObj(aprsHead[c], !map && !msg);
    if (map) {
        if (!amEnsureCanvas()) lv_label_set_text(amLegend, "APRS haritası: PSRAM ayrılamadı");
        s_amForce = true;
        lv_obj_set_width(amBox, amWidth());
        lv_label_set_text(amWideLbl, s_amWide ? "Panelli" : "Geniş");
    }
    showObj(amPanel, map && (!s_amWide || !amCanvas));
    showObj(amWideBtn, map && amCanvas);
    showObj(amBox, map && amCanvas);
    for (int i = 0; i < 4; i++) showObj(amZoomCtl[i], map && amCanvas);
    if (map) amZoomUi();
    if (s_amWork) amCardUpdate();
}

// Madde 34: yarıçap değişince (ya da ilk açılışta NVS'ten okununca geçersizse) ×1
static void amZoomSync(float R) {
    if (s_amZoomLoaded && R == s_amZoomR) return;
    if (!s_amZoomLoaded) {
        s_amZoomLoaded = true;
        float b[4];
        if (amViewLoadNvs(b) && amZoomFromBlob(b, R, s_amZoom)) {
            s_amZoomSaved = s_amZoom;
            s_amZoomSavedEver = true;
        } else amZoomReset(s_amZoom);
    } else {
        amZoomReset(s_amZoom);                   // filtre yarıçapı değişti: sıfırla
        s_amZoomDirty = true;                    // eski yarıçaplı kayıt da güncellensin
        s_amZoomChgMs = lv_tick_get();
    }
    s_amZoomR = R;
}

static void amZoomUi() {
    if (!amZoomLbl) return;
    amZoomSync((float)settingsGet().aprsRad);    // ilk gösterimde NVS'ten / yarıçap değiştiyse x1
    char b[16];
    snprintf(b, sizeof(b), "x%.1f", (double)s_amZoom.z);
    char *dot = strstr(b, ".0");
    if (dot && !dot[2]) *dot = 0;                // "x2.0" -> "x2"
    lv_label_set_text(amZoomLbl, b);
}

static void amZoomChanged() {
    amZoomUi();
    s_amZoomDirty = !s_amZoomSavedEver || !amZoomSame(s_amZoom, s_amZoomSaved);
    s_amZoomChgMs = lv_tick_get();
    s_amStage = AMS_IDLE;                        // yarım çizimi bırak, hemen yeniden başla
    s_amForce = true;
    s_amNow = true;
}

// Her uiTick'te (sekme açık olmasa da): gecikmeli NVS kaydı, yalnız LVGL görevinde
static void amZoomSaveTick() {
    uint32_t now = lv_tick_get();
    if (amCanvas && s_amWide != s_amWideSaved && now - s_amZoomChgMs >= AMZ_SAVE_IDLE_MS) {
        amWideSaveNvs(s_amWide);
        s_amWideSaved = s_amWide;
    }
    if (!s_amZoomDirty) return;
    if (!amZoomSaveDue(now, s_amZoomChgMs, s_amZoomSaveMs, s_amZoomDirty, s_amZoomSavedEver)) return;
    float b[4];
    amZoomToBlob(s_amZoom, s_amZoomR, b);
    amViewSaveNvs(b);
    s_amZoomSaved = s_amZoom;
    s_amZoomSavedEver = true;
    s_amZoomSaveMs = now;
    s_amZoomDirty = false;
    Serial.printf("[UI] APRS harita gorunumu kaydedildi (x%.2f)\n", (double)s_amZoom.z);
}

// Yeni kareyi başlat: altlık aynı görünüm için hazırsa yalnız üstü çizilir
static void amPrepare() {
    Settings s = settingsGet();
    amZoomSync((float)s.aprsRad);
    amZoomUi();
    amViewInit(s_amView, AM_W, AM_H, AM_MARGIN, (float)s.aprsRad);
    amViewApplyZoom(s_amView, s_amZoom);
    s_amView.w = amWidth();
    amProjInit(s_amProj, s_myLat, s_myLon);
    s_amSurf = {s_amBuf[0], s_amView.w, AM_H, s_amView.cx, s_amView.cy, s_amView.ringPx};
    s_amT0 = lv_tick_get();
    s_amBusy = s_amMaxSlice = 0;
    const AmView &v = s_amView;
    if (s_amBase.ok && s_amBase.lat == s_myLat && s_amBase.lon == s_myLon && s_amBase.ppk == v.pxPerKm &&
        s_amBase.cx == v.cx && s_amBase.cy == v.cy && s_amBase.w == v.w) {
        s_amRow = 0;
        s_amStage = AMS_COPY;
        return;
    }
    s_amBase = {s_myLat, s_myLon, v.pxPerKm, v.cx, v.cy, v.w, false};
    const VmStyle st = {c565(AM_BOX_TOP), c565(0x26302F), c565(0x57808F), c565(0x456878), c565(0x5A6660),
                        c565(0xA796B5), c565(0x4D5B5C), c565(0x7D7355), c565(0xC39A55), c565(0x171D1F)};
    vmBegin(s_amWork->draw, s_amMap, s_amView, s_amProj, st, s_amBits);
    // Yakınlık değiştiyse eski kare hemen ölçeklenip gösterilir, yenisi arkadan gelir
    const bool pv = s_amShown.ok && s_amShown.lat == s_myLat && s_amShown.lon == s_myLon && s_amShown.w == v.w &&
                    s_amShown.ppk != v.pxPerKm;
    s_amRow = 0;
    s_amStage = pv ? AMS_PREVIEW : AMS_BASE;
}

// Yaş soluklaşması; dolu zeminde okunur kalsın diye alt sınır yükseltilir
static uint8_t amFade(int64_t age, uint32_t maxAge) { return (uint8_t)(120 + amAgeFade(age, maxAge) * 135 / 255); }

// Gösterilen kareyi yeni görünüme ölçekle (en yakın piksel), 16 satır. Bitince true.
static bool amPreviewStep() {
    const AmView &v = s_amView;
    const uint16_t *src = s_amBuf[s_amFront];
    const uint16_t bg = c565(AM_BOX_TOP);
    const float k = s_amShown.ppk / v.pxPerKm;
    const int32_t dx = (int32_t)(k * 65536.0f);
    for (int e = s_amRow + 16; s_amRow < e && s_amRow < AM_H; s_amRow++) {
        uint16_t *q = s_amBuf[3 - s_amFront] + (size_t)s_amRow * v.w;
        const int sy = (int)lroundf(s_amShown.cy + (s_amRow - v.cy) * k);
        int64_t sx = (int64_t)((s_amShown.cx - v.cx * k) * 65536.0f) + 32768;
        for (int x = 0; x < v.w; x++, sx += dx) {
            const int32_t xx = (int32_t)(sx >> 16);
            q[x] = sy >= 0 && sy < AM_H && xx >= 0 && xx < v.w ? src[(size_t)sy * v.w + xx] : bg;
        }
    }
    return s_amRow >= AM_H;
}

// Hazır kareyi göster (kaydırma kayması sıfırlanır)
static void amFlip() {
    s_amFront = 3 - s_amFront;
    s_amShown = {s_amProj.lat0, s_amProj.lon0, s_amView.pxPerKm, s_amView.cx, s_amView.cy, s_amView.w, true};
    lv_canvas_set_buffer(amCanvas, s_amBuf[s_amFront], s_amView.w, AM_H, LV_IMG_CF_TRUE_COLOR);
    s_amHoldX = s_amHoldY = 0;
    amMoveCanvas();
    lv_obj_invalidate(amCanvas);
}

// Halkalar, merkez ve istasyon noktaları (çağrılar ve panel sonraki adımlarda)
static void amStations() {
    Settings s = settingsGet();
    AmWork &w = *s_amWork;
    const AmView &v = s_amView;
    AmHit &h = w.hit[3 - s_amFront];
    VmBoxes &occ = w.occ;
    char b[24];
    occ.n = 0;
    vmAddBox(occ, 0, 0, 226, 50);                          // yakınlık düğmeleri
    const int aw = vmTextWidth(s_amF14, AM_ATTR) + 6;
    vmAddBox(occ, v.w - aw, AM_H - 19, aw, 19);
    vmAddBox(occ, v.cx - 11, v.cy - 11, 23, 23);
    // Mesafe halkaları
    float rings[AM_MAX_RINGS];
    int nr = amRings(v.radiusKm, rings, AM_MAX_RINGS);
    for (int i = 0; i < nr; i++) vmCircle(s_amSurf, (float)v.cx, (float)v.cy, rings[i] * v.pxPerKm, AMC_RING, i == nr - 1 ? 120 : 80);
    int alPx = amAlarmRingPx(v, (float)s.aprsAl);
    if (alPx > 0) for (int k = 0; k < 2; k++) vmCircle(s_amSurf, (float)v.cx, (float)v.cy, (float)(alPx + k), AMC_ALARM, 200);
    // İstasyonlar (en yakın önce: etiket önceliği)
    bool haveView = s_aprsView && aprsCopyView(s_aprsView);
    int n = 0, outside = 0;
    const int64_t now = (int64_t)time(nullptr);
    const uint32_t maxAge = (uint32_t)s.aprsAge * 60u;
    int nAll = haveView ? aprsSorted(s_aprsView->tab, w.idx, APRS_MAX_ST, true) : 0;
    for (int k = 0; k < nAll; k++) {
        const AprsStation &a = s_aprsView->tab.st[w.idx[k]];
        float x, y;
        amProjectKm(s_amProj, a.lat, a.lon, x, y);
        int32_t px, py;
        amKmToPx(v, x, y, px, py);
        if (!amInCanvas(v, px, py)) { outside++; continue; }
        w.idx[n] = w.idx[k];
        strlcpy(h.call[n], a.call, sizeof(h.call[n]));
        h.ax[n] = (int16_t)px;
        h.heard[n] = a.lastHeard;
        h.km[n] = a.km;
        h.brg[n] = a.brg;
        h.ay[n] = (int16_t)py;
        vmAddBox(occ, px - 7, py - 7, 15, 15);
        n++;
    }
    h.n = n;
    for (int i = n - 1; i >= 0; i--) {                     // yakındaki üstte kalsın
        const AprsStation &a = s_aprsView->tab.st[w.idx[i]];
        const float px = h.ax[i], py = h.ay[i];
        const uint16_t col = amBlend565(c565(vmSymbolColor(a.symTable, a.symCode, a.moving)), AMC_HALO, amFade(now - a.lastHeard, maxAge));
        if (amHasArrow(a.course, a.speedKmh, a.moving)) {
            int o[6];
            amArrow(h.ax[i], h.ay[i], a.course, 18, o);
            vmLine(s_amSurf, px, py, o[0], o[1], 2.2f, col);
            vmLine(s_amSurf, o[0], o[1], o[2], o[3], 2.2f, col);
            vmLine(s_amSurf, o[0], o[1], o[4], o[5], 2.2f, col);
        }
        const bool sel = !strcmp(a.call, s_amSel);
        vmDisc(s_amSurf, px, py, sel ? 8.0f : 6.3f, sel ? c565(0xFFFFFF) : AMC_HALO);
        if (sel) vmDisc(s_amSurf, px, py, 6.0f, AMC_HALO);
        vmDisc(s_amSurf, px, py, 4.6f, col);
        if (a.inside) vmCircle(s_amSurf, px, py, 8.5f, AMC_ALARM, 255);
    }
    // Merkez artı işareti
    vmLine(s_amSurf, v.cx - 9, v.cy, v.cx + 9, v.cy, 2.2f, AMC_CROSS);
    vmLine(s_amSurf, v.cx, v.cy - 9, v.cx, v.cy + 9, 2.2f, AMC_CROSS);
    s_amNear = s_amPlaced = 0;
    s_amOutside = outside;
}

// En çok 4 çağrı işareti; hepsi bitince true
static bool amLabelStep() {
    Settings s = settingsGet();
    AmHit &h = s_amWork->hit[3 - s_amFront];
    const int64_t now = (int64_t)time(nullptr);
    const uint32_t maxAge = (uint32_t)s.aprsAge * 60u;
    const AmView &v = s_amView;
    for (int e = s_amNear + 4; s_amNear < e && s_amNear < h.n; s_amNear++) {
        const int i = s_amNear;
        AmBox bx;
        if (!vmPlace(s_amWork->occ, h.ax[i], h.ay[i], 9, vmTextWidth(s_amF16, h.call[i]) + 2, s_amF16.lineH, v.w, AM_H, bx)) continue;
        vmText(s_amSurf, s_amF16, bx.x + 1, bx.y, h.call[i],
               amBlend565(c565(0xFFFFFF), AMC_HALO, amFade(now - h.heard[i], maxAge)), true, AMC_HALO);
        s_amPlaced++;
    }
    return s_amNear >= h.n;
}

// Halka uzaklıkları, atıf, uyarı ve sağ panel
static void amFrame() {
    Settings s = settingsGet();
    AmWork &w = *s_amWork;
    const AmView &v = s_amView;
    VmBoxes &occ = w.occ;
    AmHit &h = w.hit[3 - s_amFront];
    const int n = h.n, outside = s_amOutside, aw = vmTextWidth(s_amF14, AM_ATTR) + 6;
    char b[24];
    float rings[AM_MAX_RINGS];
    int nr = amRings(v.radiusKm, rings, AM_MAX_RINGS);
    const int alPx = amAlarmRingPx(v, (float)s.aprsAl);
    // Halka uzaklıkları: halkanın tepesinde, sığmazsa altında
    for (int i = 0; i < nr; i++) {
        const int rp = (int)lroundf(rings[i] * v.pxPerKm);
        amFmtKm(rings[i], b, sizeof(b));
        const int tw = vmTextWidth(s_amF14, b) + 4;
        for (int k = 0; k < 2; k++) {
            int y = (k ? v.cy + rp : v.cy - rp) - s_amF14.lineH / 2;
            if (!k && y < 1 && y > -12) y = 1;             // dış halka tuvalin kenarında
            AmBox bx = {(int16_t)(v.cx - tw / 2), (int16_t)LV_CLAMP(-2000, y, 2000), (int16_t)tw, s_amF14.lineH};
            if (rp < 18 || !vmFree(occ, bx, v.w, AM_H)) continue;
            vmAddBox(occ, bx.x, bx.y, bx.w, bx.h);
            vmText(s_amSurf, s_amF14, bx.x + 2, bx.y, b, c565(0x9DB4C0), true, AMC_HALO);
            break;
        }
    }
    vmText(s_amSurf, s_amF14, v.w - aw + 3, AM_H - 18, AM_ATTR, c565(0xB6C2CA), true, AMC_HALO);

    const bool cov = s_amMap.d && vmCovers(s_amMap, s_myLat, s_myLon);
    const char *bad = !s_amMap.d ? "Harita verisi okunamadı" : !cov ? "Bu bölge için harita verisi yok" : nullptr;
    if (bad) vmText(s_amSurf, s_amF16, 236, 16, bad, AMC_ALARM, true, AMC_HALO);
    if (s_amWide) return;
    // Sağ panel
    char rl[48] = "";
    size_t k = 0;
    for (int i = 0; i < nr; i++) {
        amFmtKm(rings[i], b, sizeof(b));
        char *sp = strchr(b, ' ');                // "25 km" -> "25" (birim satır sonunda)
        if (sp) *sp = 0;
        k += snprintf(rl + k, sizeof(rl) - k, "%s%s", i ? " / " : "", b);
        if (k >= sizeof(rl)) k = sizeof(rl) - 1;
    }
    char al[32];
    if (!s.aprsAl) strlcpy(al, "kapalı", sizeof(al));
    else if (alPx < 0) snprintf(al, sizeof(al), "%u km (halka dışı)", (unsigned)s.aprsAl);
    else snprintf(al, sizeof(al), "%u km", (unsigned)s.aprsAl);
    int L = snprintf(w.legend, sizeof(w.legend),
        "Merkez: %s (kırmızı artı)\nHalkalar: %s km\n#FFC107 Sarı halka:# alarm %s\n"
        "#FFB74D Araç#  #4FC3F7 iGate/digi#  #BA9BF0 röle#\n#81C784 Meteo#  Beyaz: ev ve diğer\n%s%d istasyon",
        s.locator, rl, al, s.aprsOn ? "" : "APRS-IS kapalı · ", n);
    if (outside && L > 0 && L < (int)sizeof(w.legend)) L += snprintf(w.legend + L, sizeof(w.legend) - L, " (+%d görünüm dışı)", outside);
    for (int i = 0; i < n && i < 5 && L > 0 && L < (int)sizeof(w.legend); i++) {
        char call[APRS_CALL_MAX];
        copyNoRecolor(call, sizeof(call), h.call[i]);       // APRS nesne adında '#' olabilir
        L += snprintf(w.legend + L, sizeof(w.legend) - L, "\n  %s  %.1f km %s", call, (double)h.km[i], spCompass8(h.brg[i]));
    }
    if (L > 0 && L < (int)sizeof(w.legend))
        snprintf(w.legend + L, sizeof(w.legend) - L, "\n%d etiket · noktaya dokun: ayrıntı", s_amPlaced);
    lv_label_set_text(amLegend, w.legend);
    const bool det = s_myLat > 34.8 && s_myLat < 43.8 && s_myLon > 23.8 && s_myLon < 45.8;      // gen_map.py DET
    lv_label_set_text(amWarn, bad ? bad : !det ? "Yol ve yer adları yalnız Türkiye ve çevresinde var"
                                     : "Kara: Natural Earth · Yol, göl, yer: OpenStreetMap");
    lv_obj_set_style_text_color(amWarn, cov && det ? COL_DIM : COL_FAIR, 0);
}

static bool amActive() {
    return s_aprsMapMode && !s_aprsMsgMode && amCanvas && s_amWork && lv_scr_act() == s_main && !s_scrOffGm &&
           lv_tabview_get_tab_act(s_tabview) == TAB_APRS;
}

// Dilimli çizim (AM_TIMER_MS'de bir, her seferinde en çok ~AM_SLICE_MS)
static void amPump(lv_timer_t *) {
    if (!amActive() || lv_tick_elaps(s_amAliveMs) > 1000) return;      // uiTick durduysa (güncelleme) bekle
    if (s_amStage == AMS_IDLE) {
        if (!s_amNow || s_amDown) return;                  // düğme/sürükleme: beklemeden
        s_amNow = s_amForce = false;
        s_amVerSeen = g_aprsVersion;
        s_amLastMs = lv_tick_get();
        amPrepare();
    }
    const uint32_t t0 = lv_tick_get();
    AmWork &w = *s_amWork;
    do {
        switch (s_amStage) {
        case AMS_BASE:
            if (vmStep(w.draw, s_amSurf, 150)) { s_amBase.ok = true; s_amRow = 0; s_amStage = AMS_COPY; }
            break;
        case AMS_PREVIEW:
            if (!amPreviewStep()) break;
            w.hit[3 - s_amFront].n = 0;                    // ölçekli karede dokunma kapalı
            amFlip();
            s_amStage = AMS_BASE;
            break;
        case AMS_COPY: {
            const int k = AM_H - s_amRow < 32 ? AM_H - s_amRow : 32;
            s_amSurf.px = s_amBuf[3 - s_amFront];
            memcpy(s_amSurf.px + (size_t)s_amRow * s_amSurf.w, s_amBuf[0] + (size_t)s_amRow * s_amSurf.w, (size_t)s_amSurf.w * k * 2);
            s_amRow += k;
            if (s_amRow >= AM_H) s_amStage = AMS_STATIONS;
            break;
        }
        case AMS_STATIONS:
            amStations();
            s_amStage = AMS_LABELS;
            break;
        case AMS_LABELS:
            if (amLabelStep()) s_amStage = AMS_FRAME;
            break;
        case AMS_FRAME:
            amFrame();
            vmPlacesBegin(w.place, s_amMap, s_amView, s_amProj);
            s_amStage = AMS_PLACES;
            break;
        case AMS_PLACES:
            if (vmPlacesStep(w.place, s_amMap, s_amSurf, s_amView, s_amProj, s_amF16, s_amF14, w.occ, c565(0xDFE6EA),
                             c565(0xA9B6BB), AMC_HALO, 2, 400)) s_amStage = AMS_SHOW;
            break;
        case AMS_SHOW:
            amFlip();
            amCardUpdate();
            s_amStage = AMS_IDLE;
            if (!s_amEver || w.draw.points) {
                Serial.printf("[UI] APRS harita cizimi: %u ms (is %u ms, en uzun dilim %u ms), %u nokta, %d yer\n",
                              (unsigned)lv_tick_elaps(s_amT0), (unsigned)(s_amBusy + lv_tick_elaps(t0)), (unsigned)s_amMaxSlice,
                              (unsigned)w.draw.points, w.place.drawn);
                w.draw.points = 0;
            }
            s_amEver = true;
            break;
        default: break;
        }
    } while (s_amStage != AMS_IDLE && lv_tick_elaps(t0) < AM_SLICE_MS);
    const uint32_t el = lv_tick_elaps(t0);
    s_amBusy += el;
    if (el > s_amMaxSlice) s_amMaxSlice = el;
}

// uiTick'ten (250 ms): yeni kare gerekiyor mu
static void amTick() {
    s_amAliveMs = lv_tick_get();
    if (!amActive()) return;
    if (g_settingsVersion != s_amSetSeen) { s_amSetSeen = g_settingsVersion; s_amForce = true; }
    if (s_amStage != AMS_IDLE || s_amDown) return;
    if (amRedrawDue(lv_tick_get(), s_amLastMs, s_amEver, g_aprsVersion != s_amVerSeen, s_amForce)) s_amNow = true;
}

// ---------------------------------------------------------------------
//  TAKVİM sekmesi (madde 44): yarışma takvimi, ajanda + liste
// ---------------------------------------------------------------------
// Yerleşim (iç alan 788x362): düğmeler y0 h40 | liste kutusu y46 h292 (veri
// eskiyse h274 + "son güncelleme" satırı) | alt satır y342.
// Liste TEK nesnedir: 250+ yarışma için kayıt başına LVGL nesnesi yok; yalnız
// görünen satırlar LV_EVENT_DRAW_MAIN'de çizilir. Kaydırma da elle: 3 aylık
// ajanda ~17 000 px, LVGL'in 16 bit koordinat sınırı (8191) yetmez.
#define CAL_W       788
#define CAL_Y       46
#define CAL_H       292
#define CAL_CARD_H  60
#define CAL_CARD_X  80
#define CAL_ROW_H   34
#define CAL_HEAD_H  26
#define CAL_SB_W    8                         // sağdaki kaydırma çubuğu payı
#define CAL_STAR_PX 18
static lv_obj_t *calBox, *calFoot, *calSrc, *calStale, *calBtn[9];
static CtTable  *s_calTab = nullptr;          // PSRAM kopya
static uint16_t *s_calIdx = nullptr;          // görünen satır -> tablo indeksi (PSRAM)
static int32_t  *s_calTop = nullptr;          // satırın içerik içindeki y'si (PSRAM)
static int       s_calN = 0, s_calNoBand = 0;
static int32_t   s_calContentH = 0, s_calScroll = 0;
static bool      s_calList = false, s_calUtc = false, s_calDirty = true, s_calTimeOk = false;
static CtFilter  s_calF = {CTF_ALL, CT_BAND_ALL, false, CT_DAYS_DEF};
static int64_t   s_calNow = 0;
static char      s_calEmpty[128] = "";
static char      s_calSelId[CT_ID_MAX];
static lv_timer_t *s_calFling = nullptr;
static int32_t   s_calVel = 0, s_calMoved = 0;
static bool      s_calWasFling = false;
static uint8_t  *s_calStarA8 = nullptr;       // yıldız maskesi (fontlarda yıldız glifi yok)
static lv_img_dsc_t s_calStarImg;
static const int8_t CAL_BANDS[] = {CT_BAND_ALL, CTB_160, CTB_80, CTB_40, CTB_20, CTB_15, CTB_10, CTB_6, CTB_2};

static CtTzOff calTz() { return s_calUtc ? nullptr : contestLocalOff; }
static lv_color_t calModeCol(uint16_t modes) {
    switch (ctModeClass(modes)) {
    case CTC_CW:    return COL_ACCENT;
    case CTC_SSB:   return COL_FAIR;
    case CTC_DIG:   return lv_color_hex(0xAB7DF6);
    case CTC_MIXED: return COL_GOOD;
    default:        return COL_UNKNOWN;
    }
}

// 5 köşeli yıldız: çokgen içinde mi (4x4 örnek), 8 bit alfa
static void calStarInit() {
    s_calStarA8 = (uint8_t *)heap_caps_calloc(1, CAL_STAR_PX * CAL_STAR_PX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_calStarA8) return;
    float px[10], py[10];
    const float c = CAL_STAR_PX / 2.0f;
    for (int i = 0; i < 10; i++) {
        const float r = i % 2 ? c * 0.42f : c, a = (float)i * 0.6283185f;
        px[i] = c + r * sinf(a);
        py[i] = c + 0.5f - r * cosf(a);
    }
    for (int y = 0; y < CAL_STAR_PX; y++)
        for (int x = 0; x < CAL_STAR_PX; x++) {
            int hit = 0;
            for (int s = 0; s < 16; s++) {
                const float qx = x + (s % 4 + 0.5f) / 4, qy = y + (s / 4 + 0.5f) / 4;
                bool in = false;
                for (int i = 0, j = 9; i < 10; j = i++)
                    if ((py[i] > qy) != (py[j] > qy) && qx < (px[j] - px[i]) * (qy - py[i]) / (py[j] - py[i]) + px[i]) in = !in;
                hit += in;
            }
            s_calStarA8[y * CAL_STAR_PX + x] = (uint8_t)(hit * 255 / 16);
        }
    s_calStarImg.header.cf = LV_IMG_CF_ALPHA_8BIT;
    s_calStarImg.header.w = CAL_STAR_PX;
    s_calStarImg.header.h = CAL_STAR_PX;
    s_calStarImg.data_size = CAL_STAR_PX * CAL_STAR_PX;
    s_calStarImg.data = s_calStarA8;
}

static void calDrawStar(lv_draw_ctx_t *dc, lv_coord_t x, lv_coord_t y) {
    if (!s_calStarA8) return;
    lv_draw_img_dsc_t d;
    lv_draw_img_dsc_init(&d);
    d.recolor = COL_FAIR;                     // ALPHA_8BIT: renk recolor'dan alınır
    lv_area_t a = {x, y, (lv_coord_t)(x + CAL_STAR_PX - 1), (lv_coord_t)(y + CAL_STAR_PX - 1)};
    lv_draw_img(dc, &d, &a, &s_calStarImg);
}

// Tek satır metin; sığmazsa "..." ile kısaltılır. Recolor kapalı: '#' güvenli.
static void calDrawText(lv_draw_ctx_t *dc, lv_coord_t x, lv_coord_t y, lv_coord_t w, const lv_font_t *f, lv_color_t col,
                        const char *txt, lv_text_align_t al = LV_TEXT_ALIGN_LEFT) {
    char b[200];
    const int dots = 3 * lv_font_get_glyph_width(f, '.', '.');
    uint32_t i = 0, cut = 0;
    int cx = 0;
    while (txt[i] && i < sizeof(b) - 5) {
        const uint32_t cp = _lv_txt_encoded_next(txt, &i);
        uint32_t j = i;
        cx += lv_font_get_glyph_width(f, cp, txt[i] ? _lv_txt_encoded_next(txt, &j) : 0);
        if (cx + dots <= w) cut = i;
        if (cx > w) { memcpy(b, txt, cut); strcpy(b + cut, "..."); txt = b; break; }
    }
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = f;
    d.color = col;
    d.align = al;
    d.flag = LV_TEXT_FLAG_EXPAND;
    lv_area_t a = {x, y, (lv_coord_t)(x + w - 1), (lv_coord_t)(y + f->line_height - 1)};
    lv_draw_label(dc, &d, &a, txt, nullptr);
}

static void calRect(lv_draw_ctx_t *dc, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h, lv_color_t col, lv_coord_t r) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = col;
    d.radius = r;
    lv_area_t a = {x, y, (lv_coord_t)(x + w - 1), (lv_coord_t)(y + h - 1)};
    lv_draw_rect(dc, &d, &a);
}

static int32_t calViewH() { return lv_obj_get_height(calBox) - (s_calList ? CAL_HEAD_H : 0); }

static void calDrawAgenda(lv_draw_ctx_t *dc, const lv_area_t &o, const lv_area_t &clip) {
    const int32_t today = ctDayNum(s_calNow, calTz());
    int i = 0;
    while (i < s_calN && s_calTop[i] + CAL_CARD_H + 10 - s_calScroll < clip.y1 - o.y1) i++;
    // Gün sütunu: grubun ilk satırından başlar; grup yukarı taşarsa üstte yapışık kalır
    int g = i;
    while (g > 0 && g < s_calN && ctGroupDay(s_calTab->r[s_calIdx[g - 1]], s_calNow, calTz()) == ctGroupDay(s_calTab->r[s_calIdx[g]], s_calNow, calTz())) g--;
    for (int k = g; k < s_calN && s_calTop[k] - s_calScroll <= clip.y2 - o.y1;) {
        const int32_t day = ctGroupDay(s_calTab->r[s_calIdx[k]], s_calNow, calTz());
        int e = k + 1;
        while (e < s_calN && ctGroupDay(s_calTab->r[s_calIdx[e]], s_calNow, calTz()) == day) e++;
        int32_t y = s_calTop[k] - s_calScroll;
        const int32_t maxY = s_calTop[e - 1] - s_calScroll;      // en çok son kartın hizasına iner
        if (y < 0) y = maxY < 0 ? maxY : 0;
        int cy, cm, cd, wd;
        ctCivil(day, &cy, &cm, &cd, &wd);
        char b[24];
        snprintf(b, sizeof(b), "%d", cd);
        calDrawText(dc, o.x1, (lv_coord_t)(o.y1 + y + 2), CAL_CARD_X - 4, &font_tr_28, day == today ? COL_ACCENT : COL_TEXT, b, LV_TEXT_ALIGN_CENTER);
        ctFmtDay(b, sizeof(b), day);
        calDrawText(dc, o.x1, (lv_coord_t)(o.y1 + y + 34), CAL_CARD_X - 4, &font_tr_16, day == today ? COL_ACCENT : COL_DIM, b, LV_TEXT_ALIGN_CENTER);
        k = e;
    }
    const lv_coord_t x0 = o.x1 + CAL_CARD_X, w = CAL_W - CAL_CARD_X - CAL_SB_W - 4;
    for (; i < s_calN; i++) {
        const int32_t y = s_calTop[i] - s_calScroll;
        if (y > clip.y2 - o.y1) break;
        const CtRec &r = s_calTab->r[s_calIdx[i]];
        const lv_coord_t Y = (lv_coord_t)(o.y1 + y);
        const bool live = s_calTimeOk && r.start <= s_calNow;
        calRect(dc, x0, Y, w, CAL_CARD_H, COL_PANEL, 6);
        calRect(dc, x0, Y, 6, CAL_CARD_H, calModeCol(r.modes), 3);
        lv_coord_t x = x0 + 16;
        const lv_coord_t xe = x0 + w - 10;
        char t[160], u[32];
        lv_coord_t sw = 0;
        if (s_calTimeOk) {
            ctFmtStatus(t, sizeof(t), r, s_calNow);
            sw = lv_txt_get_width(t, strlen(t), &font_tr_16, 0, LV_TEXT_FLAG_NONE);
            if (live) calRect(dc, xe - sw - 16, Y + 6, sw + 20, 24, COL_GOOD, 6);
            calDrawText(dc, xe - sw - 6, Y + 9, sw + 4, &font_tr_16, live ? COL_TEXT : COL_DIM, t);
            sw += 26;
        }
        if (contestStarred(r.id)) { calDrawStar(dc, x, Y + 9); x += CAL_STAR_PX + 6; }
        calDrawText(dc, x, Y + 7, xe - sw - x, &font_tr_20, (r.flags & CT_F_BIG) ? COL_ACCENT : COL_TEXT, r.name);
        ctFmtRange(t, sizeof(t), r, calTz());
        size_t n = strlen(t);
        ctFmtModes(u, sizeof(u), r.modes);
        n += snprintf(t + n, sizeof(t) - n, "  ·  %s  ·  ", u);
        if (n < sizeof(t)) ctFmtBands(t + n, sizeof(t) - n, r.bands);
        calDrawText(dc, x0 + 16, Y + 35, xe - x0 - 16, &font_tr_16, COL_DIM, t);
    }
}

static const lv_coord_t CAL_COLX[6] = {8, 34, 300, 402, 500, 592};
static const lv_coord_t CAL_COLW[6] = {20, 264, 100, 96, 90, 184};

static void calDrawList(lv_draw_ctx_t *dc, const lv_area_t &o, const lv_area_t &clip) {
    static const char *head[6] = {"", "YARIŞMA", "BAŞLANGIÇ", "BİTİŞ", "MOD", "BANT"};
    int i = (int)((clip.y1 - o.y1 - CAL_HEAD_H + s_calScroll) / CAL_ROW_H);
    if (i < 0) i = 0;
    for (; i < s_calN; i++) {
        const int32_t y = CAL_HEAD_H + s_calTop[i] - s_calScroll;
        if (y > clip.y2 - o.y1) break;
        const CtRec &r = s_calTab->r[s_calIdx[i]];
        const lv_coord_t Y = (lv_coord_t)(o.y1 + y), T = Y + 8;
        calRect(dc, o.x1, Y, CAL_W - CAL_SB_W - 4, CAL_ROW_H - 2, COL_PANEL, 4);
        if (contestStarred(r.id)) calDrawStar(dc, o.x1 + CAL_COLX[0], Y + 7);
        char t[100];
        calDrawText(dc, o.x1 + CAL_COLX[1], T, CAL_COLW[1], &font_tr_16, (r.flags & CT_F_BIG) ? COL_ACCENT : COL_TEXT, r.name);
        ctFmtWhen(t, sizeof(t), r.start, calTz());
        calDrawText(dc, o.x1 + CAL_COLX[2], T, CAL_COLW[2], &font_tr_16, s_calTimeOk && r.start <= s_calNow ? COL_GOOD : COL_TEXT, t);
        ctFmtWhen(t, sizeof(t), r.end, calTz());
        calDrawText(dc, o.x1 + CAL_COLX[3], T, CAL_COLW[3], &font_tr_16, COL_TEXT, t);
        ctFmtModes(t, sizeof(t), r.modes);
        calDrawText(dc, o.x1 + CAL_COLX[4], T, CAL_COLW[4], &font_tr_16, calModeCol(r.modes), t);
        ctFmtBands(t, sizeof(t), r.bands);
        calDrawText(dc, o.x1 + CAL_COLX[5], T, CAL_COLW[5], &font_tr_16, COL_DIM, t);
    }
    // Başlık en son: üstüne kayan satırları örter
    calRect(dc, o.x1, o.y1, CAL_W, CAL_HEAD_H, COL_BG, 0);
    for (int c = 1; c < 6; c++) calDrawText(dc, o.x1 + CAL_COLX[c], o.y1 + 3, CAL_COLW[c], &font_tr_16, COL_DIM, head[c]);
}

static void onCalDraw(lv_event_t *e) {
    lv_draw_ctx_t *dc = lv_event_get_draw_ctx(e);
    lv_area_t o, clip;
    lv_obj_get_coords(calBox, &o);
    const lv_area_t *old = dc->clip_area;
    if (!_lv_area_intersect(&clip, old, &o)) return;
    dc->clip_area = &clip;
    if (!s_calN) {
        lv_draw_label_dsc_t d;
        lv_draw_label_dsc_init(&d);
        d.font = &font_tr_20;
        d.color = COL_DIM;
        d.align = LV_TEXT_ALIGN_CENTER;
        d.line_space = 8;
        lv_area_t a = {(lv_coord_t)(o.x1 + 40), (lv_coord_t)(o.y1 + 100), (lv_coord_t)(o.x2 - 40), o.y2};
        lv_draw_label(dc, &d, &a, s_calEmpty, nullptr);
    } else {
        if (s_calList) calDrawList(dc, o, clip); else calDrawAgenda(dc, o, clip);
        const int32_t vh = calViewH();
        if (s_calContentH > vh) {                       // kaydırma çubuğu
            int32_t bh = vh * vh / s_calContentH;
            if (bh < 24) bh = 24;
            const int32_t by = (vh - bh) * s_calScroll / (s_calContentH - vh);
            calRect(dc, o.x2 - 5, (lv_coord_t)(o.y2 - vh + 1 + by), 5, (lv_coord_t)bh, COL_UNKNOWN, 2);
        }
    }
    dc->clip_area = old;
}

static bool calScrollTo(int32_t y) {                    // dönen: sınıra dayandı mı
    int32_t mx = s_calContentH - calViewH();
    if (mx < 0) mx = 0;
    const int32_t v = y < 0 ? 0 : y > mx ? mx : y;
    if (v != s_calScroll) {
        s_calScroll = v;
        lv_obj_invalidate(calBox);
    }
    return v != y;
}

// Satır indeksini ve metinleri yeniden kurar (LVGL nesnesi yaratmaz): veri,
// ayar, süzgeç ya da dakika değişince
static void calRebuild() {
    if (!s_calTab || !s_calIdx || !s_calTop) return;
    const Settings s = settingsGet();
    ContestInfo inf;
    contestInfo(&inf);
    const time_t now = time(nullptr);
    s_calTimeOk = now > 1700000000;
    // Saat hiç gelmediyse (internetsiz soğuk açılış) son indirme anına göre listele
    s_calNow = s_calTimeOk ? (int64_t)now : inf.fetchedAt;
    s_calF.days = s.ctDays;
    s_calN = ctViewBuild(*s_calTab, s_calF, s_calNow, calTz(), s_calIdx, CT_MAX_REC, &s_calNoBand);
    int32_t y = 0, prev = 0;
    for (int i = 0; i < s_calN; i++) {
        if (!s_calList) {
            const int32_t d = ctGroupDay(s_calTab->r[s_calIdx[i]], s_calNow, calTz());
            if (i && d != prev) y += 10;
            prev = d;
        }
        s_calTop[i] = y;
        y += s_calList ? CAL_ROW_H : CAL_CARD_H + 6;
    }
    s_calContentH = y;

    if (inf.haveData) strlcpy(s_calEmpty, "Bu süzgeçlere uyan yarışma yok", sizeof(s_calEmpty));
    else if (inf.err[0]) snprintf(s_calEmpty, sizeof(s_calEmpty), "Takvim alınamadı: %s\nKendiliğinden yeniden denenecek", inf.err);
    else strlcpy(s_calEmpty, g_wifiState != WS_CONNECTED ? "Takvim için Wi-Fi bağlantısı bekleniyor"
                           : !s_calTimeOk ? "Saat senkronu bekleniyor" : "Takvim indiriliyor...", sizeof(s_calEmpty));

    char b[160];
    const int di = ctDaysIdx(s.ctDays);
    size_t k = snprintf(b, sizeof(b), "%d yarışma, %s", s_calN, CT_DAYS_TXT[di < 0 ? 2 : di]);
    if (s_calNoBand) snprintf(b + k, sizeof(b) - k, " · %d yarışmanın bandı bilinmiyor", s_calNoBand);
    lv_label_set_text(calFoot, b);
    const bool stale = inf.haveData && (!s_calTimeOk || (int64_t)now - inf.fetchedAt > 36 * 3600);
    if (stale) {
        char w[24];
        ctFmtWhen(w, sizeof(w), inf.fetchedAt, calTz());
        snprintf(b, sizeof(b), "Son güncelleme %s%s%s%s", w, inf.err[0] ? " · " : "", inf.err, s_calTimeOk ? "" : " · saat ayarlı değil, kalan süre gösterilmiyor");
        lv_label_set_text(calStale, b);
    }
    showObj(calStale, stale);
    lv_obj_set_height(calBox, stale ? CAL_H - 18 : CAL_H);
    lv_obj_update_layout(calBox);
    calScrollTo(s_calScroll);                           // liste kısaldıysa sınıra çek
    lv_obj_invalidate(calBox);
}

static void calBtnsShow() {
    const bool on[9] = {!s_calList, s_calList, s_calF.mode == CTF_ALL, s_calF.mode == CTF_CW, s_calF.mode == CTF_SSB,
                        s_calF.mode == CTF_DIG, s_calF.band >= 0, s_calF.big, false};
    for (int i = 0; i < 9; i++) lv_obj_set_style_bg_color(calBtn[i], on[i] ? lv_color_hex(0x1565C0) : lv_color_hex(0x37474F), 0);
    char b[24], bt[12] = "hepsi";
    if (s_calF.band >= 0) ctFmtBands(bt, sizeof(bt), 1UL << s_calF.band);
    snprintf(b, sizeof(b), "Bant: %s", bt);
    lv_label_set_text(lv_obj_get_child(calBtn[6], 0), b);
    lv_label_set_text(lv_obj_get_child(calBtn[8], 0), s_calUtc ? "UTC" : LOCAL_TZ_SHORT);
}

static void onCalBtn(lv_event_t *e) {
    const int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (i < 2) s_calList = i == 1;
    else if (i < 6) s_calF.mode = (uint8_t)(CTF_ALL + i - 2);
    else if (i == 6) {
        const int nb = sizeof(CAL_BANDS);
        int k = 0;
        while (k < nb && CAL_BANDS[k] != s_calF.band) k++;
        s_calF.band = CAL_BANDS[(k + 1) % nb];
    } else if (i == 7) s_calF.big = !s_calF.big;
    else s_calUtc = !s_calUtc;
    if (i != 8) s_calScroll = 0;                        // Local/UTC'de yer korunur
    s_calVel = 0;
    calBtnsShow();
    calRebuild();
}

// ---- Ayrıntı penceresi ----
static void onCalDetail(lv_event_t *e) {
    lv_obj_t *mbox = lv_event_get_current_target(e);
    if (lv_msgbox_get_active_btn(mbox) == 0) {          // LVGL görevi (dahili yığın): NVS güvenli
        if (contestStarToggle(s_calSelId) < 0) notifyPost(NF_SYS, "Yıldız listesi dolu (en çok 32 yarışma)");
        lv_obj_invalidate(calBox);
    }
    lv_msgbox_close_async(mbox);
}

static void calDetail(const CtRec &r) {
    strlcpy(s_calSelId, r.id, sizeof(s_calSelId));
    char l[48], u[48], md[48], bd[100], sp[CT_SPON_MAX], lg[24] = "bilinmiyor", st[48] = "saat ayarlı değil", t[560];
    ctFmtRange(l, sizeof(l), r, contestLocalOff);
    ctFmtRange(u, sizeof(u), r, nullptr);
    ctFmtModes(md, sizeof(md), r.modes);
    ctFmtBands(bd, sizeof(bd), r.bands);
    copyNoRecolor(sp, sizeof(sp), r.sponsor[0] ? r.sponsor : "-");
    if (r.logDue) { ctFmtWhen(lg, sizeof(lg), r.logDue, nullptr); strlcat(lg, " UTC", sizeof(lg)); }
    if (s_calTimeOk) ctFmtStatus(st, sizeof(st), r, (int64_t)time(nullptr));
    snprintf(t, sizeof(t), LOCAL_TZ_SHORT ": %s\nUTC: %s%s\nBant: %s\nMod: %s\nDüzenleyen: %s\nLog son tarihi: %s\nDurum: %s", l, u,
             (r.flags & CT_F_ROLLING) ? "\n(herkes kendi yerel saatinde başlar)" : "", strcmp(bd, "?") ? bd : "bilinmiyor", md, sp, lg, st);
    static const char *add[] = {"Yıldızla ve hatırlat", "Kapat", ""};
    static const char *addNoRem[] = {"Yıldızla", "Kapat", ""};           // hatırlatma AYARLAR'da kapalı
    static const char *del[] = {"Yıldızı kaldır", "Kapat", ""};
    lv_obj_t *mb = mkMsgbox(r.name, t, contestStarred(r.id) ? del : settingsGet().ctRem ? add : addNoRem, onCalDetail, 640);
    lv_obj_set_width(lv_msgbox_get_btns(mb), 590);      // varsayılan genişlikte uzun düğme yazısı sığmıyor
}

// ---- Dokunma: sürükle, savur, seç ----
static void calFlingTick(lv_timer_t *tm) {
    s_calVel = s_calVel * 92 / 100;
    if (!s_calVel || calScrollTo(s_calScroll - s_calVel / 16)) {
        s_calVel = 0;
        lv_timer_pause(tm);
    }
}

static void onCalTouch(lv_event_t *e) {
    const lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *in = lv_indev_get_act();
    if (!in) return;
    if (code == LV_EVENT_PRESSED) {
        s_calWasFling = s_calVel != 0;                  // savrulurken dokunmak yalnız durdurur
        s_calVel = s_calMoved = 0;
        lv_timer_pause(s_calFling);
    } else if (code == LV_EVENT_PRESSING) {
        lv_point_t v;
        lv_indev_get_vect(in, &v);
        s_calMoved += LV_ABS(v.y) + LV_ABS(v.x);
        s_calVel = (s_calVel + v.y * 16) / 2;           // 1/16 px, son hareketlerin ortalaması
        if (s_calMoved > 8 && v.y) calScrollTo(s_calScroll - v.y);
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        if (s_calMoved > 8) {
            if (LV_ABS(s_calVel) > 32) lv_timer_resume(s_calFling); else s_calVel = 0;
            return;
        }
        s_calVel = 0;
        if (code != LV_EVENT_RELEASED || s_calWasFling) return;
        lv_point_t pt;
        lv_indev_get_point(in, &pt);
        lv_area_t o;
        lv_obj_get_coords(calBox, &o);
        const int32_t y = pt.y - o.y1 - (s_calList ? CAL_HEAD_H : 0);
        if (y < 0) return;
        const int32_t h = s_calList ? CAL_ROW_H : CAL_CARD_H;
        for (int i = 0; i < s_calN; i++) {
            const int32_t d = y + s_calScroll - s_calTop[i];
            if (d < 0) return;
            if (d < h) { calDetail(s_calTab->r[s_calIdx[i]]); return; }
        }
    }
}

static void buildCalTab(lv_obj_t *tab) {
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(tab, 6, 0);
    const uint32_t cap = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    s_calTab = (CtTable *)heap_caps_calloc(1, sizeof(CtTable), cap);
    s_calIdx = (uint16_t *)heap_caps_calloc(CT_MAX_REC, sizeof(uint16_t), cap);
    s_calTop = (int32_t *)heap_caps_calloc(CT_MAX_REC, sizeof(int32_t), cap);
    if (!s_calTab || !s_calIdx || !s_calTop) {
        heap_caps_free(s_calTab);
        s_calTab = nullptr;
        mkLabel(tab, &font_tr_20, COL_DIM, "Yarışma takvimi: PSRAM ayrılamadı");
        return;
    }
    calStarInit();
    s_calList = settingsGet().ctView == 1;
    // Genişlik ve metinler test_font_klavye/test_takvim_metinleri_sigar ile denetlenir
    static const struct { lv_coord_t x, w; const char *txt; } B[9] = {
        {0, 82, "Ajanda"}, {86, 62, "Liste"}, {160, 74, "HEPSİ"}, {238, 52, "CW"}, {294, 54, "SSB"}, {352, 94, "DİJİTAL"},
        {458, 122, ""}, {584, 108, "Büyükler"}, {696, 92, ""},
    };
    for (int i = 0; i < 9; i++) {
        calBtn[i] = mkBtn(tab, B[i].x, 0, B[i].w, 40, B[i].txt, onCalBtn, lv_color_hex(0x37474F), (void *)(intptr_t)i);
        lv_obj_set_style_pad_hor(calBtn[i], 2, 0);
        lv_obj_set_style_text_font(lv_obj_get_child(calBtn[i], 0), &font_tr_16, 0);
    }
    calBox = lv_obj_create(tab);
    lv_obj_remove_style_all(calBox);
    lv_obj_set_pos(calBox, 0, CAL_Y);
    lv_obj_set_size(calBox, CAL_W, CAL_H);
    lv_obj_add_flag(calBox, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_clear_flag(calBox, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_CHAIN | LV_OBJ_FLAG_GESTURE_BUBBLE | LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_add_event_cb(calBox, onCalDraw, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(calBox, onCalTouch, LV_EVENT_PRESSED, nullptr);
    lv_obj_add_event_cb(calBox, onCalTouch, LV_EVENT_PRESSING, nullptr);
    lv_obj_add_event_cb(calBox, onCalTouch, LV_EVENT_RELEASED, nullptr);
    lv_obj_add_event_cb(calBox, onCalTouch, LV_EVENT_PRESS_LOST, nullptr);
    s_calFling = lv_timer_create(calFlingTick, 30, nullptr);
    lv_timer_pause(s_calFling);
    calStale = mkLabel(tab, &font_tr_16, COL_FAIR, "");
    lv_label_set_long_mode(calStale, LV_LABEL_LONG_DOT);
    lv_obj_set_size(calStale, CAL_W, font_tr_16.line_height);
    lv_obj_set_pos(calStale, 0, 323);
    calFoot = mkLabel(tab, &font_tr_16, COL_DIM, "");
    lv_obj_set_pos(calFoot, 0, 342);
    calSrc = mkLabel(tab, &font_tr_16, COL_DIM, "Kaynak: contestclock.com (CC BY 4.0)");
    lv_obj_align(calSrc, LV_ALIGN_TOP_RIGHT, 0, 342);
    calBtnsShow();
    calRebuild();
}

// uiTick'ten: yalnız TAKVİM sekmesi açıkken ve ekran açıkken
static void calTick(time_t now) {
    static uint32_t verSeen = 0xFFFFFFFF, setSeen = 0xFFFFFFFF;
    static time_t   minSeen = 0;
    static uint8_t  wifiSeen = 0xFF;
    if (!s_calTab) return;
    if (s_scrOffGm || lv_tabview_get_tab_act(s_tabview) != TAB_CAL) {
        if (s_calVel) { s_calVel = 0; lv_timer_pause(s_calFling); }
        s_calDirty = true;
        return;
    }
    if (g_contestVersion != verSeen) {
        verSeen = g_contestVersion;
        contestCopy(s_calTab);
        s_calDirty = true;
    }
    if (g_settingsVersion != setSeen || now / 60 != minSeen || g_wifiState != wifiSeen) s_calDirty = true;
    if (!s_calDirty) return;
    s_calDirty = false;
    setSeen = g_settingsVersion;
    minSeen = now / 60;
    wifiSeen = g_wifiState;
    calRebuild();
}

// ---------------------------------------------------------------------
//  Sekmeler arası otomatik gezinme (AYARLAR'dan; varsayılan KAPALI)
//  Kapalıyken zamanlayıcı YOKTUR (silinir). Açıkken 1 sn'lik zamanlayıcı
//  lib/autonav kararını uygular: AYARLAR'dayken bekler, dokunulunca 60 sn durur.
// ---------------------------------------------------------------------
static lv_timer_t *s_anTimer = nullptr;
static uint32_t    s_anLastSwitch = 0;
static uint16_t    s_anSec = AN_DEFAULT_SEC;
static lv_obj_t   *anSwitch, *anSlider, *anValue, *anSliderLbl;

static lv_obj_t *swWin = nullptr;        // "Ağları tara" penceresi: açıkken gezinme durur
static bool s_scrOffForAn = false;       // ekran koruyucu kapalıyken gezinme durur
static void anTick(lv_timer_t *) {
    if (lv_scr_act() != s_main) return;
    if (s_scrOffForAn || swWin) { s_anLastSwitch = lv_tick_get(); return; }
    if (s_kb && !lv_obj_has_flag(s_kb, LV_OBJ_FLAG_HIDDEN)) { s_anLastSwitch = lv_tick_get(); return; }
    int cur = lv_tabview_get_tab_act(s_tabview);
    uint32_t sinceTouch = lv_disp_get_inactive_time(nullptr);
    if (!anShouldAdvance(lv_tick_elaps(s_anLastSwitch), sinceTouch, s_anSec, cur)) return;
    int next = anNextTab(cur);
    if (next < 0) return;
    lv_tabview_set_act(s_tabview, next, LV_ANIM_OFF);   // olay üretmez:
    updateHdrClock(time(nullptr));                       // üst çubuk saatini elle tazele
    s_anLastSwitch = lv_tick_get();
}

static void anApply(bool on, uint16_t sec) {
    s_anSec = anClampSec(sec);
    if (on && !s_anTimer) {
        s_anTimer = lv_timer_create(anTick, 1000, nullptr);
        s_anLastSwitch = lv_tick_get();
        Serial.printf("[UI] Otomatik gezinme ACIK (%u sn)\n", (unsigned)s_anSec);
    } else if (!on && s_anTimer) {
        lv_timer_del(s_anTimer);        // kapalıyken hiçbir zamanlayıcı çalışmaz
        s_anTimer = nullptr;
        Serial.println("[UI] Otomatik gezinme KAPALI");
    }
}

static void anShowControls(bool on, uint16_t sec) {
    if (on) lv_obj_add_state(anSwitch, LV_STATE_CHECKED); else lv_obj_clear_state(anSwitch, LV_STATE_CHECKED);
    lv_slider_set_value(anSlider, sec, LV_ANIM_OFF);
    char b[16];
    snprintf(b, sizeof(b), "%u sn", (unsigned)sec);
    lv_label_set_text(anValue, b);
    if (on) {
        lv_obj_clear_flag(anSlider, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(anValue, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(anSliderLbl, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(anSlider, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(anValue, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(anSliderLbl, LV_OBJ_FLAG_HIDDEN);
    }
}

static void onAnSwitch(lv_event_t *) {
    Settings s = settingsGet();
    s.autoNavOn = lv_obj_has_state(anSwitch, LV_STATE_CHECKED);
    anApply(s.autoNavOn, s.autoNavSec);          // hemen başlar / hemen durur
    anShowControls(s.autoNavOn, s.autoNavSec);
    settingsApply(s);                            // NVS
}

static void onAnSlider(lv_event_t *e) {
    uint16_t v = anClampSec(lv_slider_get_value(anSlider));
    char b[16];
    snprintf(b, sizeof(b), "%u sn", (unsigned)v);
    lv_label_set_text(anValue, b);
    s_anSec = v;
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) {   // NVS'e yalnız bırakınca yaz
        Settings s = settingsGet();
        s.autoNavSec = v;
        settingsApply(s);
    }
}

static void setTabRefresh(bool scrolling);
static void setCloseLists();
static void onTabChanged(lv_event_t *) {
    s_anLastSwitch = lv_tick_get();      // elle geçiş de sayacı sıfırlar
    kbHide();
    setCloseLists();
    updateHdrClock(time(nullptr));       // SAAT'e girip çıkınca üst çubuk saati
    setTabRefresh(false);                // AYARLAR açıldıysa yazıları hemen tazele
}

// ---------------------------------------------------------------------
//  AYARLAR sekmesi (solda 8 düğmeli menü, sağda seçili bölüm)
// ---------------------------------------------------------------------
static lv_obj_t *taCall, *taLoc, *taHost, *taPort, *taLogin, *setStatus;
static lv_obj_t *taOpName, *taOpMail;
static lv_obj_t *brSlider, *brValue;
static void brShow(uint8_t pct);
static void ssShowControls(const Settings &s);
static lv_obj_t *wlCount, *wlRows[WL_MAX], *wlName[WL_MAX], *wlRssi[WL_MAX], *wlStatus;
static lv_obj_t *taSsid, *taPass, *taWebPass, *webInfo;
static char      wlSsidCopy[WL_MAX][WL_SSID_MAX + 1];   // sil onayı için
static uint32_t  s_wlVerSeen = 0xFFFFFFFF;
static uint32_t  s_setVerSeen = 0xFFFFFFFF;

static void setMsg(lv_obj_t *lbl, bool ok, const char *txt) {
    lv_obj_set_style_text_color(lbl, ok ? COL_GOOD : COL_POOR, 0);
    lv_label_set_text(lbl, txt);
}

// Metin kutusunu yalnız KAYITLI değer değiştiyse yaz: parlaklık/saat görünümü
// kaydı ya da başka alanın kaydı, kullanıcının henüz Kaydet'e basmadığı
// düzenlemeleri silmesin.
static void taSync(lv_obj_t *ta, const char *now, const char *prev, bool force) {
    if (force || strcmp(now, prev) != 0) lv_textarea_set_text(ta, now);
}

static void fillSettingsFields() {
    static bool     s_filled = false;
    static Settings s_prev;
    Settings s = settingsGet();
    char port[8], pport[8];
    snprintf(port, sizeof(port), "%u", s.clusterPort);
    snprintf(pport, sizeof(pport), "%u", s_prev.clusterPort);
    bool f = !s_filled;
    taSync(taCall, s.callsign, s_prev.callsign, f);
    taSync(taLoc, s.homeLoc, s_prev.homeLoc, f);
    taSync(taHost, s.clusterHost, s_prev.clusterHost, f);
    taSync(taPort, port, pport, f);
    taSync(taLogin, s.clusterLogin, s_prev.clusterLogin, f);
    taSync(taOpName, s.opName, s_prev.opName, f);
    taSync(taOpMail, s.opEmail, s_prev.opEmail, f);
    s_prev = s;
    s_filled = true;
    brShow(s.brightPct);
    ssShowControls(s);
    anShowControls(s.autoNavOn, s.autoNavSec);
    anApply(s.autoNavOn, s.autoNavSec);
    refreshStationPos();
    extShowControls(s);
    s_dxDirty = true;                    // yön/mesafe yeni lokatöre göre
}

// Madde 31: hatalı alan kırmızı çerçeveyle işaretlenir (Kaydet ile aynı
// bölümde, klavye kapanınca hepsi görünür); ileti alanın adıyla başlar. Bir sonraki Kaydet'te temizlenir.
static lv_obj_t *s_errTa = nullptr;
static void fieldErrClear() {
    if (!s_errTa) return;
    lv_obj_remove_local_style_prop(s_errTa, LV_STYLE_BORDER_COLOR, 0);
    lv_obj_remove_local_style_prop(s_errTa, LV_STYLE_BORDER_WIDTH, 0);
    s_errTa = nullptr;
}
static void fieldErr(lv_obj_t *ta, const char *txt) {
    setMsg(setStatus, false, txt);
    fieldErrClear();
    s_errTa = ta;
    lv_obj_set_style_border_color(ta, COL_POOR, 0);
    lv_obj_set_style_border_width(ta, 3, 0);
}

static void upperTrim(const char *in, char *out, size_t n) {
    size_t k = 0;
    for (const char *p = in; *p && k + 1 < n; ++p)
        if (*p != ' ') out[k++] = (char)toupper((unsigned char)*p);
    out[k] = 0;
}

// İstasyon + operatör + cluster tek grupta, tek "Kaydet". Hepsi doğrulanmadan
// hiçbiri yazılmaz. Çağrı/lokatör/giriş/sunucu yalnız ASCII kabul eder (Türkçe
// harf girilirse burada reddedilir; ekran klavyesi zaten kabul etmez).
static void onSaveSettings(lv_event_t *) {
    kbHide();
    Settings s = settingsGet();
    char call[16], loc[8], login[16], name[96], mail[96];
    upperTrim(lv_textarea_get_text(taCall), call, sizeof(call));
    upperTrim(lv_textarea_get_text(taLoc), loc, sizeof(loc));
    upperTrim(lv_textarea_get_text(taLogin), login, sizeof(login));
    opClean(lv_textarea_get_text(taOpName), name, sizeof(name));
    opClean(lv_textarea_get_text(taOpMail), mail, sizeof(mail));
    const char *host = lv_textarea_get_text(taHost);
    long port = atol(lv_textarea_get_text(taPort));
    fieldErrClear();
    if (!callValid(call)) { fieldErr(taCall, "Çağrı işareti geçersiz: 3-15 karakter, yalnız A-Z 0-9 / - (Türkçe harf olmaz)"); return; }
    if (!locValid(loc)) { fieldErr(taLoc, "Lokatör geçersiz: 4 ya da 6 karakter (ör. KN40GX)"); return; }
    if (!opNameValid(name)) { fieldErr(taOpName, "Ad Soyad geçersiz: en çok 40 bayt (Türkçe harf 2 bayt)"); return; }
    if (!opEmailValid(mail)) { fieldErr(taOpMail, "E-posta geçersiz: içinde @ olmalı, boşluk olmamalı, en çok 64 bayt"); return; }
    if (!callValid(login)) { fieldErr(taLogin, "Cluster girişi geçersiz: 3-15 karakter, A-Z 0-9 / -"); return; }
    if (!hostValid(host)) { fieldErr(taHost, "Cluster sunucusu geçersiz: 3-63 karakter, harf, rakam, . -"); return; }
    if (port < 1 || port > 65535) { fieldErr(taPort, "Port geçersiz: 1-65535 arası olmalı"); return; }
    strlcpy(s.callsign, call, sizeof(s.callsign));
    qthSetHome(s.locator, s.homeLoc, loc);
    strlcpy(s.opName, name, sizeof(s.opName));
    strlcpy(s.opEmail, mail, sizeof(s.opEmail));
    strlcpy(s.clusterHost, host, sizeof(s.clusterHost));
    s.clusterPort = (uint16_t)port;
    strlcpy(s.clusterLogin, login, sizeof(s.clusterLogin));
    settingsApply(s);                    // NVS + gerekiyorsa cluster yeniden bağlanır
    lv_textarea_set_text(taOpName, s.opName);   // temizlenmiş hâli göster
    lv_textarea_set_text(taOpMail, s.opEmail);
    setMsg(setStatus, true, "Kaydedildi (ad/e-posta açılış ekranında bir sonraki açılışta görünür)");
}

// ---- Yazılım parlaklığı (örtü) ----
// Bu kartta arka ışık yalnız AÇ/KAPA (CH422G EXIO2 -> MP3302 DISP/EN; PWM yok).
// Ayar, en üst sistem katmanına (lv_layer_sys) konan tıklanamaz, yarı saydam
// siyah bir örtüyle ekranı YAZILIMLA karartır: dokunma alttaki nesnelere geçer,
// klavye ve ileti kutuları da kararır. Arka ışık kısılmaz, güç tasarrufu YOK.
static lv_obj_t *s_dim = nullptr;

static void dimApply(int pct) {
    uint8_t opa = dimOverlayOpa(pct);
    if (!s_dim) {
        s_dim = lv_obj_create(lv_layer_sys());
        lv_obj_remove_style_all(s_dim);
        lv_obj_set_pos(s_dim, 0, 0);
        lv_obj_set_size(s_dim, 800, 480);
        lv_obj_set_style_bg_color(s_dim, lv_color_black(), 0);
        lv_obj_clear_flag(s_dim, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_CLICK_FOCUSABLE |
                                 LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_GESTURE_BUBBLE);
    }
    if (opa == 0) {
        lv_obj_add_flag(s_dim, LV_OBJ_FLAG_HIDDEN);   // %100: örtü çizilmez (ek yük yok)
    } else {
        lv_obj_set_style_bg_opa(s_dim, opa, 0);
        lv_obj_clear_flag(s_dim, LV_OBJ_FLAG_HIDDEN);
    }
}

static void brShow(uint8_t pct) {
    pct = dimClampPct(pct);
    lv_slider_set_value(brSlider, pct, LV_ANIM_OFF);
    lv_label_set_text_fmt(brValue, "%%%u", (unsigned)pct);
    dimApply(pct);
}

static void onBrSlider(lv_event_t *e) {
    uint8_t v = dimClampPct(lv_slider_get_value(brSlider));
    lv_label_set_text_fmt(brValue, "%%%u", (unsigned)v);
    dimApply(v);                                  // sürüklerken canlı
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) {   // NVS'e yalnız bırakınca yaz
        Settings s = settingsGet();
        if (s.brightPct != v) {
            s.brightPct = v;
            settingsApply(s);
        }
    }
}

// ---- Ekran koruyucu: arka ışığı gerçekten KAPATIR (README "Sonraki adımlar" 11) ----
// Karar lib/dispset ssShouldBeOff (testli). Arka ışık CH422G EXIO2 ile sürülür;
// CH422G ve GT911 aynı I2C hattında: Wire'a yalnız LVGL görevi dokunur (board.cpp
// kuralı) ve bu dosyadaki her çağrı o görevde, g_lvglMutex altında çalışır;
// web yalnız g_screenWakeRequest bayrağını koyar. Bu, I2C erişimlerini sıraya
// sokan mevcut kilittir (ayrı bir I2C mutex'i yok).
// İlk dokunuş: dokunmatik okuma geri çağrısı sarmalanır; ekran kapalıyken gelen
// basma yalnız ekranı açar ve parmak kalkana kadar LVGL'e "bırakıldı" bildirilir
// (düğmeye yanlışlıkla basılmaz).
static bool s_scrOff = false;
static bool s_tpSwallow = false;                  // açan dokunuş bitene kadar yut
static void (*s_tpReadOrig)(lv_indev_drv_t *, lv_indev_data_t *) = nullptr;
static uint8_t  s_ssMin = 0;
static bool     s_ntOn = false;
static uint16_t s_ntS = SS_DEF_NIGHT_START, s_ntE = SS_DEF_NIGHT_END;
static lv_obj_t *ssSlider, *ssValue, *ntSwitch, *ntStartDd, *ntEndDd;

static void scrSetOff(bool off) {
    if (off == s_scrOff) return;
    // Önce yaz, başarılıysa durumu değiştir: I2C hatasında s_scrOff gerçek
    // arka ışıkla tutarlı kalır (bir sonraki uiTick'te yeniden denenir).
    if (!boardSetBacklight(!off)) {
        static uint32_t lastLog = 0;
        if (lv_tick_elaps(lastLog) > 10000) {
            lastLog = lv_tick_get();
            Serial.printf("[EKRAN] HATA: CH422G yazilamadi, arka isik %s\n", off ? "kapatilamadi" : "acilamadi");
        }
        return;
    }
    s_scrOff = off;
    s_scrOffForAn = off;
    s_scrOffGm = off;
    g_screenOff = off;
    Serial.printf("[EKRAN] arka isik %s\n", off ? "KAPATILDI (ekran koruyucu)" : "ACILDI");
}

static void scrWake() {
    lv_disp_trig_activity(nullptr);               // dokunulmama süresi sıfırlanır
    scrSetOff(false);
}

static void touchReadWrap(lv_indev_drv_t *drv, lv_indev_data_t *data) {
    s_tpReadOrig(drv, data);
    if (data->state == LV_INDEV_STATE_PR) {
        if (s_scrOff) { scrWake(); s_tpSwallow = true; }
        if (s_tpSwallow) data->state = LV_INDEV_STATE_REL;   // arayüze geçmez
    } else {
        s_tpSwallow = false;
    }
}

static void scrHookTouch() {
    for (lv_indev_t *i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i)) {
        if (i->driver->type == LV_INDEV_TYPE_POINTER && i->driver->read_cb != touchReadWrap) {
            s_tpReadOrig = i->driver->read_cb;
            i->driver->read_cb = touchReadWrap;
        }
    }
}

static int localMinOfDay(time_t now) {
    if (!g_timeSynced) return -1;
    struct tm l;
    localtime_r(&now, &l);
    return l.tm_hour * 60 + l.tm_min;
}

// uiTick'ten (250 ms) çağrılır
static void scrTick(time_t now) {
    if (g_screenWakeRequest) {                   // web: "ekranı şimdi aç"
        g_screenWakeRequest = false;
        scrWake();
    }
    bool off = ssShouldBeOff(lv_disp_get_inactive_time(nullptr), s_ssMin, s_ntOn, s_ntS, s_ntE, localMinOfDay(now));
    // Kapalıyken kural artık geçerli değilse (ör. gece aralığı bitti, ayar
    // kapatıldı) ekran kendiliğinden açılır.
    if (off != s_scrOff) scrSetOff(off);
}

static void ssShowValue(uint8_t m) {
    if (m == 0) lv_label_set_text(ssValue, "Kapalı");
    else lv_label_set_text_fmt(ssValue, "%u dk", (unsigned)m);
}

static void ssShowControls(const Settings &s) {
    s_ssMin = ssClampMin(s.ssMin);
    s_ntOn = s.ntOn;
    s_ntS = ssClampMinOfDay(s.ntStart);
    s_ntE = ssClampMinOfDay(s.ntEnd);
    lv_slider_set_value(ssSlider, s_ssMin, LV_ANIM_OFF);
    ssShowValue(s_ssMin);
    if (s_ntOn) lv_obj_add_state(ntSwitch, LV_STATE_CHECKED); else lv_obj_clear_state(ntSwitch, LV_STATE_CHECKED);
    lv_dropdown_set_selected(ntStartDd, s_ntS / 30);     // liste 30 dk adımlı
    lv_dropdown_set_selected(ntEndDd, s_ntE / 30);
    if (s_ntOn) { lv_obj_clear_state(ntStartDd, LV_STATE_DISABLED); lv_obj_clear_state(ntEndDd, LV_STATE_DISABLED); }
    else        { lv_obj_add_state(ntStartDd, LV_STATE_DISABLED);   lv_obj_add_state(ntEndDd, LV_STATE_DISABLED); }
}

static void onSsSlider(lv_event_t *e) {
    uint8_t v = ssClampMin(lv_slider_get_value(ssSlider));
    ssShowValue(v);
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) {    // NVS'e yalnız bırakınca yaz
        Settings s = settingsGet();
        if (s.ssMin != v) { s.ssMin = v; s_ssMin = v; settingsApply(s); }
    }
}

static void onNtChanged(lv_event_t *) {
    Settings s = settingsGet();
    s.ntOn = lv_obj_has_state(ntSwitch, LV_STATE_CHECKED);
    // Yalnız listede seçimi değişen uç yazılır (web'den 30 dk dışı bir değer
    // girildiyse dokunulmayan uç korunur)
    uint16_t a = lv_dropdown_get_selected(ntStartDd) * 30, b = lv_dropdown_get_selected(ntEndDd) * 30;
    if (a != s.ntStart / 30 * 30) s.ntStart = a;
    if (b != s.ntEnd / 30 * 30) s.ntEnd = b;
    ssShowControls(s);
    settingsApply(s);
}

static lv_obj_t *mkTimeDd(lv_obj_t *p, lv_coord_t x, lv_coord_t y, lv_event_cb_t cb = onNtChanged) {
    static char opts[48 * 6 + 1];
    if (!opts[0]) {
        size_t k = 0;
        for (int i = 0; i < 48; i++)
            k += snprintf(opts + k, sizeof(opts) - k, "%02d:%02d%s", i / 2, (i % 2) * 30, i < 47 ? "\n" : "");
    }
    lv_obj_t *dd = lv_dropdown_create(p);
    lv_dropdown_set_options(dd, opts);
    lv_obj_set_pos(dd, x, y);
    lv_obj_set_size(dd, 120, 44);
    lv_obj_set_style_text_font(dd, &font_tr_20, 0);
    lv_obj_set_style_text_font(lv_dropdown_get_list(dd), &font_tr_20, 0);
    lv_obj_add_event_cb(dd, cb, LV_EVENT_VALUE_CHANGED, nullptr);
    return dd;
}

// ---- Pil ölçümü (README "Sonraki adımlar" 10; varsayılan KAPALI) ----
// Ölçüm src/battery_mon.cpp (IO6, ADC1), hesap lib/battery (testli).
// Kapalıyken üst çubukta ve AYARLAR'da değer gösterilmez, IO6 okunmaz.
static bool      s_batOn = false;
static lv_obj_t *batSwitch, *batInfo;

static const char *batSymbol(int pct, uint8_t st) {
    if (st == BAT_ST_CHARGING) return LV_SYMBOL_CHARGE;
    if (pct >= 90) return LV_SYMBOL_BATTERY_FULL;
    if (pct >= 65) return LV_SYMBOL_BATTERY_3;
    if (pct >= 40) return LV_SYMBOL_BATTERY_2;
    if (pct >= 15) return LV_SYMBOL_BATTERY_1;
    return LV_SYMBOL_BATTERY_EMPTY;
}

// Üst çubuk parçası (recolor biçiminde, sonda iki boşluk); kapalıyken ""
static void batHeaderText(char *out, size_t n) {
    out[0] = 0;
    if (!s_batOn) return;
    BatInfo b = batMonGet();
    if (!b.enabled) return;
    if (b.status == BAT_ST_ABSENT || b.pct < 0) {
        snprintf(out, n, "#8B98A5 " LV_SYMBOL_BATTERY_EMPTY " --#  ");
        return;
    }
    const char *col = b.status == BAT_ST_CHARGING ? "4FC3F7"
                    : b.status == BAT_ST_LOW || b.pct < 15 ? "C62828"
                    : b.pct < 40 ? "C99A06" : "2E9E44";
    snprintf(out, n, "#%s %s %d%%#  ", col, batSymbol(b.pct, b.status), b.pct);
}

static void batShowSettings(bool on) {
    s_batOn = on;
    if (on != lv_obj_has_state(batSwitch, LV_STATE_CHECKED)) {
        if (on) lv_obj_add_state(batSwitch, LV_STATE_CHECKED); else lv_obj_clear_state(batSwitch, LV_STATE_CHECKED);
    }
    char b[128];
    if (!on) {
        snprintf(b, sizeof(b), "Kapalı: IO6 okunmuyor, üst çubukta gösterilmez.\nÖnce J6'ya bölücüyü bağlayın (README \"Pil gerilimi\").");
    } else {
        BatInfo bi = batMonGet();
        if (!bi.enabled) snprintf(b, sizeof(b), "Ölçülüyor...");
        else if (bi.status == BAT_ST_ABSENT)
            snprintf(b, sizeof(b), "Pil: %d.%02d V  ·  %s\n(bölücü x%.2f, IO6)", bi.mv / 1000, (bi.mv % 1000) / 10,
                     batStatusText((BatStatus)bi.status), (double)BAT_DIV_RATIO);
        else
            snprintf(b, sizeof(b), "Pil: %d.%02d V  ·  %%%d  ·  %s\n(bölücü x%.2f, IO6; yaklaşık, yük altında düşük görünür)",
                     bi.mv / 1000, (bi.mv % 1000) / 10, bi.pct, batStatusText((BatStatus)bi.status), (double)BAT_DIV_RATIO);
    }
    if (strcmp(lv_label_get_text(batInfo), b) != 0) lv_label_set_text(batInfo, b);
}

static void onBatSwitch(lv_event_t *) {
    Settings s = settingsGet();
    s.batOn = lv_obj_has_state(batSwitch, LV_STATE_CHECKED);
    s_batOn = s.batOn;
    settingsApply(s);
    batShowSettings(s.batOn);
}

// ---- Wi-Fi listesi ----
// Soruda adı gösterilen ağ: soru açıkken liste web'den değişirse satır numarası başka ağa kayar
static char s_wlDelSsid[WL_SSID_MAX + 1] = "";
static void onWifiDelConfirm(lv_event_t *e) {
    lv_obj_t *mbox = lv_event_get_current_target(e);
    if (lv_msgbox_get_active_btn(mbox) == 0) {                               // "Evet"
        if (wifiStoreRemoveSsid(s_wlDelSsid)) setMsg(wlStatus, true, "Ağ silindi");
    }
    lv_msgbox_close_async(mbox);
}

static void onWifiDel(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    static const char *btns[] = {"Evet", "Hayır", ""};
    char txt[80], name[WL_SSID_MAX + 1];
    strlcpy(s_wlDelSsid, wlSsidCopy[idx], sizeof(s_wlDelSsid));
    wlDisplayName(s_wlDelSsid, name, sizeof(name));
    snprintf(txt, sizeof(txt), "\"%s\" ağı silinsin mi?", name);
    lv_obj_t *mbox = lv_msgbox_create(nullptr, "Kayıtlı ağı sil", txt, btns, false);
    lv_obj_set_width(mbox, 460);
    lv_obj_set_style_text_font(mbox, &font_tr_20, 0);
    lv_obj_set_height(lv_msgbox_get_btns(mbox), 60);
    lv_obj_add_event_cb(mbox, onWifiDelConfirm, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)idx);
    lv_obj_center(mbox);
}

static void onWifiAdd(lv_event_t *) {
    kbHide();
    const char *ssid = lv_textarea_get_text(taSsid), *pass = lv_textarea_get_text(taPass);
    if (!wlValid(ssid, pass)) { setMsg(wlStatus, false, "SSID 1-32 karakter; şifre boş ya da 8-63 karakter"); return; }
    if (!wifiStoreAdd(ssid, pass)) { setMsg(wlStatus, false, "Kaydedilemedi"); return; }
    g_wifiRetryNow = true;               // bağlı değilse hemen dene
    lv_textarea_set_text(taSsid, "");
    lv_textarea_set_text(taPass, "");
    setMsg(wlStatus, true, "Ağ kaydedildi (bağlı değilse hemen denenir)");
}

// ---- "Ağları tara" penceresi (madde 43) ----
// Tarama web paneliyle ORTAK (net.h wifiScanRequest / wifiScanGet): Wi-Fi
// görevinde yapılır, burada yalnız durum yoklanır (uiTick, 250 ms). Pencere ana
// ekranın çocuğu ve opak: başlık çubuğu görünür kalır, alttaki sekme çizilmez.
// Şifre yalnız metin kutusunda durur; wifiStoreAdd'e doğrudan oradan verilir
// (LVGL görevi, dahili yığın: NVS güvenli), kayda ve loga ayrıca kopyalanmaz.
#define SW_SHOW_MAX 20
static lv_obj_t   *swList, *swStatus, *swScanBtn;      // liste sayfası
static lv_obj_t   *swForm, *swTitle, *swInfo, *swPass, *swEye, *swEyeLbl, *swMsg;   // şifre sayfası
static WlScanItem *s_swItems = nullptr;                        // PSRAM, WIFI_SCAN_MAX öğe
static int         s_swN = 0, s_swSel = -1;
static bool        s_swWait = false;                           // sonuç bekleniyor

// Kutudaki şifreyi LVGL'in tamponlarında da sıfırlayıp siler
static void swWipePass() {
    if (!swPass) return;
    lv_textarea_t *t = (lv_textarea_t *)swPass;
    if (t->pwd_tmp) memset(t->pwd_tmp, 0, strlen(t->pwd_tmp));
    char *txt = lv_label_get_text(t->label);
    memset(txt, 0, strlen(txt));
    lv_textarea_set_text(swPass, "");
}

static void swSetPassHidden(bool hide) {
    lv_textarea_t *t = (lv_textarea_t *)swPass;
    if (hide == lv_textarea_get_password_mode(swPass)) return;
    if (hide) {
        lv_textarea_set_password_mode(swPass, true);           // etiket '*' ile yeniden yazılır
    } else {
        // LVGL gizli kopyayı silmeden bırakır: önce al, sıfırla, sonra kipi değiştir
        char tmp[WL_PASS_MAX + 1];
        strlcpy(tmp, t->pwd_tmp ? t->pwd_tmp : "", sizeof(tmp));
        if (t->pwd_tmp) memset(t->pwd_tmp, 0, strlen(t->pwd_tmp));
        lv_textarea_set_password_mode(swPass, false);
        lv_textarea_set_text(swPass, tmp);
        memset(tmp, 0, sizeof(tmp));
        __asm__ __volatile__("" : : "r"(tmp) : "memory");      // derleyici silmeyi atmasın
    }
    lv_label_set_text(swEyeLbl, hide ? "Göster" : "Gizle");
}

static void swShowList() {
    kbHide();
    swWipePass();
    s_swSel = -1;
    lv_obj_add_flag(swForm, LV_OBJ_FLAG_HIDDEN);
}

static void onSwEye(lv_event_t *) { swSetPassHidden(!lv_textarea_get_password_mode(swPass)); }
static void onSwBack(lv_event_t *) { swShowList(); }

static void onSwClose(lv_event_t *) {
    kbHide();
    swWipePass();
    lv_obj_add_flag(swWin, LV_OBJ_FLAG_HIDDEN);                // silinene kadar dokunma almasın
    lv_obj_del_async(swWin);                                   // düğmenin kendi olayındayız
    swWin = swList = swForm = swPass = nullptr;
    s_swWait = false;
    s_swSel = -1;
}

static void onSwRow(lv_event_t *e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (i < 0 || i >= s_swN) return;
    const WlScanItem &it = s_swItems[i];
    char name[WL_SSID_MAX + 1], b[160];
    wlDisplayName(it.ssid, name, sizeof(name));
    const bool saved = wifiStoreHas(it.ssid);
    if (it.open && saved) { setMsg(swStatus, true, "Bu açık ağ zaten kayıtlı"); return; }
    if (wifiStoreFullFor(it.ssid)) {
        setMsg(swStatus, false, "Kayıtlı ağ listesi dolu (" WL_MAX_STR "). Önce AYARLAR'dan bir ağ silin.");
        return;
    }
    s_swSel = i;
    lv_label_set_text(swTitle, name);
    snprintf(b, sizeof(b), "%s  ·  %d dBm%s", it.open ? "Açık ağ: şifre gerekmez, trafiği başkaları görebilir" : "Şifreli",
             (int)it.rssi, saved ? "  ·  kayıtlı: yeni şifre eskisinin yerine geçer" : "");
    lv_label_set_text(swInfo, b);
    lv_label_set_text(swMsg, "");
    swSetPassHidden(true);
    if (it.open) { lv_obj_add_flag(swPass, LV_OBJ_FLAG_HIDDEN);   lv_obj_add_flag(swEye, LV_OBJ_FLAG_HIDDEN); }
    else         { lv_obj_clear_flag(swPass, LV_OBJ_FLAG_HIDDEN); lv_obj_clear_flag(swEye, LV_OBJ_FLAG_HIDDEN); }
    lv_obj_clear_flag(swForm, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(swForm);
    if (!it.open) lv_event_send(swPass, LV_EVENT_FOCUSED, nullptr);   // klavye açılsın (taFocus)
}

static void swFillList() {
    lv_obj_clean(swList);
    lv_obj_scroll_to_y(swList, 0, LV_ANIM_OFF);
    for (int i = 0; i < s_swN; i++) {
        const WlScanItem &it = s_swItems[i];
        lv_obj_t *r = lv_btn_create(swList);
        lv_obj_set_pos(r, 0, i * 50);
        lv_obj_set_size(r, 756, 46);
        lv_obj_set_style_bg_color(r, COL_PANEL, 0);
        lv_obj_set_style_shadow_width(r, 0, 0);
        lv_obj_set_style_pad_all(r, 0, 0);
        lv_obj_add_event_cb(r, onSwRow, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        char b[WL_SSID_MAX + 1];
        wlDisplayName(it.ssid, b, sizeof(b));
        lv_obj_t *l = mkLabel(r, &font_tr_20, COL_TEXT, b);
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_size(l, 390, 26);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 12, 0);
        const int lv = wlSignalLevel(it.rssi);
        l = mkLabel(r, &font_tr_20, lv == 3 ? COL_GOOD : lv == 2 ? COL_FAIR : COL_POOR, LV_SYMBOL_WIFI);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 416, 0);
        l = mkLabel(r, &font_tr_16, COL_TEXT, "");
        lv_label_set_text_fmt(l, "%d dBm", (int)it.rssi);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 452, 0);
        l = mkLabel(r, &font_tr_16, it.open ? COL_FAIR : COL_DIM, it.open ? "Açık" : "Şifreli");
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 550, 0);
        if (wifiStoreHas(it.ssid)) {
            l = mkLabel(r, &font_tr_16, COL_ACCENT, LV_SYMBOL_OK " kayıtlı");
            lv_obj_align(l, LV_ALIGN_LEFT_MID, 650, 0);
        }
    }
}

static void onSwSave(lv_event_t *) {
    if (s_swSel < 0 || s_swSel >= s_swN) return;
    const WlScanItem &it = s_swItems[s_swSel];
    const char *pass = it.open ? "" : lv_textarea_get_text(swPass);
    if (!it.open && (!pass[0] || !wlValid(it.ssid, pass))) { setMsg(swMsg, false, "Şifre 8-63 karakter olmalı"); return; }
    if (wifiStoreFullFor(it.ssid)) { setMsg(swMsg, false, "Kayıtlı ağ listesi dolu (" WL_MAX_STR "). Önce bir ağ silin."); return; }
    if (!wifiStoreAdd(it.ssid, pass)) { setMsg(swMsg, false, "Kaydedilemedi"); return; }
    g_wifiRetryNow = true;                                     // bağlı değilse hemen dene
    char name[WL_SSID_MAX + 1], b[96];
    wlDisplayName(it.ssid, name, sizeof(name));
    snprintf(b, sizeof(b), "Kaydedildi: %s", name);
    swShowList();
    if (!s_swWait) swFillList();                               // "kayıtlı" işareti
    setMsg(swStatus, true, b);
}

static void swStart() {
    if (g_wifiState == WS_PORTAL) { setMsg(swStatus, false, "Kurulum portalı açıkken tarama yapılamaz"); return; }
    wifiScanRequest();                                         // false: web'den başlatılmış tarama sürüyor, onun sonucu beklenir
    s_swWait = true;
    s_swN = 0;
    lv_obj_clean(swList);
    lv_obj_add_state(swScanBtn, LV_STATE_DISABLED);
    lv_obj_set_style_text_color(swStatus, COL_DIM, 0);
    lv_label_set_text(swStatus, "Taranıyor... Bağlantı birkaç saniye yavaşlayabilir");
}
static void onSwScan(lv_event_t *) { swStart(); }

static void swTick() {                                         // uiTick'ten, 250 ms'de bir
    if (!swWin || !s_swWait) return;
    uint8_t st;
    int n = wifiScanGet(s_swItems, WIFI_SCAN_MAX, &st, nullptr);
    if (st == WSCAN_RUNNING) { s_swN = 0; return; }
    s_swWait = false;
    lv_obj_clear_state(swScanBtn, LV_STATE_DISABLED);
    if (st != WSCAN_DONE) {
        s_swN = 0;
        setMsg(swStatus, false, "Tarama başarısız, yeniden deneyin");
        return;
    }
    s_swN = LV_MIN(n, SW_SHOW_MAX);
    if (!s_swN) { setMsg(swStatus, false, "Ağ bulunamadı"); return; }
    swFillList();
    lv_obj_set_style_text_color(swStatus, COL_DIM, 0);
    lv_label_set_text_fmt(swStatus, "%d ağ bulundu; eklemek için birine dokunun", s_swN);
}

static void onSwOpen(lv_event_t *) {
    kbHide();
    if (swWin) return;
    if (!s_swItems) s_swItems = (WlScanItem *)heap_caps_malloc(sizeof(WlScanItem) * WIFI_SCAN_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_swItems) { setMsg(wlStatus, false, "Bellek yetmedi"); return; }
    swWin = mkPanel(s_main, 0, 56, 800, 424);                  // sekmelerin üstü; başlık çubuğu görünür
    lv_obj_set_style_radius(swWin, 0, 0);
    lv_obj_set_style_bg_color(swWin, COL_BG, 0);
    lv_obj_set_style_pad_all(swWin, 12, 0);
    lv_obj_t *t = mkLabel(swWin, &font_tr_20, COL_ACCENT, "Çevredeki Wi-Fi ağları");
    lv_obj_set_pos(t, 0, 0);
    swStatus = mkLabel(swWin, &font_tr_16, COL_DIM, "");
    lv_label_set_long_mode(swStatus, LV_LABEL_LONG_WRAP);      // en çok 2 satır
    lv_obj_set_width(swStatus, 440);
    lv_obj_set_pos(swStatus, 0, 24);
    swScanBtn = mkBtn(swWin, 450, 0, 190, 46, LV_SYMBOL_REFRESH "  Yeniden tara", onSwScan, lv_color_hex(0x1565C0));
    mkBtn(swWin, 650, 0, 126, 46, "Kapat", onSwClose, lv_color_hex(0x37474F));
    swList = lv_obj_create(swWin);
    lv_obj_remove_style_all(swList);
    lv_obj_set_pos(swList, 0, 64);
    lv_obj_set_size(swList, 776, 336);
    lv_obj_set_scroll_dir(swList, LV_DIR_VER);
    lv_obj_add_event_cb(swList, onSetScroll, LV_EVENT_SCROLL, nullptr);

    // Şifre sayfası: klavye alttan 230 px kaplar, üstteki 194 px'e sığar
    swForm = mkPanel(swWin, 0, 0, 776, 400);
    lv_obj_set_style_radius(swForm, 0, 0);
    lv_obj_set_style_bg_color(swForm, COL_BG, 0);
    lv_obj_set_style_pad_all(swForm, 0, 0);
    swTitle = mkLabel(swForm, &font_tr_24, COL_ACCENT, "");
    lv_label_set_long_mode(swTitle, LV_LABEL_LONG_DOT);
    lv_obj_set_size(swTitle, 776, 30);
    swInfo = mkLabel(swForm, &font_tr_16, COL_DIM, "");
    lv_obj_set_pos(swInfo, 0, 34);
    swPass = mkTa(swForm, 0, 68, 370, nullptr, WL_PASS_MAX, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_textarea_set_placeholder_text(swPass, "Wi-Fi şifresi");
    lv_textarea_set_password_mode(swPass, true);
    swEye = mkBtn(swForm, 380, 68, 110, 44, "Göster", onSwEye, lv_color_hex(0x37474F));
    swEyeLbl = lv_obj_get_child(swEye, 0);
    mkBtn(swForm, 500, 68, 150, 44, LV_SYMBOL_SAVE "  Kaydet", onSwSave, lv_color_hex(0x1565C0));
    mkBtn(swForm, 660, 68, 116, 44, "Geri", onSwBack, lv_color_hex(0x37474F));
    swMsg = mkLabel(swForm, &font_tr_16, COL_DIM, "");
    lv_obj_set_pos(swMsg, 0, 122);
    lv_obj_add_flag(swForm, LV_OBJ_FLAG_HIDDEN);
    swStart();
}

static void rebuildWifiList() {
    // Liste kopyası (WL_MAX 10: ~1 KB, şifreler dahil) LVGL görev yığınında değil, PSRAM'de;
    // bir kez ayrılır, her kullanımdan sonra sıfırlanır.
    static WlList *lp = nullptr;
    if (!lp) lp = (WlList *)heap_caps_malloc(sizeof(WlList), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!lp) return;
    WlList &l = *lp;
    wifiStoreGet(l);
    String cur = g_wifiState == WS_CONNECTED ? WiFi.SSID() : String();
    for (int i = 0; i < WL_MAX; i++) {
        if (i >= l.count) { lv_obj_add_flag(wlRows[i], LV_OBJ_FLAG_HIDDEN); continue; }
        lv_obj_clear_flag(wlRows[i], LV_OBJ_FLAG_HIDDEN);
        strlcpy(wlSsidCopy[i], l.e[i].ssid, sizeof(wlSsidCopy[i]));
        char b[64], name[WL_SSID_MAX + 1];
        wlDisplayName(l.e[i].ssid, name, sizeof(name));
        snprintf(b, sizeof(b), "%s%s", name, cur == l.e[i].ssid ? "  (bağlı)" : "");
        lv_label_set_text(wlName[i], b);
        int r = wifiStoreRssiOf(l.e[i].ssid);
        if (r == WL_RSSI_NONE) snprintf(b, sizeof(b), "görülmedi");
        else snprintf(b, sizeof(b), "%d dBm", r);
        lv_label_set_text(wlRssi[i], b);
    }
    lv_label_set_text_fmt(wlCount, "%d / %d", (int)l.count, WL_MAX);
    static int lastCount = -1;
    if (l.count == 0) setMsg(wlStatus, false, "Kayıtlı ağ yok (config.h ağı ya da portal kullanılır)");
    else if (lastCount == 0) setMsg(wlStatus, true, "Ağ kaydedildi");   // eski kırmızı uyarı kalmasın
    lastCount = l.count;
    memset(lp, 0, sizeof(*lp));          // şifre kopyası bellekte kalmasın
}

// ---- Web paneli şifresi ----
// Madde 42: boş kutu + düğme = şifreyi kaldır (onaylı). Şifre boşken web
// panelinde şifre sorulmaz; yedekten geri yükleme (ve ileride OTA) kapalıdır.
static void webPassStore(const char *p) {
    Settings s = settingsGet();
    strlcpy(s.webPass, p, sizeof(s.webPass));
    settingsApply(s);                    // LVGL görevi (dahili yığın): NVS güvenli
    lv_textarea_set_text(taWebPass, "");
    setMsg(webInfo, true, p[0] ? "Web şifresi değiştirildi" : "Web şifresi kaldırıldı: panel şifre sormaz");
}

static void onWebPassClearConfirm(lv_event_t *e) {
    lv_obj_t *mbox = lv_event_get_current_target(e);
    if (lv_msgbox_get_active_btn(mbox) == 0) webPassStore("");   // "Evet"
    lv_msgbox_close_async(mbox);
}

static void onWebPass(lv_event_t *) {
    kbHide();
    const char *p = lv_textarea_get_text(taWebPass);
    size_t n = strlen(p);
    if (!wcPassLenOk(n)) { setMsg(webInfo, false, "Şifre boş ya da 4-32 karakter olmalı"); return; }
    if (n && !asciiPrintable(p)) { setMsg(webInfo, false, "Şifre yalnız ASCII olmalı (Türkçe harf olmaz)"); return; }
    if (n) { webPassStore(p); return; }
    if (!wcAuthRequired(settingsGet().webPass)) { setMsg(webInfo, false, "Şifre zaten boş (panel şifre sormuyor)"); return; }
    static const char *btns[] = {"Evet", "Hayır", ""};
    lv_obj_t *mbox = lv_msgbox_create(nullptr, "Web şifresi",
        "Şifre kaldırılacak; aynı ağdaki herkes ayarları\ndeğiştirebilir. Yedekten yükleme kapanır.\nDevam edilsin mi?", btns, false);
    lv_obj_set_width(mbox, 600);
    lv_obj_set_style_text_font(mbox, &font_tr_20, 0);
    lv_obj_set_height(lv_msgbox_get_btns(mbox), 60);
    lv_obj_add_event_cb(mbox, onWebPassClearConfirm, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_center(mbox);
}

static void onPortalBtn(lv_event_t *)  { g_portalRequested = true; }
static void onReconnBtn(lv_event_t *)  { g_clusterReconnectRequested = true; }

static void onRestartConfirm(lv_event_t *e) {
    lv_obj_t *mbox = lv_event_get_current_target(e);
    uint16_t id = lv_msgbox_get_active_btn(mbox);
    if (id == 0) {                       // "Evet"
        Serial.println("[UI] Yeniden baslatiliyor (kullanici onayi)");
        Serial.flush();
        WiFi.disconnect(true);           // modeme deauth: PMF'li modem yeniden bağlanmayı reddetmesin
        delay(300);
        ESP.restart();
    }
    lv_msgbox_close_async(mbox);
}

static void onRestartBtn(lv_event_t *) {
    static const char *btns[] = {"Evet", "Hayır", ""};
    lv_obj_t *mbox = lv_msgbox_create(nullptr, "Yeniden başlat",
                                      "Kart yeniden başlatılsın mı?\nAyarlar korunur.", btns, false);
    lv_obj_set_width(mbox, 420);
    lv_obj_set_style_text_font(mbox, &font_tr_20, 0);
    lv_obj_set_height(lv_msgbox_get_btns(mbox), 60);
    lv_obj_add_event_cb(mbox, onRestartConfirm, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_center(mbox);
}

// Bölümün (s_setSecObj) içine kart: y ve h px, genişlik SET_W
static lv_obj_t *mkSection(lv_obj_t *sec, lv_coord_t y, lv_coord_t h, const char *title) {
    lv_obj_t *p = mkPanel(sec, 0, y, SET_W, h);
    lv_obj_t *t = mkLabel(p, &font_tr_20, COL_ACCENT, title);
    lv_obj_set_pos(t, 0, 0);
    return p;
}

// AYARLAR yerleşimi: bölüm alanı 628 x 366 px, kart iç boşluğu 8, kartlar arası 6.
//   1 İstasyon          : İstasyon ve operatör 170 | DX cluster 190 (tek Kaydet)
//   2 Ekran             : Parlaklık 86 | Ekran koruyucu 166 | Otomatik gezinme 102
//   3 Yayılım ve uydu   : Gray line 106 | Uydu geçişleri 254
//   4 Wi-Fi             : tek kart (5 satırlık kayan liste, ekleme, tarama)
//   5 APRS              : tek kart
//   6 Bildirim, takvim  : Bildirimler 166 | Yarışma takvimi 194
//   7 CAT, pil          : CAT 242 | Pil ölçümü 118
//   8 Sistem            : Web paneli 126 | Durum + düğmeler 234
// Ölçüler değişirse SCROLL_BENCH derlemesi taşan/örtüşen nesneleri yazar.

// ---- Harita / uydu / APRS / bildirim ayarları (2026-12-06) ----
static lv_obj_t *gmSlider, *gmValue;

static void onGmSlider(lv_event_t *e) {
    uint8_t v = gmClampMin(lv_slider_get_value(gmSlider));
    lv_label_set_text_fmt(gmValue, "%u dk", (unsigned)v);
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) {   // NVS'e yalnız bırakınca yaz
        Settings s = settingsGet();
        if (s.gmMin != v) { s.gmMin = v; s_gmMin = v; settingsApply(s); gmShowInfo(); }
    }
}

// ---- Uydu geçişleri ----
static lv_obj_t *satGrpCb[SG_COUNT], *satElSlider, *satElValue, *satRmSlider, *satRmValue;

static void onSatGrp(lv_event_t *e) {
    int g = (int)(intptr_t)lv_event_get_user_data(e);
    Settings s = settingsGet();
    if (lv_obj_has_state(satGrpCb[g], LV_STATE_CHECKED)) s.satGrp |= (1u << g);
    else s.satGrp &= ~(1u << g);
    settingsApply(s);
}

static void onSatSlider(lv_event_t *e) {
    bool el = lv_event_get_target(e) == satElSlider;
    int v = el ? spClampEl(lv_slider_get_value(satElSlider)) : spClampRemMin(lv_slider_get_value(satRmSlider));
    if (el) lv_label_set_text_fmt(satElValue, "%d°", v);
    else    lv_label_set_text_fmt(satRmValue, "%d dk", v);
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) {   // NVS'e yalnız bırakınca yaz
        Settings s = settingsGet();
        if (el) s.satEl = (uint8_t)v; else s.satRmin = (uint8_t)v;
        settingsApply(s);
    }
}

static lv_obj_t *mkCheck(lv_obj_t *p, lv_coord_t x, lv_coord_t y, const char *txt, lv_event_cb_t cb, void *ud) {
    lv_obj_t *c = lv_checkbox_create(p);
    lv_checkbox_set_text(c, txt);
    lv_obj_set_style_text_font(c, &font_tr_16, 0);
    lv_obj_set_style_text_color(c, COL_TEXT, 0);
    lv_obj_set_style_pad_ver(c, 10, 0);              // dokunma yüksekliği 42 px
    lv_obj_set_pos(c, x, y);
    lv_obj_add_event_cb(c, cb, LV_EVENT_VALUE_CHANGED, ud);
    return c;
}

static lv_obj_t *mkSlider(lv_obj_t *p, lv_coord_t x, lv_coord_t y, lv_coord_t w, int lo, int hi, lv_event_cb_t cb) {
    lv_obj_t *s = lv_slider_create(p);
    lv_slider_set_range(s, lo, hi);
    lv_obj_set_pos(s, x, y);
    lv_obj_set_size(s, w, 16);
    lv_obj_add_event_cb(s, cb, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(s, cb, LV_EVENT_RELEASED, nullptr);
    return s;
}

static void setChecked(lv_obj_t *o, bool on) {
    if (on) lv_obj_add_state(o, LV_STATE_CHECKED); else lv_obj_clear_state(o, LV_STATE_CHECKED);
}

// ---- APRS-IS ----
static lv_obj_t *aprsSwitch, *aprsSl[4], *aprsSlVal[4], *aprsMovCb, *aprsXsCb;
static lv_obj_t *taAprsPass, *aprsPassInfo;

// Madde 32: passcode kullanıcı tarafından girilir (kod HESAPLAMAZ). Kutu
// hiçbir zaman kayıtlı değerle doldurulmaz; NVS'e yazım LVGL görevinde.
static uint32_t s_apMsgMs = 0;               // setMsg iletisi 4 sn görünür kalsın

static void aprsPassMsg(bool ok, const char *t) {
    setMsg(aprsPassInfo, ok, t);
    s_apMsgMs = lv_tick_get();
}

// setTabRefresh'ten (APRS bölümü açıkken sn'de bir): durum değiştiyse yaz
static void aprsPassShow() {
    if (s_apMsgMs && lv_tick_elaps(s_apMsgMs) < 4000) return;
    s_apMsgMs = 0;
    bool set = aprsPassGet() >= 0;
    int ver;
    aprsLinkInfo(&ver, nullptr);
    char b[160];
    snprintf(b, sizeof(b), "Passcode %s\n%s", set ? "kayıtlı (gösterilmez)" : "girilmemiş",
             amsgModeText(set, ver));
    if (strcmp(lv_label_get_text(aprsPassInfo), b) != 0) {
        lv_obj_set_style_text_color(aprsPassInfo, COL_DIM, 0);
        lv_label_set_text(aprsPassInfo, b);
    }
}

static void onAprsPassSave(lv_event_t *) {
    kbHide();
    int v;
    const char *t = lv_textarea_get_text(taAprsPass);
    if (!amsgPassValid(t, &v)) { aprsPassMsg(false, "Passcode 0-32767 arası sayı olmalı"); return; }
    aprsPassSet(v);
    lv_textarea_set_text(taAprsPass, "");
    aprsPassMsg(true, "Passcode kaydedildi; APRS-IS yeniden bağlanıyor");
}

static void onAprsPassClear(lv_event_t *) {
    kbHide();
    lv_textarea_set_text(taAprsPass, "");
    if (aprsPassGet() < 0) { aprsPassMsg(false, "Passcode zaten yok (yalnız dinleme)"); return; }
    aprsPassSet(-1);
    aprsPassMsg(true, "Passcode silindi: yalnız dinleme, ack gönderilmez");
}

static void aprsShowVal(int i, int v) {
    if (i == 1 && v == 0) lv_label_set_text(aprsSlVal[i], "Kapalı");
    else lv_label_set_text_fmt(aprsSlVal[i], i < 2 ? "%d km" : "%d dk", v);
}

static void onAprsSwitch(lv_event_t *) {
    Settings s = settingsGet();
    s.aprsOn = lv_obj_has_state(aprsSwitch, LV_STATE_CHECKED);
    settingsApply(s);                    // görev 1 sn içinde bağlanır / kapatır
}

static void onAprsSlider(lv_event_t *e) {
    lv_obj_t *t = lv_event_get_target(e);
    int i = 0;
    while (i < 4 && aprsSl[i] != t) i++;
    if (i == 4) return;
    int v = lv_slider_get_value(t);
    v = i == 0 ? aprsClampRad(v) : i == 1 ? aprsClampAl(v) : i == 2 ? aprsClampCd(v) : aprsClampAge(v);
    aprsShowVal(i, v);
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) {   // NVS'e yalnız bırakınca yaz
        Settings s = settingsGet();
        if (i == 0) s.aprsRad = v; else if (i == 1) s.aprsAl = v; else if (i == 2) s.aprsCd = v; else s.aprsAge = v;
        settingsApply(s);
    }
}

static void onAprsCheck(lv_event_t *) {
    Settings s = settingsGet();
    s.aprsMov = lv_obj_has_state(aprsMovCb, LV_STATE_CHECKED);
    s.aprsXs = lv_obj_has_state(aprsXsCb, LV_STATE_CHECKED);
    settingsApply(s);
}

// ---- Bildirimler ----
static lv_obj_t *nfQSwitch, *nfQSDd, *nfQEDd, *nfBlinkCb;

static void onNfChanged(lv_event_t *) {
    Settings s = settingsGet();
    s.nfQOn = lv_obj_has_state(nfQSwitch, LV_STATE_CHECKED);
    // Yalnız listede seçimi değişen uç yazılır (web'den 30 dk dışı değer korunur)
    uint16_t a = lv_dropdown_get_selected(nfQSDd) * 30, b = lv_dropdown_get_selected(nfQEDd) * 30;
    if (a != s.nfQS / 30 * 30) s.nfQS = a;
    if (b != s.nfQE / 30 * 30) s.nfQE = b;
    s.nfBlink = lv_obj_has_state(nfBlinkCb, LV_STATE_CHECKED);
    settingsApply(s);
}

static void onNfTest(lv_event_t *) {
    // Sessiz aralıktaysa yalnız listeye düşer (şerit çıkmaz): kural gereği
    notifyPost(NF_SYS, "Deneme bildirimi (AYARLAR)");
}

// ---- Yarışma takvimi (madde 44): süre, açılış görünümü, hatırlatma ----
static lv_obj_t *ctDd[3];

static void onCtChanged(lv_event_t *) {
    Settings s = settingsGet();
    s.ctDays = (uint8_t)CT_DAYS_OPT[lv_dropdown_get_selected(ctDd[0])];   // büyüdüyse çekim görevi ek istek yapar
    s.ctView = (uint8_t)lv_dropdown_get_selected(ctDd[1]);
    s.ctRem = CT_REM_OPT[lv_dropdown_get_selected(ctDd[2])];
    settingsApply(s);
}

// ---- CAT (Kenwood TS-480), varsayılan KAPALI ----
static lv_obj_t *catSwitch, *catBaudDd, *catWarnSwitch, *catInfo;

static void onCatSwitch(lv_event_t *) {
    Settings s = settingsGet();
    s.catOn = lv_obj_has_state(catSwitch, LV_STATE_CHECKED);
    settingsApply(s);                    // görev 0,5 sn içinde UART'ı açar / kapatır
}

static void onCatBaud(lv_event_t *) {
    uint16_t i = lv_dropdown_get_selected(catBaudDd);
    if (i >= sizeof(CAT_BAUDS) / sizeof(CAT_BAUDS[0])) return;
    Settings s = settingsGet();
    if (s.catBaud != CAT_BAUDS[i]) { s.catBaud = CAT_BAUDS[i]; settingsApply(s); }
}

static void onCatWarnOffConfirm(lv_event_t *e) {
    lv_obj_t *mbox = lv_event_get_current_target(e);
    if (lv_msgbox_get_active_btn(mbox) == 0) {      // "Evet": uyarıları kapat
        Settings s = settingsGet();
        s.catWarn = false;
        settingsApply(s);
        setChecked(catWarnSwitch, false);
    }
    lv_msgbox_close_async(mbox);
}

static void onCatWarnSwitch(lv_event_t *) {
    bool on = lv_obj_has_state(catWarnSwitch, LV_STATE_CHECKED);
    Settings s = settingsGet();
    if (on) {
        if (!s.catWarn) { s.catWarn = true; settingsApply(s); }
        return;
    }
    if (!s.catWarn) return;
    setChecked(catWarnSwitch, true);                // onaya kadar açık kalsın
    static const char *btns[] = {"Evet", "Hayır", ""};
    mkMsgbox("Bant dışı QSY uyarısı",
             "Uyarılar kapatılacak. Telsizin hangi frekansta yayın yaptığından siz sorumlusunuz.",
             btns, onCatWarnOffConfirm, 560);
}

static void catShowSettings() {
    if (!catInfo) return;
    Settings s = settingsGet();
    char b[200];
    if (!s.catOn) snprintf(b, sizeof(b), "Kapalı: UART açılmıyor. Bağlantı: UART%d RX %d / TX %d (U7 sökülmeli,\nMAX3232 gerekir; README \"CAT kontrolü\").",
                           CAT_UART_NUM, CAT_RX_PIN, CAT_TX_PIN);
    else {
        catCopyView(&s_catView);         // sayaçlar sürüm artırmaz: saniyede bir tazele
        const char *st = CAT_STATE_TXT[s_catView.state < 4 ? s_catView.state : 0];
        int k = snprintf(b, sizeof(b), "Durum: %s  ·  %lu baud 8N1  ·  ID %03u%s  ·  sorgu %lu / yanıt %lu",
                         st, (unsigned long)s_catView.baud, (unsigned)s_catView.id,
                         s_catView.id && s_catView.id != CAT_TS480_ID ? " (TS-480 değil?)" : "",
                         (unsigned long)s_catView.polls, (unsigned long)s_catView.replies);
        if (k > 0 && (size_t)k < sizeof(b)) snprintf(b + k, sizeof(b) - k, "\n%s", s_catView.msg[0] ? s_catView.msg : "DX sekmesinde spota dokunun: onaylı QSY");
    }
    if (strcmp(lv_label_get_text(catInfo), b) != 0) lv_label_set_text(catInfo, b);
}

static lv_obj_t *mkSwitch(lv_obj_t *p, lv_coord_t x, lv_coord_t y, lv_event_cb_t cb) {
    lv_obj_t *s = lv_switch_create(p);
    lv_obj_set_pos(s, x, y);
    lv_obj_set_size(s, 80, 42);
    lv_obj_add_event_cb(s, cb, LV_EVENT_VALUE_CHANGED, nullptr);
    return s;
}

// Küçük gri açıklama; birden çok satır \n ile
static lv_obj_t *mkHint(lv_obj_t *p, lv_coord_t x, lv_coord_t y, const char *txt) {
    lv_obj_t *l = mkLabel(p, &font_tr_16, COL_DIM, txt);
    lv_obj_set_pos(l, x, y);
    return l;
}

// Kaydırıcı satırı: "ad:" x 0, kaydırıcı x 164..516 (topuz iki uçta ~13 px taşar), değer x 534
#define SL_X     164
#define SL_W     352
#define SL_VAL_X 534
static lv_obj_t *mkSliderRow(lv_obj_t *p, lv_coord_t y, const char *name, int lo, int hi, lv_event_cb_t cb, lv_obj_t **val) {
    mkHint(p, 0, y + 3, name);
    lv_obj_t *s = mkSlider(p, SL_X, y + 4, SL_W, lo, hi, cb);
    *val = mkLabel(p, &font_tr_20, COL_TEXT, "");
    lv_obj_set_pos(*val, SL_VAL_X, y);
    return s;
}

// Sabit boyutlu, satır kaydıran metin: uzun değer alttaki denetimin üstüne taşmaz
static lv_obj_t *mkInfo(lv_obj_t *p, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h, lv_color_t col) {
    lv_obj_t *l = mkLabel(p, &font_tr_16, col, "");
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_size(l, w, h);
    lv_obj_set_pos(l, x, y);
    return l;
}

// ---- Telefondan konum (madde 48): etkin konum satırı, kare kod penceresi ----
static lv_obj_t *s_plBox = nullptr, *s_plInfo = nullptr, *s_plNow = nullptr, *s_plHome = nullptr;
static uint32_t  s_plSeq = 0;
static bool      s_plDone = false;

static int plHomeKm(const Settings &s) {
    double a, b, c, d;
    if (!locToLatLon(s.homeLoc, a, b) || !locToLatLon(s.locator, c, d)) return 0;
    return (int)(gcDistanceKm(a, b, c, d) + 0.5);
}
static void plShowNow() {
    Settings s = settingsGet();
    char b[64];
    bool f = qthIsField(s.locator, s.homeLoc);
    if (f) snprintf(b, sizeof(b), "Sahada: %s, evden %d km", s.locator, plHomeKm(s));
    else strlcpy(b, "Şu an evdesin", sizeof(b));
    if (strcmp(lv_label_get_text(s_plNow), b)) lv_label_set_text(s_plNow, b);
    if (f) lv_obj_clear_flag(s_plHome, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(s_plHome, LV_OBJ_FLAG_HIDDEN);
}
static void onPlHome(lv_event_t *) { settingsSetActiveLoc(""); plShowNow(); }
static void onPlClose(lv_event_t *) { lv_obj_del_async(s_plBox); s_plBox = s_plInfo = nullptr; phoneLocCancel(); }

static void onPhoneLoc(lv_event_t *) {
    if (s_plBox) return;
    kbHide();
    bool net = WiFi.status() == WL_CONNECTED;
    s_plBox = lv_obj_create(lv_layer_top());
    lv_obj_set_size(s_plBox, 720, 400);
    lv_obj_center(s_plBox);
    lv_obj_set_style_bg_color(s_plBox, lv_color_hex(0x1A222B), 0);
    lv_obj_set_style_border_color(s_plBox, lv_color_hex(0x4B5F6D), 0);
    lv_obj_clear_flag(s_plBox, LV_OBJ_FLAG_SCROLLABLE);
    char url[160];
    bool ok = net && phoneLocBegin(WiFi.localIP().toString().c_str(), url, sizeof(url));
    if (ok) {
        lv_obj_t *qr = lv_qrcode_create(s_plBox, 300, lv_color_black(), lv_color_white());
        ok = qr && lv_qrcode_update(qr, url, strlen(url)) == LV_RES_OK;
        if (qr) {
            lv_obj_set_style_border_color(qr, lv_color_white(), 0);
            lv_obj_set_style_border_width(qr, 12, 0);          // kameranın aradığı beyaz kenar
            lv_obj_set_pos(qr, 4, 16);
        }
    }
    lv_obj_t *t = mkInfo(s_plBox, 350, 16, 330, 190, COL_TEXT);
    lv_label_set_text(t, ok ? "Telefonun kamerasıyla okut.\n\nAçılan sayfada \"Konumumu al\"a bas ve izin ver.\n\n"
                              "Telefon ve pano aynı ağda olmalı. Telefonun paylaştığı internet de olur."
                            : net ? "Kare kod oluşturulamadı." : "Wi-Fi bağlı değil.");
    s_plInfo = mkInfo(s_plBox, 350, 206, 330, 96, COL_TEXT);
    mkBtn(s_plBox, 350, 310, 160, 48, "Kapat", onPlClose, lv_color_hex(0x37474F));
    PhoneLocView v;
    phoneLocView(v);
    s_plSeq = v.seq;
    s_plDone = !ok;
}

static void plTick() {                                         // uiTick'ten
    static uint32_t setSeen = 0xFFFFFFFF;
    if (s_plNow && g_settingsVersion != setSeen) { setSeen = g_settingsVersion; plShowNow(); }
    if (!s_plBox || s_plDone) return;
    PhoneLocView v;
    phoneLocView(v);
    char b[200];
    if (v.seq != s_plSeq) {
        char loc[12];
        latLonToLoc(v.lat, v.lon, loc);
        Settings s = settingsGet();
        if (qthIsField(s.locator, s.homeLoc)) snprintf(b, sizeof(b), "Konum güncellendi: %s\nEvden %d km", loc, plHomeKm(s));
        else snprintf(b, sizeof(b), "Konum güncellendi: %s\nEvdesin", loc);
        if (v.accM > 1000) {                                   // Android "yaklaşık konum" izni
            size_t k = strlen(b);
            snprintf(b + k, sizeof(b) - k, "\nKaba konum (%u km): telefonda tam konum izni ver.", (unsigned)((v.accM + 500) / 1000));
        }
        s_plDone = true;
    } else if (!v.live) {
        strlcpy(b, "Kodun süresi doldu ya da iptal oldu. Kapatıp yeniden aç.", sizeof(b));
        s_plDone = true;
    } else snprintf(b, sizeof(b), "Bekleniyor... %u:%02u", (unsigned)(v.leftS / 60), (unsigned)(v.leftS % 60));
    if (strcmp(lv_label_get_text(s_plInfo), b)) lv_label_set_text(s_plInfo, b);
}

// 1) İstasyon: iki kart, tek Kaydet (hepsi doğrulanmadan hiçbiri yazılmaz)
static void buildSecStation(lv_obj_t *sec) {
    lv_obj_t *p = mkSection(sec, 0, 170, "İstasyon ve operatör");
    taCall   = mkTa(p, 0,   24, 170, "Çağrı işareti", 15, LV_KEYBOARD_MODE_TEXT_UPPER);
    taLoc    = mkTa(p, 180, 24, 120, "Ev lokatörü", 6, LV_KEYBOARD_MODE_TEXT_UPPER);
    lv_textarea_set_accepted_chars(taCall, TRKB_ACCEPT_CALL);   // Türkçe harf girilemez
    lv_textarea_set_accepted_chars(taLoc, TRKB_ACCEPT_LOC);
    s_plNow = mkInfo(p, 314, 22, 298, 22, COL_TEXT);
    mkBtn(p, 314, 46, 180, 44, "Telefondan al", onPhoneLoc, lv_color_hex(0x1D5D8C));
    s_plHome = mkBtn(p, 502, 46, 110, 44, "Eve dön", onPlHome, lv_color_hex(0x37474F));
    plShowNow();
    taOpName = mkTa(p, 0,   90, 290, "Ad Soyad (açılış ekranı)", OP_NAME_MAX, LV_KEYBOARD_MODE_TEXT_LOWER);
    taOpMail = mkTa(p, 300, 90, 312, "E-posta (açılış ekranı)", OP_EMAIL_MAX, LV_KEYBOARD_MODE_TEXT_LOWER);

    p = mkSection(sec, 176, 190, "DX cluster");
    taHost   = mkTa(p, 0,   24, 310, "Sunucu", 63, LV_KEYBOARD_MODE_TEXT_LOWER);
    taPort   = mkTa(p, 320, 24, 102, "Port", 5, LV_KEYBOARD_MODE_NUMBER);
    taLogin  = mkTa(p, 432, 24, 180, "Giriş çağrısı", 15, LV_KEYBOARD_MODE_TEXT_UPPER);
    lv_textarea_set_accepted_chars(taLogin, TRKB_ACCEPT_CALL);
    lv_textarea_set_accepted_chars(taHost, TRKB_ACCEPT_HOST);
    lv_textarea_set_accepted_chars(taPort, "0123456789");
    mkBtn(p, 0, 92, 220, 44, LV_SYMBOL_REFRESH "  Yeniden bağlan", onReconnBtn, lv_color_hex(0x37474F));
    mkHint(p, 230, 96, "kayıtlı ayarla bağlanır\nKaydet: iki kart birlikte");
    mkBtn(p, 442, 92, 170, 44, LV_SYMBOL_SAVE "  Kaydet", onSaveSettings, lv_color_hex(0x2E7D32));
    setStatus = mkInfo(p, 0, 138, SET_IN_W, 36, COL_DIM);
    lv_label_set_text(setStatus, "Ad/e-posta bir sonraki açılışta görünür. Cluster değişirse yeniden bağlanır.");
}

// 2) Ekran
static void buildSecScreen(lv_obj_t *sec) {
    // Parlaklık: yazılım karartması (PWM yok)
    lv_obj_t *p = mkSection(sec, 0, 86, "Ekran parlaklığı");
    mkHint(p, 180, 4, "yazılımla karartma, güç tasarrufu yok");
    brSlider = mkSliderRow(p, 38, "Işık:", DIM_MIN_PCT, DIM_MAX_PCT, onBrSlider, &brValue);

    // Ekran koruyucu: arka ışığı gerçekten kapatır
    p = mkSection(sec, 92, 166, "Ekran koruyucu (arka ışığı kapatır)");
    mkHint(p, 0, 26, "İlk dokunuş yalnız ekranı açar, veri çekimi sürer.\n"
                     "Gece: dokununca 1 dk açılır, aralık bitince kendisi açılır.");
    ssSlider = mkSliderRow(p, 70, "Dokunulmazsa:", 0, SS_MAX_MIN, onSsSlider, &ssValue);
    ntSwitch = mkSwitch(p, 0, 106, onNtChanged);
    mkHint(p, 92, 118, "Gece kapat (" LOCAL_TZ_SHORT "):");
    ntStartDd = mkTimeDd(p, 250, 105);
    lv_obj_set_pos(mkLabel(p, &font_tr_20, COL_DIM, "-"), 378, 115);
    ntEndDd = mkTimeDd(p, 394, 105);

    // Otomatik gezinme (süre yalnız anahtar açıkken görünür)
    p = mkSection(sec, 264, 102, "Sekmeler arası otomatik gezinme");
    mkHint(p, 0, 25, "SAAT > YAYILIM > DX > BANT > UYDU > APRS > TAKVİM");
    anSwitch = mkSwitch(p, 0, 44, onAnSwitch);
    anSliderLbl = mkHint(p, 100, 57, "Süre:");
    anSlider = mkSlider(p, SL_X, 58, SL_W, AN_MIN_SEC, AN_MAX_SEC, onAnSlider);
    anValue = mkLabel(p, &font_tr_20, COL_TEXT, "");
    lv_obj_set_pos(anValue, SL_VAL_X, 54);
}

// 3) Yayılım ve uydu
static void buildSecProp(lv_obj_t *sec) {
    lv_obj_t *p = mkSection(sec, 0, 106, "Gray line haritası (YAYILIM)");
    mkHint(p, 0, 26, "yalnız sekme ve ekran açıkken çizilir");
    gmSlider = mkSliderRow(p, 56, "Yenileme:", GM_MIN_MIN, GM_MAX_MIN, onGmSlider, &gmValue);

    p = mkSection(sec, 112, 254, "Uydu geçişleri (UYDU)");
    for (int g = 0; g < SG_COUNT; g++)
        satGrpCb[g] = mkCheck(p, g * 150, 32, SAT_GROUP_NAMES[g], onSatGrp, (void *)(intptr_t)g);
    satElSlider = mkSliderRow(p, 92, "En düşük tepe:", SP_EL_MIN, SP_EL_MAX, onSatSlider, &satElValue);
    satRmSlider = mkSliderRow(p, 140, "Hatırlatma:", SP_REM_MIN, SP_REM_MAX, onSatSlider, &satRmValue);
    mkHint(p, 0, 190, "Tek tek uydu seçimi: web paneli.\nHatırlatma: UYDU sekmesinde satıra dokunun.");
}

// 4) Wi-Fi. En çok 10 satır: 5 satırlık (210 px) dikey kaydırılabilir kutu; gizli
// satırlar kaydırma alanına girmez, 5 ve altında kaydırma çubuğu görünmez.
static void buildSecWifi(lv_obj_t *sec) {
    lv_obj_t *p = mkSection(sec, 0, SET_H, "Kayıtlı Wi-Fi ağları");
    wlCount = mkLabel(p, &font_tr_20, COL_DIM, "");
    lv_obj_align(wlCount, LV_ALIGN_TOP_RIGHT, 0, 0);
    wlBox = lv_obj_create(p);
    lv_obj_remove_style_all(wlBox);
    lv_obj_set_pos(wlBox, 0, 26);
    lv_obj_set_size(wlBox, SET_IN_W, 5 * 42);
    lv_obj_set_scroll_dir(wlBox, LV_DIR_VER);
    lv_obj_add_event_cb(wlBox, onSetScroll, LV_EVENT_SCROLL, nullptr);
    lv_obj_set_scrollbar_mode(wlBox, LV_SCROLLBAR_MODE_AUTO);
    for (int i = 0; i < WL_MAX; i++) {
        wlRows[i] = lv_obj_create(wlBox);
        lv_obj_remove_style_all(wlRows[i]);
        lv_obj_set_pos(wlRows[i], 0, i * 42);
        lv_obj_set_size(wlRows[i], SET_IN_W - 10, 42);   // sağda kaydırma çubuğuna yer
        lv_obj_clear_flag(wlRows[i], LV_OBJ_FLAG_SCROLLABLE);
        wlName[i] = mkLabel(wlRows[i], &font_tr_20, COL_TEXT, "");
        lv_label_set_long_mode(wlName[i], LV_LABEL_LONG_DOT);
        lv_obj_set_size(wlName[i], 370, 24);
        lv_obj_set_pos(wlName[i], 4, 9);
        wlRssi[i] = mkHint(wlRows[i], 384, 12, "");
        mkBtn(wlRows[i], 480, 1, 120, 40, LV_SYMBOL_TRASH " Sil", onWifiDel, lv_color_hex(0x8E2424), (void *)(intptr_t)i);
        lv_obj_add_flag(wlRows[i], LV_OBJ_FLAG_HIDDEN);
    }
    taSsid = mkTa(p, 0, 238, 220, "Yeni ağ SSID", WL_SSID_MAX, LV_KEYBOARD_MODE_TEXT_LOWER);
    taPass = mkTa(p, 230, 238, 220, "Şifre", WL_PASS_MAX, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_textarea_set_password_mode(taPass, true);
    mkBtn(p, 460, 258, 152, 44, LV_SYMBOL_PLUS "  Ekle", onWifiAdd, lv_color_hex(0x1565C0));
    wlStatus = mkInfo(p, 0, 310, 400, 36, COL_DIM);
    lv_label_set_text(wlStatus, "Açılışta taranır, kayıtlılardan sinyali en güçlü olana bağlanılır.");
    mkBtn(p, 412, 306, 200, 44, LV_SYMBOL_WIFI "  Ağları tara", onSwOpen, lv_color_hex(0x2E7D32));   // madde 43
}

// 5) APRS-IS
static void buildSecAprs(lv_obj_t *sec) {
    lv_obj_t *p = mkSection(sec, 0, SET_H, "APRS-IS (dinleme; passcode varsa yalnız mesaj ack'i)");
    aprsSwitch = mkSwitch(p, 0, 28, onAprsSwitch);
    mkHint(p, 92, 31, APRSIS_HOST ":14580. Konum/mesaj GÖNDERİLMEZ,\nyalnız gelen mesaja ack. İzleme listesi web'de.");
    static const char *names[4] = {"Filtre yarıçapı:", "Yaklaşma alarmı:", "Tekrar alarm:", "Listeden düşme:"};
    static const int lo[4] = {APRS_RAD_MIN, 0, APRS_CD_MIN, APRS_AGE_MIN}, hi[4] = {APRS_RAD_MAX, APRS_AL_MAX, APRS_CD_MAX, APRS_AGE_MAX};
    for (int i = 0; i < 4; i++)
        aprsSl[i] = mkSliderRow(p, 82 + i * 35, names[i], lo[i], hi[i], onAprsSlider, &aprsSlVal[i]);
    aprsMovCb = mkCheck(p, 0, 218, "Alarm yalnız hareket edenler", onAprsCheck, nullptr);
    aprsXsCb  = mkCheck(p, 320, 218, "Kendi çağrımı hariç tut", onAprsCheck, nullptr);
    taAprsPass = mkTa(p, 0, 264, 180, nullptr, 5, LV_KEYBOARD_MODE_NUMBER);
    lv_textarea_set_placeholder_text(taAprsPass, "passcode");
    lv_textarea_set_accepted_chars(taAprsPass, "0123456789");
    lv_textarea_set_password_mode(taAprsPass, true);
    mkBtn(p, 190, 264, 150, 44, LV_SYMBOL_SAVE "  Kaydet", onAprsPassSave, lv_color_hex(0x37474F));
    mkBtn(p, 350, 264, 100, 44, "Sil", onAprsPassClear, lv_color_hex(0x6D4C41));
    aprsPassInfo = mkInfo(p, 0, 313, SET_IN_W, 36, COL_DIM);
}

// 6) Bildirim, takvim
static void buildSecNotify(lv_obj_t *sec) {
    lv_obj_t *p = mkSection(sec, 0, 166, "Bildirimler (uydu, APRS, yarışma)");
    nfQSwitch = mkSwitch(p, 0, 30, onNfChanged);
    mkHint(p, 92, 42, "Gece sessiz (" LOCAL_TZ_SHORT "):");
    nfQSDd = mkTimeDd(p, 250, 29, onNfChanged);
    lv_obj_set_pos(mkLabel(p, &font_tr_20, COL_DIM, "-"), 378, 39);
    nfQEDd = mkTimeDd(p, 394, 29, onNfChanged);
    mkHint(p, 0, 80, "sessizde yalnız web listesine düşer, ekran uyanmaz");
    nfBlinkCb = mkCheck(p, 0, 105, "Şerit yanıp sönsün", onNfChanged, nullptr);
    mkBtn(p, 342, 104, 270, 44, LV_SYMBOL_BELL "  Deneme bildirimi", onNfTest, lv_color_hex(0x37474F));

    p = mkSection(sec, 172, 194, "Yarışma takvimi (TAKVİM)");   // madde 44
    static const char *ctl[3] = {"Süre:", "Açılış görünümü:", "Yıldızlı yarışmayı hatırlat:"};
    static const char *cto[3] = {"1 hafta\n2 hafta\n1 ay\n2 ay\n3 ay", "Ajanda\nListe", "Kapalı\n1 saat önce\n1 gün önce"};
    for (int i = 0; i < 3; i++) {
        mkHint(p, 0, 43 + i * 49, ctl[i]);
        ctDd[i] = lv_dropdown_create(p);
        lv_dropdown_set_options_static(ctDd[i], cto[i]);
        lv_obj_set_pos(ctDd[i], 250, 30 + i * 49);
        lv_obj_set_size(ctDd[i], 200, 44);
        lv_obj_set_style_text_font(ctDd[i], &font_tr_20, 0);
        lv_obj_set_style_text_font(lv_dropdown_get_list(ctDd[i]), &font_tr_20, 0);
        lv_obj_add_event_cb(ctDd[i], onCtChanged, LV_EVENT_VALUE_CHANGED, nullptr);
    }
}

// 7) CAT (Kenwood TS-480) ve pil
static void buildSecCat(lv_obj_t *sec) {
    lv_obj_t *p = mkSection(sec, 0, 242, "CAT (TS-480)");
    catSwitch = mkSwitch(p, 0, 28, onCatSwitch);
    mkHint(p, 92, 31, "Okuma + frekans/mod ayarı, her QSY onaylı.\nTX/PTT, güç, anten, menü komutu GÖNDERİLMEZ.");
    mkHint(p, 0, 92, "Hız:");
    catBaudDd = lv_dropdown_create(p);
    lv_dropdown_set_options(catBaudDd, "4800\n9600\n19200\n38400\n57600\n115200");
    lv_obj_set_pos(catBaudDd, 44, 79);
    lv_obj_set_size(catBaudDd, 130, 44);
    lv_obj_set_style_text_font(catBaudDd, &font_tr_20, 0);
    lv_obj_set_style_text_font(lv_dropdown_get_list(catBaudDd), &font_tr_20, 0);
    lv_obj_add_event_cb(catBaudDd, onCatBaud, LV_EVENT_VALUE_CHANGED, nullptr);
    catWarnSwitch = mkSwitch(p, 200, 80, onCatWarnSwitch);
    mkHint(p, 292, 83, "Bant dışı QSY uyarısı (onayda TR\ntahsisi / amatör bant dışı satırı)");
    catInfo = mkInfo(p, 0, 132, SET_IN_W, 94, COL_TEXT);

    // Pil: varsayılan kapalı; J6/IO6'ya dış bölücü gerekir
    p = mkSection(sec, 248, 118, "Pil ölçümü (J6 / IO6, dış bölücü gerekir)");
    batSwitch = mkSwitch(p, 0, 34, onBatSwitch);
    batInfo = mkInfo(p, 92, 30, SET_IN_W - 92, 72, COL_TEXT);
}

// 8) Sistem: web paneli, durum, portal, yeniden başlatma
static void buildSecSystem(lv_obj_t *sec) {
    lv_obj_t *p = mkSection(sec, 0, 126, "Web paneli");
    webInfo = mkInfo(p, 0, 25, SET_IN_W, 36, COL_DIM);
    taWebPass = mkTa(p, 0, 65, 240, nullptr, 32, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_textarea_set_placeholder_text(taWebPass, "yeni web şifresi");
    lv_textarea_set_password_mode(taWebPass, true);
    mkBtn(p, 250, 65, 160, 44, LV_SYMBOL_EDIT "  Değiştir", onWebPass, lv_color_hex(0x37474F));
    mkHint(p, 420, 69, "boş bırakılırsa şifre\nkaldırılır (onaylı)");

    p = mkSection(sec, 132, 234, "Durum");
    setInfo  = mkInfo(p, 0, 24, 300, 126, COL_TEXT);           // 7 satır
    setInfo2 = mkInfo(p, 312, 24, 300, 126, COL_TEXT);
    mkHint(p, 0, 152, "Portal: telefonla '" PORTAL_AP_NAME "' ağına bağlanın, 192.168.4.1'i açın.");
    mkBtn(p, 0, 173, 300, 44, LV_SYMBOL_WIFI "  Kurulum portalı",  onPortalBtn,  lv_color_hex(0x1565C0));
    mkBtn(p, 312, 173, 300, 44, LV_SYMBOL_POWER "  Yeniden başlat", onRestartBtn, lv_color_hex(0x6D4C41));
}

static void extShowControls(const Settings &s) {
    s_gmMin = gmClampMin(s.gmMin);
    lv_slider_set_value(gmSlider, s_gmMin, LV_ANIM_OFF);
    lv_label_set_text_fmt(gmValue, "%u dk", (unsigned)s_gmMin);
    for (int g = 0; g < SG_COUNT; g++) setChecked(satGrpCb[g], s.satGrp & (1u << g));
    lv_slider_set_value(satElSlider, s.satEl, LV_ANIM_OFF);
    lv_label_set_text_fmt(satElValue, "%u°", (unsigned)s.satEl);
    lv_slider_set_value(satRmSlider, s.satRmin, LV_ANIM_OFF);
    lv_label_set_text_fmt(satRmValue, "%u dk", (unsigned)s.satRmin);
    setChecked(aprsSwitch, s.aprsOn);
    const int av[4] = {s.aprsRad, s.aprsAl, s.aprsCd, s.aprsAge};
    for (int i = 0; i < 4; i++) {
        lv_slider_set_value(aprsSl[i], av[i], LV_ANIM_OFF);
        aprsShowVal(i, av[i]);
    }
    setChecked(aprsMovCb, s.aprsMov);
    setChecked(aprsXsCb, s.aprsXs);
    setChecked(nfQSwitch, s.nfQOn);
    lv_dropdown_set_selected(nfQSDd, s.nfQS / 30);
    lv_dropdown_set_selected(nfQEDd, s.nfQE / 30);
    if (s.nfQOn) { lv_obj_clear_state(nfQSDd, LV_STATE_DISABLED); lv_obj_clear_state(nfQEDd, LV_STATE_DISABLED); }
    else         { lv_obj_add_state(nfQSDd, LV_STATE_DISABLED);   lv_obj_add_state(nfQEDd, LV_STATE_DISABLED); }
    setChecked(nfBlinkCb, s.nfBlink);
    lv_dropdown_set_selected(ctDd[0], (uint16_t)LV_MAX(ctDaysIdx(s.ctDays), 0));
    lv_dropdown_set_selected(ctDd[1], s.ctView);
    lv_dropdown_set_selected(ctDd[2], (uint16_t)LV_MAX(ctRemIdx(s.ctRem), 0));
    setChecked(catSwitch, s.catOn);
    setChecked(catWarnSwitch, s.catWarn);
    for (uint16_t i = 0; i < sizeof(CAT_BAUDS) / sizeof(CAT_BAUDS[0]); i++)
        if (CAT_BAUDS[i] == s.catBaud) lv_dropdown_set_selected(catBaudDd, i);
    catShowSettings();
}

static void onSetMenu(lv_event_t *e);
static void buildSettingsTab(lv_obj_t *tab) {
    setTab = tab;
    lv_obj_clear_flag(tab, LV_OBJ_FLAG_SCROLLABLE);      // sayfa kaymaz; yalnız ağ listesi kayar
    lv_obj_set_style_pad_all(tab, SET_PAD, 0);
    static const struct { const char *name; void (*build)(lv_obj_t *); } SEC[SEC_COUNT] = {
        {"İstasyon", buildSecStation},         {"Ekran", buildSecScreen}, {"Yayılım ve uydu", buildSecProp},
        {"Wi-Fi", buildSecWifi},               {"APRS", buildSecAprs},    {"Bildirim, takvim", buildSecNotify},
        {"CAT, pil", buildSecCat},             {"Sistem", buildSecSystem}};
    for (int i = 0; i < SEC_COUNT; i++) {
        lv_obj_t *b = mkBtn(tab, 0, i * 46, SET_MENU_W, 43, SEC[i].name, onSetMenu,
                            i == s_setSec ? COL_MENU_ON : COL_PANEL, (void *)(intptr_t)i);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_hor(b, 10, 0);
        lv_obj_t *l = lv_obj_get_child(b, 0);
        lv_obj_set_style_text_font(l, &font_tr_16, 0);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
        s_setBtn[i] = b;
        lv_obj_t *s = lv_obj_create(tab);
        lv_obj_remove_style_all(s);
        lv_obj_set_pos(s, SET_X, 0);
        lv_obj_set_size(s, SET_W, SET_H);
        lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
        if (i != s_setSec) lv_obj_add_flag(s, LV_OBJ_FLAG_HIDDEN);
        s_setSecObj[i] = s;
        SEC[i].build(s);
    }
}

// Yalnız AYARLAR'da görünen yazılar; yalnız AÇIK bölümünkiler yazılır. rssi/RAM
// her saniye değişir: 5 sn'de bir okunur, metin değişmediyse etikete dokunulmaz.
static RefreshGate s_setGate, s_setSlowGate;

static void lblSet(lv_obj_t *l, const char *txt) {
    if (strcmp(lv_label_get_text(l), txt) != 0) lv_label_set_text(l, txt);
}

static void updateSysInfo() {
    Settings s = settingsGet();
    static int      rssi = 0;
    static unsigned ramKb = 0, psramKb = 0;
    if (rgDue(s_setSlowGate, true, false, lv_tick_get(), 5000)) {
        rssi = (int)WiFi.RSSI();
        ramKb = (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024);
        psramKb = (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024);
    }
    char ipBuf[16];
    getIpStr(ipBuf, sizeof(ipBuf));

    static const char *wsTxt[] = {"Bağlanıyor", "Bağlı", "PORTAL AÇIK", "Bağlanamadı"};
    static const char *csTxt[] = {"Boşta", "Bağlanıyor", "Giriş", "Çevrimiçi", "Hata / bekliyor",
                                  "LOGIN? (giriş doğrulanamadı)"};
    char buf[256];
    snprintf(buf, sizeof(buf),
             "Çağrı işareti: %s\n"
             "Lokatör: %s%s\n"
             "Cluster: %s:%u\n"
             "Cluster girişi: %s\n"
             "Cluster durumu: %s",
             s.callsign, s.locator, qthIsField(s.locator, s.homeLoc) ? " (sahada)" : "", s.clusterHost, s.clusterPort, s.clusterLogin,
             csTxt[g_clusterState < 6 ? g_clusterState : 0]);
    lblSet(setInfo, buf);
    snprintf(buf, sizeof(buf),
             "Wi-Fi: %s\n"
             "SSID: %s\n"
             "IP: %s  RSSI: %d dBm\n"
             "Boş RAM: %u KB  PSRAM: %u KB\n"
             "Son açılış: %s",
             wsTxt[g_wifiState & 3],
             g_wifiState == WS_PORTAL ? PORTAL_AP_NAME : WiFi.SSID().c_str(),
             ipBuf, rssi, ramKb, psramKb, rrText(resetReasonNow()));
    lblSet(setInfo2, buf);

    if (g_wifiState == WS_CONNECTED)
        snprintf(buf, sizeof(buf), "Adres: http://%s/   http://%s.local/\n%s", ipBuf, WEB_HOSTNAME,
                 wcAuthRequired(s.webPass) ? "(şifre kullanıcısı: admin)" : "(şifresiz: herkes değiştirebilir)");
    else
        snprintf(buf, sizeof(buf), "Wi-Fi bağlanınca: http://<IP>/  http://%s.local/", WEB_HOSTNAME);
    if (lv_obj_get_style_text_color(webInfo, 0).full == COL_DIM.full) lblSet(webInfo, buf);   // şifre iletisi dursun
}

// AYARLAR yazıları: sekme ya da bölüm açılınca ve kaydırma bitince hemen, sonra
// sn'de bir. Sekme kapalıyken, tarama penceresi üstünü örterken yazılmaz.
static void setTabRefresh(bool scrolling) {
    const bool vis = lv_tabview_get_tab_act(s_tabview) == TAB_SET && !swWin && !s_scrOff;
    if (!vis) s_setSlowGate.fresh = false;   // yeniden açılınca RSSI/RAM de hemen okunur
    if (vis && !scrolling && s_setSec == SEC_WIFI && g_wifiListVersion != s_wlVerSeen) {
        s_wlVerSeen = g_wifiListVersion;
        rebuildWifiList();
    }
    if (!rgDue(s_setGate, vis, scrolling, lv_tick_get(), 1000)) return;
    switch (s_setSec) {
        case SEC_APRS: aprsPassShow(); break;    // madde 32: passcode/doğrulama durumu
        case SEC_CAT:  catShowSettings(); batShowSettings(settingsGet().batOn); break;
        case SEC_SYS:  updateSysInfo(); break;
        default: break;
    }
}

// Açık açılır liste ekranın çocuğudur: bölümü gizlemek onu kapatmaz
static void setCloseLists() {
    lv_obj_t *const dd[] = {ntStartDd, ntEndDd, nfQSDd, nfQEDd, ctDd[0], ctDd[1], ctDd[2], catBaudDd};
    for (lv_obj_t *d : dd) if (lv_dropdown_is_open(d)) lv_dropdown_close(d);
}

// Bölüm seç (menü). Kutulardaki kaydedilmemiş yazı durur: nesneler silinmez, gizlenir.
// Seçim yalnız RAM'de (s_setSec); sekmeye dönünce aynı bölüm açıktır.
static void setSelect(int i) {
    kbHide();                                 // kaydırılmış bölümü de yerine koyar
    setCloseLists();
    if (i == s_setSec || i < 0 || i >= SEC_COUNT) return;
    lv_obj_add_flag(s_setSecObj[s_setSec], LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(s_setBtn[s_setSec], COL_PANEL, 0);
    s_setSec = (uint8_t)i;
    lv_obj_clear_flag(s_setSecObj[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(s_setBtn[i], COL_MENU_ON, 0);
    if (i == SEC_SYS) lv_obj_set_style_text_color(webInfo, COL_DIM, 0);   // eski şifre iletisi yerine adres
    s_setGate.fresh = s_setSlowGate.fresh = false;
    setTabRefresh(false);
}
static void onSetMenu(lv_event_t *e) { setSelect((int)(intptr_t)lv_event_get_user_data(e)); }

// Üst çubuk: her sekmede, saniyede bir
static void updateHeader() {
    Settings s = settingsGet();
    s_batOn = s.batOn;                   // pil ölçümünü (batMonTick) ve üst çubuğu açar/kapatır
    char buf[160];

    // Başlık: çağrı (28 px) + lokatör (20 px, taban çizgisi hizalı)
    bool field = qthIsField(s.locator, s.homeLoc);          // madde 48: sahadayken turuncu + "SAHADA"
    char hl[24];
    snprintf(hl, sizeof(hl), field ? "%s SAHADA" : "%s", s.locator);
    if (field && hdrTextW(s.callsign, &font_tr_28) + 10 + hdrTextW(hl, &font_tr_20) > hdrLeftBudget()) strlcpy(hl, s.locator, sizeof(hl));
    static int8_t fieldSeen = -1;
    if (fieldSeen != (int8_t)field) {
        fieldSeen = field;
        lv_obj_set_style_text_color(hdrLoc, field ? lv_color_hex(0xFFB74D) : COL_ACCENT, 0);
    }
    hdrSetCallLoc(s.callsign, hl);

    const char *wcol = g_wifiState == WS_CONNECTED ? "2E9E44" : (g_wifiState == WS_PORTAL ? "C99A06" : "C62828");
    const char *ccol = g_clusterState == CL_ONLINE ? "2E9E44" : (g_clusterState == CL_ERROR ? "C62828" : "C99A06");
    const char *ctxt = g_clusterState == CL_LOGIN_UNCONFIRMED ? "DXC LOGIN?" : "DXC";
    char bat[48] = "", cat[48];
    batHeaderText(bat, sizeof(bat));     // pil ölçümü kapalıyken boş
    catHeaderText(cat, sizeof(cat));     // CAT kapalıyken boş; açıkken "14.074 USB" ya da "CAT"
    snprintf(buf, sizeof(buf), "%s%s#%s " LV_SYMBOL_WIFI "#  #%s %s#", cat, bat, wcol, ccol, ctxt);
    if (g_wifiState == WS_PORTAL) snprintf(buf, sizeof(buf), "%s%s#C99A06 Portal#  #%s %s#", cat, bat, ccol, ctxt);
    if (strcmp(lv_label_get_text(hdrStatus), buf) != 0) lv_label_set_text(hdrStatus, buf);
}

#if SCROLL_BENCH
// ---------------------------------------------------------------------
//  AYARLAR ölçümü (madde 46c). YALNIZ -DSCROLL_BENCH ile derlenir: açılıştan
//  35 sn sonra AYARLAR'a geçer, 8 bölümü 2 tur açar, her geçiş için menü
//  tıklaması -> çizim bitti süresini ve yerleşim denetimini (taşan / kesik /
//  örtüşen) "[BENCH]" satırlarıyla yazar, SAAT'e döner (~18 sn). NVS/flash'a
//  yazmaz (ölçüm boyunca contestUiTick de çalışmaz).
// ---------------------------------------------------------------------
#define BENCH_START_MS 35000
#define BENCH_STEP_MS  1000
#define BENCH_ROUNDS   2
static const char *const BENCH_NAME[SEC_COUNT] = {"Istasyon", "Ekran", "Yayilim", "Wi-Fi", "APRS", "Bildirim", "CAT", "Sistem"};
static int       s_bStep = -2;                    // -2: bekliyor, -1: ısınma, sonra 0..15
static uint32_t  s_bClickUs = 0, s_bDoneUs = 0, s_bStepAt = 0;
static bool      s_bWait = false;
static int       s_bOver = 0, s_bCover = 0;
static void    (*s_bPrevMon)(lv_disp_drv_t *, uint32_t, uint32_t) = nullptr;

static void benchFrame(lv_disp_drv_t *, uint32_t, uint32_t) {   // her çizilen kareden sonra
    if (s_bWait) { s_bDoneUs = micros(); s_bWait = false; }
}

// Nesnenin logdaki adı: etiket/düğme yazısının başı; metin kutusunun İÇERİĞİ yazılmaz (şifre olabilir)
static void benchName(const lv_obj_t *o, char *b, size_t n) {
    const lv_obj_t *l = lv_obj_check_type(o, &lv_btn_class) ? lv_obj_get_child(o, 0) : o;
    const char *t = l && lv_obj_check_type(l, &lv_label_class) ? lv_label_get_text(l)
                  : lv_obj_check_type(o, &lv_checkbox_class) ? lv_checkbox_get_text(o)
                  : lv_obj_check_type(o, &lv_textarea_class) ? "(metin kutusu)"
                  : lv_obj_check_type(o, &lv_slider_class) ? "(kaydirici)"
                  : lv_obj_check_type(o, &lv_switch_class) ? "(anahtar)"
                  : lv_obj_check_type(o, &lv_dropdown_class) ? "(acilir liste)" : "(kutu)";
    snprintf(b, n, "%.28s @%d,%d-%d,%d", t, (int)o->coords.x1, (int)o->coords.y1, (int)o->coords.x2, (int)o->coords.y2);
    for (char *c = b; *c; c++) if (*c == '\n') *c = ' ';
}

// p'nin çocukları iç alanda mı, etiket yazısı etikete sığıyor mu, kardeşler örtüşüyor mu
static void benchCheck(lv_obj_t *p, bool print) {
    char a[80], b[80];
    lv_area_t in;
    if (lv_obj_check_type(p, &lv_btn_class)) in = p->coords;   // temanın düğme iç boşluğu sayılmaz
    else lv_obj_get_content_coords(p, &in);
    const uint32_t n = lv_obj_get_child_cnt(p);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(p, i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        bool over = c->coords.x1 < in.x1 || c->coords.x2 > in.x2 ||
                    (p != wlBox && (c->coords.y1 < in.y1 || c->coords.y2 > in.y2));   // ağ listesi dikey kayar
        if (lv_obj_check_type(c, &lv_label_class) && lv_label_get_long_mode(c) == LV_LABEL_LONG_WRAP) {
            lv_point_t sz;                        // sabit yükseklikli etikette yazının gerçek boyu
            lv_txt_get_size(&sz, lv_label_get_text(c), lv_obj_get_style_text_font(c, 0), 0, 0, lv_obj_get_width(c), LV_TEXT_FLAG_NONE);
            if (sz.y > lv_obj_get_height(c)) over = true;
        }
        if (over) {
            s_bOver++;
            if (print) { benchName(c, a, sizeof(a)); Serial.printf("[BENCH]   tasan: %s\n", a); }
        }
        for (uint32_t j = i + 1; j < n; j++) {
            lv_obj_t *d = lv_obj_get_child(p, j);
            lv_area_t x;
            if (lv_obj_has_flag(d, LV_OBJ_FLAG_HIDDEN) || !_lv_area_intersect(&x, &c->coords, &d->coords)) continue;
            s_bCover++;
            if (print) {
                benchName(c, a, sizeof(a));
                benchName(d, b, sizeof(b));
                Serial.printf("[BENCH]   ortusen: %s | %s\n", a, b);
            }
        }
        if (lv_obj_check_type(c, &lv_obj_class) || lv_obj_check_type(c, &lv_btn_class)) benchCheck(c, print);
    }
}

static void benchTick(lv_timer_t *t) {
    lv_disp_drv_t *drv = lv_disp_get_default()->driver;
    if (s_bStep == -2) {
        if (millis() < BENCH_START_MS || lv_scr_act() != s_main) return;
        lv_disp_trig_activity(nullptr);           // ekran koruyucu araya girmesin
        lv_tabview_set_act(s_tabview, TAB_SET, LV_ANIM_OFF);
        setSelect(SEC_COUNT - 1);                 // ısınma: ilk ölçüm de gerçek bölüm geçişi olsun
        s_bPrevMon = drv->monitor_cb;
        drv->monitor_cb = benchFrame;
        s_benchRun = true;
        s_bStep = -1;
        s_bStepAt = lv_tick_get();
        Serial.println("[BENCH] basladi: AYARLAR bolumleri sirayla aciliyor, ekrana dokunmayin");
        return;
    }
    g_uiBusyMs = millis();                        // dokunma yok: sat.cpp bekletmesi elle
    if (lv_tick_elaps(s_bStepAt) < BENCH_STEP_MS) return;
    if (s_bStep >= 0) {
        const int sec = s_bStep % SEC_COUNT;
        s_bOver = s_bCover = 0;
        benchCheck(s_setSecObj[sec], s_bStep < SEC_COUNT);   // ayrıntı yalnız ilk turda
        if (s_bWait) Serial.printf("[BENCH] bolum %d %s: CIZILMEDI, tasan %d, ortusen %d\n", sec + 1, BENCH_NAME[sec], s_bOver, s_bCover);
        else Serial.printf("[BENCH] bolum %d %s: %u ms, tasan %d, ortusen %d\n", sec + 1, BENCH_NAME[sec],
                           (unsigned)((s_bDoneUs - s_bClickUs + 500) / 1000), s_bOver, s_bCover);
    }
    if (++s_bStep < BENCH_ROUNDS * SEC_COUNT) {
        s_bStepAt = lv_tick_get();
        s_bWait = true;
        s_bClickUs = micros();
        lv_event_send(s_setBtn[s_bStep % SEC_COUNT], LV_EVENT_CLICKED, nullptr);
        return;
    }
    drv->monitor_cb = s_bPrevMon;
    s_benchRun = s_bWait = false;
    setSelect(SEC_STATION);
    lv_tabview_set_act(s_tabview, TAB_SAAT, LV_ANIM_OFF);
    updateHdrClock(time(nullptr));
    Serial.println("[BENCH] bitti");
    lv_timer_del(t);
}
#endif

// ---------------------------------------------------------------------
//  Bildirim şeridi (README 19): üst katmanda, başlık çubuğunun üstünde.
//  Yeni "sessiz olmayan" bildirim gelince ekranı uyandırır, şerit 30 sn
//  görünür (dokununca kapanır); nfBlink açıksa çerçeve 10 sn yanıp söner.
//  Gece sessiz aralığındaki bildirimler (quiet) yalnız web listesine düşer.
// ---------------------------------------------------------------------
#define NF_SHOW_MS  30000
#define NF_BLINK_MS 10000
static lv_obj_t *nfBar = nullptr, *nfText;
static uint32_t  s_nfSeenId = 0, s_nfShownAt = 0, s_nfVerSeen = 0;
static bool      s_nfBlinkOn = true;

static void nfHide() {
    if (nfBar) lv_obj_add_flag(nfBar, LV_OBJ_FLAG_HIDDEN);
    s_nfShownAt = 0;
}
static void onNfBar(lv_event_t *) { nfHide(); }

static void nfBuild() {
    nfBar = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(nfBar, 0, 0);
    lv_obj_set_size(nfBar, 800, 56);
    lv_obj_set_style_radius(nfBar, 0, 0);
    lv_obj_set_style_bg_color(nfBar, lv_color_hex(0x0D47A1), 0);
    lv_obj_set_style_bg_opa(nfBar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(nfBar, 4, 0);
    lv_obj_set_style_border_color(nfBar, COL_FAIR, 0);
    lv_obj_set_style_pad_hor(nfBar, 12, 0);
    lv_obj_set_style_pad_ver(nfBar, 0, 0);
    lv_obj_clear_flag(nfBar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(nfBar, onNfBar, LV_EVENT_CLICKED, nullptr);
    nfText = mkLabel(nfBar, &font_tr_20, COL_TEXT, "");
    lv_label_set_long_mode(nfText, LV_LABEL_LONG_DOT);
    lv_obj_set_width(nfText, 770);
    lv_obj_align(nfText, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_add_flag(nfBar, LV_OBJ_FLAG_HIDDEN);
}

static void nfTick() {
    if (!nfBar) return;
    if (g_notifyVersion != s_nfVerSeen) {
        s_nfVerSeen = g_notifyVersion;
        static NfItem it;                 // ~112 B, LVGL görev yığınında değil
        NfItem last;
        int more = 0;
        bool any = false;
        while (notifyNextLoud(s_nfSeenId, &it)) {   // en yeniye kadar ilerle
            s_nfSeenId = it.id;
            if (any) more++;
            last = it;
            any = true;
        }
        if (any) {
            const char *sym = last.kind == NF_SAT ? LV_SYMBOL_GPS : last.kind == NF_APRS || last.kind == NF_CONTEST ? LV_SYMBOL_BELL : LV_SYMBOL_WARNING;
            char b[NF_TEXT + 32];
            if (more) snprintf(b, sizeof(b), "%s  %s  (+%d)", sym, last.text, more);
            else      snprintf(b, sizeof(b), "%s  %s", sym, last.text);
            lv_label_set_text(nfText, b);
            lv_obj_clear_flag(nfBar, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_foreground(nfBar);
            s_nfShownAt = lv_tick_get() | 1;
            s_nfBlinkOn = settingsGet().nfBlink;
            scrWake();                    // ekran kapalıysa aç (dokunma süresi de sıfırlanır)
        }
    }
    if (!s_nfShownAt) return;
    uint32_t el = lv_tick_elaps(s_nfShownAt);
    if (el > NF_SHOW_MS) { nfHide(); return; }
    bool on = !s_nfBlinkOn || el > NF_BLINK_MS || (el / 500) % 2 == 0;
    lv_obj_set_style_border_opa(nfBar, on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
}

// ---------------------------------------------------------------------
//  Periyodik güncelleme (LVGL görevinde çalışır)
// ---------------------------------------------------------------------
// ---------------------------------------------------------------------
//  Madde 38: Wi-Fi ile güncelleme ilerlemesi. Web görevi yalnız g_otaState /
//  g_otaPct yazar; bu pencere (lv_layer_top) YALNIZ burada, LVGL görevinde
//  ve g_lvglMutex altında (uiTick lv_timer'dır) güncellenir.
// ---------------------------------------------------------------------
static lv_obj_t *s_otaBox, *s_otaBar, *s_otaLbl;

static void otaUiTick() {
    static uint8_t lastSt = OTAS_IDLE, lastPct = 0xFF;
    static uint32_t endMs = 0;
    uint8_t st = g_otaState, pct = g_otaPct;
    if (st == lastSt && pct == lastPct) {
        if (st == OTAS_FAIL && endMs && lv_tick_elaps(endMs) > 8000 && s_otaBox) {
            lv_obj_add_flag(s_otaBox, LV_OBJ_FLAG_HIDDEN);   // hata iletisi 8 sn sonra kapanır
            endMs = 0;
        }
        return;
    }
    if (st == OTAS_IDLE) { lastSt = st; lastPct = pct; return; }
    if (!s_otaBox) {
        s_otaBox = lv_obj_create(lv_layer_top());
        lv_obj_set_size(s_otaBox, 560, 180);
        lv_obj_center(s_otaBox);
        lv_obj_set_style_bg_color(s_otaBox, lv_color_hex(0x1E2A36), 0);
        lv_obj_set_style_border_color(s_otaBox, lv_color_hex(0x1565C0), 0);
        lv_obj_set_style_border_width(s_otaBox, 2, 0);
        lv_obj_clear_flag(s_otaBox, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *t = mkLabel(s_otaBox, &font_tr_20, COL_TEXT, LV_SYMBOL_DOWNLOAD "  Yazılım güncelleniyor");
        lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 0);
        s_otaBar = lv_bar_create(s_otaBox);
        lv_obj_set_size(s_otaBar, 500, 26);
        lv_obj_align(s_otaBar, LV_ALIGN_TOP_MID, 0, 50);
        lv_bar_set_range(s_otaBar, 0, 100);
        s_otaLbl = mkLabel(s_otaBox, &font_tr_20, COL_DIM, "");
        lv_label_set_long_mode(s_otaLbl, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(s_otaLbl, 520);
        lv_obj_align(s_otaLbl, LV_ALIGN_TOP_MID, 0, 90);
    }
    if (lastSt != OTAS_RUN && st == OTAS_RUN) g_screenWakeRequest = true;   // ekran kapalıysa aç
    lastSt = st;
    lastPct = pct;
    lv_obj_clear_flag(s_otaBox, LV_OBJ_FLAG_HIDDEN);
    lv_bar_set_value(s_otaBar, pct, LV_ANIM_OFF);
    char b[120];
    if (st == OTAS_RUN) snprintf(b, sizeof(b), "%%%u · Wi-Fi'dan yükleniyor, kartı kapatmayın", (unsigned)pct);
    else if (st == OTAS_DONE) snprintf(b, sizeof(b), "Tamamlandı ve doğrulandı · yeniden başlatılıyor");
    else snprintf(b, sizeof(b), "Güncelleme başarısız: %s\nEski sürüm çalışmaya devam ediyor.", otaErrText(g_otaErr));
    lv_obj_set_style_text_color(s_otaLbl, st == OTAS_FAIL ? COL_POOR : COL_DIM, 0);
    lv_label_set_text(s_otaLbl, b);
    endMs = st == OTAS_FAIL ? lv_tick_get() : 0;
}

static void uiTick(lv_timer_t *) {
    static time_t lastSec = 0;
    static uint32_t lastSolarVer = 0xFFFFFFFF;
    static uint32_t lastWxVer = 0xFFFFFFFF;
    static time_t   lastWxMin = 0;

    const bool scrolling = setScrolling();   // madde 46: kaydırırken ağır işler ertelenir, bitince yapılır

    // Web'den ya da portaldan ayar değişti: alanları ve gezinmeyi tazele
    if (g_settingsVersion != s_setVerSeen) {
        s_setVerSeen = g_settingsVersion;
        bool editing = s_kb && !lv_obj_has_flag(s_kb, LV_OBJ_FLAG_HIDDEN);
        Settings cs = settingsGet();
        if (cs.clockView != s_clkView) clkShowView(cs.clockView);
        if (!editing) fillSettingsFields();
        else {
            Settings s = cs;
            brShow(s.brightPct);
            ssShowControls(s);
            anShowControls(s.autoNavOn, s.autoNavSec);
            anApply(s.autoNavOn, s.autoNavSec);
            refreshStationPos();
            s_dxDirty = true;            // yön/mesafe yeni lokatöre göre
            extShowControls(s);
        }
        if (s_gmEver) gmPlaceDot(gmMe, s_myLat, s_myLon);   // lokatör değişmiş olabilir
    }
    time_t now = time(nullptr);
    scrTick(now);                        // ekran koruyucu (arka ışık)
    batMonTick(s_batOn);                 // pil ölçümü (kapalıyken IO6 okunmaz)
    if (now != lastSec) {
        lastSec = now;
        if (scrolling) updateHdrClock(now); else updateClock(now);
        updateHeader();
    }
    setTabRefresh(scrolling);
    if (!scrolling && g_solarVersion != lastSolarVer) {
        lastSolarVer = g_solarVersion;
        updateSolar();
    }
    // Hava durumu: yeni çekimde ya da dakikada bir ("eski" / Wi-Fi durumu)
    if (!scrolling && (g_wxVersion != lastWxVer || now / 60 != lastWxMin)) {
        lastWxVer = g_wxVersion;
        lastWxMin = now / 60;
        updateWeather();
    }
    plTick();                            // madde 48: telefondan konum penceresi
    swTick();                            // madde 43: "Ağları tara" penceresi
    if (!scrolling) pollSpots();         // DX tablosu: sekme kapalıyken de kurulur, onlarca ms sürebilir
    otaUiTick();                         // madde 38: güncelleme penceresi
    otaMarkValidIfReady();               // madde 38: ekran 60 sn çökmeden çalıştı -> yeni sürüm "sağlam"
    const bool otaRun = g_otaState == OTAS_RUN;   // güncelleme sürerken ağır çizimler bekler
    if (!otaRun) gmTick();               // gray line haritası (parça parça)
    satTick(now);                        // UYDU sekmesi (açıkken)
    aprsTick(now);                       // APRS sekmesi (açıkken)
    if (!otaRun) amTick();               // APRS haritası (harita görünümünde, dilimli)
    amZoomSaveTick();                    // madde 34: görünümün gecikmeli NVS kaydı
    calTick(now);                        // TAKVİM sekmesi (açıkken)
#if SCROLL_BENCH
    if (!s_benchRun)                     // ölçüm sırasında flash'a yazılmasın
#endif
    if (!scrolling) contestUiTick(now);  // takvim: flash önbelleği (adım adım) + yıldız hatırlatması
    catTick();                           // CAT: DX satırı (telsiz frekansı/mod + segment)
    nfTick();                            // bildirim şeridi
}

lv_obj_t *uiCreate() {
    s_main = lv_obj_create(nullptr);          // ayrı ekran: açılış bayrağı lv_scr_act()'te
    lv_obj_t *scr = s_main;
    lv_obj_set_style_bg_color(scr, COL_BG, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    buildHeader(scr);

    lv_obj_t *tv = lv_tabview_create(scr, LV_DIR_TOP, 50);
    s_tabview = tv;
    lv_obj_set_pos(tv, 0, 56);
    lv_obj_set_size(tv, 800, 424);
    lv_obj_set_style_bg_color(tv, COL_BG, 0);
    lv_obj_t *btns = lv_tabview_get_tab_btns(tv);
    lv_obj_set_style_text_font(btns, &font_tr_16, 0);
    // Sekmeler arası kaydırmayı kapat: tablo kaydırmasıyla çakışmasın
    lv_obj_clear_flag(lv_tabview_get_content(tv), LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(tv, onTabChanged, LV_EVENT_VALUE_CHANGED, nullptr);

    buildClockTab(lv_tabview_add_tab(tv, "SAAT"));
    buildSolarTab(lv_tabview_add_tab(tv, "YAYILIM"));
    // 8 sekme x 100 px: adlar font_tr_16 ile sığar (test_font_klavye/test_sekme_etiketleri_sigar)
    buildDxTab(lv_tabview_add_tab(tv, "DX"));
    buildBandPlanTab(lv_tabview_add_tab(tv, "BANT"));
    buildSatTab(lv_tabview_add_tab(tv, "UYDU"));
    buildAprsTab(lv_tabview_add_tab(tv, "APRS"));
    buildCalTab(lv_tabview_add_tab(tv, "TAKVİM"));
    buildSettingsTab(lv_tabview_add_tab(tv, "AYARLAR"));

    // Ortak klavye: üst katmanda, ekranın alt kısmında, başta gizli
    // Türkçe Q düzeni (lib/trkb): küçük/büyük harf haritaları değiştirilir;
    // sayı/sembol ("1#") ve NUMBER modu LVGL'in varsayılanı kalır. 4 satır x
    // ~57 px = 230 px: sekmenin üst 144 px'i (başlık + metin kutusu) açık kalır.
    s_kb = lv_keyboard_create(lv_layer_top());
    lv_obj_set_size(s_kb, 800, KB_H);
    lv_obj_align(s_kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_text_font(s_kb, &font_tr_20, 0);
    lv_obj_set_style_text_font(s_kb, &font_tr_20, LV_PART_ITEMS);   // ç ğ ı İ ö ş ü + simgeler
    lv_keyboard_set_map(s_kb, LV_KEYBOARD_MODE_TEXT_LOWER, (const char **)trkbMapLower, kbCtrlTr);
    lv_keyboard_set_map(s_kb, LV_KEYBOARD_MODE_TEXT_UPPER, (const char **)trkbMapUpper, kbCtrlTr);
    lv_obj_add_event_cb(s_kb, kbEvent, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(s_kb, kbEvent, LV_EVENT_CANCEL, nullptr);
    lv_obj_add_flag(s_kb, LV_OBJ_FLAG_HIDDEN);
    nfBuild();                               // bildirim şeridi (üst katman, başta gizli)

    refreshStationPos();
    fillSettingsFields();                    // parlaklık örtüsü de burada uygulanır
    clkShowView(settingsGet().clockView);
    s_setVerSeen = g_settingsVersion;
    updateHeader();
    updateSolar();
    scrHookTouch();                          // ekran koruyucu: ilk dokunuşu yut
    lv_timer_create(uiTick, 250, nullptr);
#if SCROLL_BENCH
    lv_timer_create(benchTick, 10, nullptr);
#endif
    return s_main;
}
