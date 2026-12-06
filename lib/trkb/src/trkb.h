// =====================================================================
//  trkb.h — Türkçe Q ekran klavyesi haritaları + metin alanı doğrulaması
//  (saf C++, LVGL'siz; test/test_uiset)
//
//  Harita biçimi LVGL 8 lv_keyboard / lv_btnmatrix ile aynıdır: satırlar
//  "\n" ile ayrılır, "" ile biter. Denetim tuşları ("1#", "ABC"/"abc",
//  simgeler) LVGL'in lv_keyboard_def_event_cb'sinin tanıdığı metinlerdir.
//  Simge baytları LVGL 8.3 lv_symbol_def.h ile aynı olmalıdır; ui.cpp bunu
//  derleme anında (static_assert) denetler.
//
//  Düzen (Türkçe Q):
//    1# q w e r t y u ı o p ğ ü  ⌫
//    ABC a s d f g h j k l ş i  ↵
//    _ - z x c v b n m ö ç . , @
//    ⌨ ← boşluk → ✓
//  Büyük harf haritasında i -> İ, ı -> I (Türkçe kuralı).
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

// LVGL 8.3 simge baytları (lv_symbol_def.h)
#define TRKB_SYM_BACKSPACE "\xEF\x95\x9A"
#define TRKB_SYM_NEW_LINE  "\xEF\xA2\xA2"
#define TRKB_SYM_KEYBOARD  "\xEF\x84\x9C"
#define TRKB_SYM_LEFT      "\xEF\x81\x93"
#define TRKB_SYM_RIGHT     "\xEF\x81\x94"
#define TRKB_SYM_OK        "\xEF\x80\x8C"

#define TRKB_BTN_COUNT  46     // satır ayracı ve sonlandırıcı hariç düğme sayısı
#define TRKB_MAP_LEN    50     // 46 düğme + 3 "\n" + 1 ""

extern const char *const trkbMapLower[TRKB_MAP_LEN];
extern const char *const trkbMapUpper[TRKB_MAP_LEN];

// Haritadaki düğme sayısı ("\n" sayılmaz, "" ile biter)
int trkbBtnCount(const char *const *map);
// Satır sayısı ("\n" + 1)
int trkbRowCount(const char *const *map);
// Denetim tuşu mu (mod değiştirici, simge, boşluk değil harf/rakam/işaret değil)
bool trkbIsCtrlKey(const char *key);

// Türkçe büyük/küçük harf eşlemesi (kod noktası). ASCII harfler + Ç Ğ İ I Ö Ş Ü.
// i -> İ (U+0130), ı (U+0131) -> I; İ -> i, I -> ı. Diğerleri değişmez.
uint32_t trUpperCp(uint32_t cp);
uint32_t trLowerCp(uint32_t cp);

// UTF-8 metni Türkçe kurala göre büyük/küçük harfe çevirir. Çıktı n-1 bayta
// sığdırılır, karakter ortadan bölünmez. Bozuk bayt olduğu gibi kopyalanır.
// Dönüş: yazılan bayt sayısı.
size_t trCaseUtf8(const char *in, char *out, size_t n, bool upper);

// ---- Metin alanı doğrulaması (ekran ve web aynı kuralı kullanır) ----
// Çağrı işareti / cluster girişi: 3..15 karakter, yalnız ASCII A-Z 0-9 / -
// (büyük harfe çevrildikten sonra çağrılır; Türkçe harf, boşluk, küçük harf reddedilir)
bool callValid(const char *s);
// Cluster sunucusu: 3..63 karakter, yalnız ASCII harf, rakam, '.', '-';
// '.' ya da '-' ile başlayamaz
bool hostValid(const char *s);
// Yalnız yazdırılabilir ASCII (0x20..0x7E) mi (boş metin true). Web şifresi için:
// HTTP Basic'te ASCII olmayan şifreyi tarayıcılar farklı kodlar.
bool asciiPrintable(const char *s);
// Ekran klavyesinin alanlara izin verdiği karakterler (lv_textarea_set_accepted_chars)
#define TRKB_ACCEPT_CALL "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789/-"
#define TRKB_ACCEPT_LOC  "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
#define TRKB_ACCEPT_HOST "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-"
