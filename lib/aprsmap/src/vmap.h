// =====================================================================
//  vmap.h — APRS haritasının vektör altlığı (madde 47). Saf C++.
//
//  Veri: data/harita.bin (tools/gen_map.py; biçim orada yazılı). Kara ve
//  sınırlar Natural Earth (kamu malı); yol, göl ve yer adları
//  © OpenStreetMap contributors (ODbL 1.0).
//
//  - Kara/deniz/göl dolgusu tek-çift kuralıyla: her kenar, geçtiği satırda
//    bir "çevirme biti" işaretler; satır soldan sağa taranır. Sıralama ve
//    değişken bellek yok, kenar sırası önemsiz, iş istendiği yerde bölünür.
//  - Görünüm dışındaki parçanın yalnız iki ucu hesaplanır (kiriş): dolgu
//    bozulmaz, izdüşüm hesabı görünen parçalarla sınırlı kalır.
//  - Çizgiler kenar yumuşatmalı, kalınlıklı; yol sınıfı ve yer adı
//    kademesi ölçeğe (px/km) göre açılır.
//  - Bütün okumalar sınır denetimli: bozuk veri taşma değil eksik çizim verir.
//
//  Arduino/LVGL'e bağımlı DEĞİLDİR. Test: test/test_vmap
// =====================================================================
#pragma once
#include "aprsmap.h"

enum VmKind : uint8_t { VMK_LAND = 0, VMK_LAKE, VMK_PROV, VMK_BORDER, VMK_PRIMARY, VMK_TRUNK, VMK_MOTOR, VMK_N };

struct VmMap {
    const uint8_t *d;
    uint32_t len;
    double   unit;                     // derece / birim
    int32_t  latMin, latMax, lonMin, lonMax;   // birim
    uint32_t chunkOfs[VMK_N][3], chunkN[VMK_N][3];   // [tür][ayrıntı: 0 uzak, 1 yakın, 2 orta]
    uint32_t placeOfs, placeN;
};
// Başlık ve tablolar geçerliyse true (değilse m.d = nullptr, çizim boş kalır)
bool vmOpen(VmMap &m, const uint8_t *d, uint32_t len);
// Nokta kara verisinin kutusunda mı
bool vmCovers(const VmMap &m, double lat, double lon);

// Merkeze göre km -> enlem/boylam (amProjectKm'in tersi)
void vmUnprojectKm(const AmProj &p, float xKm, float yKm, double &lat, double &lon);

// İstasyon noktasının rengi (RGB888): sembol türüne göre
uint32_t vmSymbolColor(char table, char code, bool moving);

// ---- Çizim ilkelleri ----
// Kenar yumuşatmalı çizgi; w = kalınlık (px), a = saydamlık (255 = örtücü)
void vmLine(AmSurf &s, float x0, float y0, float x1, float y1, float w, uint16_t c, uint8_t a = 255);
void vmCircle(AmSurf &s, float cx, float cy, float r, uint16_t c, uint8_t a);          // ~1 px çember
void vmDisc(AmSurf &s, float cx, float cy, float r, uint16_t c);                       // yumuşak kenarlı daire

// ---- Altlık (dilimli) ----
struct VmStyle {
    uint16_t sea, land, coast, lakeEdge, prov, border, primary, trunk, motor, casing;
};
struct VmDraw {
    const VmMap *m;
    AmView   v;
    AmProj   p;
    VmStyle  st;
    uint8_t *bits;                     // vmBitsSize(w, h) bayt
    int32_t  q0[2];                    // merkez (birim) ve kesri, hızlı izdüşüm için
    float    f0[2], rad, scale;
    uint16_t box[4];                   // görünüm kutusu (parça kutularıyla aynı birim)
    int32_t  cLon;                     // merkez boylamı (kutu birimi)
    uint8_t  lod, stage;
    uint32_t chunk;
    int      row;
    bool     done;
    uint32_t points;                   // izdüşümü alınan nokta (istatistik)
};
uint32_t vmBitsSize(int w, int h);
void vmBegin(VmDraw &d, const VmMap &m, const AmView &v, const AmProj &p, const VmStyle &st, uint8_t *bits);
void vmProjectFast(const VmDraw &d, int32_t la, int32_t lo, float &x, float &y);     // birim -> piksel
// Yaklaşık `cost` birimlik iş (1 birim ~ 1 nokta ya da ~16 piksel). Bitince true.
bool vmStep(VmDraw &d, AmSurf &s, int cost);

// ---- Metin (4 bit/piksel glif; yazı tipini çağıran verir) ----
struct VmGlyph { const uint8_t *bmp; int16_t adv, w, h, x, y; };   // x, y: satırın sol üstüne göre
typedef bool (*VmGlyphFn)(void *font, uint32_t cp, uint32_t next, VmGlyph &g);
struct VmFont { VmGlyphFn fn; void *font; int16_t lineH; };
int  vmTextWidth(const VmFont &f, const char *t);
// halo: harflerin çevresine 1 px kontur (okunurluk)
void vmText(AmSurf &s, const VmFont &f, int x, int y, const char *t, uint16_t c, bool halo, uint16_t haloCol);

// ---- Dolu alan listesi ve yer adları ----
#define VM_MAX_BOX 240
struct VmBoxes { AmBox b[VM_MAX_BOX]; int n; };
bool vmFree(const VmBoxes &o, const AmBox &b, int w, int h);       // tuval içinde ve çakışmıyor
void vmAddBox(VmBoxes &o, int x, int y, int w, int h);
// Etiketi noktanın sağına, soluna, üstüne ya da altına koyar (r: noktaya uzaklık)
bool vmPlace(VmBoxes &o, int px, int py, int r, int w, int h, int cw, int ch, AmBox &out);

struct VmPlaceCur { uint32_t ofs, i; int32_t box[4]; int drawn; };
#define VM_MAX_PLACES 48
void vmPlacesBegin(VmPlaceCur &c, const VmMap &m, const AmView &v, const AmProj &p);
// En çok maxDraw etiket çizer ve maxScan kayıt tarar; bitince true
bool vmPlacesStep(VmPlaceCur &c, const VmMap &m, AmSurf &s, const AmView &v, const AmProj &p, const VmFont &big,
                  const VmFont &small, VmBoxes &occ, uint16_t colBig, uint16_t colSmall, uint16_t halo,
                  int maxDraw, int maxScan);
// Kademenin (1..5) göründüğü en küçük ölçek (px/km)
float vmTierMin(uint8_t tier);
