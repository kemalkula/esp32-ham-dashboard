// =====================================================================
//  jsonw.h — Sabit tampona küçük JSON yazıcı (web paneli için, saf C++)
//
//  Kaçış: " \ ve 0x00-0x1F kontrol karakterleri; UTF-8 baytları olduğu gibi
//  geçer. Tampon taşarsa overflow=true olur ve metin geçerli JSON değildir
//  (çağıran 500 döndürmeli). Test: test/test_jsonw
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

struct JsonW {
    char  *buf;
    size_t cap;
    size_t len;
    bool   overflow;
    bool   needComma;   // aynı seviyede önceki öğeden sonra virgül
};

void jwInit(JsonW &w, char *buf, size_t cap);
void jwObjOpen(JsonW &w);                  // {
void jwObjClose(JsonW &w);                 // }
void jwArrOpen(JsonW &w);                  // [
void jwArrClose(JsonW &w);                 // ]
void jwKey(JsonW &w, const char *key);     // "key":  (sonra bir değer yazılmalı)
void jwStr(JsonW &w, const char *s);       // "kaçışlı" (NULL -> null)
void jwInt(JsonW &w, long v);
void jwNum(JsonW &w, double v, int decimals);   // NaN/Inf -> null
void jwBool(JsonW &w, bool v);
void jwNull(JsonW &w);
// Kısayollar: "key": değer
void jwKStr(JsonW &w, const char *k, const char *s);
void jwKInt(JsonW &w, const char *k, long v);
void jwKNum(JsonW &w, const char *k, double v, int decimals);
void jwKBool(JsonW &w, const char *k, bool v);

// Yalnız kaçış (başka yerde kullanmak için); dönen: yazılan bayt, taşarsa n-1'e kadar
size_t jsonEscape(const char *in, char *out, size_t n);
