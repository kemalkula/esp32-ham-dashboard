// =====================================================================
//  dispset.h — Ekran tercihleri: yazılım parlaklığı ve SAAT görünümü
//  (saf C++, test/test_uiset)
//
//  Parlaklık: bu kartta (ESP32-S3-Touch-LCD-4.3, B olmayan) arka ışık
//  CH422G EXIO2 (DISP) ile yalnız AÇ/KAPA sürülür; PWM yok. Ayar, ekranın
//  üstüne konan yarı saydam siyah bir örtüyle YAZILIMLA karartır: arka ışık
//  kısılmaz, güç tasarrufu sağlamaz. En düşük değer (DIM_MIN_PCT) okunabilir
//  kalacak şekilde sınırlıdır.
//
//  SAAT görünümü: 0 = iki saat (UTC + yerel), 1 = yalnız UTC, 2 = yalnız yerel.
// =====================================================================
#pragma once
#include <stdint.h>

#define DIM_MIN_PCT      30     // en karanlık: örtü %70 siyah
#define DIM_MAX_PCT     100     // örtü yok
#define DIM_DEFAULT_PCT 100

uint8_t dimClampPct(int pct);
// Örtünün saydamsızlığı (0 = görünmez .. 255 = tam siyah); 100 % -> 0
uint8_t dimOverlayOpa(int pct);

enum ClockView : uint8_t { CLK_BOTH = 0, CLK_UTC = 1, CLK_LOCAL = 2 };

// NVS'ten gelen değeri doğrula (bilinmeyen -> CLK_BOTH)
uint8_t clkViewSanitize(int v);
// Dokunma: iki saatli görünümde dokunulan blok (CLK_UTC / CLK_LOCAL) tek
// görünüme geçer; tek görünümde herhangi bir dokunma iki saate döner.
uint8_t clkViewOnTap(uint8_t cur, uint8_t tappedBlock);

// Gecikmeli NVS kaydı (web /api/clockview, şifresiz): art arda tıklamalarda her
// seferinde flash'a yazılmasın. Değer RAM'de hemen değişir; NVS'e yalnız son
// değişiklikten delayMs sonra ve değer kayıtlıdan farklıysa yazılır.
struct DeferSave {
    bool     pending;
    uint8_t  cur, saved;
    uint32_t lastMs;
};
void dsInit(DeferSave &d, uint8_t saved);
// Yeni değer. Dönen: değer gerçekten değişti mi (aynıysa hiçbir şey yapılmaz).
bool dsChange(DeferSave &d, uint8_t v, uint32_t nowMs);
// Şimdi yazılmalı mı? true dönerse çağıran NVS'e yazar; saved = cur olur.
bool dsDue(DeferSave &d, uint32_t nowMs, uint32_t delayMs);
// Başka bir yol (ör. cihaz dokunuşu, yetkili ayar kaydı) değeri NVS'e yazdı.
void dsSaved(DeferSave &d, uint8_t v);

// Üst çubuk saati (README "Sonraki adımlar" 13):
//   SAAT sekmesi + iki saat      -> gizli (iki saat zaten ekranda)
//   SAAT sekmesi + yalnız UTC    -> yerel saat (kısa etiket LOCAL_TZ_SHORT, "Local")
//   SAAT sekmesi + yalnız yerel  -> UTC
//   diğer sekmeler               -> UTC
enum HdrClock : uint8_t { HDR_CLK_HIDDEN = 0, HDR_CLK_UTC = 1, HDR_CLK_LOCAL = 2 };
uint8_t hdrClockMode(bool onClockTab, uint8_t clockView);

// Ekran koruyucu (README "Sonraki adımlar" 11): arka ışık CH422G EXIO2 ile
// gerçekten KAPATILIR. İki kural (biri yeterli):
//   1) Dokunulmazsa N dk sonra (0 = kapalı, 1..SS_MAX_MIN)
//   2) Gece aralığı açıksa ve yerel saat [başlangıç, bitiş) içindeyse
//      SS_NIGHT_IDLE_MS dokunulmamışsa (gece dokununca ekran kısa süre açılır)
// Gece aralığı gece yarısını geçebilir (23:00-07:00). Başlangıç == bitiş:
// aralık boş. Saat bilinmiyorsa (NTP yok, localMin < 0) gece kuralı işlemez.
#define SS_MAX_MIN        60
#define SS_NIGHT_IDLE_MS  60000UL
#define SS_DEF_NIGHT_START (23 * 60)
#define SS_DEF_NIGHT_END   (7 * 60)
uint8_t  ssClampMin(int m);               // 0..SS_MAX_MIN
uint16_t ssClampMinOfDay(int m);          // 0..1439 (sınır dışı -> kırpılır)
bool     ssInWindow(int startMin, int endMin, int nowMin);
bool     ssShouldBeOff(uint32_t idleMs, uint8_t timeoutMin, bool nightOn,
                       int nightStart, int nightEnd, int localMin);
// "HH:MM" -> dakika (0..1439); geçersizse -1
int      ssParseHHMM(const char *s);

// ---- Yalnız bir sekmeye ait yazıların tazelenmesi (madde 46) ----
// Kural: sekme görünmüyorken ve kaydırma sürerken yazılmaz; sekme açılınca ve
// kaydırma bitince hemen, sonra periodMs'de bir.
struct RefreshGate {
    bool     fresh = false;               // görünürken ve kaydırma yokken en az bir kez yazıldı
    uint32_t last = 0;
};
bool rgDue(RefreshGate &g, bool visible, bool scrolling, uint32_t nowMs, uint32_t periodMs);

// Kaydırma sürüyor mu: son kaydırma olayından SH_TAIL_MS sonrasına kadar; parmak
// basılı ama sayfa duruyorsa en çok SH_HELD_MAX_MS (takılı kalan dokunma,
// ertelenen işleri sonsuza dek bekletmesin).
#define SH_TAIL_MS       150u
#define SH_HELD_MAX_MS  5000u
struct ScrollHold {
    bool     on = false;
    uint32_t last = 0;
};
void shMark(ScrollHold &h, uint32_t nowMs);                  // kaydırma olayı
bool shActive(ScrollHold &h, uint32_t nowMs, bool held);     // held: sayfa hâlâ parmakta

// AYARLAR'da ekran klavyesi açılınca bölümün yukarı kaydırılacağı miktar (px, >= 0).
// taTop/taH: metin kutusunun bölüm içindeki üst kenarı ve boyu, visH: klavyenin
// üstünde kalan yükseklik. Kutu görünüyorsa 0; değilse başlığıyla en üste gelir.
#define SET_KB_TITLE 30                  // kutunun başlık etiketi + pay
int setKbShift(int taTop, int taH, int visH);
