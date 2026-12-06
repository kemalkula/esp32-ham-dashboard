// =====================================================================
//  ctydb.h — Çağrı işareti öneki -> ülke (DXCC/WAE varlığı) ve konum
//
//  Veri: AD1C cty.dat (country-files.com), tools/gen_cty.py ile üretilen
//  sabit (const, flash'ta) tablo: cty_data.cpp. Tam çağrı istisnaları
//  ('=' satırları) yoktur; en uzun önek eşleşmesi kullanılır.
//  Arduino'ya bağımlı DEĞİLDİR (test/test_cty).
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

#define CTY_PFX_LEN 6      // en uzun önek 5 karakter + NUL

struct CtyEntity {
    const char *name;     // "Asiatic Turkey"
    const char *pfx;      // birincil önek, kısaltma olarak: "TA"
    int16_t     lat100;   // enlem x100 (kuzey +)
    int16_t     lon100;   // boylam x100 (DOĞU +)
    const char *cont;     // "EU", "AS" ...
};

struct CtyPrefix {        // 8 bayt
    char        p[CTY_PFX_LEN];   // "TA", "TA1", "KH6"
    uint16_t    ent;              // CTY_ENTITIES indeksi
};

struct CtyOverride {      // önek kendi konumunu veriyorsa (cty.dat <enlem/boylam>)
    uint16_t    prefixIdx;
    int16_t     lat100;
    int16_t     lon100;
};

extern const CtyEntity   CTY_ENTITIES[];
extern const uint16_t    CTY_ENTITY_COUNT;
extern const CtyPrefix   CTY_PREFIXES[];
extern const uint16_t    CTY_PREFIX_COUNT;
extern const uint8_t     CTY_PREFIX_MAXLEN;
extern const CtyOverride CTY_OVERRIDES[];
extern const uint16_t    CTY_OVERRIDE_COUNT;

struct CtyResult {
    const CtyEntity *ent;
    double lat, lon;      // önek geçersiz kılması varsa o, yoksa varlığın konumu
    char   matched[12];   // eşleşen önek
};

// Çağrıyı arama için sadeleştirir: büyük harf, "/P", "/M", "/MM", "/AM",
// "/QRP", "/A", "/B", "/LH", "/R" ve tek rakamlı "/4" ekleri atılır;
// "EA8/DL1ABC" -> "EA8" (kısa olan kısım önektir), "DL1ABC/EA8" -> "EA8".
// out en az 16 bayt.
void ctyNormalizeCall(const char *call, char *out, size_t n);

// En uzun önek eşleşmesi. Bulunamazsa false.
bool ctyLookup(const char *call, CtyResult &out);
