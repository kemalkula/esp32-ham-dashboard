// =====================================================================
//  Ayrıştırma birim testleri (Unity) — lib/pano_parse
//
//  Bilgisayarda : pio test -e native          (gcc/g++ PATH'te olmalı)
//  Sadece derle : pio test -e waveshare-s3-lcd43 --without-uploading --without-testing
// =====================================================================
#include <unity.h>
#include <string.h>
#include "pano_parse.h"
#include "fixture_solarxml.h"

void setUp() {}
void tearDown() {}

static Spot parseOk(const char *line) {
    Spot s;
    memset(&s, 0x5A, sizeof(s));
    TEST_ASSERT_TRUE_MESSAGE(parseSpotLine(line, s), line);
    return s;
}

static void assertRejected(const char *line) {
    Spot s;
    TEST_ASSERT_FALSE_MESSAGE(parseSpotLine(line, s), line);
}

// ---------------------------------------------------------------------
//  DX spot satırları
// ---------------------------------------------------------------------
static void test_spot_standart_dxspider_satiri() {
    Spot s = parseOk("DX de TA1ABC:     14025.0  JA1XYZ       CW 599                         1234Z");
    TEST_ASSERT_EQUAL_STRING("TA1ABC", s.spotter);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 14025.0f, s.freqKHz);
    TEST_ASSERT_EQUAL_STRING("JA1XYZ", s.dx);
    TEST_ASSERT_EQUAL_STRING("CW 599", s.comment);
    TEST_ASSERT_EQUAL_STRING("1234", s.timeZ);
}

static void test_spot_skimmer_eki_ve_saatten_sonra_lokator() {
    Spot s = parseOk("DX de W3LPL-#:   14074.0  VK2ABC/P     FT8 -12 dB from FN20           0712Z FN20");
    TEST_ASSERT_EQUAL_STRING("W3LPL-#", s.spotter);
    TEST_ASSERT_EQUAL_STRING("VK2ABC/P", s.dx);
    TEST_ASSERT_EQUAL_STRING("FT8 -12 dB from FN20", s.comment);
    TEST_ASSERT_EQUAL_STRING("0712", s.timeZ);
}

static void test_spot_alti_haneli_frekans_2m() {
    Spot s = parseOk("DX de OH2AAA:   144174.0  ES1XYZ       FT8 KP20<ES>KO29               1955Z");
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 144174.0f, s.freqKHz);
    TEST_ASSERT_EQUAL_STRING("ES1XYZ", s.dx);
    TEST_ASSERT_EQUAL_STRING("FT8 KP20<ES>KO29", s.comment);
    TEST_ASSERT_EQUAL_STRING("1955", s.timeZ);
}

static void test_spot_iki_noktaya_yapisik_mikrodalga_frekansi() {
    Spot s = parseOk("DX de G4ABC-2:10368100.0  F6XYZ        EME                            1200Z");
    TEST_ASSERT_EQUAL_STRING("G4ABC-2", s.spotter);
    TEST_ASSERT_FLOAT_WITHIN(1.0f, 10368100.0f, s.freqKHz);
    TEST_ASSERT_EQUAL_STRING("F6XYZ", s.dx);
    TEST_ASSERT_EQUAL_STRING("EME", s.comment);
}

static void test_spot_6m_ve_10m_bant_eslemesi() {
    Spot s6 = parseOk("DX de TA2ABC:    50313.0  ZS6XYZ       FT8 +05dB                      1823Z");
    TEST_ASSERT_EQUAL_STRING("6", bandOfKHz(s6.freqKHz));
    Spot s10 = parseOk("DX de DL1ABC:    28074.0  PY2XYZ       FT8                            0930Z");
    TEST_ASSERT_EQUAL_STRING("10", bandOfKHz(s10.freqKHz));
    TEST_ASSERT_EQUAL_STRING("FT8", s10.comment);
}

static void test_spot_uzun_cagri_isaretleri_kesilir_tasmaz() {
    Spot s = parseOk("DX de VK2/DL1ABCDEF/QRP: 14025.0  VP8/G4ABCDEFGH/MM  CW 1234Z");
    TEST_ASSERT_EQUAL_STRING("VK2/DL1ABCDEF/Q", s.spotter);   // 15 karakter
    TEST_ASSERT_EQUAL_STRING("VP8/G4ABCDEFGH/", s.dx);        // 15 karakter
    TEST_ASSERT_EQUAL_STRING("1234", s.timeZ);
}

static void test_spot_saat_yoksa_cizgi_ve_tum_yorum() {
    Spot s = parseOk("DX de TA1ABC:  7074.0  TA2XYZ  FT8 tnx QSO");
    TEST_ASSERT_EQUAL_STRING("----", s.timeZ);
    TEST_ASSERT_EQUAL_STRING("FT8 tnx QSO", s.comment);
}

static void test_spot_yorumsuz_sadece_saat() {
    Spot s = parseOk("DX de TA1ABC:  7050.0  TA2XYZ  1234Z");
    TEST_ASSERT_EQUAL_STRING("1234", s.timeZ);
    TEST_ASSERT_EQUAL_STRING("", s.comment);
}

static void test_spot_dx_son_belirtec() {
    // newlib (ESP32) strtok_r burada save=NULL bırakır; glibc boş dizgi
    Spot s = parseOk("DX de TA1ABC:  7050.0  TA2XYZ");
    TEST_ASSERT_EQUAL_STRING("TA2XYZ", s.dx);
    TEST_ASSERT_EQUAL_STRING("----", s.timeZ);
    TEST_ASSERT_EQUAL_STRING("", s.comment);
}

static void test_spot_yorumdaki_saat_benzeri_deger_son_saati_bozmaz() {
    Spot s = parseOk("DX de TA1ABC:  14195.0  3Y0J  QRV again 2300Z tnx            0815Z");
    TEST_ASSERT_EQUAL_STRING("0815", s.timeZ);
    TEST_ASSERT_EQUAL_STRING("QRV again 2300Z tnx", s.comment);
}

static void test_spot_uzun_yorum_35_karakterde_kesilir() {
    Spot s = parseOk("DX de TA1ABC:  14195.0  3Y0J  abcdefghijABCDEFGHIJabcdefghijABCDEFGHIJ 1234Z");
    TEST_ASSERT_EQUAL_STRING("abcdefghijABCDEFGHIJabcdefghijABCDE", s.comment);
    TEST_ASSERT_EQUAL_STRING("1234", s.timeZ);
}

static void test_spot_bozuk_ve_spot_olmayan_satirlar_reddedilir() {
    assertRejected("");
    assertRejected("DX de TA1ABC 14025.0 JA1XYZ CW 1234Z");      // iki nokta yok
    assertRejected("DX de TA1ABC:   abc  JA1XYZ");                // frekans sayı değil
    assertRejected("DX de TA1ABC:   14025.0");                    // DX çağrısı yok
    assertRejected("DX de TA1ABC:   14.025  JA1XYZ  CW 1234Z");   // MHz yazılmış (<100)
    assertRejected("dx de TA1ABC: 14025.0 JA1XYZ");               // küçük harf
    assertRejected("WWV de W0MU <18>:   SFI=127, A=5, K=2, No Storms -> No Storms");
    assertRejected("To ALL de TA1ABC: merhaba");
    assertRejected("Please enter your call: ");
}

// ---------------------------------------------------------------------
//  Frekans -> bant
// ---------------------------------------------------------------------
static void test_bant_eslemesi_hf_ve_6m() {
    TEST_ASSERT_EQUAL_STRING("630", bandOfKHz(475.0f));
    TEST_ASSERT_EQUAL_STRING("160", bandOfKHz(1840.0f));
    TEST_ASSERT_EQUAL_STRING("80",  bandOfKHz(3573.0f));
    TEST_ASSERT_EQUAL_STRING("60",  bandOfKHz(5357.0f));
    TEST_ASSERT_EQUAL_STRING("40",  bandOfKHz(7074.0f));
    TEST_ASSERT_EQUAL_STRING("30",  bandOfKHz(10136.0f));
    TEST_ASSERT_EQUAL_STRING("20",  bandOfKHz(14074.0f));
    TEST_ASSERT_EQUAL_STRING("17",  bandOfKHz(18100.0f));
    TEST_ASSERT_EQUAL_STRING("15",  bandOfKHz(21074.0f));
    TEST_ASSERT_EQUAL_STRING("12",  bandOfKHz(24915.0f));
    TEST_ASSERT_EQUAL_STRING("10",  bandOfKHz(28074.0f));
    TEST_ASSERT_EQUAL_STRING("6",   bandOfKHz(50313.0f));
}

static void test_bant_sinirlari_dahil() {
    TEST_ASSERT_EQUAL_STRING("20", bandOfKHz(14000.0f));
    TEST_ASSERT_EQUAL_STRING("20", bandOfKHz(14350.0f));
    TEST_ASSERT_EQUAL_STRING("?",  bandOfKHz(14350.1f));
    TEST_ASSERT_EQUAL_STRING("?",  bandOfKHz(13999.9f));
    TEST_ASSERT_EQUAL_STRING("10", bandOfKHz(29700.0f));
}

static void test_bant_eslemesi_630m_4m_2m_70cm() {
    TEST_ASSERT_EQUAL_STRING("630",  bandOfKHz(472.0f));
    TEST_ASSERT_EQUAL_STRING("630",  bandOfKHz(479.0f));
    TEST_ASSERT_EQUAL_STRING("4",    bandOfKHz(70154.0f));
    TEST_ASSERT_EQUAL_STRING("4",    bandOfKHz(70500.0f));
    TEST_ASSERT_EQUAL_STRING("2",    bandOfKHz(144174.0f));
    TEST_ASSERT_EQUAL_STRING("2",    bandOfKHz(144000.0f));
    TEST_ASSERT_EQUAL_STRING("2",    bandOfKHz(146000.0f));
    TEST_ASSERT_EQUAL_STRING("70cm", bandOfKHz(432174.0f));
    TEST_ASSERT_EQUAL_STRING("70cm", bandOfKHz(430000.0f));
    TEST_ASSERT_EQUAL_STRING("70cm", bandOfKHz(440000.0f));
    // 6m'den sonra: 54 MHz üstü / 4m dışı
    TEST_ASSERT_EQUAL_STRING("?",    bandOfKHz(54001.0f));
    TEST_ASSERT_EQUAL_STRING("?",    bandOfKHz(70501.0f));
}

static void test_bant_disi_frekanslar_soru_isareti() {
    TEST_ASSERT_EQUAL_STRING("?", bandOfKHz(136.0f));      // 2200 m (eşleme yok)
    TEST_ASSERT_EQUAL_STRING("?", bandOfKHz(471.9f));
    TEST_ASSERT_EQUAL_STRING("?", bandOfKHz(27555.0f));    // 11 m
    TEST_ASSERT_EQUAL_STRING("?", bandOfKHz(146001.0f));
    TEST_ASSERT_EQUAL_STRING("?", bandOfKHz(1296200.0f));  // 23 cm (eşleme yok)
}

// ---------------------------------------------------------------------
//  hamqsl solar XML
// ---------------------------------------------------------------------
static void test_solar_gercek_hamqsl_yaniti() {
    SolarData d;
    memset(&d, 0, sizeof(d));
    parseSolarXml(FIXTURE_SOLARXML, d);
    TEST_ASSERT_EQUAL_INT(127, d.sfi);
    TEST_ASSERT_EQUAL_INT(57,  d.ssn);
    TEST_ASSERT_EQUAL_INT(5,   d.aIndex);
    TEST_ASSERT_EQUAL_INT(2,   d.kIndex);
    TEST_ASSERT_TRUE(d.sfiValid);
    TEST_ASSERT_TRUE(d.ssnValid);
    TEST_ASSERT_TRUE(d.aValid);       // "<aindex> 5</aindex>": baştaki boşluk sorun değil
    TEST_ASSERT_TRUE(d.kValid);
    TEST_ASSERT_EQUAL_STRING("B6.4", d.xray);
    TEST_ASSERT_EQUAL_STRING("04 Dec 2026 1710 GMT", d.updated);
    const char *day[4]   = {"Fair", "Good", "Good", "Fair"};
    const char *night[4] = {"Good", "Good", "Good", "Poor"};
    for (int i = 0; i < SOLAR_BAND_COUNT; i++) {
        TEST_ASSERT_EQUAL_STRING(day[i],   d.bandDay[i]);
        TEST_ASSERT_EQUAL_STRING(night[i], d.bandNight[i]);
    }
}

static void test_solar_gecerlilik_kontrolu() {
    TEST_ASSERT_TRUE(solarXmlLooksValid(FIXTURE_SOLARXML));
    TEST_ASSERT_FALSE(solarXmlLooksValid("<html><body>503 Service Unavailable</body></html>"));
    TEST_ASSERT_FALSE(solarXmlLooksValid(""));
    TEST_ASSERT_FALSE(solarXmlLooksValid(nullptr));
}

static void test_solar_eksik_alanlar_varsayilanla_dolar() {
    SolarData d;
    memset(&d, 0x5A, sizeof(d));
    parseSolarXml("<solar><solardata><solarflux>100</solarflux><sunspots>12", d);
    TEST_ASSERT_EQUAL_INT(100, d.sfi);
    TEST_ASSERT_TRUE(d.sfiValid);
    TEST_ASSERT_EQUAL_INT(0,   d.ssn);      // kapanış etiketi yok
    TEST_ASSERT_FALSE(d.ssnValid);
    TEST_ASSERT_EQUAL_INT(0,   d.kIndex);
    TEST_ASSERT_FALSE(d.kValid);            // etiket hiç yok
    TEST_ASSERT_FALSE(d.aValid);
    TEST_ASSERT_EQUAL_STRING("", d.xray);
    TEST_ASSERT_EQUAL_STRING("", d.updated);
    TEST_ASSERT_EQUAL_STRING("?", d.bandDay[0]);
    TEST_ASSERT_EQUAL_STRING("?", d.bandNight[3]);
}

static void test_solar_meta_alanlara_dokunmaz() {
    SolarData d;
    memset(&d, 0, sizeof(d));
    d.valid = true;
    strcpy(d.lastError, "onceki");
    d.fetchedAt = 123;
    parseSolarXml(FIXTURE_SOLARXML, d);
    TEST_ASSERT_TRUE(d.valid);
    TEST_ASSERT_EQUAL_STRING("onceki", d.lastError);
    TEST_ASSERT_EQUAL_INT(123, (int)d.fetchedAt);
}

static void test_solar_sayisal_olmayan_deger_gecersiz_isaretlenir() {
    // "No Report" -> sayı 0 ama geçersiz; ekranda "--" (gri) gösterilir
    SolarData d;
    memset(&d, 0x5A, sizeof(d));
    parseSolarXml("<solardata><kindex>No Report</kindex><aindex>n/a</aindex>"
                  "<solarflux>12x</solarflux><sunspots></sunspots></solardata>", d);
    TEST_ASSERT_EQUAL_INT(0, d.kIndex);
    TEST_ASSERT_FALSE(d.kValid);
    TEST_ASSERT_FALSE(d.aValid);
    TEST_ASSERT_FALSE(d.sfiValid);          // sonda sayı olmayan karakter
    TEST_ASSERT_FALSE(d.ssnValid);          // boş
}

static void test_solar_gercek_sifir_gecerli() {
    SolarData d;
    memset(&d, 0, sizeof(d));
    parseSolarXml("<solardata><kindex> 0 </kindex><aindex>0</aindex><sunspots>0</sunspots></solardata>", d);
    TEST_ASSERT_EQUAL_INT(0, d.kIndex);
    TEST_ASSERT_TRUE(d.kValid);
    TEST_ASSERT_TRUE(d.aValid);
    TEST_ASSERT_TRUE(d.ssnValid);
}

static void test_solar_uzun_metinler_tampona_sigar() {
    SolarData d;
    memset(&d, 0, sizeof(d));
    parseSolarXml("<updated> 0123456789012345678901234567890123456789XYZ </updated>"
                  "<xray>X12.345</xray>"
                  "<band name=\"80m-40m\" time=\"day\">VeryLongCondition</band>", d);
    TEST_ASSERT_EQUAL_STRING("012345678901234567890123456789012345678", d.updated);  // 39
    TEST_ASSERT_EQUAL_STRING("X12.345", d.xray);                                    // 7
    TEST_ASSERT_EQUAL_STRING("VeryLon", d.bandDay[0]);                              // 7
}

// ---------------------------------------------------------------------
//  Telnet satır okuyucu
// ---------------------------------------------------------------------
// Baytları besler, tamamlanan satırları '|' ile birleştirip out'a yazar
static void feedAll(TelnetReader &r, const uint8_t *b, size_t n, char *out, size_t outN) {
    out[0] = '\0';
    for (size_t i = 0; i < n; i++) {
        if (telnetFeed(r, b[i]) == TELNET_LINE) {
            strncat(out, r.line, outN - strlen(out) - 2);
            strcat(out, "|");
        }
    }
}

static void test_telnet_duz_satirlar_ve_cr() {
    TelnetReader r; telnetReset(r);
    const char *in = "abc\r\ndef\n\r\n";
    char out[64];
    feedAll(r, (const uint8_t *)in, strlen(in), out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("abc|def||", out);
}

static void test_telnet_iac_komutlari_atlanir() {
    TelnetReader r; telnetReset(r);
    // IAC WILL ECHO, "ab", IAC GA (tek baytlık), "cd", IAC NOP, "e\n"
    const uint8_t in[] = {255, 251, 1, 'a', 'b', 255, 249, 'c', 'd', 255, 241, 'e', '\n'};
    char out[64];
    feedAll(r, in, sizeof(in), out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("abcde|", out);   // eski kod GA'dan sonra 'c'yi yutuyordu
}

static void test_telnet_iac_iac_veri_bayti() {
    TelnetReader r; telnetReset(r);
    // IAC IAC = 0xFF veri baytı (yazdırılamaz, satıra girmez) — sonraki 'x' kaybolmamalı
    const uint8_t in[] = {'a', 255, 255, 'x', 'y', '\n'};
    char out[64];
    feedAll(r, in, sizeof(in), out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("axy|", out);
}

static void test_telnet_alt_anlasma_atlanir() {
    TelnetReader r; telnetReset(r);
    // IAC SB TTYPE SEND ... içinde IAC IAC ve '\n' var ... IAC SE, ardından veri
    const uint8_t in[] = {'q', 255, 250, 24, 1, 'Z', 255, 255, '\n', 'W', 255, 240, 'r', '\n'};
    char out[64];
    feedAll(r, in, sizeof(in), out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("qr|", out);
}

static void test_telnet_uzun_satir_kesilir_sonraki_bozulmaz() {
    TelnetReader r; telnetReset(r);
    int lines = 0;
    for (int i = 0; i < 400; i++) {
        if (telnetFeed(r, (uint8_t)('A' + i % 26)) == TELNET_LINE) lines++;
    }
    TEST_ASSERT_EQUAL_INT(0, lines);                      // taşma yeni satır üretmez
    TEST_ASSERT_EQUAL_INT(TELNET_LINE, telnetFeed(r, '\n'));
    TEST_ASSERT_TRUE(r.overflow);
    TEST_ASSERT_EQUAL_UINT32(TELNET_LINE_MAX - 1, strlen(r.line));
    TEST_ASSERT_EQUAL_CHAR('A', r.line[0]);
    // Sonraki satır temiz
    const char *nx = "DX de TA1ABC:  7050.0  TA2XYZ  1234Z\n";
    int res = TELNET_NONE;
    for (const char *c = nx; *c; ++c) res = telnetFeed(r, (uint8_t)*c);
    TEST_ASSERT_EQUAL_INT(TELNET_LINE, res);
    TEST_ASSERT_FALSE(r.overflow);
    TEST_ASSERT_EQUAL_STRING("DX de TA1ABC:  7050.0  TA2XYZ  1234Z", r.line);
}

static void test_telnet_yarim_satir_okunabilir() {
    TelnetReader r; telnetReset(r);
    const char *p = "login: ";
    int res = TELNET_NONE;
    for (const char *c = p; *c; ++c) res = telnetFeed(r, (uint8_t)*c);
    TEST_ASSERT_EQUAL_INT(TELNET_CHAR, res);
    TEST_ASSERT_EQUAL_STRING("login: ", r.line);
    TEST_ASSERT_TRUE(looksLikeLoginPrompt(r.line));
}

// ---------------------------------------------------------------------
//  Cluster giriş istemi ve oturum doğrulama
// ---------------------------------------------------------------------
static void test_giris_istemi_algilama() {
    TEST_ASSERT_TRUE(looksLikeLoginPrompt("login:"));
    TEST_ASSERT_TRUE(looksLikeLoginPrompt("Please enter your call: "));
    TEST_ASSERT_TRUE(looksLikeLoginPrompt("Your CALLSIGN:"));
    TEST_ASSERT_FALSE(looksLikeLoginPrompt("login:  "));     // iki boşluk (eski davranış)
    TEST_ASSERT_FALSE(looksLikeLoginPrompt("Welcome to the cluster"));
    TEST_ASSERT_FALSE(looksLikeLoginPrompt(""));
    TEST_ASSERT_FALSE(looksLikeLoginPrompt(nullptr));
}

static void test_oturum_dogrulama_istem_ve_karsilama() {
    TEST_ASSERT_TRUE(clusterLineConfirmsLogin("TA1KE de GB7DJK  4-Dec-2026 1234Z dxspider >", "TA1KE"));
    TEST_ASSERT_TRUE(clusterLineConfirmsLogin("TA1KE de GB7DJK  4-Dec-2026 1234Z dxspider > ", "TA1KE"));
    TEST_ASSERT_TRUE(clusterLineConfirmsLogin("Hello ta1ke, this is S50CLX in Slovenia", "TA1KE"));
    TEST_ASSERT_TRUE(clusterLineConfirmsLogin("Welcome TA1KE-2 to the AR-Cluster node", "TA1KE"));
}

static void test_oturum_dogrulama_ret_ve_belirsiz() {
    TEST_ASSERT_FALSE(clusterLineConfirmsLogin("Sorry TA1KE is an invalid callsign", "TA1KE"));
    TEST_ASSERT_FALSE(clusterLineConfirmsLogin("TA1KE: access denied >", "TA1KE"));
    TEST_ASSERT_FALSE(clusterLineConfirmsLogin("Hello and welcome!", "TA1KE"));        // çağrı yok
    TEST_ASSERT_FALSE(clusterLineConfirmsLogin("Hello TA1KEX", "TA1KE"));             // başka çağrı
    TEST_ASSERT_FALSE(clusterLineConfirmsLogin("TA1KE", "TA1KE"));                    // yankı
    TEST_ASSERT_FALSE(clusterLineConfirmsLogin("login:", "TA1KE"));
    TEST_ASSERT_FALSE(clusterLineConfirmsLogin("Hello TA1KE", ""));
    TEST_ASSERT_FALSE(clusterLineConfirmsLogin(nullptr, "TA1KE"));
}

// ---------------------------------------------------------------------
//  Test mühendisi eklemeleri (2026-12-04)
// ---------------------------------------------------------------------
static void test_telnet_wont_do_dont_secenek_baytini_atlar() {
    TelnetReader r; telnetReset(r);
    // IAC WONT 'X', IAC DO 'Y', IAC DONT 'Z' — seçenek baytı yazdırılabilir olsa da satıra girmemeli
    const uint8_t in[] = {'a', 255, 252, 'X', 'b', 255, 253, 'Y', 'c', 255, 254, 'Z', 'd', '\n'};
    char out[64];
    feedAll(r, in, sizeof(in), out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("abcd|", out);
}

static void test_telnet_sb_disinda_iac_se_ve_parcali_besleme() {
    TelnetReader r; telnetReset(r);
    // IAC SE alt anlaşma dışında: 2 baytlık komut gibi atlanır
    const uint8_t a[] = {'x', 255, 240, 'y'};
    char out[64];
    feedAll(r, a, sizeof(a), out, sizeof(out));
    // IAC WILL bir okumanın sonunda, seçenek baytı sonrakinde gelir (TCP parçalanması)
    const uint8_t b1[] = {255, 251};
    const uint8_t b2[] = {'Q', 'z', '\n'};
    feedAll(r, b1, sizeof(b1), out, sizeof(out));
    feedAll(r, b2, sizeof(b2), out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("xyz|", out);
}

static void test_telnet_255_karakter_tasma_sayilmaz_256_sayilir() {
    TelnetReader r; telnetReset(r);
    for (int i = 0; i < TELNET_LINE_MAX - 1; i++) telnetFeed(r, 'A');
    TEST_ASSERT_EQUAL_INT(TELNET_LINE, telnetFeed(r, '\n'));
    TEST_ASSERT_FALSE(r.overflow);
    TEST_ASSERT_EQUAL_UINT32(TELNET_LINE_MAX - 1, strlen(r.line));

    for (int i = 0; i < TELNET_LINE_MAX; i++) telnetFeed(r, 'B');
    TEST_ASSERT_EQUAL_INT(TELNET_LINE, telnetFeed(r, '\n'));
    TEST_ASSERT_TRUE(r.overflow);
    TEST_ASSERT_EQUAL_UINT32(TELNET_LINE_MAX - 1, strlen(r.line));
}

// net.cpp yarım satırı yalnız '>' ya da "> " ile bitiyorsa clusterLineConfirmsLogin'e
// verir. Tam hâli reddedilen bir satırın ön eki oturumu doğrulamamalı; aksi hâlde
// ret ifadesi gelmeden CL_ONLINE'a geçilir ve geri dönülmez.
static void test_oturum_reddedilen_satirin_on_eki_dogrulamaz() {
    const char *full = "Hello TA1KE, sorry your login is not allowed here";
    TEST_ASSERT_FALSE(clusterLineConfirmsLogin(full, "TA1KE"));
    char part[80];
    for (size_t n = 1; n < strlen(full); n++) {
        bool endsPrompt = full[n - 1] == '>' || (n >= 2 && full[n - 1] == ' ' && full[n - 2] == '>');
        if (!endsPrompt) continue;   // net.cpp'nin denediği yerler
        memcpy(part, full, n); part[n] = '\0';
        TEST_ASSERT_FALSE_MESSAGE(clusterLineConfirmsLogin(part, "TA1KE"), part);
    }
}

// ---------------------------------------------------------------------
static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_spot_standart_dxspider_satiri);
    RUN_TEST(test_spot_skimmer_eki_ve_saatten_sonra_lokator);
    RUN_TEST(test_spot_alti_haneli_frekans_2m);
    RUN_TEST(test_spot_iki_noktaya_yapisik_mikrodalga_frekansi);
    RUN_TEST(test_spot_6m_ve_10m_bant_eslemesi);
    RUN_TEST(test_spot_uzun_cagri_isaretleri_kesilir_tasmaz);
    RUN_TEST(test_spot_saat_yoksa_cizgi_ve_tum_yorum);
    RUN_TEST(test_spot_yorumsuz_sadece_saat);
    RUN_TEST(test_spot_dx_son_belirtec);
    RUN_TEST(test_spot_yorumdaki_saat_benzeri_deger_son_saati_bozmaz);
    RUN_TEST(test_spot_uzun_yorum_35_karakterde_kesilir);
    RUN_TEST(test_spot_bozuk_ve_spot_olmayan_satirlar_reddedilir);
    RUN_TEST(test_bant_eslemesi_hf_ve_6m);
    RUN_TEST(test_bant_sinirlari_dahil);
    RUN_TEST(test_bant_eslemesi_630m_4m_2m_70cm);
    RUN_TEST(test_bant_disi_frekanslar_soru_isareti);
    RUN_TEST(test_solar_gercek_hamqsl_yaniti);
    RUN_TEST(test_solar_gecerlilik_kontrolu);
    RUN_TEST(test_solar_eksik_alanlar_varsayilanla_dolar);
    RUN_TEST(test_solar_meta_alanlara_dokunmaz);
    RUN_TEST(test_solar_sayisal_olmayan_deger_gecersiz_isaretlenir);
    RUN_TEST(test_solar_gercek_sifir_gecerli);
    RUN_TEST(test_solar_uzun_metinler_tampona_sigar);
    RUN_TEST(test_telnet_duz_satirlar_ve_cr);
    RUN_TEST(test_telnet_iac_komutlari_atlanir);
    RUN_TEST(test_telnet_iac_iac_veri_bayti);
    RUN_TEST(test_telnet_alt_anlasma_atlanir);
    RUN_TEST(test_telnet_uzun_satir_kesilir_sonraki_bozulmaz);
    RUN_TEST(test_telnet_yarim_satir_okunabilir);
    RUN_TEST(test_giris_istemi_algilama);
    RUN_TEST(test_oturum_dogrulama_istem_ve_karsilama);
    RUN_TEST(test_oturum_dogrulama_ret_ve_belirsiz);
    RUN_TEST(test_telnet_wont_do_dont_secenek_baytini_atlar);
    RUN_TEST(test_telnet_sb_disinda_iac_se_ve_parcali_besleme);
    RUN_TEST(test_telnet_255_karakter_tasma_sayilmaz_256_sayilir);
    RUN_TEST(test_oturum_reddedilen_satirin_on_eki_dogrulamaz);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() {
    delay(2000);   // seri monitörün bağlanmasını bekle
    runAll();
}
void loop() {}
#else
int main() { return runAll(); }
#endif
