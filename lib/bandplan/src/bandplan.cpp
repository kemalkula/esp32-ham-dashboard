// bandplan.cpp — IARU Region 1 bant planı tablosu (kaynaklar: bandplan.h)
//
// Tablo, IARU belgelerindeki satırların sadeleştirilmiş hâlidir:
// - "Kullanım" metni Türkçe (UTF-8) kısaltmadır; aktivite merkezleri (CoA)
//   parantez içinde verilmiştir.
// - 80m'de IARU belgesinde 3600-3620 (dijital) ve 3600-3650 (SSB yarışma)
//   satırları çakışır; arama tek sonuç döndürsün diye 3620-3650 yazıldı.
// - 6m'de IARU belgesi 50.500-52.000 için iki alt bölümlü bir seçenek de
//   gösterir; burada tek "tüm modlar, 12 kHz" satırı kullanıldı.
// - 10m 29.600 ve 29.610 belgede tek kanal olarak geçer (lo == hi).
// - Belgede "none" / belirtilmemiş bant genişliği 0 ("-") olarak yazıldı.
#include "bandplan.h"
#include <stdio.h>
#include <string.h>

#define K(x) ((uint32_t)((x) * 1000.0 + 0.5))        // kHz -> Hz
#define M(x) ((uint32_t)((x) * 1000000.0 + 0.5))     // MHz -> Hz

// Sık kullanılan kullanım metinleri
#define U_NB      "Dar bant, dijital"
#define U_NB_AUTO "Dar bant, dijital, otomatik istasyon"
#define U_AM_AUTO "Tüm modlar, dijital, otomatik istasyon"
#define U_IBP     "IBP beacon, yalnız beacon"

static const BpSegment SEGS[] = {
    // ---- 630m (472-479 kHz) — "proposed usage" ----------------- [0]
    {K(472),    K(475),    200,  "CW",  "CW"},
    {K(475),    K(479),    0,    "DIG", "CW, dijital (500 Hz önerilir)"},

    // ---- 160m (1810-2000 kHz) ----------------------------------- [2]
    {K(1810),   K(1838),   200,  "CW",  "CW (1836 CW QRP)"},
    {K(1838),   K(1840),   500,  "DIG", "Dar bant modlar"},
    {K(1840),   K(1843),   2700, "DIG", "Tüm modlar, dijital"},
    {K(1843),   K(2000),   2700, "SSB", "Tüm modlar (LSB en düşük 1843)"},

    // ---- 80m (3500-3800 kHz) ------------------------------------ [6]
    {K(3500),   K(3510),   200,  "CW",  "CW, kıtalararası öncelik"},
    {K(3510),   K(3560),   200,  "CW",  "CW, CW yarışma tercihli (3555 QRS)"},
    {K(3560),   K(3570),   200,  "CW",  "CW (3560 CW QRP)"},
    {K(3570),   K(3580),   200,  "DIG", U_NB},
    {K(3580),   K(3590),   500,  "DIG", U_NB},
    {K(3590),   K(3600),   500,  "DIG", U_NB_AUTO},
    {K(3600),   K(3620),   2700, "DIG", "Tüm modlar, dijital, otomatik ist. (LSB en düşük 3603)"},
    {K(3620),   K(3650),   2700, "SSB", "Tüm modlar, SSB yarışma (3630 DV)"},
    {K(3650),   K(3700),   2700, "SSB", "Tüm modlar (3690 SSB QRP)"},
    {K(3700),   K(3775),   2700, "SSB", "Tüm modlar, SSB yarışma (3735 SSTV, 3760 acil)"},
    {K(3775),   K(3800),   2700, "SSB", "Tüm modlar, SSB yarışma, kıtalararası öncelik"},

    // ---- 60m (5351.5-5366.5 kHz) — "proposed usage" ------------- [17]
    {K(5351.5), K(5354.0), 200,  "CW",  "CW, dar bant modlar"},
    {K(5354.0), K(5366.0), 2700, "ALL", "Tüm modlar, ses için USB (en yüksek 5363)"},
    {K(5366.0), K(5366.5), 20,   "DIG", "Zayıf sinyal dar bant modlar"},

    // ---- 40m (7000-7200 kHz) ------------------------------------ [20]
    {K(7000),   K(7040),   200,  "CW",  "CW (7030 CW QRP)"},
    {K(7040),   K(7047),   500,  "DIG", U_NB},
    {K(7047),   K(7050),   500,  "DIG", U_NB_AUTO},
    {K(7050),   K(7053),   2700, "DIG", U_AM_AUTO},
    {K(7053),   K(7060),   2700, "DIG", "Tüm modlar, dijital (LSB en düşük 7053)"},
    {K(7060),   K(7100),   2700, "SSB", "Tüm modlar, SSB yarışma (7070 DV, 7090 QRP)"},
    {K(7100),   K(7130),   2700, "SSB", "Tüm modlar (7110 R1 acil durum)"},
    {K(7130),   K(7175),   2700, "SSB", "Tüm modlar, SSB yarışma (7165 SSTV)"},
    {K(7175),   K(7200),   2700, "SSB", "Tüm modlar, SSB yarışma, kıtalararası"},

    // ---- 30m (10100-10150 kHz) — yarisma yok -------------------- [29]
    {K(10100),  K(10130),  200,  "CW",  "CW (10116 CW QRP)"},
    {K(10130),  K(10150),  500,  "DIG", U_NB},

    // ---- 20m (14000-14350 kHz) ---------------------------------- [31]
    {K(14000),  K(14060),  200,  "CW",  "CW, CW yarışma tercihli"},
    {K(14060),  K(14070),  200,  "CW",  "CW (14055 QRS, 14060 QRP)"},
    {K(14070),  K(14089),  500,  "DIG", U_NB},
    {K(14089),  K(14099),  500,  "DIG", U_NB_AUTO},
    {K(14099),  K(14101),  0,    "BCN", U_IBP},
    {K(14101),  K(14112),  2700, "DIG", U_AM_AUTO},
    {K(14112),  K(14125),  2700, "SSB", "Tüm modlar"},
    {K(14125),  K(14300),  2700, "SSB", "Tüm modlar, SSB yarışma (14130 DV, 14195 DXped.)"},
    {K(14300),  K(14350),  2700, "SSB", "Tüm modlar (14300 küresel acil durum)"},

    // ---- 17m (18068-18168 kHz) — yarisma yok -------------------- [40]
    {K(18068),  K(18095),  200,  "CW",  "CW (18086 CW QRP)"},
    {K(18095),  K(18105),  500,  "DIG", U_NB},
    {K(18105),  K(18109),  500,  "DIG", U_NB_AUTO},
    {K(18109),  K(18111),  0,    "BCN", U_IBP},
    {K(18111),  K(18120),  2700, "DIG", U_AM_AUTO},
    {K(18120),  K(18168),  2700, "SSB", "Tüm modlar (18130 QRP, 18150 DV, 18160 acil)"},

    // ---- 15m (21000-21450 kHz) ---------------------------------- [46]
    {K(21000),  K(21070),  200,  "CW",  "CW (21055 QRS, 21060 QRP)"},
    {K(21070),  K(21090),  500,  "DIG", U_NB},
    {K(21090),  K(21110),  500,  "DIG", U_NB_AUTO},
    {K(21110),  K(21120),  2700, "DIG", "Tüm modlar (SSB değil), dijital, otomatik ist."},
    {K(21120),  K(21149),  500,  "DIG", "Dar bant modlar"},
    {K(21149),  K(21151),  0,    "BCN", U_IBP},
    {K(21151),  K(21450),  2700, "SSB", "Tüm modlar (21180 DV, 21285 QRP, 21340 SSTV, 21360 acil)"},

    // ---- 12m (24890-24990 kHz) — yarisma yok -------------------- [53]
    {K(24890),  K(24915),  200,  "CW",  "CW (24906 CW QRP)"},
    {K(24915),  K(24925),  500,  "DIG", U_NB},
    {K(24925),  K(24929),  500,  "DIG", U_NB_AUTO},
    {K(24929),  K(24931),  0,    "BCN", U_IBP},
    {K(24931),  K(24940),  2700, "DIG", U_AM_AUTO},
    {K(24940),  K(24990),  2700, "SSB", "Tüm modlar (24950 QRP, 24960 DV)"},

    // ---- 10m (28000-29700 kHz) ---------------------------------- [59]
    {K(28000),  K(28070),  200,  "CW",  "CW (28055 QRS, 28060 QRP)"},
    {K(28070),  K(28120),  500,  "DIG", U_NB},
    {K(28120),  K(28150),  500,  "DIG", U_NB_AUTO},
    {K(28150),  K(28190),  500,  "DIG", "Dar bant modlar"},
    {K(28190),  K(28199),  0,    "BCN", "IBP bölgesel zaman paylaşımlı beacon"},
    {K(28199),  K(28201),  0,    "BCN", "IBP dünya çapı zaman paylaşımlı beacon"},
    {K(28201),  K(28225),  0,    "BCN", "Sürekli çalışan beacon"},
    {K(28225),  K(28300),  2700, "BCN", "Tüm modlar, beacon"},
    {K(28300),  K(28320),  2700, "DIG", U_AM_AUTO},
    {K(28320),  K(29000),  2700, "SSB", "Tüm modlar (28330 DV, 28360 QRP, 28680 SSTV)"},
    {K(29000),  K(29100),  0,    "ALL", "Tüm modlar"},
    {K(29100),  K(29200),  0,    "FM",  "Tüm modlar, FM simpleks (10 kHz kanal)"},
    {K(29200),  K(29300),  0,    "DIG", U_AM_AUTO},
    {K(29300),  K(29510),  0,    "SAT", "Uydu bağlantıları"},
    {K(29510),  K(29520),  0,    "GRD", "Koruma kanalı"},
    {K(29520),  K(29590),  6000, "RPT", "FM röle girişi (RH1-RH8)"},
    {K(29600),  K(29600),  6000, "FM",  "FM çağrı kanalı"},
    {K(29610),  K(29610),  6000, "FM",  "FM simpleks röle (papağan)"},
    {K(29620),  K(29700),  6000, "RPT", "FM röle çıkışı (RH1-RH8)"},

    // ---- 6m (50-54 MHz) ----------------------------------------- [78]
    {M(50.000), M(50.100), 500,   "BCN", "CW; 50.000-50.030 koordineli beacon (50.050, 50.090)"},
    {M(50.100), M(50.200), 2700,  "SSB", "SSB, CW; kıtalararası (50.110), uluslararası (50.150)"},
    {M(50.200), M(50.300), 2700,  "SSB", "SSB, CW genel kullanım (50.285 çapraz bant)"},
    {M(50.300), M(50.400), 2700,  "DIG", "Dar bant, MGM (50.305 PSK, EME, MS)"},
    {M(50.400), M(50.500), 1000,  "BCN", "Yalnız beacon (50.401 WSPR)"},
    {M(50.500), M(52.000), 12000, "ALL", "Tüm modlar, FM/DV (51.510 FM çağrı)"},
    {M(52.000), M(54.000), 500000,"ALL", "Tüm modlar, geniş bant dijital deneyler"},

    // ---- 4m (70.0-70.5 MHz) — sekmede yok, DX sutunu icin ------- [85]
    {M(70.000), M(70.090), 1000,  "BCN", "MGM, CW; koordineli beacon"},
    {M(70.090), M(70.100), 1000,  "BCN", "Geçici ve kişisel beacon (70.091 WSPR)"},
    {M(70.100), M(70.250), 2700,  "SSB", "SSB, CW, MGM (70.200 CW/SSB çağrı)"},
    {M(70.250), M(70.294), 12000, "FM",  "AM, FM (70.260 AM/FM çağrı)"},
    {M(70.294), M(70.500), 12000, "FM",  "FM kanalları 12.5 kHz (70.450 FM çağrı)"},

    // ---- 2m (144-146 MHz) --------------------------------------- [90]
    {M(144.000),  M(144.025),  2700,  "SAT", "Tüm modlar, yalnız uydu downlink"},
    {M(144.025),  M(144.100),  500,   "CW",  "CW (144.050 CW çağrı)"},
    {M(144.100),  M(144.150),  500,   "DIG", "MGM ve CW (144.110-144.160 EME)"},
    {M(144.150),  M(144.400),  2700,  "SSB", "SSB, CW, MGM (144.300 SSB çağrı)"},
    {M(144.400),  M(144.490),  500,   "BCN", "Yalnız beacon"},
    {M(144.491),  M(144.493),  500,   "DIG", "Deneysel MGM (kişisel zayıf sinyal)"},
    {M(144.500),  M(144.794),  20000, "ALL", "Tüm modlar (144.500 SSTV, 144.600 veri, 144.750 ATV)"},
    {M(144.794),  M(144.9625), 12000, "DIG", "MGM, dijital haberleşme (144.800 APRS)"},
    {M(144.975),  M(145.194),  12000, "RPT", "FM/DV röle girişi"},
    {M(145.194),  M(145.206),  12000, "SAT", "FM/DV uzay haberleşmesi"},
    {M(145.206),  M(145.5625), 12000, "FM",  "FM/DV (145.375 DV çağrı, 145.500 FM çağrı)"},
    {M(145.575),  M(145.7935), 12000, "RPT", "FM/DV röle çıkışı"},
    {M(145.794),  M(145.806),  12000, "SAT", "FM/DV uzay haberleşmesi"},
    {M(145.806),  M(146.000),  12000, "SAT", "Tüm modlar, yalnız uydu"},

    // ---- 70cm (430-440 MHz) ------------------------------------- [104]
    {M(430.000),  M(431.975),  20000, "ALL", "Tüm modlar (ulusal röle ve dijital kanallar)"},
    {M(432.000),  M(432.100),  500,   "CW",  "CW, MGM (432.050 CW çağrı)"},
    {M(432.100),  M(432.400),  2700,  "SSB", "CW, SSB, MGM (432.200 SSB çağrı, 432.370 MS)"},
    {M(432.400),  M(432.490),  500,   "BCN", "Yalnız beacon"},
    // Belge "432,191-432,193" yazıyor; bu 432.100-432.400 SSB segmentiyle çakışacağı için
    // yazım hatası sayıldı ve 2m'deki 144.491-144.493 ile tutarlı olarak 432.491 kullanıldı.
    {M(432.491),  M(432.493),  500,   "DIG", "Deneysel MGM"},
    {M(432.500),  M(432.975),  12000, "ALL", "Tüm modlar (432.500 APRS, 432.600+ röle giriş 2 MHz)"},
    {M(433.000),  M(433.375),  12000, "RPT", "FM/DV röle girişi (1.6 MHz kayma)"},
    {M(433.400),  M(433.575),  12000, "FM",  "FM/DV (433.400 SSTV, 433.450 DV, 433.500 FM çağrı)"},
    {M(433.600),  M(434.000),  0,     "ALL", "Tüm modlar (dijital haberleşme)"},
    {M(434.000),  M(434.594),  12000, "ATV", "Tüm modlar, ATV"},
    {M(434.594),  M(434.981),  12000, "RPT", "FM/DV röle çıkışı (434.600-434.9875)"},
    {M(435.000),  M(436.000),  0,     "SAT", "Uydu servisi"},
    {M(436.000),  M(438.000),  0,     "SAT", "Uydu servisi ve DATV/veri"},
    {M(438.000),  M(440.000),  0,     "ALL", "Tüm modlar (röle ve dijital kanallar)"},
};                                                                 // [118]

static const BpBand BANDS[] = {
    // name    btn     lo           hi           first cnt  sekmede
    {"630m",  "630",  K(472),      K(479),      0,    2,  false},
    {"160m",  "160",  K(1810),     K(2000),     2,    4,  true},
    {"80m",   "80",   K(3500),     K(3800),     6,    11, true},
    {"60m",   "60",   K(5351.5),   K(5366.5),   17,   3,  true},
    {"40m",   "40",   K(7000),     K(7200),     20,   9,  true},
    {"30m",   "30",   K(10100),    K(10150),    29,   2,  true},
    {"20m",   "20",   K(14000),    K(14350),    31,   9,  true},
    {"17m",   "17",   K(18068),    K(18168),    40,   6,  true},
    {"15m",   "15",   K(21000),    K(21450),    46,   7,  true},
    {"12m",   "12",   K(24890),    K(24990),    53,   6,  true},
    {"10m",   "10",   K(28000),    K(29700),    59,   19, true},
    {"6m",    "6",    M(50.0),     M(54.0),     78,   7,  true},
    {"4m",    "4",    M(70.0),     M(70.5),     85,   5,  false},
    {"2m",    "2m",   M(144.0),    M(146.0),    90,   14, true},
    {"70cm",  "70cm", M(430.0),    M(440.0),    104,  14, true},
};

// FT8: IARU planında yok; WSJT-X varsayılan "dial" frekansları (USB)
static const BpMark MARKS[] = {
    {K(1840),    "FT8", "WSJT-X"},
    {K(3573),    "FT8", "WSJT-X"},
    {K(5357),    "FT8", "WSJT-X"},
    {K(7074),    "FT8", "WSJT-X"},
    {K(10136),   "FT8", "WSJT-X"},
    {K(14074),   "FT8", "WSJT-X"},
    {K(18100),   "FT8", "WSJT-X"},
    {K(21074),   "FT8", "WSJT-X"},
    {K(24915),   "FT8", "WSJT-X"},
    {K(28074),   "FT8", "WSJT-X"},
    {M(50.313),  "FT8", "WSJT-X"},
    {M(144.174), "FT8", "WSJT-X"},
};

// Türkiye amatör tahsisleri — BTK Milli Frekans Planı (2023, "Uygulama" sütunu:
// "Amatör ... Aralığında"). Yalnız tablodaki bantlar; 2200m ve 23cm+ alınmadı.
// 160m ve 80m'de belge birincil (P) / ikincil (S) ayrımı yapar; diğerlerinde
// ayrım yazılmadığı için 'P' girildi. 4m (70 MHz) için tahsis YOK.
static const BpTrRange TR[] = {
    {K(472),      K(479),      'P'},
    {K(1810),     K(1840),     'P'},
    {K(1840),     K(1850),     'S'},
    {K(3500),     K(3610),     'P'},
    {K(3610),     K(3800),     'S'},
    {K(5351.5),   K(5366.5),   'P'},
    {K(7000),     K(7200),     'P'},
    {K(10100),    K(10150),    'P'},
    {K(14000),    K(14350),    'P'},
    {K(18068),    K(18168),    'P'},
    {K(21000),    K(21450),    'P'},
    {K(24890),    K(24990),    'P'},
    {K(28000),    K(29700),    'P'},
    {M(50.0),     M(52.0),     'P'},
    {M(144.0),    M(146.0),    'P'},
    {M(430.200),  M(430.700),  'P'},
    {M(431.550),  M(431.825),  'P'},
    {M(432.000),  M(432.975),  'P'},
    {M(433.400),  M(433.575),  'P'},
    {M(435.000),  M(437.975),  'P'},
    {M(439.150),  M(439.425),  'P'},
};

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

size_t           bpTrCount()            { return COUNT(TR); }
const BpTrRange *bpTrAt(size_t i)       { return i < COUNT(TR) ? &TR[i] : nullptr; }

bool bpTrAllowedKHz(double kHz) {
    if (!(kHz > 0) || kHz > 4.0e6) return false;
    uint32_t hz = (uint32_t)(kHz * 1000.0 + 0.5);
    for (size_t i = 0; i < COUNT(TR); i++)
        if (hz >= TR[i].loHz && hz <= TR[i].hiHz) return true;
    return false;
}

BpTrCover bpTrCoverage(uint32_t loHz, uint32_t hiHz) {
    if (hiHz < loHz) return BP_TR_NONE;
    if (loHz == hiHz) return bpTrAllowedKHz(loHz / 1000.0) ? BP_TR_FULL : BP_TR_NONE;
    // TR aralıkları sıralı ve bitişik olanlar birleşik sayılır: [lo,hi) içinde
    // kapsanan toplam uzunluğu hesapla.
    uint64_t covered = 0;
    for (size_t i = 0; i < COUNT(TR); i++) {
        uint32_t a = TR[i].loHz > loHz ? TR[i].loHz : loHz;
        uint32_t b = TR[i].hiHz < hiHz ? TR[i].hiHz : hiHz;
        if (b > a) covered += (b - a);
    }
    if (covered == 0) return BP_TR_NONE;
    return covered >= (uint64_t)(hiHz - loHz) ? BP_TR_FULL : BP_TR_PARTIAL;
}

char bpTrStatus(uint32_t loHz, uint32_t hiHz) {
    // Çakışan aralıklardan biri ikincil ise 'S' (temkinli), yalnız birincil ise 'P'
    uint32_t end = hiHz > loHz ? hiHz : loHz + 1;
    char st = 0;
    for (size_t i = 0; i < COUNT(TR); i++) {
        if (TR[i].hiHz > loHz && TR[i].loHz < end) {
            if (TR[i].status == 'S') return 'S';
            st = TR[i].status;
        }
    }
    return st;
}

const char *bpTrLabel(uint32_t loHz, uint32_t hiHz) {
    switch (bpTrCoverage(loHz, hiHz)) {
        case BP_TR_FULL:    return bpTrStatus(loHz, hiHz) == 'S' ? "Evet(S)" : "Evet";
        case BP_TR_PARTIAL: return "Kısmi";
        default:            return "YOK";
    }
}

size_t           bpBandCount()          { return COUNT(BANDS); }
const BpBand    *bpBandAt(size_t i)     { return i < COUNT(BANDS) ? &BANDS[i] : nullptr; }

const char *bpSsbSideband(const BpBand *bd) {
    if (!bd) return nullptr;
    if (strcmp(bd->name, "630m") == 0 || strcmp(bd->name, "30m") == 0) return nullptr;
    if (strcmp(bd->name, "60m") == 0) return "USB";
    return bd->loHz < 10000000u ? "LSB" : "USB";
}
size_t           bpSegmentCount()       { return COUNT(SEGS); }
const BpSegment *bpSegmentAt(size_t i)  { return i < COUNT(SEGS) ? &SEGS[i] : nullptr; }
size_t           bpMarkCount()          { return COUNT(MARKS); }
const BpMark    *bpMarkAt(size_t i)     { return i < COUNT(MARKS) ? &MARKS[i] : nullptr; }

const BpSegment *bpFind(double kHz, const BpBand **bandOut) {
    if (bandOut) *bandOut = nullptr;
    if (!(kHz > 0) || kHz > 4.0e6) return nullptr;      // uint32 Hz sınırı (~4.29 GHz)
    uint32_t hz = (uint32_t)(kHz * 1000.0 + 0.5);
    for (size_t b = 0; b < COUNT(BANDS); b++) {
        const BpBand &bd = BANDS[b];
        if (hz < bd.loHz || hz > bd.hiHz) continue;
        if (bandOut) *bandOut = &bd;
        for (uint16_t k = 0; k < bd.segCount; k++) {
            const BpSegment &s = SEGS[bd.firstSeg + k];
            bool last = (k + 1 == bd.segCount);
            if (s.loHz == s.hiHz) { if (hz == s.loHz) return &s; continue; }
            if (hz >= s.loHz && (hz < s.hiHz || (last && hz == s.hiHz))) return &s;
        }
        return nullptr;                                     // bant içi boşluk
    }
    return nullptr;
}

const char *bpTagOfKHz(double kHz) {
    const BpSegment *s = bpFind(kHz);
    return s ? s->tag : "";
}

void bpFmtMHz(uint32_t hz, char *buf, size_t n) {
    if (!buf || n == 0) return;
    char frac[8];
    snprintf(frac, sizeof(frac), "%06u", (unsigned)(hz % 1000000u));
    int keep = 6;
    while (keep > 3 && frac[keep - 1] == '0') keep--;      // en az 3 ondalık kalsın
    frac[keep] = '\0';
    snprintf(buf, n, "%u.%s", (unsigned)(hz / 1000000u), frac);
}

void bpFmtBw(uint32_t bw, char *buf, size_t n) {
    if (!buf || n == 0) return;
    if (bw == 0)            snprintf(buf, n, "-");
    else if (bw < 1000)     snprintf(buf, n, "%u", (unsigned)bw);
    else if (bw % 1000 == 0) snprintf(buf, n, "%uk", (unsigned)(bw / 1000));
    else                    snprintf(buf, n, "%u.%uk", (unsigned)(bw / 1000), (unsigned)((bw % 1000) / 100));
}

// UTF-8: tampon dolup snprintf bir çok baytlı karakteri ortadan kestiyse,
// yarım kalan karakteri at (ekranda bozuk glif görünmesin).
void bpUtf8Trim(char *buf) {
    if (!buf) return;
    size_t len = strlen(buf);
    if (len == 0) return;
    size_t i = len;
    while (i > 0 && ((unsigned char)buf[i - 1] & 0xC0) == 0x80) i--;   // devam baytları
    if (i == 0) { buf[0] = '\0'; return; }
    unsigned char lead = (unsigned char)buf[i - 1];
    size_t need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    if (len - (i - 1) < need) buf[i - 1] = '\0';
}

// ---- Kayan şerit ----
static size_t bandMarkCount(const BpBand &bd) {
    size_t c = 0;
    for (size_t m = 0; m < COUNT(MARKS); m++)
        if (MARKS[m].hz >= bd.loHz && MARKS[m].hz <= bd.hiHz) c++;
    return c;
}

size_t bpTickerCount() {
    size_t c = 0;
    for (size_t b = 0; b < COUNT(BANDS); b++)
        if (BANDS[b].tabVisible) c += BANDS[b].segCount + bandMarkCount(BANDS[b]);
    return c;
}

void bpTickerLine(size_t i, char *buf, size_t n) {
    if (!buf || n == 0) return;
    buf[0] = '\0';
    size_t total = bpTickerCount();
    if (total == 0) return;
    i %= total;                                            // döngü
    char a[16], b[16];
    for (size_t bi = 0; bi < COUNT(BANDS); bi++) {
        const BpBand &bd = BANDS[bi];
        if (!bd.tabVisible) continue;
        if (i < bd.segCount) {
            const BpSegment &s = SEGS[bd.firstSeg + i];
            BpTrCover cv = bpTrCoverage(s.loHz, s.hiHz);
            const char *tr = cv == BP_TR_NONE ? "[TR YOK] " : cv == BP_TR_PARTIAL ? "[TR kısmi] " : "";
            bpFmtMHz(s.loHz, a, sizeof(a));
            if (s.loHz == s.hiHz) {
                snprintf(buf, n, "%-5s %s  %s%s", bd.name, a, tr, s.usage);
            } else {
                bpFmtMHz(s.hiHz, b, sizeof(b));
                snprintf(buf, n, "%-5s %s-%s  %s%s", bd.name, a, b, tr, s.usage);
            }
            bpUtf8Trim(buf);
            return;
        }
        i -= bd.segCount;
        size_t mc = bandMarkCount(bd);
        if (i < mc) {
            size_t k = 0;
            for (size_t m = 0; m < COUNT(MARKS); m++) {
                if (MARKS[m].hz < bd.loHz || MARKS[m].hz > bd.hiHz) continue;
                if (k++ == i) {
                    bpFmtMHz(MARKS[m].hz, a, sizeof(a));
                    snprintf(buf, n, "%-5s %s %s  (%s, plan dışı)", bd.name, MARKS[m].text, a, MARKS[m].source);
                    bpUtf8Trim(buf);
                    return;
                }
            }
        }
        i -= mc;
    }
}
