//  phone_loc.cpp — bkz. phone_loc.h
#include <Arduino.h>
#include <esp_random.h>
#include "phone_loc.h"
#include "hamcalc.h"
#include "app_state.h"

static SemaphoreHandle_t s_mx = xSemaphoreCreateMutex();
static PlSession s_ses = {};
static uint32_t  s_seq = 0, s_acc = 0;
static double    s_lat = 0, s_lon = 0;

struct PlLock { PlLock() { xSemaphoreTake(s_mx, portMAX_DELAY); } ~PlLock() { xSemaphoreGive(s_mx); } };

bool phoneLocBegin(const char *ip, char *url, size_t n) {
    uint8_t rnd[PL_TOK_LEN];
    esp_fill_random(rnd, sizeof(rnd));
    PlLock l;
    plStart(s_ses, rnd, millis());
    if (plUrl(s_ses, ip, url, n)) return true;
    plStop(s_ses);
    return false;
}

void phoneLocCancel() { PlLock l; plStop(s_ses); }

PlResult phoneLocSubmit(const char *tok, const char *lat, const char *lon, const char *acc, char *locOut) {
    PlLock l;
    double la, lo;
    uint32_t ac;
    PlResult r = plSubmit(s_ses, millis(), tok, lat, lon, acc, la, lo, ac);
    if (r == PL_OK) {
        latLonToLoc(la, lo, locOut);
        settingsSetActiveLoc(locOut);        // önce konum, sonra sonuç: pencere eski değeri okumasın
        s_lat = la; s_lon = lo; s_acc = ac; s_seq++;
    }
    return r;
}

void phoneLocView(PhoneLocView &v) {
    PlLock l;
    uint32_t now = millis();
    v.live = plLive(s_ses, now);
    v.leftS = v.live ? (PL_TTL_MS - (now - s_ses.startMs)) / 1000 : 0;
    v.seq = s_seq; v.lat = s_lat; v.lon = s_lon; v.accM = s_acc;
}

// Telefonun GitHub sayfasından döndüğü yerel sayfa. Konum "#" bölümünde gelir.
const char PHONE_LOC_PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="tr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Panoya konum gönder</title>
<style>body{margin:0;background:#10151b;color:#dfe6ec;font:18px/1.5 system-ui,sans-serif}main{max-width:460px;margin:auto;padding:28px 20px}h1{font-size:24px}button{font:inherit;width:100%;min-height:52px;border:0;border-radius:8px;background:#1d6fa5;color:#fff}button:disabled{opacity:.5}p{color:#aebbc5}#d{color:#fff}</style></head>
<body><main><h1>Panoya ulaştın</h1><p id="k"></p><button id="b">Panoya gönder</button><p id="d" role="status"></p></main><script>
var q=new URLSearchParams(location.hash.slice(1)),b=document.getElementById("b"),d=document.getElementById("d"),k=document.getElementById("k");
history.replaceState(null,"","/konum");
if(!q.get("t")){b.disabled=true;k.textContent="Konum gelmedi. Panodaki kare kodu yeniden okut."}
else k.textContent="Enlem "+q.get("la")+", boylam "+q.get("lo")+" (yaklaşık "+q.get("ac")+" m)";
b.onclick=async function(){b.disabled=true;d.textContent="Gönderiliyor…";try{
var r=await fetch("/api/konum",{method:"POST",body:new URLSearchParams({tok:q.get("t"),lat:q.get("la"),lon:q.get("lo"),acc:q.get("ac")})}),j=await r.json();
if(r.ok)d.textContent="Tamam. Pano "+j.loc+" konumuna geçti"+(j.field?" (evden "+j.homeKm+" km)":" (evdesin)")+". Bu sayfayı kapatabilirsin.";
else{d.textContent=j.error;b.disabled=r.status!=400}}catch(e){d.textContent="Gönderilemedi. Yeniden dene.";b.disabled=false}}
</script></body></html>)HTML";
