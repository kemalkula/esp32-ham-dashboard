// =====================================================================
//  app_state.h — Görevler (task) arası paylaşılan veri
//
//  Kural: Ağ ve web görevleri LVGL fonksiyonu ÇAĞIRMAZ. Veriyi buradaki
//  yapılara g_dataMutex altında yazar; arayüz, LVGL döngüsü içindeki bir
//  lv_timer ile bu veriyi (sürüm sayaçlarına bakarak) okuyup ekrana basar.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "opinfo.h"
#include "wxparse.h"

// Kalıcı ayarlar (config.h varsayılanları + NVS'teki değerler)
struct Settings {
    char callsign[16];
    char locator[8];         // etkin lokatör (evde = homeLoc; sahada telefondan gelen)
    char homeLoc[8];         // ev lokatörü: kullanıcının yazdığı, yedeğe giren (madde 48)
    char clusterHost[64];
    uint16_t clusterPort;
    char clusterLogin[16];
    bool     autoNavOn;      // sekmeler arası otomatik gezinme (varsayılan kapalı)
    uint16_t autoNavSec;     // gezinme aralığı, 5..300 sn
    char     webPass[33];    // web paneli ayar şifresi (HTTP Basic, kullanıcı "admin")
    char     opName[OP_NAME_MAX + 1];    // açılış ekranı: ad soyad (UTF-8, boş olabilir)
    char     opEmail[OP_EMAIL_MAX + 1];  // açılış ekranı: e-posta (boş olabilir)
    uint8_t  brightPct;      // yazılım parlaklığı DIM_MIN_PCT..100 (lib/dispset; PWM değil, örtü)
    uint8_t  clockView;      // SAAT görünümü: 0 iki saat, 1 yalnız UTC, 2 yalnız yerel
    // Ekran koruyucu (lib/dispset ss*): arka ışığı CH422G EXIO2 ile kapatır
    uint8_t  ssMin;          // dokunulmazsa kapat: 0 = kapalı, 1..60 dk (varsayılan 0)
    bool     ntOn;           // gece aralığında kapat (varsayılan kapalı)
    uint16_t ntStart, ntEnd; // gece aralığı, yerel (Local) gün dakikası 0..1439
    bool     batOn;          // pil ölçümü (IO6, dış bölücü gerekir); varsayılan KAPALI
    // ---- 2026-12-06: gray line haritası, uydu geçişleri, APRS-IS, bildirim ----
    // NVS anahtarları (en çok 15 karakter) app_state.cpp'de; sınırlar lib'lerde.
    uint8_t  gmMin;          // harita güncelleme 1..30 dk (lib/graymap, varsayılan 5)
    uint8_t  satGrp;         // uydu grup maskesi (lib/satpass SatGroup), varsayılan 0x0F
    uint32_t satOn;          // uydu başına açık (SAT_CATALOG sırası)
    uint32_t satRem;         // uydu başına hatırlatma (varsayılan ISS)
    uint8_t  satEl;          // en düşük tepe açısı 0..60° (varsayılan 20)
    uint8_t  satRmin;        // hatırlatma geçişten N dk önce, 1..60 (varsayılan 5)
    bool     aprsOn;         // APRS-IS dinleme (varsayılan KAPALI; açılınca 1 TCP bağlantısı)
    uint16_t aprsRad;        // sunucu filtresi yarıçapı 5..500 km (50)
    uint16_t aprsAl;         // yaklaşma alarmı yarıçapı 0 (kapalı)..100 km (10)
    uint16_t aprsCd;         // aynı istasyon tekrar alarm bekleme 1..240 dk (30)
    uint8_t  aprsAge;        // listeden düşme 10..180 dk (60)
    bool     aprsMov;        // alarm yalnız hareket edenler (kapalı)
    bool     aprsXs;         // kendi çağrımızı hariç tut (açık)
    char     aprsWl[64];     // izlenen çağrılar (virgülle; boş = hepsi)
    bool     nfQOn;          // gece bildirim sessiz (açık)
    uint16_t nfQS, nfQE;     // sessiz aralık, yerel gün dakikası (23:00-07:00)
    bool     nfBlink;        // bildirimde çerçeve yanıp sönsün (açık)
    // ---- 2026-12-06: CAT (Kenwood TS-480, lib/cat480 + src/cat.cpp) ----
    bool     catOn;          // CAT bağlantısı (varsayılan KAPALI; kapalıyken UART açılmaz)
    uint32_t catBaud;        // seri hız (CAT_BAUDS; varsayılan 9600)
    bool     catWarn;        // QSY onayında bant dışı / TR dışı uyarı satırı (varsayılan AÇIK)
    // ---- 2026-12-26: yarışma takvimi (madde 44, lib/contest + src/contest_cal.cpp) ----
    uint8_t  ctDays;         // gösterilen süre: 7, 14, 31, 62, 92 gün (varsayılan 31)
    uint8_t  ctView;         // açılış görünümü: 0 Ajanda (varsayılan), 1 Liste
    uint16_t ctRem;          // yıldızlı yarışma hatırlatması: 0 kapalı, 60, 1440 dk önce (60)
};

// SolarData, Spot ve SOLAR_BAND_COUNT donanımdan bağımsız modülde
// (lib/pano_parse) tanımlı; native birim testleri de aynı tanımı kullanır.
#include "pano_parse.h"

enum ClusterState : uint8_t {
    CL_IDLE = 0,
    CL_CONNECTING,
    CL_LOGGING_IN,
    CL_ONLINE,                // spot ya da cluster istemi/karşılaması görüldü
    CL_ERROR,
    CL_LOGIN_UNCONFIRMED,     // giriş gönderildi ama 15 sn'de doğrulanmadı ("LOGIN?")
};

enum WifiState : uint8_t {
    WS_CONNECTING = 0,
    WS_CONNECTED,
    WS_PORTAL,                // kurulum portalı açık (AP modu)
    WS_FAILED,
};

// ---- Paylaşılan global'ler (app_state.cpp'de tanımlı) ----
extern SemaphoreHandle_t g_dataMutex;   // g_solar, g_settings, spot halkası için
extern SemaphoreHandle_t g_lvglMutex;   // LVGL çağrıları için (özyinelemeli)

extern Settings  g_settings;
extern SolarData g_solar;
extern volatile uint32_t g_uiBusyMs;        // ekrana son dokunma/kaydırma anı (millis); ağır hesap bekler
extern volatile uint32_t g_solarVersion;    // her başarılı/başarısız çekimde artar
extern volatile uint32_t g_settingsVersion; // ayar değişince artar (UI kendini tazeler)

// Hava durumu (Open-Meteo, lib/wxparse). net.cpp yazar, UI/web okur (g_dataMutex)
struct WxState {
    WxData d;              // son BAŞARILI veri (hata olursa korunur)
    bool   haveData;
    time_t fetchedAt;      // son başarılı çekim (epoch)
    time_t lastTry;        // son deneme (epoch)
    char   lastError[48];  // boş = son deneme başarılı
};
extern WxState g_wx;
extern volatile uint32_t g_wxVersion;       // her çekim denemesinde artar

extern volatile WifiState    g_wifiState;
extern volatile ClusterState g_clusterState;
extern volatile bool         g_timeSynced;
extern volatile bool         g_portalRequested;   // Ayarlar sekmesinden / web'den istenir
extern volatile bool         g_clusterReconnectRequested;
extern volatile bool         g_wifiRetryNow;      // yeni ağ eklendi: bağlı değilse hemen dene
// Web paneli <-> portal (ikisi de port 80): portal açılmadan önce web durdurulur
extern volatile bool         g_webStopRequest;
extern volatile bool         g_webStopped;
// Ekran koruyucu: web "ekranı şimdi aç" isteği (UI görevi uygular; I2C'ye
// yalnız LVGL görevi dokunur) ve arka ışık durumu (UI yazar, web okur)
extern volatile bool         g_screenWakeRequest;
extern volatile bool         g_screenOff;

// IP metni: yalnız bu iki fonksiyonla, g_dataMutex altında erişilir
void setIpStr(const char *ip);
void getIpStr(char *out, size_t n);

void appStateInit();
void settingsLoad();     // NVS -> g_settings (yoksa config.h varsayılanları)
void settingsSave();     // g_settings -> NVS
Settings settingsGet();  // kilitli kopya
// Kilitli güncelleme + NVS + sürüm artışı. cluster bilgisi değiştiyse
// cluster yeniden bağlanır. save=false: yalnız RAM + sürüm (NVS'e sonra
// settingsSave() ile yazılır; web /api/clockview gecikmeli kaydı için).
void settingsApply(const Settings &s, bool save = true);
// Yalnız SAAT görünümünü kilit altında değiştirir (diğer alanlara dokunmaz).
// save=true: NVS'e yazar (yalnız dahili yığınlı görevden: LVGL ya da web).
// v önceden clkViewSanitize'dan geçmiş olmalı.
void settingsSetClockView(uint8_t v, bool save);
void settingsSetActiveLoc(const char *loc);   // madde 48: telefondan gelen konum; "" = eve dön

// APRS-IS passcode (madde 32): Settings'te DEĞİL (yedeğe, JSON'a, ayar
// kopyalarına girmez). Yalnız NVS "aprsPc" + RAM'de tek değer. Kod passcode
// HESAPLAMAZ; kullanıcı AYARLAR'dan / web'den girer. -1 = yok (yalnız dinleme).
int  aprsPassGet();
// v: 0..32767 ya da -1 (sil). NVS'e yazar: yalnız dahili yığınlı görevden
// (LVGL ya da web). APRS görevi değişikliği 1 sn içinde görüp yeniden bağlanır.
void aprsPassSet(int v);

// APRS haritası görünümü (madde 34): yalnız LVGL görevinden okunur/yazılır.
// blob = {R(km), z, ox, oy}; doğrulama lib/aprsmap amZoomLoad.
bool amViewLoadNvs(float out[4]);
void amViewSaveNvs(const float v[4]);
bool amWideLoadNvs();                          // madde 47: harita tam genişlik mi
void amWideSaveNvs(bool wide);

// ---- DX spot halkası (en yeni üstte), PSRAM'de, g_dataMutex altında ----
#define SPOT_RING 60
extern volatile uint32_t g_spotVersion;     // yeni spot gelince artar
void spotRingPush(const Spot &s);            // cluster görevi
// En yeniden eskiye en çok max spot kopyalar; dönen: adet
int  spotRingCopy(Spot *out, int max);

// ---- Ortak bildirimler (lib/notify), PSRAM'de, g_dataMutex altında ----
// Her görevden çağrılabilir (yalnız RAM; NVS/flash yazmaz). Gece sessiz
// aralığındaysa kayıt "sessiz" işaretlenir: şerit ve ekran uyandırma olmaz.
#include "notify.h"
extern volatile uint32_t g_notifyVersion;
void notifyPost(uint8_t kind, const char *text);
int  notifyCopy(NfItem *out, int max);                    // en yeni üstte
bool notifyNextLoud(uint32_t afterId, NfItem *out);

// LVGL kilidi: LVGL'e ana döngü dışından dokunacak her kod bunu kullanmalı
inline void lvglLock()   { xSemaphoreTakeRecursive(g_lvglMutex, portMAX_DELAY); }
inline void lvglUnlock() { xSemaphoreGiveRecursive(g_lvglMutex); }
