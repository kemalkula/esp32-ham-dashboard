// =====================================================================
//  aprsmap.h — APRS haritası (README "Sonraki adımlar" 20). Saf C++.
//
//  - Merkezden eşit uzaklıklı (azimuthal equidistant) izdüşüm: haritadaki
//    her nokta merkezden gerçek büyük daire mesafesi ve kerterizinde.
//    Küre R = 6371 km (lib/hamcalc ile aynı). Kıyı noktaları için float,
//    küçük açılarda kararlı formüller (haversine; acos kullanılmaz).
//  - Ölçek: dış halka = APRS-IS r/ filtre yarıçapı (aprsRad).
//  - Mesafe halkaları (R/4 ve R/2'nin altındaki "yuvarlak" değerler + R),
//    alarm halkası (aprsAl; harita dışındaysa çizilmez).
//  - Kıyı verisi: Natural Earth 1:10m coastline, tools/gen_coast.py ile
//    SABİT bir bölge için üretilir (coast_data.cpp). Merkez bölge dışındaysa
//    kıyı çizilmez (amCoverage -> AM_COVER_NONE), ekranda uyarı yazılır.
//  - RGB565 yüzeye çizim: dolgu (halka içi/dışı), Cohen-Sutherland kırpmalı
//    Bresenham çizgi (isteğe bağlı daire maskesi), çember, dolu daire,
//    dikdörtgen. Hepsi sınır denetimli (yüzey dışına yazmaz).
//  - Etiket çakışma önleme (8 aday konum, öncelik sırası), yaş soluklaşması,
//    yön oku, yeniden çizim zamanlaması.
//
//  Arduino/LVGL'e bağımlı DEĞİLDİR. Test: test/test_aprsmap
// =====================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

// ---- Kıyı verisi (coast_data.cpp, tools/gen_coast.py) ----
// Akış: satır başına ilk nokta mutlak int16 enlem, int16 boylam (LE);
// sonra int8 (dEnlem, dBoylam); fark sığmazsa -128 + mutlak int16 x2.
// Değerler nicemleme orijinine göre "birim" cinsinden; derece =
// (q + q0) * unitE5 * 1e-5.
struct AmCoastSet {
    int32_t latMinE5, latMaxE5, lonMinE5, lonMaxE5;   // veri kutusu (1e-5 derece)
    int32_t q0Lat, q0Lon;                             // orijin (birim)
    int32_t unitE5;                                   // birim (1e-5 derece)
    uint16_t nLines;
    uint32_t nPoints;
    const uint32_t *lineOfs;    // nLines + 1
    const int16_t  *lineBox;    // nLines * 4: enlemMin, enlemMax, boylamMin, boylamMax (birim)
    const uint8_t  *stream;
    uint32_t streamLen;
};
extern const AmCoastSet amCoast;

struct AmCoastIter {
    const AmCoastSet *cs;
    uint32_t p, end;
    int32_t  qLat, qLon;       // son nokta (birim, orijine göre)
    bool     first;
};
// line geçersizse ya da ofsetler bozuksa false
bool amCoastLineBegin(const AmCoastSet &cs, int line, AmCoastIter &it);
// Sonraki nokta (birim). Akış bittiyse ya da kesikse false (taşma yok).
bool amCoastNext(AmCoastIter &it, int32_t &qLat, int32_t &qLon);
double amCoastLat(const AmCoastSet &cs, int32_t qLat);
double amCoastLon(const AmCoastSet &cs, int32_t qLon);

enum AmCover : uint8_t {
    AM_COVER_NONE = 0,     // merkez veri kutusunun dışında: kıyı çizilmez
    AM_COVER_PARTIAL,      // merkez içeride, ama dairenin bir kısmı kutu dışında
    AM_COVER_FULL,
};
AmCover amCoverage(const AmCoastSet &cs, double lat0, double lon0, float radiusKm);
// Daireyi (merkez, yarıçap) kapsayan enlem/boylam kutusu, birim cinsinden
// (lineBox ile karşılaştırmak için): out[4] = enlemMin, enlemMax, boylamMin, boylamMax
void amCullBox(const AmCoastSet &cs, double lat0, double lon0, float radiusKm, int32_t out[4]);
bool amBoxHit(const int16_t lineBox[4], const int32_t cull[4]);

// ---- İzdüşüm ----
#define AM_EARTH_R 6371.0f
struct AmProj {
    double lat0, lon0;     // derece
    float  sin0, cos0;
};
void amProjInit(AmProj &p, double lat0, double lon0);
// Merkeze göre km (x doğu +, y kuzey +). Antipoda yakın noktalar için de
// sonlu değer verir (k sınırlanır); haritada zaten kırpılır.
void amProjectKm(const AmProj &p, double lat, double lon, float &xKm, float &yKm);

// ---- Görünüm (tuval) ----
struct AmView {
    int   w, h;          // tuval
    int   cx, cy;        // merkez pikseli
    int   ringPx;        // dış halka yarıçapı (px)
    float radiusKm;      // dış halka (km) = aprsRad
    float pxPerKm;
};
// margin: dış halka ile tuval kenarı arası (px). radiusKm < 1 -> 1.
void amViewInit(AmView &v, int w, int h, int margin, float radiusKm);
// km -> piksel (y aşağı). Sonuç int32'ye sığacak şekilde sınırlanır.
void amKmToPx(const AmView &v, float xKm, float yKm, int32_t &px, int32_t &py);
bool amInCanvas(const AmView &v, int32_t px, int32_t py);

// ---- Halkalar ----
#define AM_MAX_RINGS 4
// 1, 2, 2.5, 5 x 10^k dizisinden v'ye eşit ya da küçük en büyük değer (v > 0)
float amNiceFloor(float v);
// İç halkalar: niceFloor(R/4), niceFloor(R/2) (tekrar ve >= 0.9R olanlar atılır)
// + dış halka R. Artan sırada; dönen adet (en az 1).
int   amRings(float radiusKm, float *out, int max);
// "2.5 km" / "25 km" (tam sayıysa ondalıksız). out en az 12 bayt.
void  amFmtKm(float km, char *out, size_t n);
// Alarm halkası yarıçapı (px). alKm = 0 (kapalı) ya da dış halkadan büyükse -1.
int   amAlarmRingPx(const AmView &v, float alKm);

// ---- Yüzey ve çizim (RGB565) ----
struct AmSurf {
    uint16_t *px;
    int w, h;
    int ccx, ccy, cr;    // daire maskesi (kıyı çizgisi yalnız dış halkanın içinde)
};
static inline uint16_t amRgb565(uint32_t rgb888) {
    return (uint16_t)(((rgb888 >> 8) & 0xF800) | ((rgb888 >> 5) & 0x07E0) | ((rgb888 >> 3) & 0x001F));
}
// a: 0 = yalnız bg, 255 = yalnız fg
uint16_t amBlend565(uint16_t fg, uint16_t bg, uint8_t a);
// [y0, y1) satırları: daire (ccx, ccy, cr) içi `inside`, dışı `outside`
void amFillRows(AmSurf &s, int y0, int y1, uint16_t inside, uint16_t outside);
void amPlot(AmSurf &s, int x, int y, uint16_t c);
void amFillRect(AmSurf &s, int x, int y, int w, int h, uint16_t c);
// Tuvale (0..w-1, 0..h-1) Cohen-Sutherland kırpma. Tamamen dışarıdaysa false.
bool amClipRect(int32_t &x0, int32_t &y0, int32_t &x1, int32_t &y1, int w, int h);
// Çizgi; circleMask ise yalnız daire maskesinin içindeki pikseller
void amLine(AmSurf &s, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c, bool circleMask);
void amCircle(AmSurf &s, int cx, int cy, int r, uint16_t c);
void amDisc(AmSurf &s, int cx, int cy, int r, uint16_t c);

// Kıyıyı parça parça çiz (LVGL görevinde dilimlemek için)
struct AmCoastCursor {
    int         line;
    AmCoastIter it;
    bool        inLine, haveLast;
    int32_t     lx, ly;
    bool        done;
    uint32_t    points;     // işlenen nokta (istatistik)
};
void amCoastCursorInit(AmCoastCursor &c);
// En çok maxPts nokta işler; bitince true. Kutusu cull ile kesişmeyen
// çizgiler atlanır. Çizgiler daire maskesiyle kırpılır.
bool amDrawCoastStep(AmCoastCursor &c, AmSurf &s, const AmView &v, const AmProj &p,
                     const AmCoastSet &cs, const int32_t cull[4], uint16_t color, int maxPts);

// ---- İstasyonlar ----
// Yaş soluklaşması: maxAgeSec'in ilk %25'inde 255, sonra doğrusal olarak
// AM_FADE_MIN'e iner (maxAge'de ve sonrasında AM_FADE_MIN).
#define AM_FADE_MIN 80
uint8_t amAgeFade(int64_t ageSec, uint32_t maxAgeSec);
// Yön oku: (x, y) noktasından rota yönünde len px. out: uç x,y, sol kanat x,y,
// sağ kanat x,y. Rota kuzeyden saat yönünde derece (0/360 = yukarı).
void amArrow(int x, int y, int courseDeg, int len, int out[6]);
// Rota bilinir ve istasyon hareketliyse ok çizilir
bool amHasArrow(int courseDeg, int speedKmh, bool moving);

// ---- Etiket çakışma önleme ----
struct AmBox { int16_t x, y, w, h; };
bool amBoxOverlap(const AmBox &a, const AmBox &b);
// Sıra = öncelik (ör. en yakın önce). Her etiket için 8 aday (sağ, sol, üst,
// alt, sağ üst, sağ alt, sol üst, sol alt) denenir: tuval içinde, yerleşmiş
// etiketlerle ve (dotR+1) kutulu noktalarla çakışmayan ilk aday seçilir.
// Hiçbiri olmazsa placed[i] = false (yalnız nokta çizilir). Dönen: yerleşen.
int amPlaceLabels(const int16_t *ax, const int16_t *ay, const int16_t *lw, const int16_t *lh, int n,
                  int canvasW, int canvasH, int dotR, AmBox *out, bool *placed);

// ---- Yeniden çizim zamanı ----
#define AM_REDRAW_DATA_MS  15000u    // yeni paket: en çok 15 sn'de bir
#define AM_REDRAW_AGE_MS   60000u    // veri değişmese de dakikada bir (soluklaşma)
#define AM_REDRAW_FORCE_MS  2000u    // zorlama (görünüm açıldı, ayar değişti): en az 2 sn arayla
bool amRedrawDue(uint32_t nowMs, uint32_t lastMs, bool everDrawn, bool dataChanged, bool forced);

// ---- Yakınlaştırma / kaydırma (madde 34) ----
// Web panelindeki amClamp / amZoomAt / amPanBy ile AYNI kural (×1..×16).
// ox, oy: görünüm merkezinin istasyona göre konumu (km; doğu, kuzey).
// s0: ×1'deki px/km (AmView.pxPerKm), R: dış halka km (aprsRad).
#define AMZ_MIN 1.0f
#define AMZ_MAX 16.0f
struct AmZoom { float z, ox, oy; };
void amZoomReset(AmZoom &v);
// z [1,16]'ya; merkez, R*(1-1/z) yarıçaplı dairenin içine çekilir
void amZoomClamp(AmZoom &v, float R);
// (px,py) noktası sabit kalacak şekilde f kat yakınlaştır (cx,cy: tuval merkezi)
void amZoomAt(AmZoom &v, float f, float px, float py, float cx, float cy, float s0, float R);
// Parmak dx,dy piksel sürüklendi (sağa/aşağı pozitif)
void amZoomPanBy(AmZoom &v, float dx, float dy, float s0, float R);
// ×1 görünümünü (amViewInit) yakınlaştırılmış görünüme çevirir: merkez,
// halka yarıçapı ve px/km ölçeklenir. Diğer tüm çizim fonksiyonları değişmez.
void amViewApplyZoom(AmView &v, const AmZoom &z);
// NVS kaydı: {R, z, ox, oy}. Bozuk, sonsuz/NaN, başka yarıçapa ait ya da
// sınır dışı ölçek -> false (çağıran ×1'e döner). Geçerliyse kırpılmış döner.
bool amZoomFromBlob(const float b[4], float R, AmZoom &out);
void amZoomToBlob(const AmZoom &v, float R, float b[4]);
bool amZoomSame(const AmZoom &a, const AmZoom &b);   // kaydı gereksiz kılacak kadar yakın
// Gecikmeli NVS kaydı: değişiklik var, son değişiklikten 10 sn geçti ve
// son kayıttan en az 60 sn geçti (ilk kayıtta yalnız 10 sn şartı).
#define AMZ_SAVE_IDLE_MS 10000u
#define AMZ_SAVE_GAP_MS  60000u
bool amZoomSaveDue(uint32_t nowMs, uint32_t lastChangeMs, uint32_t lastSaveMs, bool dirty, bool everSaved);
