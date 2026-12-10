// =====================================================================
//  aprsmsg.h — APRS mesajları ve alındı onayı (ack) (README "Sonraki
//              adımlar" 32). Saf C++ (Arduino'suz), test: test/test_aprsmsg
//
//  Kaynak: APRS Protocol Reference 1.0.1 bölüm 14 (mesaj, ack/rej),
//  APRS 1.1 eki "replyack" ({NN}AA biçimi), APRS-IS giriş/filtre belgeleri.
//
//  GÖNDERME SINIRI: kart APRS-IS'e YALNIZ ack gönderir. Gönderilecek her
//  satır amsgTxAllowed()'dan geçmek ZORUNDA; konum, serbest mesaj ya da
//  başka paket bu kalıba uymaz ve gönderilmez.
//
//  Passcode bu kodda HESAPLANMAZ; kullanıcı kendisi girer (amsgPassValid
//  yalnız biçimi denetler).
// =====================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>

#define AMSG_CALL_MAX   10      // "TA1ABC-15" + NUL
#define AMSG_ID_MAX     8       // msgno en çok 5 (+ numarasızda "~xxxxxx")
#define AMSG_TEXT_CHARS 67      // APRS mesaj metni en çok 67 karakter
#define AMSG_TEXT_MAX   (AMSG_TEXT_CHARS * 2 + 1)   // Türkçe harf 2 bayt
#define AMSG_TOCALL     "APZTPN" // deneysel TOCALL (APZxxx): Telsiz PaNosu
#define AMSG_LINE_MAX   64      // ack satırı (CRLF hariç) üst sınırı

struct AmsgPacket {
    char src[AMSG_CALL_MAX];     // gönderen (olduğu gibi, SSID dahil)
    char to[AMSG_CALL_MAX];      // alıcı: boşluklar kırpılmış, büyük harf
    char text[AMSG_TEXT_MAX];    // süzülmüş metin (UTF-8, font dışı -> '?')
    char msgno[6];               // boş = numarasız mesaj
    bool isAckRej;               // "ackNN" / "rejNN": mesaj olarak gösterilmez
    bool isTelemetry;            // PARM./UNIT./EQNS./BITS. tanımı: mesaj değil
};

// TNC2 satırı ("SRC>DEST,PATH::ALICI____:metin{NN"). Mesaj paketi ise true.
// Üçüncü taraf ('}') içindeki mesaj da çözülür (bir kat).
bool amsgParseLine(const char *line, AmsgPacket &m);

// Ayardaki çağrı -> temel çağrı (büyük harf, '/' ve '-SSID' atılır). "" olabilir.
void amsgBaseCall(const char *call, char *out, size_t n);
// Alıcı bize mi: (kırpılmış, büyük harf) TAM temel çağrı ya da "TEMEL-" +
// 1-2 harf/rakam SSID. TA1KEA, TA1KE1, TA1KEX-5, "TA1KE-" -> false.
bool amsgForMe(const char *addressee, const char *myCall);

// Metin süzgeci: UTF-8 çözülür; ekran fontunda olan (ASCII 0x20-0x7E,
// Türkçe harfler, ° ± ·) kalır, diğerleri ve bozuk bayt '?'. En çok
// maxChars karakter. out en az maxChars*2+1 bayt olmalı (n ile sınırlı).
void amsgSanitize(const char *in, size_t inLen, char *out, size_t n, int maxChars);

// ---- Tekrar eleme (gönderen + msgno; numarasızda metin özeti) ----
#define AMSG_DEDUP_N   32
#define AMSG_DEDUP_TTL 3600u    // sn: bu kadar eski kayıt "yeni" sayılır
struct AmsgSeen {
    char     src[AMSG_CALL_MAX];
    char     id[AMSG_ID_MAX];
    uint32_t firstS;            // ilk görülme (sn, tekdüze sayaç)
    uint32_t lastAckS;          // son ack (acked true ise geçerli)
    bool     used, acked;
};
struct AmsgDedup {
    AmsgSeen e[AMSG_DEDUP_N];
    int      next;
};
void amsgDedupInit(AmsgDedup &d);
// Mesajın tekrar anahtarı: msgno varsa o, yoksa "~" + metnin 24 bit özeti
void amsgDedupKey(const AmsgPacket &m, char out[AMSG_ID_MAX]);
// Kayıt indeksi döner (her zaman geçerli); *isNew: ilk kez (ya da süresi dolmuş)
int amsgDedupSeen(AmsgDedup &d, const char *src, const char *id, uint32_t nowS, bool *isNew);

// ---- Ack hız sınırı ----
#define AMSG_ACK_MIN_GAP_S 30   // aynı mesaja en sık 30 sn'de bir
#define AMSG_ACK_PER_MIN   10   // genel: 60 sn'de en çok 10 paket
struct AmsgRate {
    uint32_t t[AMSG_ACK_PER_MIN];
    int      n, head;
};
void amsgRateInit(AmsgRate &r);
// İzin varsa true döner ve gönderimi kaydeder (e.lastAckS, r).
bool amsgAckAllowed(AmsgRate &r, AmsgSeen &e, uint32_t nowS);

// ---- Ack satırı + gönderme izni ----
// "<from>>APZTPN,TCPIP*::<to 9 kar.>:ack<msgno>" (CRLF YOK). Geçersizse false.
bool amsgAckLine(char *out, size_t n, const char *from, const char *to, const char *msgno);
// Satır şu kalıba uyuyor mu (değilse GÖNDERİLMEZ):
//   ^<TEMEL>(-[A-Z0-9]{1,2})?>APZ[A-Z0-9]{0,3},TCPIP\*::<9 kar.>:ack[A-Za-z0-9]{1,5}$
// <TEMEL> = amsgBaseCall(myCall). CR/LF ya da başka bayt içeren satır reddedilir.
bool amsgTxAllowed(const char *line, const char *myCall);

// ---- APRS-IS giriş yanıtı ----
// "# logresp CALL verified, server T2X" -> 1, "unverified" -> 0, logresp değil -> -1.
// server: sunucu adı (bulunamazsa boş).
int amsgLogresp(const char *line, char *server, size_t n);

// Passcode biçimi: 1-5 rakam, 0..32767. Geçerliyse *out yazılır.
bool amsgPassValid(const char *s, int *out);

// ---- Son mesajlar listesi (en yeni üstte kopyalanır) ----
#define AMSG_LIST_N 20
enum AmsgAck : uint8_t { AMSG_ACK_NONE = 0, AMSG_ACK_NO = 1, AMSG_ACK_SENT = 2 };
struct AmsgItem {
    char    from[AMSG_CALL_MAX];
    char    to[AMSG_CALL_MAX];
    char    msgno[6];
    char    text[AMSG_TEXT_MAX];
    int64_t t;                  // epoch (0 = saat yok)
    uint8_t ack;                // AmsgAck: numarasız / gönderilmedi / gönderildi
};
struct AmsgList {
    AmsgItem it[AMSG_LIST_N];
    int      n, head;           // head: bir sonraki yazılacak yer
    uint32_t total;             // açılıştan beri gelen (yeni) mesaj
};
void amsgListInit(AmsgList &l);
AmsgItem *amsgListAdd(AmsgList &l, const AmsgPacket &m, int64_t t);
// Aynı gönderen + msgno'lu son kayıt (yoksa nullptr)
AmsgItem *amsgListFind(AmsgList &l, const char *from, const char *msgno);
int amsgListCopy(const AmsgList &l, AmsgItem *out, int max);   // en yeni önce

// Ekran/web durum metni (ack kipi). verified: -1 bilinmiyor, 0 hayır, 1 evet
const char *amsgModeText(bool passSet, int verified);
