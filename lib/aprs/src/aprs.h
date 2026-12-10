// =====================================================================
//  aprs.h — APRS-IS satırı çözümleyici + yakındaki istasyonlar tablosu +
//           yaklaşma alarmı kararı (README "Sonraki adımlar" 19). Saf C++.
//
//  Kaynak: APRS Protocol Reference 1.0.1 (TAPR/APRS101, 2000) bölüm 8
//  (sıkıştırılmamış konum), 9 (sıkıştırılmış), 10 (Mic-E), 11 (nesne/öğe),
//  17 (üçüncü taraf '}'), 20 (sembol tabloları).
//  Desteklenen konum biçimleri: '!' '=' '/' '@' (sıkıştırılmamış ve
//  sıkıştırılmış), ';' nesne, ')' öğe, '`' ve '\'' Mic-E, '}' içindeki paket.
//  Hız km/s'ye çevrilir (1 knot = 1.852 km/s). Mesaj, durum, telemetri, ham
//  NMEA gibi konum içermeyen paketler false döner.
//
//  Yalnız dinleme: bu kod RF'e ya da APRS-IS'e paket GÖNDERMEZ.
//  Test: test/test_aprs
// =====================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <time.h>

#define APRS_CALL_MAX 10        // "TA1ABC-15" + NUL
#define APRS_CMT_MAX  44

enum AprsFmt : uint8_t { APRS_UNCOMP = 0, APRS_COMP = 1, APRS_MICE = 2 };

struct AprsPacket {
    char    src[APRS_CALL_MAX];    // gönderen (SSID dahil)
    char    name[APRS_CALL_MAX];   // nesne/öğe adı; değilse src
    bool    isObject;
    double  lat, lon;
    char    symTable, symCode;
    int16_t course;                // ° (1..360), -1 bilinmiyor
    int16_t speedKmh;              // -1 bilinmiyor
    uint8_t fmt;                   // AprsFmt
    char    comment[APRS_CMT_MAX]; // yalnız yazdırılabilir ASCII
};

// TNC2 biçimli satır ("SRC>DEST,PATH:bilgi"). Konum çözüldüyse true.
bool aprsParseLine(const char *line, AprsPacket &p);

// Sembol -> kısa Türkçe ad ("Araç", "Motosiklet", "Ev", "Röle"...)
const char *aprsSymbolName(char table, char code);

// "TA1KE-9" ile "TA1KE" aynı temel çağrı mı (SSID yok sayılır, büyük/küçük duyarsız)
bool aprsSameBase(const char *a, const char *b);
// İzleme listesi: virgül/boşlukla ayrılmış çağrılar. "TA1KE" SSID'li hepsini,
// "TA1KE-9" yalnız onu tutar. Boş liste -> false.
bool aprsWatchContains(const char *list, const char *call);
// Liste geçerli mi: en çok 63 bayt, yalnız A-Z 0-9 - / , boşluk
bool aprsWatchListValid(const char *list);

// ---- Yakındaki istasyonlar ----
#define APRS_MAX_ST 64
struct AprsStation {
    char    call[APRS_CALL_MAX];
    double  lat, lon;
    float   km, brg;
    int16_t speedKmh, course;
    char    symTable, symCode;
    uint8_t fmt;
    bool    moving;          // son pakette hız > 0 ya da konum 100 m'den fazla değişti
    bool    inside;          // son kontrolde alarm yarıçapı içindeydi
    int64_t firstHeard, lastHeard, lastAlarm;
    char    comment[APRS_CMT_MAX];
};
struct AprsTable {
    AprsStation st[APRS_MAX_ST];
    int         n;
};
void aprsTableInit(AprsTable &t);
// Ekle/güncelle; dolarsa en eski duyulan çıkar. Dönen: indeks.
int  aprsUpsert(AprsTable &t, const AprsPacket &p, double myLat, double myLon, int64_t now);
// maxAgeSec'ten eski istasyonları sil; dönen: silinen sayısı
int  aprsExpire(AprsTable &t, int64_t now, uint32_t maxAgeSec);
// Sıralı indeks listesi (mesafe ya da son duyulma); dönen n
int  aprsSorted(const AprsTable &t, uint8_t *idx, int max, bool byDist);

// ---- Yaklaşma alarmı ----
struct AprsAlarmCfg {
    uint16_t    radiusKm;     // 0 = alarm kapalı
    uint32_t    cooldownSec;  // aynı istasyon için tekrar bekleme
    bool        onlyMoving;
    bool        excludeSelf;
    const char *myCall;       // kendi çağrımız (SSID'li hâlleri hariç tutulur)
    const char *watch;        // boş değilse yalnız bu çağrılar
};
// Upsert'ten hemen sonra çağrılır. Kural: istasyon yarıçapa GİRİNCE (önceki
// kontrolde dışarıdaydı) ya da ilk kez yarıçap içinde ve HAREKET ederken
// duyulunca; cooldown dolmuşsa true (lastAlarm güncellenir). İlk kez içeride
// duyulan sabit istasyonlar (ev, röle) alarm vermez.
bool aprsAlarmCheck(AprsStation &s, bool firstSeen, const AprsAlarmCfg &c, int64_t now);

// Ayar sınırları
#define APRS_RAD_MIN   5
#define APRS_RAD_MAX   500
#define APRS_RAD_DEF   50
#define APRS_AL_MAX    100
#define APRS_AL_DEF    10
#define APRS_CD_MIN    1
#define APRS_CD_MAX    240
#define APRS_CD_DEF    30
#define APRS_AGE_MIN   10
#define APRS_AGE_MAX   180
#define APRS_AGE_DEF   60
uint16_t aprsClampRad(int v);
uint16_t aprsClampAl(int v);
uint16_t aprsClampCd(int v);
uint8_t  aprsClampAge(int v);
// APRS-IS giriş satırı (yalnız dinleme, pass -1): out en az 128 bayt
void aprsLoginLine(char *out, size_t n, const char *call, double lat, double lon, int radiusKm);
// Madde 32: pass 0..32767 (kullanıcının girdiği passcode; geçersiz -> -1),
// msgFilter: " g/TEMEL*" eklenir (çağrımıza gelen mesajlar)
void aprsLoginLineEx(char *out, size_t n, const char *call, int pass, double lat, double lon, int radiusKm,
                     bool msgFilter);
