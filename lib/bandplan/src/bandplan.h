// =====================================================================
//  bandplan.h — IARU Region 1 amatör bant planı (HF + 6m/4m/2m/70cm)
//
//  Donanımdan bağımsız, sabit (const -> flash'ta) tablo + arama fonksiyonları.
//  Arduino/LVGL'e bağımlı DEĞİLDİR; `pio test -e native` ile test edilir
//  (test/test_bandplan).
//
//  Kaynak (2026-12-04'te iaru-r1.org'dan indirilip okundu):
//    HF : "IARU Region 1 HF Band Plan, Effective from 16 OCT 2020"
//         https://www.iaru-r1.org/wp-content/uploads/2021/06/hf_r1_bandplan.pdf
//    VHF: "IARU Region 1 VHF band plan, Effective December 2020 (VGC Novi Sad)"
//         https://www.iaru-r1.org/wp-content/uploads/2020/12/VHF-Bandplan.pdf
//    UHF: "IARU Region 1 UHF band plan, Effective December 2020 (VGC Novi Sad)"
//         https://www.iaru-r1.org/wp-content/uploads/2021/03/UHF-Bandplan.pdf
//  FT8 frekansları IARU planında YOKTUR; WSJT-X varsayılan çağrı (dial)
//  frekanslarıdır ve ayrı işaretlenir (BpMark).
//
//  Türkiye: BTK Milli Frekans Planı 2023 ("MFP+Türkçe", 23.01.2023) amatör
//  tahsisleri ayrı tabloda (BpTrRange) tutulur; segment başına "TR" durumu
//  bpTrLabel() ile verilir. Sınıf (A/B) kısıtlamaları ve güç sınırları bu
//  belgede yoktur: FTM / Amatör Telsizcilik Yönetmeliğinden kontrol edin.
//
//  Metinler UTF-8 Türkçedir (ekran fontu src/fonts: Türkçe glifli Montserrat).
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

// Segment kısa etiketi (DX tablosundaki "SEG" sütunu, en çok 3 karakter)
//   CW  : yalnız CW
//   DIG : dar bant modlar / dijital (RTTY, PSK, FT8, MGM ...)
//   SSB : tüm modlar, pratikte ses (SSB) segmenti
//   ALL : tüm modlar (ses ağırlıklı olmayan / karışık)
//   BCN : beacon
//   SAT : uydu
//   FM  : FM / dijital ses simpleks
//   RPT : röle giriş veya çıkış
//   ATV : amatör TV
//   GRD : koruma kanalı
struct BpSegment {
    uint32_t    loHz;      // başlangıç (Hz)
    uint32_t    hiHz;      // bitiş (Hz); loHz == hiHz ise tek kanal
    uint32_t    bwHz;      // maks. bant genişliği (Hz); 0 = belirtilmemiş / sınırsız
    const char *tag;       // kısa etiket (yukarıdaki liste)
    const char *usage;     // kullanım (UTF-8 Türkçe, kısa)
};

struct BpBand {
    const char *name;      // "20m", "70cm"
    const char *btn;       // düğme metni: "20", "2m", "70cm"
    uint32_t    loHz;      // R1 planındaki bant alt sınırı
    uint32_t    hiHz;      // R1 planındaki bant üst sınırı
    uint16_t    firstSeg;  // bpSegmentAt() indeksi
    uint16_t    segCount;
    bool        tabVisible;// BANT PLANI sekmesinde düğmesi var mı
};

struct BpMark {            // plan dışı ama yaygın frekanslar (ör. FT8)
    uint32_t    hz;
    const char *text;      // "FT8"
    const char *source;    // "WSJT-X"
};

struct BpTrRange {         // Türkiye amatör tahsisi (BTK MFP 2023)
    uint32_t    loHz;
    uint32_t    hiHz;
    char        status;    // 'P' birincil, 'S' ikincil
};

enum BpTrCover { BP_TR_NONE = 0, BP_TR_PARTIAL, BP_TR_FULL };

size_t           bpTrCount();
const BpTrRange *bpTrAt(size_t i);
bool             bpTrAllowedKHz(double kHz);                    // uçlar dahil
BpTrCover        bpTrCoverage(uint32_t loHz, uint32_t hiHz);    // segment ne kadar TR'de izinli
char             bpTrStatus(uint32_t loHz, uint32_t hiHz);      // 'P', 'S' ya da 0
const char      *bpTrLabel(uint32_t loHz, uint32_t hiHz);       // "Evet", "Evet(S)", "Kısmi", "YOK"

size_t           bpBandCount();
const BpBand    *bpBandAt(size_t i);
size_t           bpSegmentCount();
const BpSegment *bpSegmentAt(size_t i);
size_t           bpMarkCount();
const BpMark    *bpMarkAt(size_t i);

// Bantta ses (SSB) için alışılmış yan bant: 10 MHz altı "LSB", 10 MHz ve
// üstü "USB"; 60 m istisna (USB, R1/ITU-WRC-15 uygulaması). SSB'ye izin
// olmayan bantlarda (630 m, 30 m) NULL.
const char      *bpSsbSideband(const BpBand *bd);

// Frekans (kHz, DX cluster'daki gibi) -> segment. Bant içinde ama planda
// tanımsız bir boşluktaysa NULL döner; *bandOut yine bandı gösterir.
// Bant dışındaysa NULL ve *bandOut = NULL.
// Sınır kuralı: segment [lo, hi) aralığıdır; bandın son segmenti hi'yi de
// kapsar; tek kanallık segment (lo == hi) yalnız tam o frekansı kapsar.
const BpSegment *bpFind(double kHz, const BpBand **bandOut = nullptr);

// Kısa etiket ya da "" (DX tablosu için)
const char *bpTagOfKHz(double kHz);

// Hz -> "14.070", "5.3515", "144.9625" (MHz, en az 3 ondalık, gereksiz 0'lar atılır)
void bpFmtMHz(uint32_t hz, char *buf, size_t n);

// Bant genişliği -> "200", "2.7k", "12k", "500k"; 0 -> "-"
void bpFmtBw(uint32_t bwHz, char *buf, size_t n);

// Kayan şerit satırları (2026-12-05'ten beri ekranda kullanılmıyor; SAAT sekmesinde
// yerine hava durumu var. Testleri ve olası yeniden kullanım için duruyor):
// her bant için segmentler, ardından o bandın işaretleri
// (FT8). Ör. "20m  14.070-14.089  Dar bant, dijital", "20m  FT8 14.074 (WSJT-X)"
size_t bpTickerCount();
// Satır UTF-8'dir; tampon küçükse yarım kalan çok baytlı karakter atılır.
void   bpTickerLine(size_t i, char *buf, size_t n);

// Sonu yarım kalmış UTF-8 karakterini kırpar (snprintf kesmesinden sonra)
void   bpUtf8Trim(char *buf);
