// =====================================================================
//  lib/aprs birim testleri. Örnek paketler APRS101 (APRS Protocol
//  Reference 1.0.1) örneklerinden ve elle kodlanmış Mic-E vektörlerinden:
//   - "S32U6T"-benzeri Mic-E: 33°25.64'G 112°07.74'B, 20 kn, 251° (APRS101
//     bölüm 10'daki bilgi alanı "`(_fn\"Oj/")
//   - KN41GX yakını Mic-E: 41°58.75'K 28°32.40'D, 36 kn, 88°
//   - Sıkıştırılmış "/5L!!<*e7>7P[": 49°30'K 72°45'B, 88°, 36.2 kn (bölüm 9)
// =====================================================================
#include <unity.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "aprs.h"

void setUp() {}
void tearDown() {}

static const double MY_LAT = 41.979167, MY_LON = 28.541667;

static void test_sikistirilmamis() {
    AprsPacket p;
    TEST_ASSERT_TRUE(aprsParseLine("FROMCALL>APRS,WIDE2-1:!4903.50N/07201.75W-Test 001234", p));
    TEST_ASSERT_EQUAL_STRING("FROMCALL", p.src);
    TEST_ASSERT_DOUBLE_WITHIN(1e-5, 49.058333, p.lat);
    TEST_ASSERT_DOUBLE_WITHIN(1e-5, -72.029167, p.lon);
    TEST_ASSERT_EQUAL_CHAR('/', p.symTable);
    TEST_ASSERT_EQUAL_CHAR('-', p.symCode);
    TEST_ASSERT_EQUAL_STRING("Test 001234", p.comment);
    TEST_ASSERT_EQUAL(-1, p.course);
    TEST_ASSERT_EQUAL(-1, p.speedKmh);
    TEST_ASSERT_EQUAL(APRS_UNCOMP, p.fmt);
    TEST_ASSERT_FALSE(p.isObject);
    // Kerteriz/hız uzantısı ve SSID
    TEST_ASSERT_TRUE(aprsParseLine("TA1XYZ-9>APRS,TCPIP*,qAC,T2TURKIYE:=4903.50N/07201.75W>088/036 motor", p));
    TEST_ASSERT_EQUAL_STRING("TA1XYZ-9", p.src);
    TEST_ASSERT_EQUAL(88, p.course);
    TEST_ASSERT_EQUAL(67, p.speedKmh);                      // 36 kn
    TEST_ASSERT_EQUAL_STRING("motor", p.comment);
    // Zaman damgalı
    TEST_ASSERT_TRUE(aprsParseLine("X>APRS:@092345z4903.50N/07201.75W>088/036", p));
    TEST_ASSERT_DOUBLE_WITHIN(1e-5, 49.058333, p.lat);
    TEST_ASSERT_TRUE(aprsParseLine("X>APRS:/092345h4903.50S\\07201.75E&", p));
    TEST_ASSERT_DOUBLE_WITHIN(1e-5, -49.058333, p.lat);
    TEST_ASSERT_DOUBLE_WITHIN(1e-5, 72.029167, p.lon);
    TEST_ASSERT_EQUAL_CHAR('\\', p.symTable);
    // Konum belirsizliği (boşluk)
    TEST_ASSERT_TRUE(aprsParseLine("X>APRS:!4903.  N/07201.  W-", p));
    TEST_ASSERT_DOUBLE_WITHIN(1e-5, 49.05, p.lat);
}

static void test_sikistirilmis() {
    AprsPacket p;
    TEST_ASSERT_TRUE(aprsParseLine("TA1ABC>APRS:=/5L!!<*e7>7P[", p));
    TEST_ASSERT_DOUBLE_WITHIN(1e-4, 49.5, p.lat);
    TEST_ASSERT_DOUBLE_WITHIN(1e-4, -72.75, p.lon);
    TEST_ASSERT_EQUAL_CHAR('/', p.symTable);
    TEST_ASSERT_EQUAL_CHAR('>', p.symCode);
    TEST_ASSERT_EQUAL(88, p.course);
    TEST_ASSERT_EQUAL(67, p.speedKmh);                      // 36.2 kn
    TEST_ASSERT_EQUAL(APRS_COMP, p.fmt);
    // cs boş: hız/kerteriz yok; yorum
    TEST_ASSERT_TRUE(aprsParseLine("TA1ABC>APRS:!/5L!!<*e7>  [Merhaba", p));
    TEST_ASSERT_EQUAL(-1, p.course);
    TEST_ASSERT_EQUAL(-1, p.speedKmh);
    TEST_ASSERT_EQUAL_STRING("Merhaba", p.comment);
    // Geçersiz base-91 karakteri
    TEST_ASSERT_FALSE(aprsParseLine("TA1ABC>APRS:=/5L!~<*e7>7P[", p));
}

static void test_mic_e() {
    AprsPacket p;
    // Güney/Batı, boylam +100, 20 kn 251°, sembol jip
    TEST_ASSERT_TRUE(aprsParseLine("N0CALL>3325VT,WIDE1-1:`(_fn\"Oj/", p));
    TEST_ASSERT_DOUBLE_WITHIN(1e-5, -(33 + 25.64 / 60.0), p.lat);
    TEST_ASSERT_DOUBLE_WITHIN(1e-5, -(112 + 7.74 / 60.0), p.lon);
    TEST_ASSERT_EQUAL(37, p.speedKmh);                      // 20 kn
    TEST_ASSERT_EQUAL(251, p.course);
    TEST_ASSERT_EQUAL_CHAR('j', p.symCode);
    TEST_ASSERT_EQUAL_CHAR('/', p.symTable);
    TEST_ASSERT_EQUAL(APRS_MICE, p.fmt);
    // Kuzey/Doğu (KN41GX yakını), 36 kn 88°, araç, yorumda irtifa ve önek atılır
    TEST_ASSERT_TRUE(aprsParseLine("TA1XYZ-9>415X75-1,WIDE1-1,qAR,TA1DIGI:`8<DoXt>/]\"4V}Selam=", p));
    TEST_ASSERT_DOUBLE_WITHIN(1e-5, 41 + 58.75 / 60.0, p.lat);
    TEST_ASSERT_DOUBLE_WITHIN(1e-5, 28 + 32.40 / 60.0, p.lon);
    TEST_ASSERT_EQUAL(67, p.speedKmh);
    TEST_ASSERT_EQUAL(88, p.course);
    TEST_ASSERT_EQUAL_CHAR('>', p.symCode);
    TEST_ASSERT_EQUAL_STRING("Selam", p.comment);
    // Kısa/bozuk hedef ve bilgi alanı
    TEST_ASSERT_FALSE(aprsParseLine("X>415X7:`8<DoXt>/", p));
    TEST_ASSERT_FALSE(aprsParseLine("X>415X75:`8<Do", p));
    TEST_ASSERT_FALSE(aprsParseLine("X>41#X75:`8<DoXt>/", p));
}

static void test_nesne_oge_ucuncu_taraf() {
    AprsPacket p;
    TEST_ASSERT_TRUE(aprsParseLine("TA1KE>APRS:;LEADER   *092345z4903.50N/07201.75W>088/036", p));
    TEST_ASSERT_TRUE(p.isObject);
    TEST_ASSERT_EQUAL_STRING("LEADER", p.name);
    TEST_ASSERT_EQUAL_STRING("TA1KE", p.src);
    TEST_ASSERT_EQUAL(88, p.course);
    TEST_ASSERT_FALSE(aprsParseLine("TA1KE>APRS:;LEADER   _092345z4903.50N/07201.75W>", p));   // silinmiş
    TEST_ASSERT_TRUE(aprsParseLine("X>APRS:)AID #2!4903.50N/07201.75WA", p));
    TEST_ASSERT_EQUAL_STRING("AID#2", p.name);
    TEST_ASSERT_TRUE(p.isObject);
    TEST_ASSERT_TRUE(aprsParseLine("TA1KE>APRS:}N0CALL>APRS,TCPIP,TA1KE*:!4903.50N/07201.75W-", p));
    TEST_ASSERT_EQUAL_STRING("N0CALL", p.src);
    // İç içe üçüncü taraf tek seviye
    TEST_ASSERT_FALSE(aprsParseLine("A>B:}C>D:}E>F:!4903.50N/07201.75W-", p));
}

static void test_konum_olmayanlar() {
    AprsPacket p;
    TEST_ASSERT_FALSE(aprsParseLine("# aprsc 2.1.19-g730c5c0 6 Dec 2026 07:30:00 GMT T2TURKIYE", p));
    TEST_ASSERT_FALSE(aprsParseLine("X>APRS::TA1KE    :merhaba{1", p));          // mesaj
    TEST_ASSERT_FALSE(aprsParseLine("X>APRS:>durum metni", p));                  // durum
    TEST_ASSERT_FALSE(aprsParseLine("X>APRS:T#005,199,000,255,073,123,01101001", p));
    TEST_ASSERT_FALSE(aprsParseLine("X>APRS:$GPRMC,063909,A,3349.4302,N", p));
    TEST_ASSERT_FALSE(aprsParseLine("X>APRS:!4903.50Q/07201.75W-", p));          // N/S yok
    TEST_ASSERT_FALSE(aprsParseLine("X>APRS:!9903.50N/07201.75W-", p));          // enlem > 90
    TEST_ASSERT_FALSE(aprsParseLine("X>APRS:!4903.50N/07201", p));               // kısa
    TEST_ASSERT_FALSE(aprsParseLine("bozuk satır", p));
    TEST_ASSERT_FALSE(aprsParseLine("", p));
    TEST_ASSERT_FALSE(aprsParseLine(nullptr, p));
    TEST_ASSERT_FALSE(aprsParseLine(">APRS:!4903.50N/07201.75W-", p));           // gönderen yok
    TEST_ASSERT_FALSE(aprsParseLine("COKUZUNCAGRI1>APRS:!4903.50N/07201.75W-", p));
    // Yorumda kontrol karakteri / UTF-8 atılır
    TEST_ASSERT_TRUE(aprsParseLine("X>APRS:!4903.50N/07201.75W-a\x01" "b\xC3\xBC" "c", p));
    TEST_ASSERT_EQUAL_STRING("abc", p.comment);
}

static void test_semboller_ve_cagri() {
    TEST_ASSERT_EQUAL_STRING("Araç", aprsSymbolName('/', '>'));
    TEST_ASSERT_EQUAL_STRING("Motosiklet", aprsSymbolName('/', '<'));
    TEST_ASSERT_EQUAL_STRING("Ev", aprsSymbolName('/', '-'));
    TEST_ASSERT_EQUAL_STRING("Röle", aprsSymbolName('/', 'r'));
    TEST_ASSERT_EQUAL_STRING("Digi", aprsSymbolName('\\', '#'));
    TEST_ASSERT_EQUAL_STRING("Meteo", aprsSymbolName('/', '_'));
    TEST_ASSERT_EQUAL_STRING("Diğer", aprsSymbolName('/', '~'));
    TEST_ASSERT_TRUE(aprsSameBase("TA1KE-9", "ta1ke"));
    TEST_ASSERT_TRUE(aprsSameBase("TA1KE", "TA1KE-15"));
    TEST_ASSERT_FALSE(aprsSameBase("TA1KEX", "TA1KE"));
    TEST_ASSERT_FALSE(aprsSameBase("", ""));
    TEST_ASSERT_TRUE(aprsWatchContains("TA2ABC, TA1KE", "TA1KE-9"));
    TEST_ASSERT_TRUE(aprsWatchContains("TA2ABC,TA1KE-9", "TA1KE-9"));
    TEST_ASSERT_FALSE(aprsWatchContains("TA2ABC,TA1KE-9", "TA1KE-7"));
    TEST_ASSERT_FALSE(aprsWatchContains("TA2ABC", "TA2AB"));
    TEST_ASSERT_FALSE(aprsWatchContains("", "TA1KE"));
    TEST_ASSERT_TRUE(aprsWatchListValid("TA1KE, TA2ABC-9"));
    TEST_ASSERT_TRUE(aprsWatchListValid(""));
    TEST_ASSERT_FALSE(aprsWatchListValid("TA1KE;rm"));
    TEST_ASSERT_FALSE(aprsWatchListValid("T\xC3\x9C"));
    char longl[80];
    memset(longl, 'A', 64);
    longl[64] = 0;
    TEST_ASSERT_FALSE(aprsWatchListValid(longl));
    char lg[140];
    aprsLoginLine(lg, sizeof(lg), "TA1KE/P", MY_LAT, MY_LON, 50);
    TEST_ASSERT_EQUAL_STRING("user TA1KE pass -1 vers TelsizPanosu 1.0 filter r/41.98/28.54/50\r\n", lg);
    aprsLoginLine(lg, sizeof(lg), "", MY_LAT, MY_LON, 9999);
    TEST_ASSERT_EQUAL_STRING("user N0CALL pass -1 vers TelsizPanosu 1.0 filter r/41.98/28.54/500\r\n", lg);
}

static AprsPacket mk(const char *call, double dLatKm, int16_t spd) {
    AprsPacket p;
    memset(&p, 0, sizeof(p));
    strcpy(p.src, call);
    strcpy(p.name, call);
    p.lat = MY_LAT + dLatKm / 111.195;
    p.lon = MY_LON;
    p.symTable = '/';
    p.symCode = '>';
    p.speedKmh = spd;
    p.course = -1;
    return p;
}

static void test_tablo_mesafe_sira_eskime() {
    static AprsTable t;
    aprsTableInit(t);
    AprsPacket a = mk("TA1AAA", 20, 0), b = mk("TA1BBB", 5, 0), c = mk("TA1CCC", 12, 30);
    TEST_ASSERT_EQUAL(0, aprsUpsert(t, a, MY_LAT, MY_LON, 1000));
    TEST_ASSERT_EQUAL(1, aprsUpsert(t, b, MY_LAT, MY_LON, 1100));
    TEST_ASSERT_EQUAL(2, aprsUpsert(t, c, MY_LAT, MY_LON, 1200));
    TEST_ASSERT_EQUAL(0, aprsUpsert(t, a, MY_LAT, MY_LON, 1300));   // güncelleme
    TEST_ASSERT_EQUAL(3, t.n);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 20.0f, t.st[0].km);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 0.0f, t.st[0].brg);              // kuzey
    TEST_ASSERT_FALSE(t.st[0].moving);
    TEST_ASSERT_TRUE(t.st[2].moving);                                // hız > 0
    uint8_t idx[8];
    TEST_ASSERT_EQUAL(3, aprsSorted(t, idx, 8, true));
    TEST_ASSERT_EQUAL_STRING("TA1BBB", t.st[idx[0]].call);
    TEST_ASSERT_EQUAL_STRING("TA1CCC", t.st[idx[1]].call);
    TEST_ASSERT_EQUAL_STRING("TA1AAA", t.st[idx[2]].call);
    TEST_ASSERT_EQUAL(3, aprsSorted(t, idx, 8, false));
    TEST_ASSERT_EQUAL_STRING("TA1AAA", t.st[idx[0]].call);           // en yeni duyulan
    TEST_ASSERT_EQUAL(2, aprsSorted(t, idx, 2, true));
    // Konum değişti (sabit hız 0): hareketli
    AprsPacket a2 = mk("TA1AAA", 19, 0);
    aprsUpsert(t, a2, MY_LAT, MY_LON, 1400);
    TEST_ASSERT_TRUE(t.st[0].moving);
    // Eskime: 60 dk
    TEST_ASSERT_EQUAL(2, aprsExpire(t, 1100 + 3600 + 200, 3600));    // BBB (1100) ve CCC (1200)
    TEST_ASSERT_EQUAL(1, t.n);
    TEST_ASSERT_EQUAL_STRING("TA1AAA", t.st[0].call);
    // Tablo dolunca en eski çıkar
    aprsTableInit(t);
    char cs[12];
    for (int i = 0; i < APRS_MAX_ST + 1; i++) {
        snprintf(cs, sizeof(cs), "TA%dX", i);
        AprsPacket q = mk(cs, 1, 0);
        aprsUpsert(t, q, MY_LAT, MY_LON, 100 + i);
    }
    TEST_ASSERT_EQUAL(APRS_MAX_ST, t.n);
    for (int i = 0; i < t.n; i++) TEST_ASSERT_TRUE(strcmp(t.st[i].call, "TA0X") != 0);
}

static void test_yaklasma_alarmi() {
    static AprsTable t;
    aprsTableInit(t);
    AprsAlarmCfg c = {10, 1800, false, true, "TA1KE", ""};
    // İlk kez dışarıda: alarm yok
    AprsPacket p = mk("TA2ABC-9", 20, 50);
    int i = aprsUpsert(t, p, MY_LAT, MY_LON, 1000);
    TEST_ASSERT_FALSE(aprsAlarmCheck(t.st[i], true, c, 1000));
    // Yarıçapa girdi: alarm
    p = mk("TA2ABC-9", 8, 50);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 1100);
    TEST_ASSERT_TRUE(aprsAlarmCheck(t.st[i], false, c, 1100));
    // İçeride kalıyor: tekrar yok
    p = mk("TA2ABC-9", 6, 50);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 1200);
    TEST_ASSERT_FALSE(aprsAlarmCheck(t.st[i], false, c, 1200));
    // Çıktı, 10 dk sonra yeniden girdi: bekleme süresi (30 dk) dolmadı
    p = mk("TA2ABC-9", 15, 50);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 1300);
    TEST_ASSERT_FALSE(aprsAlarmCheck(t.st[i], false, c, 1300));
    p = mk("TA2ABC-9", 9, 50);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 1700);
    TEST_ASSERT_FALSE(aprsAlarmCheck(t.st[i], false, c, 1700));
    // Çık-gir, bekleme doldu
    p = mk("TA2ABC-9", 15, 50);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 2800);
    aprsAlarmCheck(t.st[i], false, c, 2800);
    p = mk("TA2ABC-9", 9, 50);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 2950);
    TEST_ASSERT_TRUE(aprsAlarmCheck(t.st[i], false, c, 2950));
    // İlk kez içeride: sabit istasyon alarm vermez, hareketli verir
    p = mk("TA3EV", 3, 0);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 3000);
    TEST_ASSERT_FALSE(aprsAlarmCheck(t.st[i], true, c, 3000));
    p = mk("TA3ARAC-7", 3, 40);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 3000);
    TEST_ASSERT_TRUE(aprsAlarmCheck(t.st[i], true, c, 3000));
    // Kendi çağrımız (SSID'li) hariç
    p = mk("TA1KE-9", 3, 40);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 3000);
    TEST_ASSERT_FALSE(aprsAlarmCheck(t.st[i], true, c, 3000));
    // İzleme listesi: listede olmayan alarm vermez
    AprsAlarmCfg w = {10, 1800, false, true, "TA1KE", "TA4WATCH"};
    p = mk("TA5OTHER", 3, 40);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 3000);
    TEST_ASSERT_FALSE(aprsAlarmCheck(t.st[i], true, w, 3000));
    p = mk("TA4WATCH-9", 3, 40);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 3000);
    TEST_ASSERT_TRUE(aprsAlarmCheck(t.st[i], true, w, 3000));
    // Yalnız hareket edenler: sabit giren alarm vermez
    AprsAlarmCfg m = {10, 1800, true, true, "TA1KE", ""};
    p = mk("TA6SABIT", 20, 0);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 3000);
    aprsAlarmCheck(t.st[i], true, m, 3000);
    // Konum 100 m'den fazla değişti -> hareketli sayılır; bu yüzden aynı yere "girmeyi" sabit tutmak için
    // hız 0 ve konum aynı: dışarıda kalır, alarm yok
    TEST_ASSERT_FALSE(aprsAlarmCheck(t.st[i], false, m, 3010));
    // Alarm yarıçapı 0 = kapalı
    AprsAlarmCfg off = {0, 1800, false, true, "TA1KE", ""};
    p = mk("TA7YAKIN", 1, 40);
    i = aprsUpsert(t, p, MY_LAT, MY_LON, 3000);
    TEST_ASSERT_FALSE(aprsAlarmCheck(t.st[i], true, off, 3000));
    // Sınırlar
    TEST_ASSERT_EQUAL(5, aprsClampRad(0));
    TEST_ASSERT_EQUAL(500, aprsClampRad(5000));
    TEST_ASSERT_EQUAL(0, aprsClampAl(-1));
    TEST_ASSERT_EQUAL(100, aprsClampAl(1000));
    TEST_ASSERT_EQUAL(1, aprsClampCd(0));
    TEST_ASSERT_EQUAL(240, aprsClampCd(999));
    TEST_ASSERT_EQUAL(10, aprsClampAge(1));
    TEST_ASSERT_EQUAL(180, aprsClampAge(999));
}

// test-muhendisi 2026-12-06: sınır bulguları
static bool printableAscii(const char *s) {
    for (; *s; ++s) if ((unsigned char)*s < 0x21 || (unsigned char)*s > 0x7E) return false;
    return true;
}

static void test_tm_enlem_boylam_ust_sinir() {
    AprsPacket p;
    // 90° + dakika ya da 180° + dakika geçersiz konumdur (bölüm 8)
    TEST_ASSERT_FALSE(aprsParseLine("X>APRS:!9030.00N/07201.75W-", p));
    TEST_ASSERT_FALSE(aprsParseLine("X>APRS:!4903.50N/18030.00W-", p));
    // Tam sınır geçerli
    TEST_ASSERT_TRUE(aprsParseLine("X>APRS:!9000.00N/18000.00W-", p));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 90.0, p.lat);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -180.0, p.lon);
}

static void test_tm_cagri_ve_nesne_adi_yazdirilabilir() {
    AprsPacket p;
    // Nesne adında kontrol / UTF-8 baytları: ekrana (LVGL) ve JSON'a gitmeden atılır
    TEST_ASSERT_TRUE(aprsParseLine("TA1KE>APRS:;AB\x01\xC3\xBC" "C   *092345z4903.50N/07201.75W>", p));
    TEST_ASSERT_TRUE(printableAscii(p.name));
    TEST_ASSERT_EQUAL_STRING("ABC", p.name);
    TEST_ASSERT_TRUE(aprsParseLine("T\xC3\xBC" "1A>APRS:!4903.50N/07201.75W-", p));
    TEST_ASSERT_TRUE(printableAscii(p.src));
    TEST_ASSERT_EQUAL_STRING("T1A", p.src);
}

static int runAll() {
    UNITY_BEGIN();
    RUN_TEST(test_tm_enlem_boylam_ust_sinir);
    RUN_TEST(test_tm_cagri_ve_nesne_adi_yazdirilabilir);
    RUN_TEST(test_sikistirilmamis);
    RUN_TEST(test_sikistirilmis);
    RUN_TEST(test_mic_e);
    RUN_TEST(test_nesne_oge_ucuncu_taraf);
    RUN_TEST(test_konum_olmayanlar);
    RUN_TEST(test_semboller_ve_cagri);
    RUN_TEST(test_tablo_mesafe_sira_eskime);
    RUN_TEST(test_yaklasma_alarmi);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>
void setup() { delay(2000); runAll(); }
void loop() {}
#else
int main() { return runAll(); }
#endif
