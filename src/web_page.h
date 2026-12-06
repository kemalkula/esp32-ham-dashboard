// =====================================================================
//  web_page.h — Web panelinin tek sayfası (HTML + CSS + JS, UTF-8, flash'ta)
//  Sıkıştırılmadı (~14 KB): düzenlemesi kolay kalsın; yerel ağda hızlı.
// =====================================================================
#pragma once
#include <pgmspace.h>

static const char WEB_PAGE_HTML[] PROGMEM = R"HTMLPAGE(<!DOCTYPE html>
<html lang="tr"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Telsiz Panosu</title>
<style>
:root{--bg:#0b0f14;--pn:#161c24;--tx:#e6edf3;--dim:#8b98a5;--ac:#4fc3f7;--good:#2e9e44;--fair:#c99a06;--poor:#c62828;--ln:#263039}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--tx);font:15px/1.4 system-ui,Segoe UI,Roboto,sans-serif}
header{display:flex;flex-wrap:wrap;gap:8px 16px;align-items:center;padding:10px 14px;background:#10161d}
header b{color:var(--ac);font-size:20px}#hutc{font-size:20px}#hst{margin-left:auto;color:var(--dim)}
nav{display:flex;overflow-x:auto;background:#10161d;border-bottom:1px solid var(--ln)}
nav button{flex:1;min-width:92px;padding:12px 8px;background:none;border:0;color:var(--dim);font-size:15px;border-bottom:3px solid transparent}
nav button.on{color:var(--tx);border-bottom-color:var(--ac)}
main{padding:12px;max-width:1100px;margin:auto}section{display:none}section.on{display:block}
.card{background:var(--pn);border-radius:10px;padding:12px;margin-bottom:10px}
.grid{display:grid;gap:10px;grid-template-columns:repeat(auto-fit,minmax(150px,1fr))}
.big{font-size:42px;font-variant-numeric:tabular-nums}.dim{color:var(--dim)}.ac{color:var(--ac)}
.tile{text-align:center}.tile .v{font-size:34px}
table{width:100%;border-collapse:collapse;font-size:14px}th,td{padding:6px 5px;border-bottom:1px solid var(--ln);text-align:left;vertical-align:top}
th{color:var(--dim);font-weight:600;position:sticky;top:0;background:var(--pn)}
.scroll{overflow-x:auto}
input,select,button.b{background:#0f141a;color:var(--tx);border:1px solid var(--ln);border-radius:6px;padding:8px;font-size:15px}
button.b{cursor:pointer;background:#1565c0;border:0}button.b.red{background:#8e2424}button.b.grn{background:#2e7d32}
label{display:block;margin:6px 0 2px;color:var(--dim)}.row{display:flex;flex-wrap:wrap;gap:8px;align-items:end}
.c-Good{background:var(--good)}.c-Fair{background:var(--fair)}.c-Poor{background:var(--poor)}
.cond{border-radius:6px;padding:4px 8px;text-align:center}
.wx{display:grid;gap:12px;grid-template-columns:repeat(auto-fit,minmax(210px,1fr));align-items:start}.wxh{display:grid;grid-template-columns:repeat(4,1fr);gap:6px;text-align:center}.wxi{font-size:40px;margin-right:8px;vertical-align:-4px}.wxe{font-size:22px;line-height:28px}
#msg{position:fixed;left:50%;bottom:14px;transform:translateX(-50%);background:#263039;padding:8px 14px;border-radius:8px;display:none}
</style></head><body>
<header><b id="hcall">-</b><span id="hutc">--:-- UTC</span><span id="hst"></span></header>
<nav id="tabs"><button data-t="saat" class="on">Saat</button><button data-t="yay">Yayılım</button><button data-t="dx">DX Cluster</button><button data-t="bp">Bant Planı</button><button data-t="sat">Uydu</button><button data-t="aprs">APRS</button><button data-t="set">Ayarlar</button></nav>
<main>
<section id="saat" class="on">
 <div class="grid"><div class="card tile"><div class="dim">UTC</div><div class="big ac" id="cu">--:--:--</div><div class="dim" id="cud"></div></div>
 <div class="card tile"><div class="dim" id="tzl">TA</div><div class="big" id="cl">--:--:--</div><div class="dim" id="cld"></div></div></div>
 <div class="card"><div id="sun" class="dim">Güneş bilgisi bekleniyor…</div></div>
 <div class="card"><div class="dim" style="margin-bottom:6px">Hava durumu</div><div id="wx" class="dim">Bekleniyor…</div></div>
 <div class="card"><div class="dim" style="margin-bottom:6px">Son bildirimler (uydu hatırlatması, APRS yaklaşma alarmı)</div><div id="nfl" class="dim">Bildirim yok</div></div>
</section>
<section id="sat">
 <div class="card dim" id="satst">Bekleniyor…</div>
 <div class="card scroll"><table><thead><tr><th>Uydu</th><th>AOS (TA)</th><th>LOS</th><th>Süre</th><th>Tepe</th><th>Yön (AOS › tepe › LOS)</th><th>Hatırlatma</th></tr></thead><tbody id="satb"></tbody></table></div>
 <div class="card"><h3>Yerli GEO uydular (çanak yönü)</h3><table><thead><tr><th>Uydu</th><th>Yörünge</th><th>Azimut</th><th>Yükseklik</th></tr></thead><tbody id="geob"></tbody></table><div class="dim">~ = TLE yok, katalog boylamından yaklaşık.</div></div>
 <div class="card"><h3>Uydu seçimi</h3><div class="dim">"?" = durumu/frekansı kesin değil (README "Uydu geçişleri"). Grup kapalıysa uydu açık olsa da gösterilmez.</div>
  <div class="scroll"><table><thead><tr><th>Göster</th><th>Hatırlat</th><th>Uydu</th><th>NORAD</th><th>Grup</th><th>Frekans / mod</th><th>TLE</th></tr></thead><tbody id="catb"></tbody></table></div>
  <p class="row"><button class="b" id="saveSat">Uydu seçimini kaydet</button></p></div>
</section>
<section id="aprs">
 <div class="card dim" id="aprsst">Bekleniyor…</div>
 <div class="card"><canvas id="amap" width="560" height="560" style="width:100%;max-width:560px;display:block;margin:auto"></canvas><div class="dim" id="aminfo" style="margin-top:6px">APRS haritası yükleniyor…</div></div>
 <div class="card scroll"><table><thead><tr><th>İstasyon</th><th>Tür</th><th>Mesafe</th><th>Yön</th><th>Hız</th><th>Son</th><th>Yorum</th></tr></thead><tbody id="aprsb"></tbody></table></div>
</section>
<section id="yay">
 <div class="card"><canvas id="gmap" width="640" height="240" style="width:100%;max-width:640px;display:block"></canvas><div class="dim" id="gminfo">Gray line haritası yükleniyor…</div></div>
 <div class="grid" id="tiles"></div>
 <div class="card scroll"><table><thead><tr><th>Bant</th><th>Gündüz</th><th>Gece</th></tr></thead><tbody id="sb"></tbody></table></div>
 <div class="card dim" id="sinfo"></div>
</section>
<section id="dx">
 <div class="card row">
  <div><label>Bant</label><select id="fb"></select></div>
  <div><label>Çağrı (içerir)</label><input id="fc" size="10" placeholder="ör. JA"></div>
  <div><label>Mod</label><select id="fm"><option value="ALL">HEPSİ</option><option>CW</option><option>SSB</option><option value="DIG">DİJİTAL</option><option>FT8</option></select></div>
  <div><label><input type="checkbox" id="fa" checked> Otomatik yenile (10 sn)</label></div>
  <div class="dim" id="dxc"></div>
 </div>
 <div class="card scroll"><table><thead><tr><th>UTC</th><th>kHz</th><th>DX</th><th>Ülke</th><th>Yön / mesafe</th><th>SEG</th><th>Mod</th><th>Spotter</th><th>Yorum</th></tr></thead><tbody id="dxb"></tbody></table></div>
</section>
<section id="bp">
 <div class="card row"><div><label>Bant</label><select id="bsel"></select></div><div class="dim" id="binfo"></div></div>
 <div class="card scroll"><table><thead><tr><th>MHz</th><th>BW</th><th>Tür</th><th>TR</th><th>Kullanım</th></tr></thead><tbody id="bpb"></tbody></table></div>
</section>
<section id="set">
 <div class="card"><div class="row"><div><label>Ayar şifresi (kullanıcı admin)</label><input id="pw" type="password" autocomplete="current-password"></div>
 <div class="dim">Okuma serbest; kaydetmek için şifre gerekir (varsayılan config.h WEB_PASS).</div></div></div>
 <div class="card"><h3>İstasyon ve operatör</h3>
  <div class="row"><div><label>Çağrı işareti</label><input id="s_call" size="10"></div><div><label>Lokatör</label><input id="s_loc" size="7"></div></div>
  <div class="row"><div><label>Ad Soyad (açılış ekranı, en çok 40 bayt)</label><input id="s_opname" size="26" maxlength="40"></div><div><label>E-posta (açılış ekranı, en çok 64 bayt)</label><input id="s_opmail" size="30" maxlength="64" autocomplete="email"></div></div>
  <div class="dim">Çağrı ve lokatör yalnız A-Z 0-9 / - (Türkçe harf olmaz); ad soyadda Türkçe harf kullanılabilir. Ad/e-posta açılış ekranında bir sonraki açılışta görünür.</div>
  <div class="row"><div><label>Cluster girişi</label><input id="s_clog" size="10"></div><div><label>Cluster sunucusu</label><input id="s_chost" size="22"></div><div><label>Port</label><input id="s_cport" size="6" type="number"></div></div>
  <h3>Ekran parlaklığı</h3>
  <div class="row"><div><label>Işık (<span id="brv">-</span>)</label><input id="s_bright" type="range" min="30" max="100" step="5"></div>
  <div class="dim">Yazılımla karartma: bu kartta arka ışık yalnız aç/kapa; arka ışık kısılmaz, güç tasarrufu yok.</div></div>
  <h3>Ekran koruyucu (arka ışığı kapatır)</h3>
  <div class="row"><div><label>Dokunulmazsa kapat (<span id="ssv">-</span>)</label><input id="s_ssMin" type="range" min="0" max="60" step="1"></div>
  <label><input type="checkbox" id="s_ntOn"> Gece kapat (TA)</label><div><label>Başlangıç</label><input id="s_ntStart" type="time"></div><div><label>Bitiş</label><input id="s_ntEnd" type="time"></div>
  <button class="b" id="wake" type="button">Ekranı şimdi aç</button></div>
  <div class="dim">0 = kapalı. Gece aralığında 1 dk dokunulmazsa kapanır, aralık bitince kendisi açılır. Ekrana ilk dokunuş yalnız ekranı açar. Ekran: <span id="scr">-</span></div>
  <h3>Pil ölçümü</h3>
  <div class="row"><label><input type="checkbox" id="s_batOn"> Açık (J6/IO6'ya dış bölücü gerekir; kapalıyken IO6 okunmaz)</label><div class="dim" id="batv"></div></div>
  <h3>Sekmeler arası otomatik gezinme</h3>
  <div class="row"><label><input type="checkbox" id="s_anOn"> Açık</label><div id="anBox"><label>Süre (sn, 5-300)</label><input id="s_anSec" type="number" min="5" max="300" size="5"></div></div>
  <h3>Gray line haritası (YAYILIM)</h3>
  <div class="row"><div><label>Yenileme (dk, 1-30)</label><input id="s_gmMin" type="number" min="1" max="30" size="4"></div><div class="dim">Harita yalnız YAYILIM sekmesi ve ekran açıkken çizilir.</div></div>
  <h3>Uydu geçişleri</h3>
  <div class="row" id="sgBox"></div>
  <div class="row"><div><label>En düşük tepe açısı (°, 0-60)</label><input id="s_satEl" type="number" min="0" max="60" size="4"></div><div><label>Hatırlatma (geçişten dk önce, 1-60)</label><input id="s_satRmin" type="number" min="1" max="60" size="4"></div><div class="dim">Uydu başına seçim: Uydu sekmesi.</div></div>
  <h3>APRS-IS (yalnız dinleme)</h3>
  <div class="row"><label><input type="checkbox" id="s_aprsOn"> Açık (rotate.aprs2.net:14580, pass -1; paket gönderilmez)</label></div>
  <div class="row"><div><label>Sunucu filtresi yarıçapı (km, 5-500)</label><input id="s_aprsRad" type="number" min="5" max="500" size="5"></div><div><label>Yaklaşma alarmı (km, 0 = kapalı, en çok 100)</label><input id="s_aprsAl" type="number" min="0" max="100" size="5"></div><div><label>Aynı istasyona tekrar alarm (dk, 1-240)</label><input id="s_aprsCd" type="number" min="1" max="240" size="5"></div><div><label>Listeden düşme (dk, 10-180)</label><input id="s_aprsAge" type="number" min="10" max="180" size="5"></div></div>
  <div class="row"><label><input type="checkbox" id="s_aprsMov"> Alarm yalnız hareket edenler</label><label><input type="checkbox" id="s_aprsXs"> Kendi çağrımı hariç tut</label><div><label>İzlenen çağrılar (virgülle; boş = hepsi; "TA1ABC" tüm SSID'ler)</label><input id="s_aprsWl" size="30" maxlength="63"></div></div>
  <h3>Bildirimler</h3>
  <div class="row"><label><input type="checkbox" id="s_nfQOn"> Gece sessiz (TA)</label><div><label>Başlangıç</label><input id="s_nfQS" type="time"></div><div><label>Bitiş</label><input id="s_nfQE" type="time"></div><label><input type="checkbox" id="s_nfBlink"> Şerit yanıp sönsün</label></div>
  <div class="dim">Sessiz aralıkta bildirim yalnız listeye yazılır: ekran uyanmaz, şerit çıkmaz.</div>
  <h3>CAT (Kenwood TS-480)</h3>
  <div class="row"><label><input type="checkbox" id="s_catOn"> Açık (kapalıyken UART açılmaz)</label><div><label>Hız (baud, 8N1)</label><select id="s_catBaud"><option>4800</option><option>9600</option><option>19200</option><option>38400</option><option>57600</option><option>115200</option></select></div><label><input type="checkbox" id="s_catWarn"> Bant dışı QSY uyarısı</label></div>
  <div class="dim" id="catst">Yalnız okuma + frekans/mod ayarı (FA/MD); yayına geçirme, güç, anten, menü komutu gönderilmez. QSY yalnız ekranda, DX spotuna dokunup onaylayarak yapılır.</div>
  <div class="row"><div><label>Yeni ayar şifresi (boş = değişmez)</label><input id="s_newpass" type="password" autocomplete="new-password"></div></div>
  <p class="row"><button class="b" id="saveS">Kaydet</button><button class="b grn" id="recon">Cluster yeniden bağlan</button></p></div>
 <div class="card"><h3>Kayıtlı Wi-Fi ağları</h3><div id="wcon" class="dim"></div>
  <table><thead><tr><th>SSID</th><th>Son RSSI</th><th></th></tr></thead><tbody id="wl"></tbody></table>
  <div class="row"><div><label>Yeni ağ SSID</label><input id="w_ssid" size="16"></div><div><label>Şifre</label><input id="w_pass" type="password" size="16" autocomplete="new-password"></div><button class="b" id="wadd">Ağ ekle</button></div>
  <p class="row"><button class="b red" id="portal">Kurulum portalını aç</button></p></div>
 <div class="card dim" id="sys"></div>
</section>
</main><div id="msg"></div>
<script>
const $=id=>document.getElementById(id);let clockOff=0,tzOff=180,st=null;
const esc=s=>String(s==null?'':s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
function msg(t){const m=$('msg');m.textContent=t;m.style.display='block';clearTimeout(m._t);m._t=setTimeout(()=>m.style.display='none',3500)}
async function get(u){const r=await fetch(u,{cache:'no-store'});return r.json()}
async function post(u,data){const pw=$('pw').value||sessionStorage.getItem('pw')||'';
 const r=await fetch(u,{method:'POST',headers:{'Authorization':'Basic '+btoa('admin:'+pw),'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(data)});
 const j=await r.json().catch(()=>({error:'yanıt okunamadı'}));if(r.status==401){msg('Şifre gerekli ya da yanlış');throw 0}
 if(!r.ok){msg('Hata: '+(j.error||r.status));throw 0}if($('pw').value)sessionStorage.setItem('pw',$('pw').value);return j}
document.querySelectorAll('nav button').forEach(b=>b.onclick=()=>{document.querySelectorAll('nav button,section').forEach(e=>e.classList.remove('on'));b.classList.add('on');$(b.dataset.t).classList.add('on');refreshTab()});
const days=['Paz','Pzt','Sal','Çar','Per','Cum','Cmt'];
function fmt(d){return d.toISOString().substr(11,8)}
function tick(){if(!st)return;const now=new Date(Date.now()+clockOff);const loc=new Date(now.getTime()+tzOff*60000);
 if(!st.synced){$('cu').textContent=$('cl').textContent='--:--:--';$('hutc').textContent='--:-- UTC';return}
 $('cu').textContent=fmt(now);$('cl').textContent=fmt(loc);$('hutc').textContent=fmt(now).substr(0,5)+' UTC';
 const dd=d=>days[d.getUTCDay()]+' '+String(d.getUTCDate()).padStart(2,'0')+'.'+String(d.getUTCMonth()+1).padStart(2,'0')+'.'+d.getUTCFullYear();
 $('cud').textContent=dd(now);$('cld').textContent=dd(loc)}
async function loadState(){try{st=await get('/api/state');clockOff=st.epoch*1000-Date.now();tzOff=st.tzOffsetMin;$('tzl').textContent=st.tzLabel;
 $('hcall').textContent=st.call+'  '+st.loc;$('hst').textContent='Wi-Fi: '+st.wifi.stateText+(st.wifi.ssid?' ('+st.wifi.ssid+', '+st.wifi.rssi+' dBm)':'')+' · DXC: '+st.cluster.stateText+(st.screenOn===false?' · Ekran kapalı':'');if($('scr'))$('scr').textContent=st.screenOn?'açık':'kapalı (ekran koruyucu)';
 const b=st.battery||{};const bt=b.enabled?(b.pct==null?'Pil: --':'Pil: %'+b.pct)+' ('+(b.mv/1000).toFixed(2)+' V, '+b.statusText+')':'';if(bt)$('hst').textContent+=' · '+bt;if($('batv'))$('batv').textContent=bt||'Ölçüm kapalı';
 $('sys').innerHTML='IP: '+esc(st.wifi.ip)+' · Çalışma: '+Math.floor(st.uptime/3600)+' sa '+Math.floor(st.uptime%3600/60)+' dk<br>Boş dahili RAM: '+Math.round(st.heapInt/1024)+' KB (en düşük '+Math.round(st.heapIntMin/1024)+' KB) · PSRAM: '+Math.round(st.psram/1024)+' KB'}catch(e){$('hst').textContent='Bağlantı yok'}}
const WXC=['#8b98a5','#f2c94c','#c9d6a3','#9aa7b4','#b0a999','#81d4fa','#4fa3f7','#e6edf3','#b388ff'];
const u8len=s=>new TextEncoder().encode(s).length;
async function loadWeather(){const w=await get('/api/weather');const r=x=>x==null?'-':Math.round(x);
 const hm=t=>new Date((t+tzOff*60)*1000).toISOString().substr(11,5);let h='';
 if(w.valid){h='<div class="wx"><div><span class="wxi" title="'+esc(w.text)+'">'+esc(w.emoji||'')+'</span><span class="big">'+r(w.temp)+'°</span><div style="font-size:20px;color:'+WXC[w.cls]+'">'+esc(w.text)+'</div><div class="dim">Hissedilen '+r(w.feels)+'°</div></div>'
  +'<div>En düşük '+r(w.tMin)+'° · En yüksek '+r(w.tMax)+'°<br>Yağış olasılığı (bugün) '+(w.popMax==null?'-':'%'+w.popMax)+'<br>Rüzgâr '+(w.windKmh==null?'-':Math.round(w.windKmh)+' km/s '+esc(w.windDirText)+' ('+w.windDir+'°)')+'<br>Nem '+(w.humidity==null?'-':'%'+w.humidity)+' · Basınç '+(w.pressure==null?'-':Math.round(w.pressure)+' hPa')+'</div>'
  +'<div class="wxh">'+w.hours.map(x=>'<div><div class="dim">'+esc(x.t)+'</div><div style="font-size:20px">'+r(x.temp)+'°</div><div class="dim" title="'+esc(x.text)+'">'+(x.pop==null?'-':'%'+x.pop)+'</div><div class="wxe" title="'+esc(x.text)+'">'+esc(x.emoji||'')+'</div></div>').join('')+'</div></div>'}
 const st=!w.lastTry?'Bekleniyor · ':w.error?'<span style="color:var(--poor)">'+(w.valid?'Güncellenemedi: ':'Alınamadı: ')+esc(w.error)+'</span> · ':'';
 h+='<div class="dim" style="margin-top:6px">'+st+'Son güncelleme: '+(w.fetchedAt?hm(w.fetchedAt)+' TA':'-')+' · Yenileme '+w.refreshMin+' dk · Kaynak: <a href="https://open-meteo.com/" target="_blank" rel="noopener" style="color:var(--ac)">Open-Meteo.com</a> (CC BY 4.0)</div>';
 $('wx').innerHTML=h}
function sunText(s){if(!s||!s.valid)return'Saat senkron değil ya da lokatör geçersiz.';
 if(s.status!='ok')return s.status=='up'?'Güneş bugün batmıyor':'Güneş bugün doğmuyor';
 const t=x=>x?x.local+' TA ('+x.utc+' UTC)':'-';
 return '<b>Gün doğumu</b> '+t(s.rise)+' · <b>Gün batımı</b> '+t(s.set)+'<br>Sivil alacakaranlık: '+t(s.dawn)+' – '+t(s.dusk)+'<br>Güneş yüksekliği '+s.elev+'° · <b class="ac">'+esc(s.gray)+'</b> <span class="dim">(gray line: -6°…+6°)</span>'}
async function loadSolar(){const s=await get('/api/solar');$('sun').innerHTML=sunText(s.sun);
 const tl=[['SFI',s.sfi],['SN',s.ssn],['A',s.a],['K',s.k],['X-RAY',s.xray||null]];
 $('tiles').innerHTML=tl.map(x=>'<div class="card tile"><div class="dim">'+x[0]+'</div><div class="v">'+(x[1]==null?'--':esc(x[1]))+'</div></div>').join('');
 $('sb').innerHTML=s.bands.map(b=>'<tr><td>'+b.name+'</td><td><div class="cond c-'+esc(b.day)+'">'+(esc(b.day)||'-')+'</div></td><td><div class="cond c-'+esc(b.night)+'">'+(esc(b.night)||'-')+'</div></td></tr>').join('');
 const fa=s.fetchedAt?new Date(s.fetchedAt*1000).toISOString().substr(11,5)+' UTC':'-';
 $('sinfo').innerHTML='Kaynak: hamqsl.com · Veri: '+esc(s.updated||'-')+' · Son çekim: '+fa+' · Yenileme: '+s.refreshMin+' dk · Durum: '+(s.error?esc(s.error):'OK');
 if(s.map)gmMaybe(s.map).catch(()=>{$('gminfo').textContent='Gray line haritası çizilemedi'});else $('gminfo').textContent='Gray line haritası: saat henüz ayarlanmadı'}
// Gray line haritası: cihazdaki lib/graymap ile aynı izdüşüm ve renkler
const GW=640,GH=240;let gmMask=null,gmLast=0;
async function gmLoad(){if(gmMask)return gmMask;const r=await fetch('/api/landmask');if(!r.ok)throw 0;const b=new Uint8Array(await r.arrayBuffer());
 const ofs=new Uint16Array(b.buffer,0,GH+1),rle=b.subarray((GH+1)*2),m=new Uint8Array(GW*GH);
 for(let y=0;y<GH;y++){let p=ofs[y],x=0,c=0;while(p<ofs[y+1]&&x<GW){const n=rle[p++];if(c)m.fill(1,y*GW+x,y*GW+Math.min(GW,x+n));x+=n;c^=1}}return gmMask=m}
function gmMix(a,b,t){if(t<=0)return a;if(t>=1)return b;return a.map((v,i)=>Math.round(v+(b[i]-v)*t))}
const GC={dS:[0x1E,0x5A,0x8C],dL:[0x5E,0x8C,0x3A],dC:[0x9C,0xC2,0x7A],nS:[0x0A,0x16,0x26],nL:[0x1F,0x2C,0x1D],nC:[0x46,0x60,0x4A],am:[0xE0,0xA0,0x30]},SM6=Math.sin(-6*Math.PI/180);
async function gmMaybe(mp){const per=Math.max(1,Math.min(30,mp.gmMin||5))*60000;if(gmLast&&Date.now()-gmLast<per)return;const m=await gmLoad();
 const cv=$('gmap'),cx=cv.getContext('2d'),img=cx.createImageData(GW,GH),d=img.data,R=Math.PI/180,sd=Math.sin(mp.dec*R),cd=Math.cos(mp.dec*R);
 const cosH=new Float64Array(GW);for(let x=0;x<GW;x++)cosH[x]=Math.cos((-180+(x+.5)*360/GW-mp.subLon)*R);
 for(let y=0;y<GH;y++){const la=(78-(y+.5)*135/GH)*R,a=Math.sin(la)*sd,b=Math.cos(la)*cd;
  for(let x=0;x<GW;x++){const i=y*GW+x,land=m[i];let coast=false;
   if(land){const xl=x?x-1:GW-1,xr=x+1<GW?x+1:0;coast=!m[y*GW+xl]||!m[y*GW+xr]||(y>0&&!m[i-GW])||(y+1<GH&&!m[i+GW])}
   const day=land?(coast?GC.dC:GC.dL):GC.dS,ngt=land?(coast?GC.nC:GC.nL):GC.nS,s=a+b*cosH[x];let c;
   if(s>=0)c=day;else if(s<=SM6)c=ngt;else{const t=s/SM6;c=gmMix(gmMix(day,ngt,t),GC.am,.45*Math.sin(Math.PI*t))}
   d[i*4]=c[0];d[i*4+1]=c[1];d[i*4+2]=c[2];d[i*4+3]=255}}
 cx.putImageData(img,0,0);
 const dot=(lat,lon,col)=>{let x=(((lon+180)%360+360)%360)*GW/360,y=(78-lat)*GH/135;if(y<0||y>=GH)return;cx.beginPath();cx.arc(x,y,4,0,7);cx.fillStyle=col;cx.fill();cx.strokeStyle='#000';cx.stroke()};
 dot(mp.dec,mp.subLon,'#ffd400');dot(mp.lat,mp.lon,'#ff3030');gmLast=Date.now();
 $('gminfo').textContent='Gray line haritası · kırmızı: istasyon, sarı: güneşin tepede olduğu yer · çizim '+new Date().toLocaleTimeString('tr-TR',{hour:'2-digit',minute:'2-digit'})+' · yenileme '+(per/60000)+' dk · Natural Earth (kamu malı)'}
const bands=['ALL','160','80','60','40','30','20','17','15','12','10','6','4','2','70cm'];
$('fb').innerHTML=bands.map(b=>'<option value="'+b+'">'+(b=='ALL'?'HEPSİ':b)+'</option>').join('');
async function loadSpots(){const q=new URLSearchParams({band:$('fb').value,call:$('fc').value.trim(),mode:$('fm').value});
 const j=await get('/api/spots?'+q);$('dxc').textContent=j.count+' / '+j.total+' spot';
 $('dxb').innerHTML=j.spots.map(s=>'<tr><td>'+esc(s.t)+'</td><td>'+s.f.toFixed(1)+'</td><td class="ac">'+esc(s.dx)+'</td><td title="'+esc(s.ctyName)+'">'+esc(s.cty)+'</td><td>'+(s.km!=null?s.brg+'° '+s.km+' km'+(s.loc?' ('+esc(s.loc)+')':''):'-')+'</td><td>'+esc(s.seg)+'</td><td>'+(s.mode=='ALL'?'':s.mode=='DIG'?'DİJİTAL':esc(s.mode))+'</td><td>'+esc(s.sp)+'</td><td>'+esc(s.cmt)+'</td></tr>').join('')}
['fb','fm'].forEach(i=>$(i).onchange=loadSpots);$('fc').oninput=()=>{clearTimeout(window._fc);window._fc=setTimeout(loadSpots,300)};
async function loadBands(){const j=await get('/api/bandplan');$('bsel').innerHTML=j.bands.map(b=>'<option'+(b.name=='20m'?' selected':'')+'>'+esc(b.name)+'</option>').join('');loadBand()}
async function loadBand(){const j=await get('/api/bandplan?band='+encodeURIComponent($('bsel').value));
 $('binfo').textContent=j.name+' R1 '+j.lo+'-'+j.hi+' · SSB: '+(j.ssb||'yok')+' · TR: '+(j.tr.length?j.tr.join(', '):'tahsis yok')+(j.marks.length?' · '+j.marks.join(', '):'');
 $('bpb').innerHTML=j.segs.map(s=>'<tr><td>'+s.rng+'</td><td>'+s.bw+'</td><td>'+s.tag+'</td><td>'+esc(s.tr)+'</td><td>'+esc(s.usage)+'</td></tr>').join('')}
$('bsel').onchange=loadBand;
async function loadSettings(){const s=await get('/api/settings');['call','loc','chost','cport','clog','anSec','opname','opmail'].forEach(k=>$('s_'+k).value=s[k]);$('s_anOn').checked=s.anOn;anVis();$('s_ssMin').value=s.ssMin;ssVis();$('s_ntOn').checked=s.ntOn;$('s_ntStart').value=s.ntStart;$('s_ntEnd').value=s.ntEnd;$('s_batOn').checked=s.batOn;$('s_gmMin').value=s.gmMin;
 $('sgBox').innerHTML=['Hava','Amatör','Yerli','Yerli GEO'].map((n,g)=>'<label><input type="checkbox" id="s_sg'+g+'"'+(s.satGrp>>g&1?' checked':'')+'> '+n+'</label>').join('');
 ['satEl','satRmin','aprsRad','aprsAl','aprsCd','aprsAge','aprsWl','nfQS','nfQE'].forEach(k=>$('s_'+k).value=s[k]);['aprsOn','aprsMov','aprsXs','nfQOn','nfBlink','catOn','catWarn'].forEach(k=>$('s_'+k).checked=s[k]);$('s_catBaud').value=String(s.catBaud);
 $('catst').textContent='Durum: '+(s.catState||'-')+(s.catHz?' · '+(s.catHz/1e6).toFixed(6).replace(/(\.\d{3})(\d{3})$/,'$1.$2')+' MHz '+s.catMode:'')+(s.catId?' · ID '+String(s.catId).padStart(3,'0'):'')+' · Yalnız okuma + FA/MD; yayına geçirme komutu gönderilmez. QSY yalnız ekranda (DX spotuna dokun, onayla).';
 $('s_bright').min=s.brightMin;$('s_bright').value=s.bright;brVis();
 const w=await get('/api/wifi');$('wcon').textContent=w.connected?'Bağlı: '+w.connected:'Bağlı değil';
 $('wl').innerHTML=w.nets.map(n=>'<tr><td>'+esc(n.ssid)+(n.ssid==w.connected?' <span class="ac">(bağlı)</span>':'')+'</td><td>'+(n.rssi==null?'görülmedi':n.rssi+' dBm')+'</td><td><button class="b red" data-s="'+esc(n.ssid)+'">Sil</button></td></tr>').join('')||'<tr><td colspan=3 class="dim">Kayıtlı ağ yok</td></tr>';
 $('wl').querySelectorAll('button').forEach(b=>b.onclick=async()=>{if(!confirm('"'+b.dataset.s+'" silinsin mi?'))return;try{await post('/api/wifi/delete',{ssid:b.dataset.s});msg('Silindi');loadSettings()}catch(e){}})}
function brVis(){$('brv').textContent='%'+$('s_bright').value}$('s_bright').oninput=brVis;
function ssVis(){const v=+$('s_ssMin').value;$('ssv').textContent=v?v+' dk':'kapalı'}$('s_ssMin').oninput=ssVis;
$('wake').onclick=async()=>{try{await post('/api/screen/wake',{});msg('Ekran açılıyor');setTimeout(loadState,800)}catch(e){}};
function anVis(){$('anBox').style.display=$('s_anOn').checked?'block':'none'}$('s_anOn').onchange=anVis;
$('saveS').onclick=async()=>{const d={call:$('s_call').value,loc:$('s_loc').value,chost:$('s_chost').value,cport:$('s_cport').value,clog:$('s_clog').value,anOn:$('s_anOn').checked?1:0,anSec:$('s_anSec').value,bright:$('s_bright').value,ssMin:$('s_ssMin').value,ntOn:$('s_ntOn').checked?1:0,ntStart:$('s_ntStart').value||'23:00',ntEnd:$('s_ntEnd').value||'07:00',batOn:$('s_batOn').checked?1:0,gmMin:$('s_gmMin').value,opname:$('s_opname').value.trim(),opmail:$('s_opmail').value.trim()};
 let sg=0;for(let g=0;g<4;g++)if($('s_sg'+g)&&$('s_sg'+g).checked)sg|=1<<g;d.satGrp=sg;
 ['satEl','satRmin','aprsRad','aprsAl','aprsCd','aprsAge'].forEach(k=>d[k]=$('s_'+k).value);['aprsOn','aprsMov','aprsXs','nfQOn','nfBlink','catOn','catWarn'].forEach(k=>d[k]=$('s_'+k).checked?1:0);d.catBaud=$('s_catBaud').value;
 d.aprsWl=$('s_aprsWl').value.trim().toUpperCase();d.nfQS=$('s_nfQS').value||'23:00';d.nfQE=$('s_nfQE').value||'07:00';
 if(!/^[A-Z0-9\/\-, ]{0,63}$/.test(d.aprsWl)){msg('İzleme listesi: en çok 63 karakter, A-Z 0-9 - / , boşluk');return}
 if(u8len(d.opname)>40){msg('Ad soyad en çok 40 bayt (Türkçe harf 2 bayt)');return}if(d.opmail&&(!/^[^@\s]+@[^@\s]+$/.test(d.opmail)||u8len(d.opmail)>64)){msg('E-posta geçersiz');return}
 if(!/^[A-Za-z0-9\/-]{3,15}$/.test(d.call.trim())){msg('Çağrı işareti: 3-15 karakter, yalnız A-Z 0-9 / - (Türkçe harf olmaz)');return}
 if($('s_newpass').value)d.newpass=$('s_newpass').value;try{await post('/api/settings',d);if(d.newpass){$('pw').value=d.newpass;sessionStorage.setItem('pw',d.newpass);$('s_newpass').value=''}msg('Kaydedildi');loadState()}catch(e){}};
$('s_catWarn').onchange=()=>{if(!$('s_catWarn').checked&&!confirm('Uyarılar kapatılacak. Telsizin hangi frekansta yayın yaptığından siz sorumlusunuz.'))$('s_catWarn').checked=true};
$('recon').onclick=async()=>{try{await post('/api/cluster/reconnect',{});msg('Cluster yeniden bağlanıyor')}catch(e){}};
$('wadd').onclick=async()=>{try{await post('/api/wifi/add',{ssid:$('w_ssid').value,pass:$('w_pass').value});$('w_ssid').value=$('w_pass').value='';msg('Ağ kaydedildi');loadSettings()}catch(e){}};
$('portal').onclick=async()=>{if(!confirm('Kurulum portalı açılsın mı? Web paneli portal kapanana kadar (en çok 5 dk) çalışmaz.'))return;try{const j=await post('/api/portal',{});msg(j.info)}catch(e){}};
const hmL=t=>new Date((t+tzOff*60)*1000).toISOString().substr(11,5);
let catDirty=false;
async function loadSat(full){const j=await get('/api/sat');
 $('satst').textContent='TLE '+j.tleOk+'/'+j.cat.length+' · Celestrak çekimi '+(j.tleFetchedAt?hmL(j.tleFetchedAt)+' TA':'-')+' · en düşük tepe '+j.satEl+'° · hatırlatma '+j.satRmin+' dk önce'+(j.computing?' · hesaplanıyor…':'')+(j.error?' · son hata: '+j.error:'');
 const rem={};j.cat.forEach(c=>rem[c.i]=c.rem);
 $('satb').innerHTML=j.passes.map(p=>'<tr><td>'+esc(p.name)+'</td><td>'+(p.live?'<b style="color:var(--good)">ŞİMDİ</b>':hmL(p.aos))+'</td><td>'+hmL(p.los)+'</td><td>'+Math.round((p.los-p.aos)/60)+' dk</td><td>'+p.maxEl+'°</td><td>'+p.dAos+' › '+p.dMax+' › '+p.dLos+' ('+p.azAos+'° › '+p.azLos+'°)</td><td>'+(rem[p.i]?'açık':'')+'</td></tr>').join('')||'<tr><td colspan=7 class="dim">'+(j.tleOk?(j.computing?'Hesaplanıyor…':'24 saatte uygun geçiş yok'):'TLE bekleniyor')+'</td></tr>';
 $('geob').innerHTML=j.cat.filter(c=>c.grp==3&&c.active).map(c=>'<tr><td>'+esc(c.name)+'</td><td>'+c.geoLon+'°D</td><td>'+(c.az==null?'-':(c.approx?'~':'')+c.az+'°')+'</td><td>'+(c.el==null?'-':c.el+'°')+'</td></tr>').join('')||'<tr><td colspan=4 class="dim">Grup kapalı</td></tr>';
 if(full||!catDirty){catDirty=false;$('catb').innerHTML=j.cat.map(c=>'<tr><td><input type="checkbox" class="con" data-i="'+c.i+'"'+(c.on?' checked':'')+'></td><td><input type="checkbox" class="crem" data-i="'+c.i+'"'+(c.rem?' checked':'')+'></td><td>'+esc(c.name)+(c.unc?' ?':'')+'</td><td>'+c.norad+'</td><td>'+esc(j.groups[c.grp])+'</td><td>'+esc(c.freq)+'</td><td>'+esc(c.tle)+(c.tleAgeD!=null?' ('+c.tleAgeD+' g)':'')+'</td></tr>').join('');
  $('catb').querySelectorAll('input').forEach(x=>x.onchange=()=>catDirty=true)}}
$('saveSat').onclick=async()=>{let on=0,rem=0;$('catb').querySelectorAll('.con').forEach(x=>{if(x.checked)on+=2**+x.dataset.i});$('catb').querySelectorAll('.crem').forEach(x=>{if(x.checked)rem+=2**+x.dataset.i});
 try{await post('/api/settings',{satOn:on,satRem:rem});catDirty=false;msg('Uydu seçimi kaydedildi');setTimeout(()=>loadSat(true).catch(()=>{}),1500)}catch(e){}};
async function loadAprs(){const j=await get('/api/aprs');
 $('aprsst').innerHTML=(j.on?esc(j.stateText):'Kapalı (Ayarlar › APRS-IS)')+(j.on?' · '+esc(j.server||'')+' · filtre '+j.rad+' km · '+j.count+' istasyon · alarm '+(j.al?j.al+' km':'kapalı')+' · satır '+j.lines+' / konum '+j.parsed:'')+(j.error?' · <span style="color:var(--poor)">'+esc(j.error)+'</span>':'');
 $('aprsb').innerHTML=j.st.map(s=>'<tr><td class="ac">'+esc(s.call)+'</td><td>'+esc(s.sym)+'</td><td>'+s.km+' km</td><td>'+s.brg+'° '+esc(s.dir)+'</td><td>'+(s.spd>0?s.spd+' km/s':'-')+'</td><td>'+Math.round(s.age/60)+' dk</td><td>'+esc(s.cmt)+'</td></tr>').join('')||'<tr><td colspan=7 class="dim">'+(j.on?'Henüz istasyon yok':'APRS-IS kapalı')+'</td></tr>'
 amDraw(j).catch(()=>{$('aminfo').textContent='APRS haritası çizilemedi'})}
// APRS haritası: cihazdaki lib/aprsmap ile aynı izdüşüm (merkezden eşit uzaklıklı), halkalar, kıyı (/api/coast, önbellekli)
let amCst=null;
async function amLoad(){if(amCst)return amCst;const r=await fetch('/api/coast');if(!r.ok)throw 0;const v=new DataView(await r.arrayBuffer());
 if(v.byteLength<44||String.fromCharCode(v.getUint8(0),v.getUint8(1),v.getUint8(2),v.getUint8(3))!='CST1')throw 0;
 const g=i=>v.getInt32(4+i*4,true),nL=v.getUint32(32,true),s0=44+(nL+1)*4,u=g(6)*1e-5,lines=[];if(s0>v.byteLength)throw 0;
 for(let l=0;l<nL;l++){let p=s0+v.getUint32(44+l*4,true),e=Math.min(v.byteLength,s0+v.getUint32(48+l*4,true)),la=0,lo=0,f=true;const pts=[];
  while(p<e){if(f){if(e-p<4)break;la=v.getInt16(p,true);lo=v.getInt16(p+2,true);p+=4;f=false}
   else{const d=v.getInt8(p);if(d==-128){if(e-p<5)break;la=v.getInt16(p+1,true);lo=v.getInt16(p+3,true);p+=5}else{if(e-p<2)break;la+=d;lo+=v.getInt8(p+1);p+=2}}
   pts.push([(la+g(4))*u,(lo+g(5))*u])}
  lines.push(pts)}
 return amCst={box:[g(0)*1e-5,g(1)*1e-5,g(2)*1e-5,g(3)*1e-5],lines}}
function amProj(la0,lo0,la,lo){const R=Math.PI/180;let dl=lo-lo0;dl=((dl+540)%360+360)%360-180;const dp=(la-la0)*R,dL=dl*R,cp=Math.cos(la*R),s1=Math.sin(dp/2),s2=Math.sin(dL/2);
 const h=Math.min(1,Math.max(0,s1*s1+Math.cos(la0*R)*cp*s2*s2)),c=2*Math.asin(Math.sqrt(h)),k=c>1e-9?c/Math.max(Math.sin(c),1e-9):1;
 return[6371*k*cp*Math.sin(dL),6371*k*(Math.sin(dp)+Math.sin(la0*R)*cp*2*s2*s2)]}
function amNice(v){let b=1;while(b*10<=v)b*=10;while(b>v)b/=10;for(const m of[5,2.5,2,1])if(m*b<=v*1.0001)return m*b;return b}
function amRings(R){const o=[];for(const r of[amNice(R/4),amNice(R/2)])if(r>0&&r<R*.9&&!o.includes(r))o.push(r);o.push(R);return o}
function amCover(c,la,lo,R){const b=c.box;if(!(la>=b[0]&&la<=b[1]&&lo>=b[2]&&lo<=b[3]))return 0;const d=R/111.195,e=Math.max(Math.abs(la-d),Math.abs(la+d)),cs=e>=89?0:Math.cos(e*Math.PI/180),dl=cs<.01?180:Math.min(180,R/(111.195*cs));
 return(la-d>=b[0]&&la+d<=b[1]&&lo-dl>=b[2]&&lo+dl<=b[3])?2:1}
async function amDraw(j){const cv=$('amap'),x=cv.getContext('2d'),W=cv.width,H=cv.height,cx=W/2,cy=H/2,rp=Math.min(W,H)/2-12,R=Math.max(1,j.rad),s=rp/R;
 const P=(la,lo)=>{const p=amProj(j.myLat,j.myLon,la,lo);return[cx+p[0]*s,cy-p[1]*s]};
 x.globalAlpha=1;x.fillStyle='#161c24';x.fillRect(0,0,W,H);x.beginPath();x.arc(cx,cy,rp,0,7);x.fillStyle='#0d1824';x.fill();
 let cov=0,c=null;try{c=await amLoad();cov=j.posOk?amCover(c,j.myLat,j.myLon,R):0}catch(e){c=null}
 if(c&&cov){x.save();x.beginPath();x.arc(cx,cy,rp,0,7);x.clip();x.strokeStyle='#7cb46a';x.lineWidth=1;
  for(const ln of c.lines){x.beginPath();ln.forEach((p,i)=>{const q=P(p[0],p[1]);i?x.lineTo(q[0],q[1]):x.moveTo(q[0],q[1])});x.stroke()}x.restore()}
 const rs=amRings(R);x.font='13px system-ui,sans-serif';
 rs.forEach((r,i)=>{x.beginPath();x.arc(cx,cy,r*s,0,7);x.strokeStyle=i==rs.length-1?'#78909c':'#3b4c57';x.lineWidth=1;x.stroke();if(r*s>=18){x.fillStyle='#8b98a5';x.fillText((Math.round(r*10)/10)+' km',cx+r*s*.7071+3,cy-r*s*.7071-3)}});
 if(j.al>0&&j.al<=R){x.beginPath();x.arc(cx,cy,j.al*s,0,7);x.strokeStyle='#c99a06';x.lineWidth=2;x.stroke()}
 x.fillStyle='#8b98a5';x.fillText('K',cx+4,cy-rp+14);
 x.strokeStyle='#ff1744';x.lineWidth=2;x.beginPath();x.moveTo(cx-9,cy);x.lineTo(cx+9,cy);x.moveTo(cx,cy-9);x.lineTo(cx,cy+9);x.stroke();
 const fade=a=>{if(!j.maxAge||a<=0)return 1;const f=a/j.maxAge;return f<=.25?1:f>=1?80/255:(255-175*(f-.25)/.75)/255};
 const colOf=st=>st.in?'#ffc107':st.mov?'#4fc3f7':'#e6edf3',pts=[];let out=0;
 for(const st of j.st){const p=P(st.lat,st.lon);if(Math.hypot(p[0]-cx,p[1]-cy)>rp+4){out++;continue}pts.push({st,x:p[0],y:p[1],w:x.measureText(st.call).width+2,h:15})}
 for(const o of pts){const st=o.st;x.globalAlpha=fade(st.age);x.strokeStyle=x.fillStyle=colOf(st);
  if(st.crs>=1&&st.crs<=360&&(st.mov||st.spd>0)){const a=st.crs*Math.PI/180,tx=o.x+Math.sin(a)*16,ty=o.y-Math.cos(a)*16;x.lineWidth=1.5;x.beginPath();x.moveTo(o.x,o.y);x.lineTo(tx,ty);
   for(const d of[a+Math.PI-.52,a+Math.PI+.52]){x.moveTo(tx,ty);x.lineTo(tx+Math.sin(d)*5,ty-Math.cos(d)*5)}x.stroke()}
  x.beginPath();x.arc(o.x,o.y,3.5,0,7);x.fill();if(st.in){x.lineWidth=1.5;x.beginPath();x.arc(o.x,o.y,6,0,7);x.stroke()}}
 const ov=(a,b)=>a.x<b.x+b.w&&b.x<a.x+a.w&&a.y<b.y+b.h&&b.y<a.y+a.h,placed=[];
 pts.forEach((o,i)=>{const g=5,w=o.w,h=o.h,X=o.x,Y=o.y,cand=[[X+g,Y-h/2],[X-g-w,Y-h/2],[X-w/2,Y-g-h],[X-w/2,Y+g],[X+g,Y-g-h+2],[X+g,Y+g-2],[X-g-w,Y-g-h+2],[X-g-w,Y+g-2]];
  for(const [bx,by] of cand){const b={x:bx,y:by,w,h};if(bx<0||by<0||bx+w>W||by+h>H||placed.some(p=>ov(b,p))||pts.some((q,k)=>k!=i&&ov(b,{x:q.x-4,y:q.y-4,w:9,h:9})))continue;
   placed.push(b);x.globalAlpha=1;x.fillStyle='#0d1824';x.fillRect(b.x,b.y,w,h);x.globalAlpha=fade(o.st.age);x.fillStyle=colOf(o.st);x.fillText(o.st.call,b.x+1,b.y+12);break}});
 x.globalAlpha=1;
 $('aminfo').innerHTML='Merkez '+esc(j.loc)+' (artı) · halkalar '+rs.map(r=>Math.round(r*10)/10).join(' / ')+' km (dış halka = filtre yarıçapı) · <span style="color:#c99a06">sarı halka</span>: alarm '+(j.al?j.al+' km'+(j.al>R?' (harita dışı)':''):'kapalı')+' · mavi: hareketli, beyaz: sabit, soluk: eski · '+pts.length+' istasyon'+(out?' (+'+out+' halka dışı)':'')+' · '
  +(cov==0?'<span style="color:var(--poor)">Bu bölge için kıyı verisi yok</span>':cov==1?'<span style="color:#c99a06">Kıyı verisi kısmi</span> (Natural Earth 1:10m)':'Kıyı: Natural Earth 1:10m (kamu malı)')}
async function loadNotify(){const j=await get('/api/notify');
 $('nfl').innerHTML=j.items.map(n=>'<div>'+hmL(n.t)+' TA · <b>'+esc(n.kind)+'</b> · '+esc(n.text)+(n.quiet?' <span class="dim">(sessiz)</span>':'')+'</div>').join('')||'Bildirim yok'}
function cur(){return document.querySelector('nav button.on').dataset.t}
function refreshTab(){const t=cur();if(t=='saat'||t=='yay')loadSolar().catch(()=>{});if(t=='saat'){loadWeather().catch(()=>{});loadNotify().catch(()=>{})}if(t=='dx')loadSpots().catch(()=>{});if(t=='sat')loadSat(true).catch(()=>{});if(t=='aprs')loadAprs().catch(()=>{});if(t=='set')loadSettings().catch(()=>{})}
$('pw').value=sessionStorage.getItem('pw')||'';
loadState();loadBands().catch(()=>{});refreshTab();setInterval(tick,250);setInterval(loadState,10000);
setInterval(()=>{const t=cur();if(t=='dx'&&$('fa').checked)loadSpots().catch(()=>{});if(t=='saat'||t=='yay')loadSolar().catch(()=>{});if(t=='saat'){loadWeather().catch(()=>{});loadNotify().catch(()=>{})}if(t=='sat')loadSat(false).catch(()=>{});if(t=='aprs')loadAprs().catch(()=>{})},10000);
</script></body></html>)HTMLPAGE";
