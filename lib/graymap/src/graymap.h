// =====================================================================
//  graymap.h — YAYILIM sekmesindeki gray line haritası (saf C++, testli)
//
//  - 1 bit kara/deniz maskesi (Natural Earth 1:110m land, kamu malı),
//    tools/gen_landmask.py ile üretilir -> landmask_data.cpp (RLE, flash)
//  - Güneşin tepede olduğu nokta (subsolar) ve her piksel için güneş
//    yüksekliğinin sinüsü: sin(el) = sin(φ)sin(δ) + cos(φ)cos(δ)cos(λ-λs).
//    Çizim başına bir kez güneş konumu + sütun başına cos tablosu; piksel
//    başına yalnız 1 çarpma + 1 toplama.
//  - Renk: gündüz / gray line (0° .. -6°, sivil alacakaranlık) / gece,
//    kara ve deniz ayrı; kıyı (denize komşu kara pikseli) biraz açık.
//  - Çizim zamanı kararı (ayarlanabilir 1-30 dk, varsayılan 5)
//
//  Arduino/LVGL'e bağımlı DEĞİLDİR. Çıktı RGB565 (LVGL LV_COLOR_DEPTH 16,
//  LV_COLOR_16_SWAP 0 ile lv_color_t.full aynı düzen). Test: test/test_graymap
// =====================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <time.h>

// Izgara: eşdikdörtgen, kutuplar kırpılmış (78°K .. 57°G). Boylam -180..180.
// 640 px / 360° = 1.778 px/°, 240 px / 135° = 1.778 px/° (oran korunur).
#define GM_W        640
#define GM_H        240
#define GM_LAT_TOP  78.0
#define GM_LAT_SPAN 135.0

#define GM_MIN_MIN     1      // güncelleme aralığı (dk)
#define GM_MAX_MIN     30
#define GM_DEFAULT_MIN 5

extern const uint16_t gmMaskRowOfs[GM_H + 1];
extern const uint8_t  gmMaskRle[];

// Bir satırı çöz: bits[GM_W/8], bit x = (bits[x>>3] >> (x&7)) & 1 (1 = kara).
// Bozuk veri koruması: satır taşarsa false (kalan pikseller deniz).
bool gmDecodeRow(int y, uint8_t *bits);
static inline bool gmBit(const uint8_t *bits, int x) { return (bits[x >> 3] >> (x & 7)) & 1; }

// Koordinat <-> piksel (piksel merkezi). Harita dışı enlem için -1.
int    gmLatToY(double lat);
int    gmLonToX(double lon);          // boylam sarılır (-180..180)
double gmYToLat(int y);
double gmXToLon(int x);
bool   gmIsLand(double lat, double lon);   // test/yardımcı (satırı çözer)

// Güneş konumu (NOAA Solar Calculator ile aynı denklemler)
struct GmSun {
    double decDeg;      // deklinasyon = subsolar enlem
    double subLonDeg;   // subsolar boylam (-180..180)
    double eotMin;      // zaman denklemi (dk)
};
void   gmSunAt(time_t utc, GmSun &s);
double gmSinElev(const GmSun &s, double lat, double lon);

// Renk (RGB888 ve RGB565). sinEl: güneş yüksekliğinin sinüsü.
uint32_t gmColor888(bool land, bool coast, double sinEl);
static inline uint16_t gmTo565(uint32_t c) {
    return (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
}

// Çizim bağlamı: güneş + sütun tablosu. ~5 KB; çağıran PSRAM'de tutar.
struct GmCtx {
    GmSun sun;
    float sd, cd;            // sin/cos deklinasyon
    float cosH[GM_W];        // cos(λx - λs)
};
void gmPrepare(GmCtx &c, time_t utc);
// [y0, y1) satırlarını out'a (satır adımı GM_W piksel, RGB565) çizer.
void gmRenderRows(const GmCtx &c, int y0, int y1, uint16_t *out);

// Çizim zamanı geldi mi? Hiç çizilmediyse hemen; sonra interval dakikada bir.
bool    gmDue(uint32_t nowMs, uint32_t lastMs, bool everDrawn, uint8_t intervalMin);
uint8_t gmClampMin(int m);
