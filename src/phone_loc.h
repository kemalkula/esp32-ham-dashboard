#pragma once
//  phone_loc.h — Telefondan konum (madde 48, DENEME): oturum ve sonuç, görevler arası
//  DENEME AŞAMASI: gelen konum yalnız ekranda gösterilir, lokatör DEĞİŞMEZ.
#include <stdint.h>
#include <stddef.h>
#include "phoneloc.h"

bool phoneLocBegin(const char *ip, char *url, size_t n);   // yeni kod + kare kod içeriği (LVGL görevi)
void phoneLocCancel();
PlResult phoneLocSubmit(const char *tok, const char *lat, const char *lon, const char *acc, char *locOut);   // web görevi
struct PhoneLocView { bool live; uint32_t leftS; uint32_t seq; double lat, lon; uint32_t accM; };
void phoneLocView(PhoneLocView &v);
extern const char PHONE_LOC_PAGE[];
