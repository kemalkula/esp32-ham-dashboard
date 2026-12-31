// =====================================================================
//  wifilist.h — Kayıtlı Wi-Fi ağ listesi ve bağlanma sırası (saf mantık)
//
//  NVS'e yazma/okuma src/wifi_store.cpp'dedir; burada yalnız liste işlemleri
//  ve "hangi ağa hangi sırayla bağlanılır" kararı var (test/test_wifilist).
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

#define WL_MAX       10     // 2026-12-07: 5 -> 10 (eski 5'lik NVS kaydı wlFromV1 ile taşınır)
#define WL_MAX_STR   "10"   // ekran metni için; WL_MAX ile aynı tutulmalı (testte denetlenir)
#define WL_SSID_MAX  32
#define WL_PASS_MAX  64

struct WlEntry {
    char     ssid[WL_SSID_MAX + 1];
    char     pass[WL_PASS_MAX + 1];
    uint32_t seq;          // eklenme/güncellenme sırası (büyük = yeni)
};

struct WlList {
    uint8_t  count;
    uint32_t nextSeq;
    WlEntry  e[WL_MAX];
};

// Eski (2026-12-07 öncesi) NVS biçimi: aynı alanlar, 5 kayıt. NVS'te ikili blob
// olarak "list" anahtarında durur; yeni biçim ayrı anahtarda (wifi_store.cpp).
#define WL_MAX_V1 5
struct WlListV1 {
    uint8_t  count;
    uint32_t nextSeq;
    WlEntry  e[WL_MAX_V1];
};
// Eski blob -> yeni liste. Boyut sizeof(WlListV1) değilse false (out boş).
// Bozuk alanlar wlSanitize ile düzeltilir; sıra (seq) korunur.
bool wlFromV1(const void *blob, size_t n, WlList &out);

void wlInit(WlList &l);
// SSID 1-32 bayt; şifre boş (açık ağ) ya da 8-63 karakter / 64 hex
bool wlValid(const char *ssid, const char *pass);
int  wlFind(const WlList &l, const char *ssid);          // yoksa -1
// Aynı SSID varsa şifresini günceller ve en yeni yapar; yoksa ekler; liste
// doluysa EN ESKİ (seq en küçük) kayıt çıkarılır. Dönen: indeks, geçersizse -1.
int  wlAddOrUpdate(WlList &l, const char *ssid, const char *pass);
// Bu SSID eklenirse başka bir kayıt silinir mi (liste dolu ve SSID listede yok)
bool wlWouldEvict(const WlList &l, const char *ssid);
bool wlRemove(WlList &l, int idx);
// Tutarlılık: count sınırı, NUL sonlandırma, nextSeq > tüm seq (NVS'ten
// bozuk veri gelirse). Düzeltme yaptıysa true.
bool wlSanitize(WlList &l);

struct WlScan {             // tarama sonucu (aynı SSID birden çok BSSID olabilir)
    const char *ssid;
    int         rssi;
};

#define WL_RSSI_NONE (-127)
struct WlCand {
    char ssid[WL_SSID_MAX + 1];
    char pass[WL_PASS_MAX + 1];
    int  rssi;              // taramada görülmediyse WL_RSSI_NONE
    bool fromConfig;        // config.h'deki ağ
};

// Bağlanma sırası:
//  1. Taramada görülen adaylar, RSSI'si yüksek olan önce
//  2. Görülmeyenler (gizli SSID olabilir / tarama başarısız): kayıtlılar
//     yeniden eskiye, config.h ağı en sonda
// cfgSsid boş/NULL ise yok sayılır; kayıtlı listede aynı SSID varsa kayıtlı
// (kullanıcının girdiği) şifre kullanılır. Dönen: aday sayısı (<= maxOut).
size_t wlPlan(const WlList &l, const char *cfgSsid, const char *cfgPass,
              const WlScan *scan, size_t nScan, WlCand *out, size_t maxOut);

// Web paneli "Ağları tara" listesi: ham tarama sonucunu (aynı SSID birden
// çok BSSID olabilir) tekilleştirir. Boş SSID (gizli ağ) ve 32 bayttan uzun
// SSID atlanır; aynı SSID'de en güçlü RSSI kalır, herhangi bir BSSID'si
// açıksa (şifresiz) "open" true olur; RSSI'ye göre azalan (eşitse SSID'ye
// göre) sıralanır. Dönen: çıktı sayısı (<= maxOut).
struct WlScanRaw {
    const char *ssid;
    int         rssi;
    bool        open;
};
struct WlScanItem {
    char   ssid[WL_SSID_MAX + 1];
    int8_t rssi;
    bool   open;
};
size_t wlScanMerge(const WlScanRaw *raw, size_t nRaw, WlScanItem *out, size_t maxOut);

// SSID'nin YALNIZ ekranda gösterilecek hâli: ekran fontunda olmayan karakter ve
// bozuk UTF-8 baytı '?' olur (font kümesi: tools/gen_fonts.ps1 $latin). Kayıt ve
// bağlanma her zaman özgün SSID ile yapılır. Çıktı girdiden uzun olmaz.
void wlDisplayName(const char *ssid, char *out, size_t n);
// Sinyal düzeyi: 3 güçlü (>= -60 dBm), 2 orta (>= -75), 1 zayıf
int  wlSignalLevel(int rssi);
