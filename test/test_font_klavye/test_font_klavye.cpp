// =====================================================================
//  Font + klavye bağımsız doğrulaması (test-muhendisi), LVGL'in GERÇEK
//  font kodu (lv_font.c, lv_font_fmt_txt.c) ve src/fonts/*.c ile:
//   - Türkçe Q klavyenin her tuşunun (simgeler dahil) font_tr_20'de glifi var
//   - kalın fontlar çağrı işaretinde izin verilen her karakteri içeriyor
//   - font_trb_140 ile en geniş saat metni 744 px'e, satır 112 px'e sığıyor
//
//  LVGL ve src/fonts derlemeye eklenmezse (pio test -e native: ortamda LVGL
//  yok) test kendini YOK SAYILDI olarak işaretler. MSVC ile çalıştırma:
//  LVGL kaynakları + src/fonts/font_tr_20.c, font_trb_28/48/140.c C olarak
//  derlenip bağlanır, /DTM_WITH_LVGL /DLV_CONF_INCLUDE_SIMPLE /Iinclude.
// =====================================================================
#include <unity.h>
#include <string.h>
#include <stdio.h>
#include "trkb.h"

void setUp() {}
void tearDown() {}

#ifdef TM_WITH_LVGL
#include "lvgl.h"
extern "C" {   // font .c dosyaları C olarak derlenir (MSVC değişken adlarını da süsler)
LV_FONT_DECLARE(font_tr_20)
LV_FONT_DECLARE(font_trb_28)
LV_FONT_DECLARE(font_trb_48)
LV_FONT_DECLARE(font_trb_140)
}

static uint32_t u8next(const char *s, size_t *i) {
    const unsigned char *p = (const unsigned char *)s + *i;
    if (p[0] < 0x80) { *i += 1; return p[0]; }
    if ((p[0] & 0xE0) == 0xC0) { *i += 2; return ((p[0] & 0x1Fu) << 6) | (p[1] & 0x3Fu); }
    if ((p[0] & 0xF0) == 0xE0) { *i += 3; return ((p[0] & 0x0Fu) << 12) | ((p[1] & 0x3Fu) << 6) | (p[2] & 0x3Fu); }
    *i += 1; return 0xFFFD;
}

static bool hasGlyph(const lv_font_t *f, uint32_t cp) {
    lv_font_glyph_dsc_t g;
    if (!lv_font_get_glyph_dsc(f, &g, cp, 0)) return false;
    return cp == ' ' || (g.box_w > 0 && g.adv_w > 0);
}

static void checkMap(const char *const *map, const char *name) {
    int keys = 0;
    for (int i = 0; map[i][0]; i++) {
        if (!strcmp(map[i], "\n")) continue;
        size_t k = 0, n = strlen(map[i]);
        while (k < n) {
            uint32_t cp = u8next(map[i], &k);
            char msg[64];
            snprintf(msg, sizeof(msg), "%s tus %d U+%04X", name, i, (unsigned)cp);
            TEST_ASSERT_TRUE_MESSAGE(hasGlyph(&font_tr_20, cp), msg);
        }
        keys++;
    }
    TEST_ASSERT_EQUAL_INT(TRKB_BTN_COUNT, keys);
}

static void test_klavye_glifleri_font_tr_20() {
    checkMap(trkbMapLower, "kucuk");
    checkMap(trkbMapUpper, "buyuk");
}

// LVGL'in değişmeyen sayı/sembol ("1#") ve NUMBER haritalarındaki karakterler
static void test_lvgl_sembol_haritasi_glifleri() {
    const char *s = "1234567890+&/*=%!?#<>\\@$(){}[];\"'.,-_:";
    for (size_t i = 0; s[i]; i++) {
        char m[24];
        snprintf(m, sizeof(m), "'%c'", s[i]);
        TEST_ASSERT_TRUE_MESSAGE(hasGlyph(&font_tr_20, (unsigned char)s[i]), m);
    }
    static const uint32_t sym[] = {0xF00D /*CLOSE*/, 0xF0C7 /*SAVE*/, 0xF067 /*PLUS*/, 0xF304 /*EDIT*/};
    for (size_t i = 0; i < sizeof(sym) / sizeof(sym[0]); i++)
        TEST_ASSERT_TRUE_MESSAGE(hasGlyph(&font_tr_20, sym[i]), "dugme simgesi");
}

// Çağrı işaretinde izin verilen her karakter kalın 48/28'de ayrı bir glif olmalı
static void test_kalin_fontlar_cagri_karakterleri() {
    const char *ok = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/-";
    const lv_font_t *fs[] = {&font_trb_48, &font_trb_28};
    for (int f = 0; f < 2; f++) {
        for (size_t i = 0; ok[i]; i++) {
            char m[24];
            snprintf(m, sizeof(m), "font %d '%c'", f, ok[i]);
            TEST_ASSERT_TRUE_MESSAGE(hasGlyph(fs[f], (unsigned char)ok[i]), m);
        }
        lv_font_glyph_dsc_t a, b;
        lv_font_get_glyph_dsc(fs[f], &a, '/', 0);
        lv_font_get_glyph_dsc(fs[f], &b, '-', 0);
        TEST_ASSERT_FALSE_MESSAGE(a.box_h == b.box_h && a.box_w == b.box_w && a.ofs_y == b.ofs_y, "'/' '-' ile ayni glif");
    }
}

static int textWidth(const lv_font_t *f, const char *s) {
    int w = 0;
    for (size_t i = 0; s[i]; i++) w += lv_font_get_glyph_width(f, (unsigned char)s[i], (unsigned char)s[i + 1]);
    return w;
}

// Tek saat görünümü: tüm HH:MM:SS değerlerinde metin 744 px'lik etikete sığmalı
static void test_buyuk_saat_genisligi() {
    int maxW = 0;
    char worst[12] = "";
    char t[12];
    for (int h = 0; h < 24; h++)
        for (int m = 0; m < 60; m++)
            for (int s = 0; s < 60; s++) {
                snprintf(t, sizeof(t), "%02d:%02d:%02d", h, m, s);
                int w = textWidth(&font_trb_140, t);
                if (w > maxW) { maxW = w; strcpy(worst, t); }
            }
    int dashW = textWidth(&font_trb_140, "--:--:--");
    char msg[96];
    snprintf(msg, sizeof(msg), "en genis %s = %d px, --:--:-- = %d px, satir %d px", worst, maxW, dashW,
             (int)lv_font_get_line_height(&font_trb_140));
    TEST_MESSAGE(msg);
    TEST_ASSERT_TRUE_MESSAGE(maxW <= 744, msg);
    TEST_ASSERT_TRUE(dashW <= 744);
    TEST_ASSERT_TRUE(lv_font_get_line_height(&font_trb_140) <= 112);
    // İki saatli görünüm: font_trb_48 etiket genişliği 340
    int w48 = 0;
    for (int h = 0; h < 24; h++) {
        snprintf(t, sizeof(t), "%02d:44:44", h);
        int w = textWidth(&font_trb_48, t);
        if (w > w48) w48 = w;
    }
    TEST_ASSERT_TRUE(w48 <= 340);
}

// UTF-8 metin genişliği (kerning dahil), lv_txt_get_size'ın tek satır karşılığı
static int textWidthU8(const lv_font_t *f, const char *s) {
    int w = 0;
    size_t i = 0;
    while (s[i]) {
        uint32_t c = u8next(s, &i);
        size_t j = i;
        uint32_t n = s[j] ? u8next(s, &j) : 0;
        w += lv_font_get_glyph_width(f, c, n);
    }
    return w;
}

// README 15: SAAT sekmesindeki güneş satırı ("... · GECE · Güneş -70°") 760 px'lik
// etikete sığmalı (LV_LABEL_LONG_CLIP: sığmazsa sonu kesilir). En geniş rakam ve
// en uzun durum adıyla en kötü durum denenir.
static void test_gunes_satiri_genisligi() {
    static const char *gl[3] = {"GÜNDÜZ", "GRAY LINE", "GECE"};
    int maxW = 0;
    char worst[200] = "", t[200];
    for (int d = 0; d < 10; d++)
        for (int g = 0; g < 3; g++) {
            char hm[6];
            snprintf(hm, sizeof(hm), "%d%d:%d%d", d, d, d, d);
            snprintf(t, sizeof(t), "Doğuş %s TA (%sZ) · Batış %s TA (%sZ) · %s · Güneş %+d°", hm, hm, hm, hm, gl[g], -(d * 11 + 8));
            int w = textWidthU8(&font_tr_20, t);
            if (w > maxW) { maxW = w; strcpy(worst, t); }
        }
    char msg[260];
    snprintf(msg, sizeof(msg), "en genis %d px: %s", maxW, worst);
    TEST_MESSAGE(msg);
    TEST_ASSERT_TRUE_MESSAGE(maxW <= 760, msg);
}

// Sekme çubuğu: 7 sekme (SAAT YAYILIM DX BANT UYDU APRS AYARLAR) 800 px'te; her düğme
// 800/7 = 114 px. Etiket + ~2x6 px iç boşluk sığmalı.
static void test_sekme_etiketleri_sigar() {
    static const char *tabs[] = {"SAAT", "YAYILIM", "DX", "BANT", "UYDU", "APRS", "AYARLAR"};
    for (size_t i = 0; i < sizeof(tabs) / sizeof(tabs[0]); i++) {
        int w = textWidthU8(&font_tr_20, tabs[i]);
        char msg[64];
        snprintf(msg, sizeof(msg), "%s = %d px", tabs[i], w);
        TEST_ASSERT_TRUE_MESSAGE(w <= 800 / 7 - 12, msg);
    }
}

// font_trb_140 yalnız "- 0-9 :" içerir; saat dışı karakter yanlış glife düşer mi
static void test_trb140_kapsam_disi_KARAKTERIZASYON() {
    lv_font_glyph_dsc_t dot, dash;
    bool hasDot = lv_font_get_glyph_dsc(&font_trb_140, &dot, '.', 0);
    lv_font_get_glyph_dsc(&font_trb_140, &dash, '-', 0);
    char msg[96];
    snprintf(msg, sizeof(msg), "'.' bulundu=%d box %dx%d, '-' box %dx%d", hasDot, dot.box_w, dot.box_h, dash.box_w, dash.box_h);
    TEST_MESSAGE(msg);
    // Saat etiketine yalnız "0-9 : -" yazılıyor; bu karakterlerin hepsi var
    const char *used = "0123456789:-";
    for (size_t i = 0; used[i]; i++) TEST_ASSERT_TRUE(hasGlyph(&font_trb_140, (unsigned char)used[i]));
}
#else
static void test_lvgl_yok() { TEST_IGNORE_MESSAGE("LVGL + src/fonts bu ortamda derlenmiyor (MSVC betiğiyle çalıştırın)"); }
#endif

int main(int, char **) {
    UNITY_BEGIN();
#ifdef TM_WITH_LVGL
    RUN_TEST(test_klavye_glifleri_font_tr_20);
    RUN_TEST(test_lvgl_sembol_haritasi_glifleri);
    RUN_TEST(test_kalin_fontlar_cagri_karakterleri);
    RUN_TEST(test_buyuk_saat_genisligi);
    RUN_TEST(test_trb140_kapsam_disi_KARAKTERIZASYON);
    RUN_TEST(test_gunes_satiri_genisligi);
    RUN_TEST(test_sekme_etiketleri_sigar);
#else
    RUN_TEST(test_lvgl_yok);
#endif
    return UNITY_END();
}
