// =====================================================================
//  lib/aprsmsg birim testleri (madde 32, 2026-12-11)
//    - alıcı eşleme (TA1KE / TA1KE-n kabul; TA1KEA, TA1KE1, TA1KEX-5 ret)
//    - satır çözümü, msgno ({NN, {NN}AA), ack/rej ve telemetri ayıklama
//    - metin süzgeci (font dışı -> '?', 67 karakter)
//    - tekrar eleme, ack hız sınırı, ack satırı, GÖNDERME İZNİ
//    - logresp (verified/unverified), passcode biçimi, mesaj listesi
// =====================================================================
#include <unity.h>
#include <string.h>
#include <stdio.h>
#include "aprsmsg.h"
#include "aprs.h"

void setUp() {}
void tearDown() {}

// ---------------- alıcı eşleme ----------------
static void test_alici_eslesme() {
    TEST_ASSERT_TRUE(amsgForMe("TA1KE    ", "TA1KE"));
    TEST_ASSERT_TRUE(amsgForMe("TA1KE-5  ", "TA1KE"));
    TEST_ASSERT_TRUE(amsgForMe("ta1ke-9", "TA1KE"));
    TEST_ASSERT_TRUE(amsgForMe("TA1KE-15 ", "ta1ke"));
    TEST_ASSERT_TRUE(amsgForMe("TA1KE-5", "TA1KE-9"));     // ayardaki SSID yok sayılır
    TEST_ASSERT_TRUE(amsgForMe("TA1KE", "TA1KE/P"));
    TEST_ASSERT_FALSE(amsgForMe("TA1KEA   ", "TA1KE"));
    TEST_ASSERT_FALSE(amsgForMe("TA1KE1   ", "TA1KE"));
    TEST_ASSERT_FALSE(amsgForMe("TA1KEX-5 ", "TA1KE"));
    TEST_ASSERT_FALSE(amsgForMe("TA1KE-   ", "TA1KE"));
    TEST_ASSERT_FALSE(amsgForMe("TA1KE-123", "TA1KE"));
    TEST_ASSERT_FALSE(amsgForMe("XTA1KE   ", "TA1KE"));
    TEST_ASSERT_FALSE(amsgForMe("TA1K     ", "TA1KE"));
    TEST_ASSERT_FALSE(amsgForMe("TA1KE    ", ""));
    TEST_ASSERT_FALSE(amsgForMe("TA1KE    ", nullptr));
    TEST_ASSERT_FALSE(amsgForMe("TA1KE-5  X", "TA1KE"));   // 9'dan uzun
    char b[AMSG_CALL_MAX];
    amsgBaseCall("ta1ke-9", b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("TA1KE", b);
    amsgBaseCall("TA1KE/P", b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("TA1KE", b);
    amsgBaseCall("TA;KE", b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("", b);
}

// ---------------- satır çözümü ----------------
static void test_cozum_numarali() {
    AmsgPacket m;
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC-9>APDR16,TCPIP*,qAC,T2TURKEY::TA1KE-5  :Merhaba nasilsin{42", m));
    TEST_ASSERT_EQUAL_STRING("TA2ABC-9", m.src);
    TEST_ASSERT_EQUAL_STRING("TA1KE-5", m.to);
    TEST_ASSERT_EQUAL_STRING("Merhaba nasilsin", m.text);
    TEST_ASSERT_EQUAL_STRING("42", m.msgno);
    TEST_ASSERT_FALSE(m.isAckRej);
    TEST_ASSERT_FALSE(m.isTelemetry);
    // Yeni biçim {NN}AA
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC>APRS,WIDE1-1,qAR,TA1X::ta1ke    :selam{AB}C1", m));
    TEST_ASSERT_EQUAL_STRING("TA1KE", m.to);
    TEST_ASSERT_EQUAL_STRING("selam", m.text);
    TEST_ASSERT_EQUAL_STRING("AB", m.msgno);
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC>APRS::TA1KE    :selam{AB}", m));
    TEST_ASSERT_EQUAL_STRING("AB", m.msgno);
    // Numarasız
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC>APRS::TA1KE    :numarasiz", m));
    TEST_ASSERT_EQUAL_STRING("", m.msgno);
    TEST_ASSERT_EQUAL_STRING("numarasiz", m.text);
    // Bozuk numara: metinde kalır, numarasız sayılır
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC>APRS::TA1KE    :a{123456", m));
    TEST_ASSERT_EQUAL_STRING("", m.msgno);
    TEST_ASSERT_EQUAL_STRING("a{123456", m.text);
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC>APRS::TA1KE    :a{1 2", m));
    TEST_ASSERT_EQUAL_STRING("", m.msgno);
    // CRLF kırpılır
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC>APRS::TA1KE    :x{7\r\n", m));
    TEST_ASSERT_EQUAL_STRING("7", m.msgno);
    TEST_ASSERT_EQUAL_STRING("x", m.text);
}

static void test_cozum_ack_rej_telemetri() {
    AmsgPacket m;
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC>APRS::TA1KE-5  :ack42", m));
    TEST_ASSERT_TRUE(m.isAckRej);
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC>APRS::TA1KE-5  :rej42", m));
    TEST_ASSERT_TRUE(m.isAckRej);
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC>APRS::TA1KE-5  :ackAB}C1", m));
    TEST_ASSERT_TRUE(m.isAckRej);
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC>APRS::TA1KE-5  :ack", m));
    TEST_ASSERT_FALSE(m.isAckRej);                     // numarasız "ack" düz metin
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC>APRS::TA1KE-5  :acknowledge me", m));
    TEST_ASSERT_FALSE(m.isAckRej);
    TEST_ASSERT_TRUE(amsgParseLine("TA2ABC>APRS::TA1KE-5  :ACK12", m));
    TEST_ASSERT_FALSE(m.isAckRej);                     // büyük harf ack değil
    TEST_ASSERT_TRUE(amsgParseLine("TA1KE-9>APRS::TA1KE-9  :PARM.Pil,Isi", m));
    TEST_ASSERT_TRUE(m.isTelemetry);
    TEST_ASSERT_TRUE(amsgParseLine("TA1KE-9>APRS::TA1KE-9  :EQNS.0,1,0", m));
    TEST_ASSERT_TRUE(m.isTelemetry);
}

static void test_cozum_red_ve_ucuncu_taraf() {
    AmsgPacket m;
    TEST_ASSERT_FALSE(amsgParseLine("TA2ABC>APRS:!4100.00N/02800.00E-", m));     // konum
    TEST_ASSERT_FALSE(amsgParseLine("TA2ABC>APRS::TA1KE:kisa", m));             // alıcı 9 değil
    TEST_ASSERT_FALSE(amsgParseLine("TA2ABC>APRS::TA1KE    x", m));
    TEST_ASSERT_FALSE(amsgParseLine("TA2ABC>APRS::         :bos alici", m));
    TEST_ASSERT_FALSE(amsgParseLine("TA2ABCDEFGH>APRS::TA1KE    :uzun kaynak", m));
    TEST_ASSERT_FALSE(amsgParseLine("TA2/ABC>APRS::TA1KE    :kotu kaynak", m));
    TEST_ASSERT_FALSE(amsgParseLine("bozuk satir", m));
    TEST_ASSERT_FALSE(amsgParseLine("", m));
    TEST_ASSERT_FALSE(amsgParseLine(nullptr, m));
    TEST_ASSERT_FALSE(amsgParseLine("TA2ABC>APRS::TA1K", m));                   // kesik
    // Üçüncü taraf: iç paketin göndereni kullanılır
    TEST_ASSERT_TRUE(amsgParseLine("TA3GW>APRS,TCPIP*:}TA2ABC>APRS,TCPIP,TA3GW*::TA1KE-7  :rf{5", m));
    TEST_ASSERT_EQUAL_STRING("TA2ABC", m.src);
    TEST_ASSERT_EQUAL_STRING("TA1KE-7", m.to);
    TEST_ASSERT_EQUAL_STRING("5", m.msgno);
    // İki kat iç içe çözülmez
    TEST_ASSERT_FALSE(amsgParseLine("A>B:}C>D:}E>F::TA1KE    :x", m));
}

// ---------------- metin süzgeci ----------------
static void test_suzgec() {
    char o[AMSG_TEXT_MAX];
    amsgSanitize("abc\x01\x7f" "d", 6, o, sizeof(o), 67);
    TEST_ASSERT_EQUAL_STRING("abc??d", o);
    // Türkçe harfler kalır (UTF-8), emoji ve Kiril '?'
    const char *tr = "\xC3\x87" "ay \xC4\x9F" "\xC4\xB0" "\xC5\x9F" " \xF0\x9F\x98\x80 \xD0\x96";
    amsgSanitize(tr, strlen(tr), o, sizeof(o), 67);
    TEST_ASSERT_EQUAL_STRING("\xC3\x87" "ay \xC4\x9F" "\xC4\xB0" "\xC5\x9F" " ? ?", o);
    // Bozuk UTF-8 baytları '?'
    amsgSanitize("a\xC3" "b\x80" "c", 5, o, sizeof(o), 67);
    TEST_ASSERT_EQUAL_STRING("a?b?c", o);
    amsgSanitize("\xC0\xAF", 2, o, sizeof(o), 67);               // aşırı uzun '/'
    TEST_ASSERT_EQUAL_STRING("??", o);
    // 67 karakter sınırı (Türkçe 2 bayt: tampon yeter)
    char in[200];
    for (int i = 0; i < 80; i++) { in[2 * i] = '\xC3'; in[2 * i + 1] = '\xBC'; }   // ü x 80
    amsgSanitize(in, 160, o, sizeof(o), 67);
    TEST_ASSERT_EQUAL(134, (int)strlen(o));
    // Küçük tampon: karakter ortasından kesilmez
    char s4[4];
    amsgSanitize("\xC3\xBC\xC3\xBC", 4, s4, sizeof(s4), 67);
    TEST_ASSERT_EQUAL_STRING("\xC3\xBC", s4);
    // Satırdan gelen metin de süzülür ve kısalır
    AmsgPacket m;
    char line[300];
    char longTxt[120];
    memset(longTxt, 'x', 100);
    longTxt[100] = 0;
    snprintf(line, sizeof(line), "TA2ABC>APRS::TA1KE    :%s{9", longTxt);
    TEST_ASSERT_TRUE(amsgParseLine(line, m));
    TEST_ASSERT_EQUAL(67, (int)strlen(m.text));
    TEST_ASSERT_EQUAL_STRING("9", m.msgno);
}

// ---------------- tekrar eleme ----------------
static void test_tekrar_eleme() {
    static AmsgDedup d;
    amsgDedupInit(d);
    bool nw;
    int a = amsgDedupSeen(d, "TA2ABC", "42", 100, &nw);
    TEST_ASSERT_TRUE(nw);
    int b = amsgDedupSeen(d, "TA2ABC", "42", 130, &nw);
    TEST_ASSERT_FALSE(nw);
    TEST_ASSERT_EQUAL(a, b);
    amsgDedupSeen(d, "TA2ABC-1", "42", 130, &nw);       // farklı gönderen
    TEST_ASSERT_TRUE(nw);
    amsgDedupSeen(d, "TA2ABC", "43", 130, &nw);         // farklı no
    TEST_ASSERT_TRUE(nw);
    amsgDedupSeen(d, "TA2ABC", "42", 100 + AMSG_DEDUP_TTL + 1, &nw);   // süresi doldu
    TEST_ASSERT_TRUE(nw);
    // Halka dolunca en eski düşer
    amsgDedupInit(d);
    char id[8];
    for (int i = 0; i < AMSG_DEDUP_N + 1; i++) {
        snprintf(id, sizeof(id), "%d", i);
        amsgDedupSeen(d, "X", id, 10, &nw);
    }
    amsgDedupSeen(d, "X", "0", 11, &nw);
    TEST_ASSERT_TRUE(nw);
    amsgDedupSeen(d, "X", "5", 11, &nw);
    TEST_ASSERT_FALSE(nw);
    // Numarasızda anahtar metin özeti
    AmsgPacket p1, p2;
    amsgParseLine("A>B::TA1KE    :ayni", p1);
    amsgParseLine("A>B::TA1KE    :farkli", p2);
    char k1[AMSG_ID_MAX], k2[AMSG_ID_MAX];
    amsgDedupKey(p1, k1);
    amsgDedupKey(p2, k2);
    TEST_ASSERT_EQUAL_CHAR('~', k1[0]);
    TEST_ASSERT_EQUAL(7, (int)strlen(k1));
    TEST_ASSERT_TRUE(strcmp(k1, k2) != 0);
    amsgParseLine("A>B::TA1KE    :ayni{12", p1);
    amsgDedupKey(p1, k1);
    TEST_ASSERT_EQUAL_STRING("12", k1);
}

// ---------------- hız sınırı ----------------
static void test_hiz_siniri() {
    static AmsgDedup d;
    AmsgRate r;
    amsgDedupInit(d);
    amsgRateInit(r);
    bool nw;
    int i = amsgDedupSeen(d, "TA2ABC", "1", 0, &nw);
    TEST_ASSERT_TRUE(amsgAckAllowed(r, d.e[i], 0));        // ilk kopya (saat 0 olsa da)
    TEST_ASSERT_FALSE(amsgAckAllowed(r, d.e[i], 10));      // 30 sn dolmadı
    TEST_ASSERT_FALSE(amsgAckAllowed(r, d.e[i], 29));
    TEST_ASSERT_TRUE(amsgAckAllowed(r, d.e[i], 30));       // tekrar kopya: yine ack
    // Genel sınır: 60 sn'de en çok 10
    amsgRateInit(r);
    char id[8];
    int ok = 0;
    for (int k = 0; k < 15; k++) {
        snprintf(id, sizeof(id), "m%d", k);
        int j = amsgDedupSeen(d, "TA2ABC", id, 1000, &nw);
        if (amsgAckAllowed(r, d.e[j], 1000 + (uint32_t)k)) ok++;
    }
    TEST_ASSERT_EQUAL(AMSG_ACK_PER_MIN, ok);
    int j = amsgDedupSeen(d, "TA2ABC", "yeni", 1059, &nw);
    TEST_ASSERT_FALSE(amsgAckAllowed(r, d.e[j], 1059));
    TEST_ASSERT_TRUE(amsgAckAllowed(r, d.e[j], 1060));     // ilk gönderim 60 sn önce
}

// ---------------- ack satırı + izin ----------------
static void test_ack_satiri() {
    char l[AMSG_LINE_MAX + 8];
    TEST_ASSERT_TRUE(amsgAckLine(l, sizeof(l), "TA1KE-5", "TA2ABC-9", "42"));
    TEST_ASSERT_EQUAL_STRING("TA1KE-5>APZTPN,TCPIP*::TA2ABC-9 :ack42", l);
    TEST_ASSERT_TRUE(amsgTxAllowed(l, "TA1KE"));
    TEST_ASSERT_TRUE(amsgAckLine(l, sizeof(l), "TA1KE", "TA2X", "AB"));
    TEST_ASSERT_EQUAL_STRING("TA1KE>APZTPN,TCPIP*::TA2X     :ackAB", l);
    TEST_ASSERT_TRUE(amsgTxAllowed(l, "TA1KE/P"));
    TEST_ASSERT_FALSE(amsgAckLine(l, sizeof(l), "TA1KE", "TA2X", ""));
    TEST_ASSERT_FALSE(amsgAckLine(l, sizeof(l), "TA1KE", "TA2X", "123456"));
    TEST_ASSERT_FALSE(amsgAckLine(l, sizeof(l), "TA1KE", "TA2X:", "1"));
    TEST_ASSERT_FALSE(amsgAckLine(l, sizeof(l), "TA1KE", "TA2ABCDEFG", "1"));
    TEST_ASSERT_FALSE(amsgAckLine(l, 10, "TA1KE", "TA2X", "1"));    // tampon küçük
}

static void test_gonderme_izni() {
    const char *C = "TA1KE";
    TEST_ASSERT_TRUE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::TA2ABC   :ack1", C));
    TEST_ASSERT_TRUE(amsgTxAllowed("TA1KE-15>APZ,TCPIP*::TA2ABC-12:ackZZ999", C));
    // Konum / durum / serbest mesaj / başka çağrı -> ASLA
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*:!4100.00N/02800.00E-", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*:>durum", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::TA2ABC   :merhaba", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::TA2ABC   :ack1 ek", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::TA2ABC   :ack123456", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::TA2ABC   :rej1", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::TA2ABC   :ack", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA2XYZ>APZTPN,TCPIP*::TA2ABC   :ack1", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KEA>APZTPN,TCPIP*::TA2ABC   :ack1", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE-123>APZTPN,TCPIP*::TA2ABC   :ack1", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("ta1ke>APZTPN,TCPIP*::TA2ABC   :ack1", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APRS,TCPIP*::TA2ABC   :ack1", C));     // TOCALL APZ değil
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPNX,TCPIP*::TA2ABC   :ack1", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,WIDE2-2::TA2ABC   :ack1", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::TA2ABC  :ack1", C));     // alıcı 8
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::TA2 ABC   :ack1", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::         :ack1", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::TA2ABC   :ack1\r\n", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::TA2ABC   :ack1\nTA1KE>APZ:!x", C));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::TA2ABC   :ack1", ""));
    TEST_ASSERT_FALSE(amsgTxAllowed("TA1KE>APZTPN,TCPIP*::TA2ABC   :ack1", nullptr));
    TEST_ASSERT_FALSE(amsgTxAllowed("", C));
    TEST_ASSERT_FALSE(amsgTxAllowed(nullptr, C));
    TEST_ASSERT_FALSE(amsgTxAllowed("user TA1KE pass 1 vers x", C));               // giriş satırı da değil
}

// ---------------- logresp + passcode ----------------
static void test_logresp() {
    char sv[32];
    TEST_ASSERT_EQUAL(1, amsgLogresp("# logresp TA1KE verified, server T2TURKEY", sv, sizeof(sv)));
    TEST_ASSERT_EQUAL_STRING("T2TURKEY", sv);
    TEST_ASSERT_EQUAL(0, amsgLogresp("# logresp TA1KE unverified, server T2X\r", sv, sizeof(sv)));
    TEST_ASSERT_EQUAL_STRING("T2X", sv);
    TEST_ASSERT_EQUAL(0, amsgLogresp("# logresp TA1KE verifiedX, server T2X", sv, sizeof(sv)));
    TEST_ASSERT_EQUAL(-1, amsgLogresp("# aprsc 2.1.14 11 Dec 2026", sv, sizeof(sv)));
    TEST_ASSERT_EQUAL(-1, amsgLogresp("TA2X>APRS::TA1KE    :# logresp X verified", sv, sizeof(sv)));
    TEST_ASSERT_EQUAL(-1, amsgLogresp(nullptr, sv, sizeof(sv)));
    TEST_ASSERT_EQUAL(1, amsgLogresp("# logresp TA1KE verified", nullptr, 0));
}

static void test_passcode_bicimi() {
    int v = -5;
    TEST_ASSERT_TRUE(amsgPassValid("0", &v));
    TEST_ASSERT_EQUAL(0, v);
    TEST_ASSERT_TRUE(amsgPassValid("32767", &v));
    TEST_ASSERT_EQUAL(32767, v);
    TEST_ASSERT_TRUE(amsgPassValid("00012", &v));
    TEST_ASSERT_EQUAL(12, v);
    TEST_ASSERT_FALSE(amsgPassValid("32768", &v));
    TEST_ASSERT_FALSE(amsgPassValid("-1", &v));
    TEST_ASSERT_FALSE(amsgPassValid("", &v));
    TEST_ASSERT_FALSE(amsgPassValid("123456", &v));
    TEST_ASSERT_FALSE(amsgPassValid("12a", &v));
    TEST_ASSERT_FALSE(amsgPassValid(" 12", &v));
    TEST_ASSERT_FALSE(amsgPassValid(nullptr, &v));
}

static void test_giris_satiri() {
    char lg[180];
    aprsLoginLineEx(lg, sizeof(lg), "TA1KE-9", 12345, 41.98, 28.54, 50, true);
    TEST_ASSERT_EQUAL_STRING("user TA1KE-9 pass 12345 vers TelsizPanosu 1.0 filter r/41.98/28.54/50 g/TA1KE*\r\n", lg);
    aprsLoginLineEx(lg, sizeof(lg), "ta1ke/p", -1, 41.98, 28.54, 50, true);
    TEST_ASSERT_EQUAL_STRING("user TA1KE pass -1 vers TelsizPanosu 1.0 filter r/41.98/28.54/50 g/TA1KE*\r\n", lg);
    aprsLoginLineEx(lg, sizeof(lg), "TA1KE", 40000, 41.98, 28.54, 50, false);    // geçersiz -> -1
    TEST_ASSERT_EQUAL_STRING("user TA1KE pass -1 vers TelsizPanosu 1.0 filter r/41.98/28.54/50\r\n", lg);
    aprsLoginLineEx(lg, sizeof(lg), "", 5, 41.98, 28.54, 50, true);               // N0CALL: g/ yok
    TEST_ASSERT_EQUAL_STRING("user N0CALL pass 5 vers TelsizPanosu 1.0 filter r/41.98/28.54/50\r\n", lg);
}

static void test_kip_metni() {
    TEST_ASSERT_EQUAL_STRING("Yalnız dinleme (passcode yok)", amsgModeText(false, 1));
    TEST_ASSERT_EQUAL_STRING("Passcode doğrulandı: mesajlara ack gönderilir", amsgModeText(true, 1));
    TEST_ASSERT_NOT_NULL(strstr(amsgModeText(true, 0), "ack yok"));
    TEST_ASSERT_NOT_NULL(strstr(amsgModeText(true, -1), "bekleniyor"));
}

// ---------------- mesaj listesi ----------------
static void test_liste() {
    static AmsgList l;
    amsgListInit(l);
    AmsgPacket m;
    char line[80];
    for (int i = 0; i < AMSG_LIST_N + 3; i++) {
        snprintf(line, sizeof(line), "TA2ABC>APRS::TA1KE-5  :mesaj %d{%d", i, i);
        TEST_ASSERT_TRUE(amsgParseLine(line, m));
        AmsgItem *it = amsgListAdd(l, m, 1000 + i);
        TEST_ASSERT_EQUAL(AMSG_ACK_NO, it->ack);
    }
    TEST_ASSERT_EQUAL(AMSG_LIST_N, l.n);
    TEST_ASSERT_EQUAL(AMSG_LIST_N + 3, (int)l.total);
    static AmsgItem out[AMSG_LIST_N];
    int n = amsgListCopy(l, out, AMSG_LIST_N);
    TEST_ASSERT_EQUAL(AMSG_LIST_N, n);
    char exp[24];
    snprintf(exp, sizeof(exp), "mesaj %d", AMSG_LIST_N + 2);
    TEST_ASSERT_EQUAL_STRING(exp, out[0].text);                 // en yeni önce
    TEST_ASSERT_EQUAL_STRING("mesaj 3", out[n - 1].text);
    TEST_ASSERT_EQUAL_STRING("TA1KE-5", out[0].to);
    TEST_ASSERT_NOT_NULL(amsgListFind(l, "TA2ABC", "10"));
    TEST_ASSERT_NULL(amsgListFind(l, "TA2ABC", "1"));             // düştü
    TEST_ASSERT_NULL(amsgListFind(l, "TA2ABC", ""));
    amsgParseLine("TA2ABC>APRS::TA1KE    :numarasiz", m);
    TEST_ASSERT_EQUAL(AMSG_ACK_NONE, amsgListAdd(l, m, 5)->ack);
    TEST_ASSERT_EQUAL(2, amsgListCopy(l, out, 2));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_alici_eslesme);
    RUN_TEST(test_cozum_numarali);
    RUN_TEST(test_cozum_ack_rej_telemetri);
    RUN_TEST(test_cozum_red_ve_ucuncu_taraf);
    RUN_TEST(test_suzgec);
    RUN_TEST(test_tekrar_eleme);
    RUN_TEST(test_hiz_siniri);
    RUN_TEST(test_ack_satiri);
    RUN_TEST(test_gonderme_izni);
    RUN_TEST(test_logresp);
    RUN_TEST(test_passcode_bicimi);
    RUN_TEST(test_giris_satiri);
    RUN_TEST(test_liste);
    RUN_TEST(test_kip_metni);
    return UNITY_END();
}
