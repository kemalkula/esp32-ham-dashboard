// =====================================================================
//  splash.cpp — Açılış ekranı (geometri: lib/flaggeo, testli)
//
//  Yerleşim (800 x 480):
//    sol ~3/5 : Türk bayrağı, en G = 320 px, boy 1.5 G = 480 px (uçkurluk
//               dahil; uçkurluk çizilmez -> görünen 470 x 320), sola dayalı,
//               dikeyde ortalı (y = 80)
//    sağ ~2/5 : bilgi sütunu (x 470..800), dikeyde ortalı, alt alta:
//               çağrı işareti (48 px KALIN Montserrat Bold; uzunsa 28 px
//               kalın; vurgulu), ad soyad, e-posta,
//               lokatör (küçük). Ad/e-posta Settings'ten (NVS; varsayılan
//               config.h OPERATOR_NAME / OPERATOR_EMAIL); boşsa satır yok.
// =====================================================================
#include "splash.h"
#include "flaggeo.h"
#include "app_state.h"
#include "fonts/fonts.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <math.h>

#define FLAG_G     320                       // en (px); boy 1.5G = 480 px (uçkurluk dahil)
#define FLAG_RED   0xE30A17                  // RAL 3020 karşılığı
#define SCR_W      800
#define SCR_H      480
#define INFO_PAD_L 16
#define INFO_PAD_R 12

static lv_obj_t  *s_splash = nullptr;
static lv_color_t *s_buf = nullptr;
static lv_obj_t  *s_next = nullptr;

static void canvasDeleted(lv_event_t *) {
    if (s_buf) { heap_caps_free(s_buf); s_buf = nullptr; }
    Serial.println("[SPLASH] canvas tamponu serbest");
}

static lv_coord_t textW(const char *txt, const lv_font_t *f) {
    lv_point_t sz;
    lv_txt_get_size(&sz, txt, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return sz.x;
}

// Sığan ilk fontu seç (büyükten küçüğe); hiçbiri sığmazsa en küçüğü
static const lv_font_t *fitFont(const char *txt, lv_coord_t maxW, const lv_font_t *const *fonts, int n) {
    for (int i = 0; i < n; i++)
        if (textW(txt, fonts[i]) <= maxW) return fonts[i];
    return fonts[n - 1];
}

// Çağrı işareti kalın fontlarda (font_trb_48/28: yalnız A-Z 0-9 / - . :) çizilebilir mi
static bool fitsBigFont(const char *s) {
    for (const char *p = s; *p; ++p) {
        char c = *p;
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == '-' || c == '.')) return false;
    }
    return *s != 0;
}

static lv_obj_t *infoLabel(lv_obj_t *col, const lv_font_t *f, uint32_t rgb, const char *txt, lv_coord_t w) {
    lv_obj_t *l = lv_label_create(col);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(rgb), 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, w);
    lv_label_set_text(l, txt);
    return l;
}

void splashShow() {
    uint32_t t0 = millis();
    FlagGeom g;
    flagGeometry(FLAG_G, g);
    // Gönder tarafındaki uçkurluk ekranda çizilmez: görünen alan sleeve..L
    const int W = (int)ceilf(g.L - g.sleeve);    // 470
    const int H = FLAG_G;                        // 320
    const int flagY = (SCR_H - H) / 2;           // 80: dikeyde ortalı

    s_splash = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(s_splash, lv_color_hex(0x0B0F14), 0);
    lv_obj_set_style_pad_all(s_splash, 0, 0);
    lv_obj_clear_flag(s_splash, LV_OBJ_FLAG_SCROLLABLE);

    const size_t bufBytes = LV_CANVAS_BUF_SIZE_TRUE_COLOR(W, H);
    s_buf = (lv_color_t *)heap_caps_malloc(bufBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    uint32_t drawMs = 0;
    if (s_buf) {
        uint32_t td = millis();
        const lv_color_t red = lv_color_hex(FLAG_RED), white = lv_color_white();
        for (int i = 0; i < W * H; i++) s_buf[i] = red;
        // Yalnız ay+yıldızın sınır kutusunda kapsama hesapla (hız)
        int x0 = (int)floorf(g.outerCx - g.outerR - g.sleeve) - 2;
        int x1 = (int)ceilf(g.starCx + g.starR - g.sleeve) + 2;
        int y0 = (int)floorf(g.cy - g.outerR) - 2;
        int y1 = (int)ceilf(g.cy + g.outerR) + 2;
        if (x0 < 0) x0 = 0;
        if (x1 > W) x1 = W;
        if (y0 < 0) y0 = 0;
        if (y1 > H) y1 = H;
        for (int y = y0; y < y1; y++) {
            for (int x = x0; x < x1; x++) {
                float c = flagWhiteCoverage(g, x + g.sleeve + 0.5f, y + 0.5f, false);
                if (c <= 0.0f) continue;
                uint8_t m = c >= 1.0f ? 255 : (uint8_t)(c * 255.0f + 0.5f);
                s_buf[y * W + x] = lv_color_mix(white, red, m);
            }
        }
        drawMs = millis() - td;
        lv_obj_t *cv = lv_canvas_create(s_splash);
        lv_canvas_set_buffer(cv, s_buf, W, H, LV_IMG_CF_TRUE_COLOR);
        lv_obj_set_pos(cv, 0, flagY);            // sola dayalı
        lv_obj_add_event_cb(cv, canvasDeleted, LV_EVENT_DELETE, nullptr);
    } else {
        Serial.println("[SPLASH] PSRAM yok, bayrak atlandi");
    }

    // ---- Sağ bilgi sütunu ----
    Settings s = settingsGet();
    const lv_coord_t colX = W, colW = SCR_W - W;                 // 470, 330
    const lv_coord_t tw = colW - INFO_PAD_L - INFO_PAD_R;        // metin genişliği 302
    lv_obj_t *col = lv_obj_create(s_splash);
    lv_obj_remove_style_all(col);
    lv_obj_set_size(col, colW, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_left(col, INFO_PAD_L, 0);
    lv_obj_set_style_pad_right(col, INFO_PAD_R, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(col, 6, 0);
    lv_obj_clear_flag(col, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

    // Çağrı işareti: kalın 48 px; sığmazsa kalın 28 px, o da sığmazsa 24 px (normal).
    // Kalın fontlarda glifi olmayan karakter varsa (ayar doğrulaması bunu engeller,
    // eski NVS değeri için güvence) normal 28/24 px.
    static const lv_font_t *const callFonts[] = {&font_trb_48, &font_trb_28, &font_tr_24};
    static const lv_font_t *const callFontsPlain[] = {&font_tr_28, &font_tr_24};
    const lv_font_t *cf = fitsBigFont(s.callsign) ? fitFont(s.callsign, tw, callFonts, 3)
                                                  : fitFont(s.callsign, tw, callFontsPlain, 2);
    infoLabel(col, cf, 0x4FC3F7, s.callsign, tw);

    // Vurgu çizgisi
    lv_obj_t *bar = lv_obj_create(col);
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, 72, 3);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(FLAG_RED), 0);
    lv_obj_set_style_radius(bar, 1, 0);

    // Ad soyad: 28 -> 24 -> 20 px; yine sığmazsa satır kaydırır
    if (s.opName[0]) {
        static const lv_font_t *const nameFonts[] = {&font_tr_28, &font_tr_24, &font_tr_20};
        infoLabel(col, fitFont(s.opName, tw, nameFonts, 3), 0xE6EDF3, s.opName, tw);
    }
    // E-posta: 20 -> 16 px; 16 px'te de sığmazsa '@' önünden iki satıra bölünür
    if (s.opEmail[0]) {
        static const lv_font_t *const mailFonts[] = {&font_tr_20, &font_tr_16};
        const lv_font_t *mf = fitFont(s.opEmail, tw, mailFonts, 2);
        char mail[OP_EMAIL_MAX + 2];
        strlcpy(mail, s.opEmail, sizeof(mail));
        const char *at = strchr(s.opEmail, '@');
        if (textW(mail, mf) > tw && at && at != s.opEmail) {
            size_t k = (size_t)(at - s.opEmail);
            mail[k] = '\n';
            strlcpy(mail + k + 1, at, sizeof(mail) - k - 1);
        }
        infoLabel(col, mf, 0x8B98A5, mail, tw);
    }
    // Lokatör (küçük)
    char loc[40];
    snprintf(loc, sizeof(loc), "%s  ·  Telsiz Panosu", s.locator);
    lv_obj_t *ll = infoLabel(col, &font_tr_16, 0x5C6B7A, loc, tw);
    lv_obj_set_style_pad_top(ll, 6, 0);

    lv_obj_update_layout(col);
    lv_obj_set_pos(col, colX, (SCR_H - lv_obj_get_height(col)) / 2);   // dikeyde ortalı

    lv_scr_load(s_splash);
    lv_refr_now(nullptr);                 // hemen göster (ana UI kurulurken ekranda kalsın)
    Serial.printf("[SPLASH] bayrak %dx%d, canvas PSRAM %u B, cizim %lu ms, toplam %lu ms\n",
                  W, H, (unsigned)(s_buf ? bufBytes : 0), (unsigned long)drawMs,
                  (unsigned long)(millis() - t0));
}

static void switchCb(lv_timer_t *t) {
    lv_timer_del(t);
    if (s_next) lv_scr_load_anim(s_next, LV_SCR_LOAD_ANIM_FADE_ON, 400, 0, true);   // true: bayrak ekranı silinir
    s_splash = nullptr;
}

void splashFinish(lv_obj_t *nextScreen, uint32_t delayMs) {
    s_next = nextScreen;
    if (!s_splash) { lv_scr_load(nextScreen); return; }
    lv_timer_create(switchCb, delayMs, nullptr);
}
