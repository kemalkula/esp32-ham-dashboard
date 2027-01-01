#pragma once
//
//  phoneloc.h — Telefondan konum alma (madde 48): saf, testli kısım
//
//  Akış: panodaki kare kod -> GitHub Pages'teki HTTPS sayfa konumu alır ->
//  panonun /konum sayfasına döner -> POST /api/konum (tek kullanımlık kod).
//
#include <stdint.h>
#include <stddef.h>

#define PL_TOK_LEN   10
#define PL_TTL_MS    300000UL     // kod 5 dakika geçerli
#define PL_MAX_TRIES 10           // bu kadar yanlış koddan sonra kod iptal

struct PlSession {
    bool     active;
    char     tok[PL_TOK_LEN + 1];
    uint32_t startMs;
    uint8_t  tries;
};
enum PlResult : uint8_t { PL_OK = 0, PL_NO_SESSION, PL_EXPIRED, PL_BAD_TOKEN, PL_BAD_DATA };

// rnd: PL_TOK_LEN rastgele bayt (kartta esp_random)
void plStart(PlSession &s, const uint8_t *rnd, uint32_t nowMs);
void plStop(PlSession &s);
bool plLive(const PlSession &s, uint32_t nowMs);
// Kod doğru ve veri geçerliyse PL_OK döner ve oturum kapanır (tek kullanım).
// Veri hatasında oturum açık kalır, kullanıcı yeniden deneyebilir.
PlResult plSubmit(PlSession &s, uint32_t nowMs, const char *tok, const char *lat, const char *lon, const char *acc,
                  double &oLat, double &oLon, uint32_t &oAccM);
// "-12.345" biçimi: yalnız rakam, baştaki eksi ve tek nokta. Üs, nan, inf, boşluk yok.
bool plParseNum(const char *t, double lo, double hi, double &out);
// Kare kodun içeriği; sığmazsa false
bool plUrl(const PlSession &s, const char *ip, char *out, size_t n);
