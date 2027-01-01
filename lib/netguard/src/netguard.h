// =====================================================================
//  netguard.h — İnternet çekiminde gövde inerken sessizlik ve toplam süre
//  sınırı (saf mantık, test/test_netguard). Kullanan: src/net.cpp GuardSink
//  (hava, TLE, solar, yarışma takvimi).
// =====================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

#define NG_SILENCE_MS  15000u    // bu kadar süre hiç bayt gelmezse vazgeç
#define NG_TOTAL_MS   120000u    // gövdenin tamamı için üst sınır

struct NetGuard {
    uint32_t t0 = 0, lastRx = 0;
};

// Süre gövdeden başlar (bağlantı ve TLS el sıkışması sayılmaz)
inline void ngStart(NetGuard &g, uint32_t now) { g.t0 = g.lastRx = now; }

// n bayt geldi (0 = veri bekleniyor). false: sınır aşıldı, çekimi bırak.
// Farklar uint32_t: millis() başa sarınca da doğru.
inline bool ngAlive(NetGuard &g, uint32_t now, size_t n) {
    if (n) g.lastRx = now;
    return now - g.lastRx <= NG_SILENCE_MS && now - g.t0 <= NG_TOTAL_MS;
}

// Uzunluğu bildirilmeyen gövde: bağlantı kapanınca biter. HTTPClient bu durumda
// veri beklerken sink'i hiç çağırmaz (sınırlar işlemez, susan sunucuda döngü
// bitmez); burada bekleyişte de write(b, 0) çağrılır. Dönen: bayt ya da -1.
template <class Conn, class Client, class Sink>
int ngPumpToClose(Conn &conn, Client &client, Sink &sink) {
    uint8_t b[512];
    int total = 0;
    while (conn.connected()) {
        const int av = client.available();
        const size_t n = av > 0 ? client.readBytes(b, av < (int)sizeof(b) ? (size_t)av : sizeof(b)) : 0;
        if (sink.write(b, n) != n || sink.getWriteError()) return -1;
        total += (int)n;
    }
    return total;
}
