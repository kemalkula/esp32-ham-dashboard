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
LV_FONT_DECLARE(font_tr_16)
LV_FONT_DECLARE(font_tr_20)
LV_FONT_DECLARE(font_tr_28)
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
            snprintf(t, sizeof(t), "Local: Doğuş %s (%sZ) · Batış %s (%sZ) · %s · Güneş %+d°", hm, hm, hm, hm, gl[g], -(d * 11 + 8));
            int w = textWidthU8(&font_tr_20, t);
            if (w > maxW) { maxW = w; strcpy(worst, t); }
        }
    char msg[260];
    snprintf(msg, sizeof(msg), "en genis %d px: %s", maxW, worst);
    TEST_MESSAGE(msg);
    TEST_ASSERT_TRUE_MESSAGE(maxW <= 760, msg);
}

// 2026-12-07: yerel saat etiketi "TA" -> "Local" (config.h LOCAL_TZ_SHORT / LOCAL_TZ_LABEL).
// Daha uzun etiket yerleşimde taşmamalı (ui.cpp ölçüleri).
static void test_local_etiketi_sigar() {
    char m[96];
    // Üst çubuk: saat alanı "00:00 UTC" ile "00:00 Local"un genişi kadar ayrılır; çağrı+lokatör
    // solda, durum sağda en az ~200 px kalmalı (800 - 2*12 dolgu; merkez +40)
    int hu = textWidthU8(&font_tr_28, "00:00 UTC"), hl = textWidthU8(&font_tr_28, "88:88 Local");
    int half = ((hu > hl ? hu : hl) + 1) / 2 + 4;
    int left = 776 / 2 + 40 - half - 12, right = 776 - (776 / 2 + 40 + half + 12);
    snprintf(m, sizeof(m), "saat %d px, sol %d px, sag %d px", hl, left, right);
    TEST_MESSAGE(m);
    TEST_ASSERT_TRUE_MESSAGE(left >= 250 && right >= 180, m);
    // UYDU sekmesi başlığı "AOS Local" 92 px'lik sütuna (font_tr_16; "AOS (Local)" 92 px, sığmıyordu)
    int a = textWidthU8(&font_tr_16, "AOS Local");
    snprintf(m, sizeof(m), "AOS Local %d px", a);
    TEST_ASSERT_TRUE_MESSAGE(a <= 92 - 4, m);
    // SAAT bloğu başlığı (font_tr_28, panel 375 px) ve tek büyük saat başlığı (font_tr_20)
    TEST_ASSERT_TRUE(textWidthU8(&font_tr_28, "Local (UTC+3)") <= 375 - 24);
    TEST_ASSERT_TRUE(textWidthU8(&font_tr_20, "Local (UTC+3)") <= 744);
    // AYARLAR: "Gece kapat (Local):" / "Gece sessiz (Local):" x=92'de, saat listesi x=250'de
    int gk = textWidthU8(&font_tr_16, "Gece kapat (Local):"), gs = textWidthU8(&font_tr_16, "Gece sessiz (Local):");
    snprintf(m, sizeof(m), "Gece kapat %d px, Gece sessiz %d px (sinir 154)", gk, gs);
    TEST_MESSAGE(m);
    TEST_ASSERT_TRUE_MESSAGE(gk <= 250 - 92 - 4 && gs <= 250 - 92 - 4, m);
    // Glifler fontlarda var (ASCII): L o c a l ( ) + U T C
    const lv_font_t *fonts[] = {&font_tr_16, &font_tr_20, &font_tr_28};
    for (const lv_font_t *f : fonts) {
        lv_font_glyph_dsc_t g;
        for (const char *c = "Local(UTC+3)"; *c; c++) TEST_ASSERT_TRUE(lv_font_get_glyph_dsc(f, &g, (uint32_t)*c, 0) && g.adv_w > 0);
    }
}

// Sekme çubuğu: 8 sekme (SAAT YAYILIM DX BANT UYDU APRS TAKVİM AYARLAR) 800 px'te; her düğme
// 800/8 = 100 px. Etiket + ~2x6 px iç boşluk sığmalı (madde 44: yazı 20 -> 16 px).
static void test_sekme_etiketleri_sigar() {
    static const char *tabs[] = {"SAAT", "YAYILIM", "DX", "BANT", "UYDU", "APRS", "TAKVİM", "AYARLAR"};
    for (size_t i = 0; i < sizeof(tabs) / sizeof(tabs[0]); i++) {
        int w = textWidthU8(&font_tr_16, tabs[i]);
        char msg[64];
        snprintf(msg, sizeof(msg), "%s = %d px (20 px yazi: %d)", tabs[i], w, textWidthU8(&font_tr_20, tabs[i]));
        TEST_MESSAGE(msg);
        TEST_ASSERT_TRUE_MESSAGE(w <= 800 / 8 - 12, msg);
    }
}

// Madde 44: TAKVİM sekmesi (ui.cpp buildCalTab / calDraw*) ölçüleri; sınırı aşan metin ekranda
// "..." ile kısalır, düğme ve sabit başlıklar ise tam sığmalı.
static void test_takvim_metinleri_sigar() {
    static const struct { const lv_font_t *f; const char *txt; int max; } T[] = {
        {&font_tr_16, "Ajanda", 82 - 6}, {&font_tr_16, "Liste", 62 - 6}, {&font_tr_16, "HEPSİ", 74 - 6}, {&font_tr_16, "CW", 52 - 6},
        {&font_tr_16, "SSB", 54 - 6}, {&font_tr_16, "DİJİTAL", 94 - 6}, {&font_tr_16, "Bant: hepsi", 122 - 6}, {&font_tr_16, "Bant: 160 m", 122 - 6},
        {&font_tr_16, "Büyükler", 108 - 6}, {&font_tr_16, "Local", 92 - 6},
        {&font_tr_16, "YARIŞMA", 264}, {&font_tr_16, "BAŞLANGIÇ", 100}, {&font_tr_16, "BİTİŞ", 96}, {&font_tr_16, "28.08 20:00", 96},
        {&font_tr_16, "CW SSB", 90}, {&font_tr_16, "FT8/FT4", 90}, {&font_tr_16, "160 80 40 20 15 10 m", 184},
        {&font_tr_28, "28", 76}, {&font_tr_16, "Ağu Cmt", 76}, {&font_tr_16, "Haz Çar", 76},
        // Kart 2. satırı: 788 - 80 - 12 - 26 = 670 px
        {&font_tr_16, "Cmt 28.08 20:00 - Paz 28.08 20:00  ·  CW SSB  ·  160 80 40 20 15 10 m", 670},
        // Alt satır: sol metin + kaynak atfı yan yana
        {&font_tr_16, "400 yarışma, 2 hafta · 88 yarışmanın bandı bilinmiyor" "Kaynak: contestclock.com (CC BY 4.0)", 788 - 16},
        // AYARLAR: açılır liste ve başlıkları
        {&font_tr_16, "Yıldızlı yarışmayı hatırlat:", 250}, {&font_tr_16, "Açılış görünümü:", 240}, {&font_tr_20, "1 saat önce", 190 - 50}, {&font_tr_20, "Ajanda", 160 - 50},
        // AYARLAR (madde 46c): kart iç genişliği 612, menü düğmesi 158 - 2 x 10
        {&font_tr_16, "SAAT > YAYILIM > DX > BANT > UYDU > APRS > TAKVİM", 612},
        {&font_tr_16, "İstasyon", 138}, {&font_tr_16, "Ekran", 138}, {&font_tr_16, "Yayılım ve uydu", 138}, {&font_tr_16, "Wi-Fi", 138},
        {&font_tr_16, "APRS", 138}, {&font_tr_16, "Bildirim, takvim", 138}, {&font_tr_16, "CAT, pil", 138}, {&font_tr_16, "Sistem", 138},
        {&font_tr_20, "500 km", 612 - 534}, {&font_tr_20, "300 sn", 612 - 534}, {&font_tr_16, "Yaklaşma alarmı:", 164 - 13},
        // Ayrıntı penceresi (640 px): düğme yarısı
        {&font_tr_20, "Yıldızla ve hatırlat", 280},
    };
    bool ok = true;
    for (const auto &t : T) {
        const int w = textWidthU8(t.f, t.txt);
        if (w <= t.max) continue;
        char msg[200];
        snprintf(msg, sizeof(msg), "SIGMIYOR %d > %d px: %s", w, t.max, t.txt);
        TEST_MESSAGE(msg);
        ok = false;
    }
    TEST_ASSERT_TRUE(ok);
    // lib/contest süzgecinin bıraktığı her karakter 16 ve 20 px fontta var
    static const uint32_t keep[] = {0xB0, 0xB1, 0xB7, 0xC7, 0xD6, 0xDC, 0xE7, 0xF6, 0xFC, 0x11E, 0x11F, 0x130, 0x131, 0x15E, 0x15F};
    for (uint32_t c : keep) TEST_ASSERT_TRUE(hasGlyph(&font_tr_16, c) && hasGlyph(&font_tr_20, c));
    for (uint32_t c = 0x20; c < 0x7F; c++) TEST_ASSERT_TRUE(hasGlyph(&font_tr_16, c) && hasGlyph(&font_tr_20, c));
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
    RUN_TEST(test_local_etiketi_sigar);
    RUN_TEST(test_lvgl_sembol_haritasi_glifleri);
    RUN_TEST(test_kalin_fontlar_cagri_karakterleri);
    RUN_TEST(test_buyuk_saat_genisligi);
    RUN_TEST(test_trb140_kapsam_disi_KARAKTERIZASYON);
    RUN_TEST(test_gunes_satiri_genisligi);
    RUN_TEST(test_sekme_etiketleri_sigar);
    RUN_TEST(test_takvim_metinleri_sigar);
#else
    RUN_TEST(test_lvgl_yok);
#endif
    return UNITY_END();
}
