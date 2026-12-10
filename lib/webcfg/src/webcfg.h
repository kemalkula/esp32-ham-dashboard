// =====================================================================
//  webcfg.h — Web paneli şifre kuralları ve ayar yedeği (JSON) ayrıştırıcı
//             Saf C++ (Arduino'suz), host testli: test/test_webcfg
//
//  Şifre (madde 42, 2026-12-10):
//    - Boş şifre = web panelinde şifre sorulmaz (Basic Auth atlanır).
//    - Dolu şifre 4-32 karakter (ASCII denetimi lib/trkb asciiPrintable).
//    - "Tehlikeli" işlemler (yedekten geri yükleme, ileride Wi-Fi ile
//      yazılım güncelleme / OTA) şifre BOŞKEN kapalıdır: wcDangerAllowed.
//
//  Yedek (madde 39): dosya düz bir JSON nesnesidir; değerleri metin, sayı ya
//  da true/false. wcJsonEach üst düzey her anahtar/değer çifti için geri
//  çağırma yapar; iç içe nesne/dizi ve null atlanır. Doğrulama çağıranda
//  (web.cpp: ayar formuyla aynı doğrulayıcılar).
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

#define WC_PASS_MIN 4
#define WC_PASS_MAX 32

// Yeni şifre uzunluğu geçerli mi: 0 (şifreyi kaldır) ya da 4-32
bool wcPassLenOk(size_t n);
// Şifre tanımlı mı (boş değil): Basic Auth denetimi yapılır
bool wcAuthRequired(const char *pass);
// Tehlikeli işlemlere (geri yükleme, OTA) izin var mı: yalnız şifre tanımlıyken
bool wcDangerAllowed(const char *pass);

// ---- Düz JSON nesnesi ayrıştırıcı ----
#define WCJ_KEY_MAX 24    // anahtar en çok 24 bayt
#define WCJ_VAL_MAX 160   // değer en çok 160 bayt (UTF-8, kaçışlar çözülmüş)
#define WCJ_DEPTH   8     // atlanan iç içe nesne/dizi derinliği

enum WcJsonResult {
    WCJ_OK = 0,
    WCJ_STOP = 1,          // geri çağırma false döndü (çağıranın hatası)
    WCJ_SYNTAX = -1,       // JSON bozuk ya da üst düzey nesne değil
    WCJ_TOO_LONG = -2,     // anahtar ya da değer sınırı aştı
    WCJ_DEEP = -3,         // iç içe yapı çok derin
};

// key, val: sıfır sonlu (kaçışlar çözülmüş). isStr: değer JSON metniydi.
// Sayı ham metin olarak ("50", "-1.5"), true/false "true"/"false" gelir.
typedef bool (*WcKvCb)(const char *key, const char *val, bool isStr, void *ctx);

// js[0..n) içindeki üst düzey nesneyi tarar. Başta UTF-8 BOM olabilir.
int wcJsonEach(const char *js, size_t n, WcKvCb cb, void *ctx);
