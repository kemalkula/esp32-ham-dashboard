// =====================================================================
//  notify.h — Ortak bildirim altyapısı (README "Sonraki adımlar" 19),
//             saf C++, testli. Uydu hatırlatması (18) ve APRS yaklaşma
//             alarmı (19) ve yarışma hatırlatması (44) kullanır.
//
//  - NfRing    : son NF_MAX bildirim (en yeni üstte kopyalanır); web
//                panelindeki "Son bildirimler" listesi ve ekrandaki şerit
//  - nfQuietNow: gece sessiz aralığı (yerel dakika, gece yarısını aşabilir)
//  - NfCooldown: aynı anahtar (istasyon, geçiş) için tekrar bekleme süresi
//  - nfUtf8Copy: UTF-8 karakterini bölmeden kısaltan kopya
//
//  Kilit yok: app_state.cpp g_dataMutex altında çağırır.
// =====================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <time.h>

#define NF_MAX  20
#define NF_TEXT 96

enum NfKind : uint8_t { NF_SYS = 0, NF_SAT = 1, NF_APRS = 2, NF_CONTEST = 3 };

struct NfItem {
    uint32_t id;          // 1'den artan; 0 = boş
    int64_t  t;           // unix sn
    uint8_t  kind;        // NfKind
    bool     quiet;       // gece sessizdeydi: şerit/uyandırma yok, yalnız listede
    char     text[NF_TEXT];
};

struct NfRing {
    NfItem   items[NF_MAX];
    int      head;        // bir sonraki yazılacak
    int      count;
    uint32_t nextId;
};

void     nfInit(NfRing &r);
uint32_t nfPush(NfRing &r, int64_t t, uint8_t kind, bool quiet, const char *text);
// En yeniden eskiye en çok max kayıt; dönen adet
int      nfCopy(const NfRing &r, NfItem *out, int max);
// id'den sonraki ilk (en eski) sessiz OLMAYAN kayıt; yoksa false
bool     nfNextLoud(const NfRing &r, uint32_t afterId, NfItem *out);

// Gece sessiz: on ise ve yerel dakika [s, e) aralığındaysa (s > e: gece yarısını
// aşar; s == e: aralık yok). localMin < 0 (saat bilinmiyor) -> sessiz değil.
bool nfQuietNow(bool on, uint16_t s, uint16_t e, int localMin);

// Tekrar bekleme: anahtar son cdSec içinde kullanıldıysa false; değilse
// kaydeder ve true. Tablo dolunca en eski kayıt yer açar.
#define NF_CD_SLOTS 48
struct NfCooldown {
    uint32_t key[NF_CD_SLOTS];
    int64_t  t[NF_CD_SLOTS];
};
void nfCooldownInit(NfCooldown &c);
bool nfCooldownTake(NfCooldown &c, uint32_t key, int64_t now, uint32_t cdSec);

uint32_t nfHash(const char *s);                    // FNV-1a (0 olmaz)
// UTF-8 güvenli kopya: n-1 bayta sığmayan çok baytlı karakter bölünmez
void     nfUtf8Copy(char *dst, size_t n, const char *src);
