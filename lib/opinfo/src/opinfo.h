// =====================================================================
//  opinfo.h — Operatör bilgisi (açılış ekranındaki ad soyad ve e-posta)
//  doğrulama ve temizleme (saf C++, test/test_opinfo)
//
//  Değerler UTF-8; sınırlar BAYT cinsinden (Türkçe harf 2 bayt):
//    ad soyad  en çok OP_NAME_MAX  (40) bayt
//    e-posta   en çok OP_EMAIL_MAX (64) bayt
//  İkisi de boş olabilir (açılış ekranında o satır gösterilmez).
// =====================================================================
#pragma once
#include <stddef.h>

#define OP_NAME_MAX   40
#define OP_EMAIL_MAX  64

// Baştaki/sondaki boşlukları atar, aradaki ardışık boşlukları teke indirir,
// kontrol karakterlerini (0x00-0x1F, 0x7F) atar; çıktıyı n-1 bayta sığdırırken
// UTF-8 karakterini ortadan bölmez. out en az 1 bayt.
void opClean(const char *in, char *out, size_t n);

// Geçerli UTF-8 mi (fazla uzun kodlama, vekil çift ve > U+10FFFF reddedilir)
bool opUtf8Valid(const char *s);

// Ad soyad: boş ya da 1..OP_NAME_MAX bayt, geçerli UTF-8, kontrol karakteri yok
bool opNameValid(const char *s);

// E-posta (basit biçim): boş ya da 3..OP_EMAIL_MAX bayt; tam bir '@', önünde
// ve arkasında en az bir karakter; boşluk/kontrol karakteri yok; geçerli UTF-8
bool opEmailValid(const char *s);
