// =====================================================================
//  battery.h — Li-ion pil gerilimi -> yüzde, yumuşatma, histerezis ve
//  durum tahmini (saf C++, Arduino'ya bağımlı değil; test/test_battery)
//
//  Ölçüm (src/battery_mon.cpp): IO6 (J6 "Sensor AD") üzerindeki dış gerilim
//  bölücüden analogReadMilliVolts ortalaması x BAT_DIV_RATIO (config.h).
//  Eğri: tek hücre Li-ion/LiPo, yüksüz (dinlenme) gerilimine göre yaklaşık
//  tipik eğri. Yük altında gerilim düşer, yüzde biraz düşük görünür; şarjda
//  gerilim yükselir, yüzde gerçekte olduğundan yüksek görünür. Kaba bir
//  göstergedir, yakıt göstergesi (coulomb sayacı) değildir.
// =====================================================================
#pragma once
#include <stdint.h>

#define BAT_MV_ABSENT    2500   // altı: pil/bölücü bağlı değil (yüzen giriş)
#define BAT_MV_FULL      4170   // üstü ve eğilim yok: dolu ya da şarj cihazında
#define BAT_MV_LOW       3500   // altı: düşük (uyarı rengi)
#define BAT_HYST_PCT        3   // gösterilen yüzde en az bu kadar değişince güncellenir
#define BAT_TREND_SAMPLES   6   // eğilim penceresi (örnek, ör. dakikada bir = 5 dk)
#define BAT_TREND_RISE_MV  30   // ardışık yükselişlerin toplamı en az bu kadar ->
#define BAT_TREND_MIN_RISES 3   // ... ve en az bu kadar ARDIŞIK yükselen örnek -> şarj
                                // (yük kalkınca tek seferlik toparlanma şarj sayılmaz)

// ADC ölçümü (bölücü çıkışı, mV) x oran -> pil mV (yuvarlanır); geçersizse 0
int batMvFromAdc(int adcMv, float divRatio);

// Pil gerilimi (mV) -> yüzde 0..100 (parça parça doğrusal eğri, tekdüze)
int batPctFromMv(int mv);

// Üstel yumuşatma (EMA). alpha 0..1 (küçük = daha yavaş). İlk örnek doğrudan.
struct BatFilter {
    bool  init;
    float mv;
};
void  batFilterReset(BatFilter &f);
float batFilterAdd(BatFilter &f, float mv, float alpha);

// Gösterilen yüzde için histerezis: shown < 0 ise yeni değer; fark
// BAT_HYST_PCT'den küçükse eski değer korunur; 0 ve 100 her zaman gösterilir.
int batPctHyst(int shown, int fresh);

// Durum: eğilim penceresi (en eski..en yeni, dakikada bir örnek gibi)
enum BatStatus : uint8_t {
    BAT_ST_NONE = 0,     // ölçüm yok / kapalı
    BAT_ST_ABSENT,       // pil ya da bölücü bağlı değil
    BAT_ST_DISCHARGING,  // normal (pilden çalışıyor)
    BAT_ST_LOW,          // düşük
    BAT_ST_CHARGING,     // gerilim yükseliyor (USB takılı, şarj)
    BAT_ST_FULL,         // dolu ya da şarj cihazında bekliyor
};
struct BatTrend {
    int n;                         // dolu örnek sayısı
    int head;                      // bir sonraki yazılacak
    int mv[BAT_TREND_SAMPLES];
};
void batTrendReset(BatTrend &t);
void batTrendPush(BatTrend &t, int mv);
// En eski ile en yeni örnek farkı (n < 2 ise 0)
int  batTrendDelta(const BatTrend &t);
// En yeniden geriye kesintisiz yükselen adım sayısı ve bu adımların toplam
// yükselişi (mV). Şarj kararı bunlara bakar.
int  batTrendRiseRun(const BatTrend &t, int *riseMv);
BatStatus batStatus(int mvNow, const BatTrend &t);
// Kısa Türkçe durum metni (UTF-8): "Pilden", "Şarj oluyor", ...
const char *batStatusText(BatStatus s);
