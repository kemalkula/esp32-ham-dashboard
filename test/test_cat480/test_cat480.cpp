// =====================================================================
//  lib/cat480 birim testleri: izin listesi (yayına geçirme / güç / menü
//  komutları ASLA geçmez), komut üreticiler, akış çözücü (';' sınırları,
//  kesik satır, taşma, bozuk bayt), IF/FA/MD/ID çözümü, QSY uyarısı
//  (engel değil), spot için mod önerisi, biçimleme, seri hız.
// =====================================================================
#include <unity.h>
#include <string.h>
#include <stdio.h>
#include "cat480.h"

void setUp() {}
void tearDown() {}

// TS-480 IF yanıtı örneği (';' hariç 37 karakter). Hamlib kenwood.c indeksleri:
// frekans [2..12], TX [28], mod [29], VFO [30], split [32]
static void mkIF(char *b, const char *freq11, char tx, char mode, char vfo, char split) {
    // "IF" + frekans(11) + 5 boşluk + "+0000" + RIT XIT + bellek(3) + TX mod VFO tarama split ton tonno(2) kayma
    snprintf(b, 64, "IF%s     +000000000%c%c%c0%c0000", freq11, tx, mode, vfo, split);
}

// ---- 1. İzin listesi: tek kapı ----
static void test_izin_listesi_okuma_ve_ayar() {
    TEST_ASSERT_TRUE(catCmdAllowed("FA;"));
    TEST_ASSERT_TRUE(catCmdAllowed("MD;"));
    TEST_ASSERT_TRUE(catCmdAllowed("IF;"));
    TEST_ASSERT_TRUE(catCmdAllowed("ID;"));
    TEST_ASSERT_TRUE(catCmdAllowed("FA00014074000;"));
    TEST_ASSERT_TRUE(catCmdAllowed("FA00000030000;"));
    TEST_ASSERT_TRUE(catCmdAllowed("FA99999999999;"));
    const char *modes[] = {"MD1;", "MD2;", "MD3;", "MD4;", "MD5;", "MD6;", "MD7;", "MD9;"};
    for (const char *m : modes) TEST_ASSERT_TRUE_MESSAGE(catCmdAllowed(m), m);
}

static void test_izin_listesi_yasakli_komutlar() {
    // Yayına geçirme, güç, anten, menü, açma/kapama, otomatik bilgi, VFO B, bellek ...
    const char *bad[] = {
        "TX;", "TX0;", "TX1;", "TX2;", "RX;", "TX", "tx;",
        "PC100;", "PC005;", "PC;", "AN1;", "AN;", "EX0010000;", "EX;", "PS0;", "PS1;", "PS;",
        "AI0;", "AI1;", "AI2;", "AI;", "FB00014074000;", "FB;", "FR1;", "FT1;", "SP1;",
        "MC001;", "VX1;", "KY HELLO;", "KS020;", "SV;", "RT1;", "XT1;", "AC111;", "SR;",
        "MD0;", "MD8;", "MD10;", "MDA;", "MD;;", "MD",
        "FA0001407400;", "FA000140740000;", "FA0001407400A;", "FA 0014074000;", "FA-0014074000;",
        "fa00014074000;", "Fa;", "if;", "ID", "IF", ";", "", "  ;", "IF; ",
        "FA;TX;", "FA;TX1;", "IF;PS0;", "MD2;TX;", "FA00014074000;TX;", "TX;FA;",
        "FA00014074000\r;", "IF\n;", "ID;\n", "FA\x01;", "I\xC4\xB0;",
    };
    for (const char *b : bad) TEST_ASSERT_FALSE_MESSAGE(catCmdAllowed(b), b);
    TEST_ASSERT_FALSE(catCmdAllowed(nullptr));
    // çok uzun (sonunda ';' bile olsa)
    char lng[64];
    memset(lng, 'F', sizeof(lng) - 2);
    lng[sizeof(lng) - 2] = ';';
    lng[sizeof(lng) - 1] = 0;
    TEST_ASSERT_FALSE(catCmdAllowed(lng));
}

// Tüm 2 harfli komut + 0..3 karakter son ek uzayı: yalnız listedekiler geçer
static void test_izin_listesi_kaba_kuvvet() {
    const char alpha[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    const char tails[][5] = {"", "0", "1", "2", "9", "00", "01", "10", "000", "100", "020", " "};
    int passed = 0;
    char c[24];
    for (int i = 0; i < 26; i++)
        for (int j = 0; j < 26; j++)
            for (const auto &t : tails) {
                snprintf(c, sizeof(c), "%c%c%s;", alpha[i], alpha[j], t);
                bool ok = catCmdAllowed(c);
                if (!ok) continue;
                passed++;
                bool expected = !strcmp(c, "FA;") || !strcmp(c, "MD;") || !strcmp(c, "IF;") || !strcmp(c, "ID;") ||
                                !strcmp(c, "MD1;") || !strcmp(c, "MD2;") || !strcmp(c, "MD9;");
                TEST_ASSERT_TRUE_MESSAGE(expected, c);
                TEST_ASSERT_FALSE_MESSAGE(c[0] == 'T' && c[1] == 'X', c);
            }
    TEST_ASSERT_EQUAL_INT(7, passed);
}

// ---- 2. Komut üreticiler ----
static void test_komut_ureticiler() {
    char b[CAT_CMD_MAX];
    TEST_ASSERT_EQUAL_UINT(3, catBuildRead(CAT_RD_IF, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("IF;", b);
    TEST_ASSERT_EQUAL_UINT(3, catBuildRead(CAT_RD_ID, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("ID;", b);
    catBuildRead(CAT_RD_FA, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("FA;", b);
    catBuildRead(CAT_RD_MD, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("MD;", b);
    TEST_ASSERT_EQUAL_UINT(0, catBuildRead((CatRead)9, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("", b);

    TEST_ASSERT_EQUAL_UINT(14, catBuildSetFreq(14074000, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("FA00014074000;", b);
    catBuildSetFreq(7250000, b, sizeof(b));            // bant dışı (R1) ama ENGELLENMEZ
    TEST_ASSERT_EQUAL_STRING("FA00007250000;", b);
    catBuildSetFreq(4294967295u, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("FA04294967295;", b);
    TEST_ASSERT_EQUAL_UINT(0, catBuildSetFreq(0, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("", b);
    char small[10];
    TEST_ASSERT_EQUAL_UINT(0, catBuildSetFreq(14074000, small, sizeof(small)));   // sığmaz -> boş
    TEST_ASSERT_EQUAL_STRING("", small);

    TEST_ASSERT_EQUAL_UINT(4, catBuildSetMode(2, b, sizeof(b)));
    TEST_ASSERT_EQUAL_STRING("MD2;", b);
    TEST_ASSERT_EQUAL_UINT(0, catBuildSetMode(8, b, sizeof(b)));
    TEST_ASSERT_EQUAL_UINT(0, catBuildSetMode(0, b, sizeof(b)));
    TEST_ASSERT_EQUAL_UINT(0, catBuildSetMode(10, b, sizeof(b)));
    TEST_ASSERT_EQUAL_UINT(0, catBuildSetMode(2, nullptr, 0));
    // Üretilen her komut izin listesinde
    static const uint32_t hzs[] = {30000u, 1840000u, 14074000u, 50313000u, 60000000u, 145500000u};
    for (uint32_t hz : hzs) {
        TEST_ASSERT_TRUE(catBuildSetFreq(hz, b, sizeof(b)) > 0);
        TEST_ASSERT_TRUE(catCmdAllowed(b));
    }
}

static void test_mod_adlari() {
    TEST_ASSERT_EQUAL_STRING("LSB", catModeName(1));
    TEST_ASSERT_EQUAL_STRING("USB", catModeName(2));
    TEST_ASSERT_EQUAL_STRING("CW", catModeName(3));
    TEST_ASSERT_EQUAL_STRING("FM", catModeName(4));
    TEST_ASSERT_EQUAL_STRING("AM", catModeName(5));
    TEST_ASSERT_EQUAL_STRING("FSK", catModeName(6));
    TEST_ASSERT_EQUAL_STRING("CW-R", catModeName(7));
    TEST_ASSERT_EQUAL_STRING("FSK-R", catModeName(9));
    TEST_ASSERT_EQUAL_STRING("?", catModeName(0));
    TEST_ASSERT_EQUAL_STRING("?", catModeName(8));
    TEST_ASSERT_EQUAL_STRING("?", catModeName(200));
}

// ---- 3. Akış çözücü ----
static int feedAll(CatRx &rx, const char *s, size_t n, char frames[][CAT_FRAME_MAX + 1], int maxF, int *bad) {
    int nf = 0;
    char out[CAT_FRAME_MAX + 1];
    for (size_t i = 0; i < n; i++) {
        CatRxResult r = catRxFeed(rx, s[i], out, sizeof(out));
        if (r == CAT_RX_FRAME && nf < maxF) strcpy(frames[nf++], out);
        if (r == CAT_RX_BAD && bad) (*bad)++;
    }
    return nf;
}

static void test_akis_sinirlari() {
    CatRx rx;
    catRxInit(rx);
    char f[8][CAT_FRAME_MAX + 1];
    int bad = 0;
    const char s1[] = "FA00014074000;MD2;ID020;";
    TEST_ASSERT_EQUAL_INT(3, feedAll(rx, s1, strlen(s1), f, 8, &bad));
    TEST_ASSERT_EQUAL_STRING("FA00014074000", f[0]);
    TEST_ASSERT_EQUAL_STRING("MD2", f[1]);
    TEST_ASSERT_EQUAL_STRING("ID020", f[2]);
    TEST_ASSERT_EQUAL_INT(0, bad);

    // Kesik satır: iki parçada gelir, ';' gelmeden çerçeve yok
    catRxInit(rx);
    TEST_ASSERT_EQUAL_INT(0, feedAll(rx, "FA000140", 8, f, 8, &bad));
    TEST_ASSERT_EQUAL_INT(1, feedAll(rx, "74000;MD", 8, f, 8, &bad));
    TEST_ASSERT_EQUAL_STRING("FA00014074000", f[0]);
    TEST_ASSERT_EQUAL_INT(1, feedAll(rx, "3;", 2, f, 8, &bad));
    TEST_ASSERT_EQUAL_STRING("MD3", f[0]);

    // Boş çerçeveler ve CR/LF yok sayılır; hata yanıtı "?" çerçevedir
    catRxInit(rx);
    const char s2[] = ";;\r\nID020;\r\n?;";
    TEST_ASSERT_EQUAL_INT(2, feedAll(rx, s2, strlen(s2), f, 8, &bad));
    TEST_ASSERT_EQUAL_STRING("ID020", f[0]);
    TEST_ASSERT_EQUAL_STRING("?", f[1]);
    TEST_ASSERT_TRUE(catIsError(f[1]));
    TEST_ASSERT_FALSE(catIsError(f[0]));
}

static void test_akis_tasma_ve_bozuk_bayt() {
    CatRx rx;
    catRxInit(rx);
    char f[4][CAT_FRAME_MAX + 1];
    int bad = 0;
    // CAT_FRAME_MAX'tan uzun çöp, sonra geçerli çerçeve
    char big[200];
    memset(big, 'X', 150);
    big[150] = ';';
    strcpy(big + 151, "MD2;");
    TEST_ASSERT_EQUAL_INT(1, feedAll(rx, big, strlen(big), f, 4, &bad));
    TEST_ASSERT_EQUAL_STRING("MD2", f[0]);
    TEST_ASSERT_EQUAL_INT(1, bad);
    TEST_ASSERT_TRUE(rx.len <= CAT_FRAME_MAX);

    // Tam CAT_FRAME_MAX uzunluk kabul, +1 taşma
    catRxInit(rx);
    bad = 0;
    char ok[CAT_FRAME_MAX + 2];
    memset(ok, 'A', CAT_FRAME_MAX);
    ok[CAT_FRAME_MAX] = ';';
    TEST_ASSERT_EQUAL_INT(1, feedAll(rx, ok, CAT_FRAME_MAX + 1, f, 4, &bad));
    TEST_ASSERT_EQUAL_UINT(CAT_FRAME_MAX, strlen(f[0]));
    char over[CAT_FRAME_MAX + 3];
    memset(over, 'A', CAT_FRAME_MAX + 1);
    over[CAT_FRAME_MAX + 1] = ';';
    TEST_ASSERT_EQUAL_INT(0, feedAll(rx, over, CAT_FRAME_MAX + 2, f, 4, &bad));
    TEST_ASSERT_EQUAL_INT(1, bad);

    // Yazdırılamaz bayt (gürültü, yanlış baud): o çerçeve atılır, sonraki sağlam
    catRxInit(rx);
    bad = 0;
    const char noisy[] = "FA0001\x00\xff" "4074000;IF;";
    TEST_ASSERT_EQUAL_INT(1, feedAll(rx, noisy, sizeof(noisy) - 1, f, 4, &bad));
    TEST_ASSERT_EQUAL_STRING("IF", f[0]);
    TEST_ASSERT_EQUAL_INT(1, bad);

    // Çıktı tamponu küçükse BAD (taşma yok)
    catRxInit(rx);
    char tiny[4];
    for (const char *p = "FA00014074000"; *p; p++) catRxFeed(rx, *p, tiny, sizeof(tiny));
    TEST_ASSERT_EQUAL_INT(CAT_RX_BAD, catRxFeed(rx, ';', tiny, sizeof(tiny)));
    TEST_ASSERT_EQUAL_STRING("", tiny);
}

// ---- 4. Yanıt çözücüler ----
static void test_if_cozumu() {
    char b[64];
    CatStatus st;
    mkIF(b, "00014074000", '0', '2', '0', '0');
    TEST_ASSERT_EQUAL_UINT(37, strlen(b));
    TEST_ASSERT_TRUE(catParseIF(b, st));
    TEST_ASSERT_EQUAL_UINT32(14074000, st.hz);
    TEST_ASSERT_EQUAL_UINT8(2, st.mode);
    TEST_ASSERT_FALSE(st.tx);
    TEST_ASSERT_EQUAL_UINT8(0, st.vfo);
    TEST_ASSERT_FALSE(st.split);

    mkIF(b, "00007030000", '1', '3', '1', '1');
    TEST_ASSERT_TRUE(catParseIF(b, st));
    TEST_ASSERT_EQUAL_UINT32(7030000, st.hz);
    TEST_ASSERT_EQUAL_UINT8(3, st.mode);
    TEST_ASSERT_TRUE(st.tx);                  // yalnız gösterilir; firmware TX göndermez
    TEST_ASSERT_EQUAL_UINT8(1, st.vfo);
    TEST_ASSERT_TRUE(st.split);

    // Geçersiz: mod 8/0, TX '2', VFO '3', split 'x', harf frekans, kısa/uzun, yanlış önek
    const char *badCases[][5] = {
        {"00014074000", "0", "8", "0", "0"}, {"00014074000", "0", "0", "0", "0"},
        {"00014074000", "2", "2", "0", "0"}, {"00014074000", "0", "2", "3", "0"},
        {"00014074000", "0", "2", "0", "x"}, {"0001407400A", "0", "2", "0", "0"},
    };
    for (auto &c : badCases) {
        mkIF(b, c[0], c[1][0], c[2][0], c[3][0], c[4][0]);
        TEST_ASSERT_FALSE_MESSAGE(catParseIF(b, st), b);
    }
    mkIF(b, "00014074000", '0', '2', '0', '0');
    b[36] = 0;                                 // 36 karakter (kesik)
    TEST_ASSERT_FALSE(catParseIF(b, st));
    mkIF(b, "00014074000", '0', '2', '0', '0');
    strcat(b, "0");                            // 38 karakter
    TEST_ASSERT_FALSE(catParseIF(b, st));
    mkIF(b, "00014074000", '0', '2', '0', '0');
    b[0] = 'X';
    TEST_ASSERT_FALSE(catParseIF(b, st));
    TEST_ASSERT_FALSE(catParseIF(nullptr, st));
    TEST_ASSERT_FALSE(catParseIF("IF", st));
}

static void test_fa_md_id_cozumu() {
    uint32_t hz = 0;
    TEST_ASSERT_TRUE(catParseFA("FA00014074000", hz));
    TEST_ASSERT_EQUAL_UINT32(14074000, hz);
    TEST_ASSERT_TRUE(catParseFA("FA04294967295", hz));
    TEST_ASSERT_EQUAL_UINT32(4294967295u, hz);
    TEST_ASSERT_FALSE(catParseFA("FA04294967296", hz));   // uint32 taşması
    TEST_ASSERT_FALSE(catParseFA("FA99999999999", hz));
    TEST_ASSERT_FALSE(catParseFA("FA0001407400", hz));
    TEST_ASSERT_FALSE(catParseFA("FA000140740000", hz));
    TEST_ASSERT_FALSE(catParseFA("FB00014074000", hz));
    TEST_ASSERT_FALSE(catParseFA("FA0001407400 ", hz));
    TEST_ASSERT_FALSE(catParseFA(nullptr, hz));

    uint8_t m = 0;
    TEST_ASSERT_TRUE(catParseMD("MD9", m));
    TEST_ASSERT_EQUAL_UINT8(9, m);
    TEST_ASSERT_FALSE(catParseMD("MD8", m));
    TEST_ASSERT_FALSE(catParseMD("MD0", m));
    TEST_ASSERT_FALSE(catParseMD("MD", m));
    TEST_ASSERT_FALSE(catParseMD("MD22", m));
    TEST_ASSERT_FALSE(catParseMD("MDx", m));

    uint16_t id = 0;
    TEST_ASSERT_TRUE(catParseID("ID020", id));
    TEST_ASSERT_EQUAL_UINT16(CAT_TS480_ID, id);
    TEST_ASSERT_TRUE(catParseID("ID019", id));
    TEST_ASSERT_EQUAL_UINT16(19, id);
    TEST_ASSERT_FALSE(catParseID("ID20", id));
    TEST_ASSERT_FALSE(catParseID("ID0200", id));
    TEST_ASSERT_FALSE(catParseID("IDabc", id));
    TEST_ASSERT_FALSE(catParseID("?", id));
}

// ---- 5. QSY uyarısı: engel DEĞİL, yalnız metin ----
static void test_qsy_uyarisi() {
    TEST_ASSERT_EQUAL_INT(CAT_QSY_OK, catQsyCheck(14074000));
    TEST_ASSERT_EQUAL_INT(CAT_QSY_OK, catQsyCheck(3700000));      // TR ikincil tahsis
    TEST_ASSERT_EQUAL_INT(CAT_QSY_OK, catQsyCheck(7000000));      // alt uç dahil
    TEST_ASSERT_EQUAL_INT(CAT_QSY_OK, catQsyCheck(7200000));      // üst uç dahil
    TEST_ASSERT_EQUAL_INT(CAT_QSY_NOT_TR, catQsyCheck(1900000));  // R1 160 m, TR 1850'ye kadar
    TEST_ASSERT_EQUAL_INT(CAT_QSY_NOT_TR, catQsyCheck(52500000)); // R1 6 m 54'e kadar, TR 52'ye kadar
    TEST_ASSERT_EQUAL_INT(CAT_QSY_NOT_TR, catQsyCheck(70200000)); // 4 m: TR tahsisi yok
    TEST_ASSERT_EQUAL_INT(CAT_QSY_OUT_OF_BAND, catQsyCheck(7250000));   // R2'de yasal, R1 dışı
    TEST_ASSERT_EQUAL_INT(CAT_QSY_OUT_OF_BAND, catQsyCheck(11000000));
    TEST_ASSERT_EQUAL_INT(CAT_QSY_OUT_OF_BAND, catQsyCheck(27185000));  // CB
    TEST_ASSERT_EQUAL_INT(CAT_QSY_OUT_OF_BAND, catQsyCheck(0));
    TEST_ASSERT_EQUAL_STRING("", catQsyWarnText(CAT_QSY_OK));
    TEST_ASSERT_EQUAL_STRING("Türkiye tahsisi dışında. Bulunduğunuz ülkenin kurallarını kontrol edin.",
                             catQsyWarnText(CAT_QSY_NOT_TR));
    TEST_ASSERT_EQUAL_STRING("Amatör bant dışı. Yayın yapmadan önce yasal durumu kontrol edin.",
                             catQsyWarnText(CAT_QSY_OUT_OF_BAND));
    // Uyarı ne olursa olsun komut üretilebilir (kullanıcı kararı 2026-12-06)
    char b[CAT_CMD_MAX];
    TEST_ASSERT_TRUE(catBuildSetFreq(7250000, b, sizeof(b)) > 0);
    TEST_ASSERT_TRUE(catBuildSetFreq(11000000, b, sizeof(b)) > 0);
    // Cihaz aralığı (yasal değil, donanım)
    TEST_ASSERT_TRUE(catRigCanTune(30000));
    TEST_ASSERT_TRUE(catRigCanTune(60000000));
    TEST_ASSERT_FALSE(catRigCanTune(29999));
    TEST_ASSERT_FALSE(catRigCanTune(144300000));
}

static void test_spot_mod_onerisi() {
    TEST_ASSERT_EQUAL_UINT8(3, catModeForSpot(14025000, 1));    // CW
    TEST_ASSERT_EQUAL_UINT8(2, catModeForSpot(7074000, 4));     // FT8 -> USB (40 m'de bile)
    TEST_ASSERT_EQUAL_UINT8(2, catModeForSpot(3580000, 3));     // dijital -> USB
    TEST_ASSERT_EQUAL_UINT8(1, catModeForSpot(7150000, 2));     // 40 m SSB -> LSB
    TEST_ASSERT_EQUAL_UINT8(2, catModeForSpot(14250000, 2));    // 20 m SSB -> USB
    TEST_ASSERT_EQUAL_UINT8(2, catModeForSpot(5360000, 2));     // 60 m -> USB
    TEST_ASSERT_EQUAL_UINT8(4, catModeForSpot(29600000, 0));    // 10 m FM çağrı
    TEST_ASSERT_EQUAL_UINT8(3, catModeForSpot(14010000, 0));    // bilinmiyor + CW segmenti
    TEST_ASSERT_EQUAL_UINT8(1, catModeForSpot(7250000, 0));     // bant dışı, 10 MHz altı -> LSB
    TEST_ASSERT_EQUAL_UINT8(2, catModeForSpot(11000000, 2));    // bant dışı, üstü -> USB
    for (uint32_t hz = 1800000; hz < 54000000; hz += 37000)
        for (uint8_t k = 0; k <= 4; k++) TEST_ASSERT_TRUE(catModeValid(catModeForSpot(hz, k)));
}

static void test_bicim_ve_baud() {
    char b[24];
    catFmtFreq(14074000, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("14.074.000", b);
    catFmtFreq(1840500, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("1.840.500", b);
    catFmtFreq(50313000, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("50.313.000", b);
    catFmtFreq(0, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("-", b);
    char s[5];
    catFmtFreq(14074000, s, sizeof(s));                     // kırpılır, taşmaz
    TEST_ASSERT_EQUAL_UINT(4, strlen(s));

    TEST_ASSERT_TRUE(catBaudValid(9600));
    TEST_ASSERT_TRUE(catBaudValid(4800));
    TEST_ASSERT_TRUE(catBaudValid(115200));
    TEST_ASSERT_FALSE(catBaudValid(0));
    TEST_ASSERT_FALSE(catBaudValid(1200));
    TEST_ASSERT_FALSE(catBaudValid(9601));
    TEST_ASSERT_EQUAL_UINT32(9600, catBaudClamp(1234));
    TEST_ASSERT_EQUAL_UINT32(38400, catBaudClamp(38400));
    TEST_ASSERT_EQUAL_UINT32(CAT_BAUD_DEFAULT, 9600);
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_izin_listesi_okuma_ve_ayar);
    RUN_TEST(test_izin_listesi_yasakli_komutlar);
    RUN_TEST(test_izin_listesi_kaba_kuvvet);
    RUN_TEST(test_komut_ureticiler);
    RUN_TEST(test_mod_adlari);
    RUN_TEST(test_akis_sinirlari);
    RUN_TEST(test_akis_tasma_ve_bozuk_bayt);
    RUN_TEST(test_if_cozumu);
    RUN_TEST(test_fa_md_id_cozumu);
    RUN_TEST(test_qsy_uyarisi);
    RUN_TEST(test_spot_mod_onerisi);
    RUN_TEST(test_bicim_ve_baud);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
