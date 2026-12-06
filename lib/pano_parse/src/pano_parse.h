// =====================================================================
//  pano_parse.h — Donanımdan bağımsız ayrıştırma mantığı
//
//  Arduino/FreeRTOS/LVGL'e bağımlı DEĞİLDİR; bu sayede bilgisayarda
//  `pio test -e native` ile birim testi yapılabilir (test/test_parse).
//  net.cpp (solar XML, DX spot satırı) ve ui.cpp (bant filtresi) kullanır.
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <time.h>

// hamqsl.com solar verisi
// HF bant grupları hamqsl XML'indeki sırayla: 80m-40m, 30m-20m, 17m-15m, 12m-10m
#define SOLAR_BAND_COUNT 4
struct SolarData {
    bool    valid;
    int     sfi;              // Solar Flux Index
    int     ssn;              // Güneş lekesi sayısı
    int     aIndex;
    int     kIndex;
    // Değer XML'de gerçekten sayı mıydı? hamqsl bazen "No Report" vb. yazar;
    // o zaman sayı 0 kalır ama *Valid=false olur (gerçek 0'dan ayırt etmek için).
    bool    sfiValid;
    bool    ssnValid;
    bool    aValid;
    bool    kValid;
    char    xray[8];          // ör. "B6.3"
    char    updated[40];      // hamqsl'in kendi zaman damgası
    char    bandDay[SOLAR_BAND_COUNT][8];    // "Good" / "Fair" / "Poor"
    char    bandNight[SOLAR_BAND_COUNT][8];
    char    lastError[48];    // boşsa son çekim başarılı
    time_t  fetchedAt;        // son başarılı çekim (UTC epoch)
};

// DX cluster spotu
struct Spot {
    float   freqKHz;
    char    dx[16];
    char    spotter[16];
    char    timeZ[6];         // "1234" (UTC)
    char    comment[36];
};

// "DX de SP5XYZ:     14025.0  DL1ABC       CW 599 TNX            1234Z KO02"
// Spot satırı değilse (veya frekans/DX çağrısı yoksa) false döner.
bool parseSpotLine(const char *line, Spot &out);

// Frekans (kHz) -> bant adı: "630", "160" ... "6", "4", "2", "70cm";
// tanınmayan frekansta "?". HF sınırları dünya genelindeki spotları da
// kapsayacak kadar geniş (ör. 80m 3500-4000, 40m 7000-7300); 630m, 4m, 2m,
// 70cm sınırları IARU Region 1 planından (Türkiye'deki izinli sınırlar
// farklı olabilir, bkz. README).
const char *bandOfKHz(float kHz);

// ---------------------------------------------------------------------
//  Telnet satır okuyucu (DX cluster)
//  - IAC IAC  -> veri baytı 0xFF (yazdırılamaz olduğu için satıra girmez)
//  - IAC WILL/WONT/DO/DONT <opt> -> atlanır (3 bayt)
//  - IAC SB ... IAC SE -> alt anlaşma tamamen atlanır
//  - IAC <diğer komut> (NOP, GA ...) -> 2 bayt atlanır
//  - '\r' ve yazdırılamaz baytlar yok sayılır, '\n' satırı bitirir
//  - 255 karakteri aşan satır KESİLİR: fazlası '\n' gelene kadar atılır,
//    sonraki satır bozulmaz.
// ---------------------------------------------------------------------
#define TELNET_LINE_MAX 256
struct TelnetReader {
    uint8_t state;        // iç durum (TS_*)
    bool    overflow;     // bu satır kesildi mi
    bool    lineDone;     // önceki çağrı bir satır teslim etti; sonraki baytta sıfırlanır
    size_t  len;
    char    line[TELNET_LINE_MAX];   // her zaman '\0' ile biter
};
enum { TELNET_NONE = 0, TELNET_CHAR = 1, TELNET_LINE = 2 };
void telnetReset(TelnetReader &r);
// Bir bayt işler. TELNET_LINE: r.line tam bir satır (r.overflow kesildi mi);
// TELNET_CHAR: satıra yazdırılabilir bir karakter eklendi (r.line yarım satır);
// TELNET_NONE: hiçbir şey olmadı (komut baytı, '\r', taşma vb.).
int telnetFeed(TelnetReader &r, uint8_t ch);

// Yarım satır bir giriş istemi gibi bitiyor mu ("login:", "call:", "callsign:",
// sonda tek boşluk olabilir; büyük/küçük harf duyarsız)
bool looksLikeLoginPrompt(const char *partial);

// Giriş gönderildikten sonra gelen satır, oturumun açıldığını gösteriyor mu?
// - Çağrı işaretini içeren ve '>' ile biten istem ("TA1KE de GB7DJK 4-Dec-2026 1234Z dxspider >")
// - Çağrı işaretini içeren karşılama ("Hello TA1KE", "Welcome TA1KE")
// "invalid", "sorry", "denied", "not allowed" gibi ret ifadeleri varsa false.
bool clusterLineConfirmsLogin(const char *line, const char *call);

// Yanıt gövdesi hamqsl solar XML'i gibi görünüyor mu (<solardata> var mı)
bool solarXmlLooksValid(const char *body);

// solarxml.php gövdesinden sfi/ssn/aIndex/kIndex/xray/updated ve bant
// koşullarını doldurur. valid, lastError, fetchedAt alanlarına DOKUNMAZ.
// Bulunamayan sayı 0, metin "", bant koşulu "?" olur.
void parseSolarXml(const char *xml, SolarData &out);
