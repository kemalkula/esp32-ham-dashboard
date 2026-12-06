// =====================================================================
//  flaggeo.h — Türk bayrağı geometrisi (açılış ekranı için, saf C++)
//
//  Kaynak: 2893 sayılı Türk Bayrağı Kanunu'na ekli cetvel ve Türk Bayrağı
//  Tüzüğü madde 3 (lexpera.com.tr'den 2026-12-05'te okundu). G = bayrak ENİ
//  (yüksekliği):
//    Boy (uçkurluk dış kenarından uçuma)          1.5 G
//    Uçkurluk (beyaz, gönder tarafı) genişliği     G/30
//    Ay dış çemberi çapı                          0.5 G, merkezi uçkurluk İÇ
//                                                  kenarından 0.5 G
//    Ay iç çemberi çapı                           0.4 G, merkezi dış merkezden
//                                                  uçuma doğru 0.0625 G
//    Yıldız çevrel çemberi çapı                   0.25 G
//    F: ay iç çemberi ile yıldız çemberi arası      G/3, iç çemberin eksende
//       GÖNDER tarafındaki noktasından (innerCx - innerR) yıldızın sola bakan
//       ucuna kadar. Yıldızın ucu bu yüzden iç çemberin içinde kalır ve ayın
//       boynuzları yıldızın ucunu kucaklar.
//    Merkezler bayrak ekseni (y = G/2) üzerinde; ayın ağzı uçuma bakar.
//  Bağımsız referans: Wikimedia Commons "Flag_of_Turkey.svg" (viewBox G=60000,
//  uçkurluksuz): dış merkez 30000, iç merkez 33750, yıldız ucu 41750, sağ uçlar
//  (55318, ±4408), boynuz uçları (42675, ±8021). test_misc bu değerlerle karşılaştırır.
//  2026-12-06 hata: F uçum tarafından ölçülmüştü (yıldız 0.4 G sağdaydı).
//  Renk: al RAL 3020 ≈ #E30A17, beyaz.
//  Koordinatlar: x uçkurluk dış kenarından sağa, y üst kenardan aşağı (px).
// =====================================================================
#pragma once
#include <stdint.h>

struct FlagGeom {
    float G;            // en (yükseklik)
    float L;            // boy = 1.5 G
    float sleeve;       // uçkurluk genişliği = G/30
    float cy;           // eksen
    float outerCx, outerR;
    float innerCx, innerR;
    float starCx, starR, starInnerR;
    float starTipX;     // sola bakan uç (iç çember + G/3)
    float vx[10], vy[10];   // yıldız köşeleri: çift indeks dış uç, tek indeks iç köşe; vx[0] sola bakan uç
};

void flagGeometry(float G, FlagGeom &g);

// (x, y) piksel merkezinde beyazın kapsama oranı 0..1 (kenar yumuşatmalı:
// imzalı mesafe ile ~1 px geçiş). drawSleeve=false ise uçkurluk al boyanır
// (ekranda gönder kısmı gösterilmez; ölçüler yine uçkurluğa göre).
float flagWhiteCoverage(const FlagGeom &g, float x, float y, bool drawSleeve);

// Nokta yıldız çokgeninin içinde mi (çift-tek kuralı)
bool flagInStar(const FlagGeom &g, float x, float y);
