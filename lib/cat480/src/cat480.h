// =====================================================================
//  cat480.h — Kenwood TS-480 CAT protokolü (saf C++, donanımdan bağımsız)
//
//  README "Sonraki adımlar" 1. Seri hat, görev ve ekran src/cat.cpp'dedir;
//  bu modül yalnız komut üretir, izin listesini uygular ve yanıtları çözer.
//  Test: test/test_cat480 (Unity, native).
//
//  GÜVENLİK KURALI (değişmez): telsize giden HER komut catCmdAllowed()
//  izin listesinden geçer. Listede YALNIZ şunlar vardır:
//    okuma : "FA;"  "MD;"  "IF;"  "ID;"
//    ayar  : "FA" + 11 hane Hz + ";"      (VFO A frekansı)
//            "MD" + mod kodu + ";"        (1..7, 9; 8 ve 0 yok)
//  Yayına geçirme (TX, TX0/1/2), güç (PC), anten (AN), menü (EX), açma/
//  kapama (PS), otomatik bilgi (AI) ve diğer HER ŞEY reddedilir. Birden çok
//  komutun birleştirilmesi (ör. "FA;TX;") da reddedilir.
//
//  Protokol kaynağı (README "CAT kontrolü" bölümünde ayrıntı):
//    Hamlib rigs/kenwood/kenwood.c ve ts480.c (GitHub, 2026-12-06 okundu):
//    komutlar ';' ile biter; IF yanıtı ';' hariç 37 karakter; frekans
//    [2..12], TX/RX [28], mod [29], VFO [30], split [32]; mod tablosu
//    1 LSB, 2 USB, 3 CW, 4 FM, 5 AM, 6 FSK, 7 CW-R, 9 FSK-R; ID 020 = TS-480;
//    hata yanıtı "?;".
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

#define CAT_FRAME_MAX   48      // ';' hariç en uzun kabul edilen yanıt (IF: 37)
#define CAT_CMD_MAX     16      // en uzun giden komut "FA00014074000;" = 14 + NUL
#define CAT_TS480_ID    20      // "ID020;"

// TS-480'in ayarlayabildiği aralık (alıcı 30 kHz..60 MHz?, README'de "?").
// Bu bir YASAL sınır değil, cihaz sınırıdır: dışındaki değeri telsiz "?;"
// ile reddeder; arayüz bu durumda onay penceresi yerine bilgi gösterir.
#define CAT_RIG_MIN_HZ  30000UL
#define CAT_RIG_MAX_HZ  60000000UL

// ---- İzin listesi (TEK kapı) ----
// s: NUL ile biten tam komut (';' dahil). Listede değilse false.
bool catCmdAllowed(const char *s);

// ---- Komut üreticiler: çıktı her zaman catCmdAllowed()'dan geçer ----
enum CatRead : uint8_t { CAT_RD_FA = 0, CAT_RD_MD, CAT_RD_IF, CAT_RD_ID, CAT_RD_COUNT };
// Dönen: yazılan uzunluk (NUL hariç); hata/izin yoksa 0 ve out[0] = 0.
size_t catBuildRead(CatRead r, char *out, size_t n);
size_t catBuildSetFreq(uint32_t hz, char *out, size_t n);   // 1..99999999999 biçim; aralık cihaz kontrolünde
size_t catBuildSetMode(uint8_t mode, char *out, size_t n);

// ---- Mod kodları ----
bool        catModeValid(uint8_t mode);       // 1..7, 9
const char *catModeName(uint8_t mode);        // "LSB" ... ; geçersizse "?"

// ---- Akış çözücü: bayt bayt besle, ';' gelince çerçeve ----
struct CatRx {
    char    buf[CAT_FRAME_MAX + 1];
    uint8_t len;
    bool    bad;      // taşma ya da yazdırılamaz bayt: bir sonraki ';'e kadar at
};
enum CatRxResult : uint8_t { CAT_RX_NONE = 0, CAT_RX_FRAME, CAT_RX_BAD };
void        catRxInit(CatRx &rx);
// CAT_RX_FRAME: out'a ';' hariç çerçeve (NUL ile) yazıldı. CR/LF yok sayılır.
// CAT_RX_BAD  : bozuk/taşan çerçeve atıldı (out boş).
CatRxResult catRxFeed(CatRx &rx, char c, char *out, size_t n);

// ---- Yanıt çözücüler (çerçeve ';' HARİÇ) ----
struct CatStatus {
    uint32_t hz;      // VFO frekansı (Hz)
    uint8_t  mode;    // mod kodu
    bool     tx;      // true: telsiz yayında (yalnız gösterilir)
    uint8_t  vfo;     // 0 VFO A, 1 VFO B, 2 bellek
    bool     split;
};
bool catParseIF(const char *f, CatStatus &st);
bool catParseFA(const char *f, uint32_t &hz);
bool catParseMD(const char *f, uint8_t &mode);
bool catParseID(const char *f, uint16_t &id);
bool catIsError(const char *f);               // "?", "E", "O" (Kenwood hata yanıtları)

// ---- QSY kontrolü (bant planı uyarısı; ENGEL DEĞİL) ----
// Kullanıcı kararı (2026-12-06): FA/MD hiçbir frekans için engellenmez;
// yalnız onay penceresinde uyarı satırı gösterilir.
enum CatQsyWarn : uint8_t {
    CAT_QSY_OK = 0,       // IARU R1 bandı içinde ve Türkiye tahsisinde
    CAT_QSY_NOT_TR,       // IARU R1 amatör bandı içinde, Türkiye tahsisi dışında
    CAT_QSY_OUT_OF_BAND,  // amatör bant planı dışında
};
CatQsyWarn  catQsyCheck(uint32_t hz);
const char *catQsyWarnText(CatQsyWarn w);     // OK -> ""
bool        catRigCanTune(uint32_t hz);       // CAT_RIG_MIN_HZ..CAT_RIG_MAX_HZ

// Spot için önerilen mod. kind: 0 bilinmiyor, 1 CW, 2 SSB, 3 dijital, 4 FT8
// (lib/dxfilter DxMode ile aynı sıra). Dijital/FT8 -> USB; SSB/bilinmiyor ->
// bant yan bandı (10 MHz altı LSB, üstü USB; 60 m USB); FM segmenti -> FM.
uint8_t catModeForSpot(uint32_t hz, uint8_t kind);

// Hz -> "14.074.000" (MHz.kHz.Hz); 0 -> "-"
void catFmtFreq(uint32_t hz, char *out, size_t n);

// Seri hız: izin verilen değerler (TS-480 menüsü 4800..57600?, Hamlib 115200'e kadar)
#define CAT_BAUD_DEFAULT 9600
bool     catBaudValid(uint32_t b);
uint32_t catBaudClamp(uint32_t b);            // geçersizse CAT_BAUD_DEFAULT
extern const uint32_t CAT_BAUDS[6];
