// =====================================================================
//  web_js_test.mjs — Web panelinin (src/web_page.h) JS'i için kartsız test
//
//  Çalıştırma:  node test/test_web_js/web_js_test.mjs
//  (tools/hosttest/runall.ps1 node varsa bunu da çalıştırır)
//
//  1) Sayfadaki <script> söz dizimi (new Function ile ayrıştırma)
//  2) /*SAF-BAS* ... /*SAF-SON*/ arasındaki saf fonksiyonlar: şifre denetimi,
//     saat görünümü (lib/dispset clkViewOnTap / hdrClockMode ile aynı kural),
//     APRS haritası yakınlaştırma/kaydırma matematiği, Basic Auth kodlaması
//  3) $('id') ile kullanılan her sabit kimlik HTML'de var mı; eski şifre
//     alanları (#pw, #s_newpass) kaldırıldı mı; localStorage yalnız harita görünümü mü
//  Çıktı Unity biçiminde: "N Tests M Failures".
// =====================================================================
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const page = readFileSync(join(root, 'src', 'web_page.h'), 'utf8');
const html = page.slice(page.indexOf('R"HTMLPAGE(') + 11, page.lastIndexOf(')HTMLPAGE"'));
const script = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));

let tests = 0, fails = 0;
function t(name, fn) {
  tests++;
  try { fn(); console.log(`web_js_test.mjs:${name}:PASS`); }
  catch (e) { fails++; console.log(`web_js_test.mjs:${name}:FAIL: ${e.message}`); }
}
const eq = (a, b, m) => { if (a !== b) throw new Error(`${m || ''} beklenen ${JSON.stringify(b)}, gelen ${JSON.stringify(a)}`); };
const near = (a, b, eps, m) => { if (!(Math.abs(a - b) <= eps)) throw new Error(`${m || ''} beklenen ${b}±${eps}, gelen ${a}`); };
const ok = (c, m) => { if (!c) throw new Error(m || 'koşul sağlanmadı'); };

t('sozdizimi', () => { new Function(script); });

const a = script.indexOf('/*SAF-BAS*'), b = script.indexOf('/*SAF-SON*/');
ok(a >= 0 && b > a, 'SAF blok işaretleri yok');
const F = new Function(script.slice(a, b) +
  '\nreturn {b64,pwCheck,clkOnTap,hdrMode,amClamp,amZoomAt,amPanBy,amViewStr,amViewLoad,AMZ_MIN,AMZ_MAX,fieldId,bkName,bkCheck,rstTime,apcCheck,msgAckTxt,otaPre};')();
const webCpp = readFileSync(join(root, 'src', 'web.cpp'), 'utf8');

t('sifre_denetimi', () => {
  eq(F.pwCheck('abcd', 'abcd'), '');
  eq(F.pwCheck('a'.repeat(32), 'a'.repeat(32)), '');
  eq(F.pwCheck('abcd', 'abce'), 'Yeni şifreler aynı değil');           // önce eşleşme
  eq(F.pwCheck('abc', 'abc'), 'Yeni şifre 4-32 karakter olmalı');
  eq(F.pwCheck('a'.repeat(33), 'a'.repeat(33)), 'Yeni şifre 4-32 karakter olmalı');
  ok(F.pwCheck('şifre1', 'şifre1').includes('ASCII'));
  ok(F.pwCheck('ab\tcd', 'ab\tcd').includes('ASCII'));                  // kontrol karakteri
  eq(F.pwCheck('a b~!', 'a b~!'), '');                                   // 0x20-0x7E (sunucu asciiPrintable)
  // Madde 42: boş yeni şifre = şifreyi kaldır (sayfa ayrıca confirm sorar)
  eq(F.pwCheck('', ''), '');
  eq(F.pwCheck('', 'a'), 'Yeni şifreler aynı değil');
});

t('basic_auth_kodlama', () => {
  eq(F.b64('admin:telsiz73'), Buffer.from('admin:telsiz73').toString('base64'));
  // ASCII dışı (yanlış yazılmış) şifre istisna atmaz, UTF-8 baytları gider
  eq(F.b64('admin:ş'), Buffer.from('admin:ş', 'utf8').toString('base64'));
});

t('saat_gorunumu_cihazla_ayni', () => {
  // lib/dispset clkViewOnTap: tek saat görünümündeyken dokunuş -> iki saat; iki saatteyken -> dokunulan
  eq(F.clkOnTap(0, 1), 1); eq(F.clkOnTap(0, 2), 2);
  eq(F.clkOnTap(1, 1), 0); eq(F.clkOnTap(2, 2), 0); eq(F.clkOnTap(1, 2), 0);
  eq(F.clkOnTap(0, 7), 0);
  // hdrClockMode: 0 gizli, 1 UTC, 2 yerel
  eq(F.hdrMode(false, 1), 1); eq(F.hdrMode(true, 0), 0);
  eq(F.hdrMode(true, 1), 2); eq(F.hdrMode(true, 2), 1);
});

t('harita_yakinlastirma_siniri', () => {
  const R = 50, s0 = 268 / 50;
  let v = { z: 1, ox: 0, oy: 0 };
  for (let i = 0; i < 20; i++) v = F.amZoomAt(v, 1.5, 280, 280, 280, 280, s0, R);
  eq(v.z, F.AMZ_MAX, 'üst sınır');
  for (let i = 0; i < 20; i++) v = F.amZoomAt(v, 1 / 1.5, 280, 280, 280, 280, s0, R);
  eq(v.z, F.AMZ_MIN, 'alt sınır');
  eq(v.ox, 0); eq(v.oy, 0);                                              // z=1: kaydırma yok
});

t('harita_imlec_altindaki_nokta_sabit', () => {
  const R = 100, s0 = 268 / 100, cx = 280, cy = 280, px = 400, py = 150;
  const v0 = { z: 2, ox: 10, oy: -5 };
  const km = v => [v.ox + (px - cx) / (s0 * v.z), v.oy - (py - cy) / (s0 * v.z)];
  const before = km(v0), v1 = F.amZoomAt(v0, 1.25, px, py, cx, cy, s0, R), after = km(v1);
  near(v1.z, 2.5, 1e-12);
  near(after[0], before[0], 1e-9, 'x km'); near(after[1], before[1], 1e-9, 'y km');
});

t('harita_kaydirma_ve_sinir', () => {
  const R = 50, s0 = 268 / 50;
  let v = F.amPanBy({ z: 4, ox: 0, oy: 0 }, -s0 * 4 * 3, s0 * 4 * 2, s0, R);   // sola/aşağı sürükle
  near(v.ox, 3, 1e-9); near(v.oy, 2, 1e-9);                              // içerik sola/aşağı: görünüm doğuya/kuzeye
  v = F.amPanBy({ z: 4, ox: 0, oy: 0 }, -1e6, 0, s0, R);                   // çok uzağa
  near(Math.hypot(v.ox, v.oy), R * (1 - 1 / 4), 1e-9, 'sınır R(1-1/z)');
  v = F.amClamp({ z: 0, ox: 5, oy: 5 }, R);                                // geçersiz z
  eq(v.z, 1); eq(v.ox, 0); eq(v.oy, 0);
});

t('kimlikler_ve_eski_alanlar', () => {
  const ids = new Set([...html.matchAll(/\bid="([^"]+)"/g)].map(m => m[1]));
  const used = new Set([...script.matchAll(/\$\('([A-Za-z0-9_]+)'\)/g)].map(m => m[1]));
  const dynamic = /^s_sg\d$/;                                            // sgBox içinde üretilir
  const missing = [...used].filter(i => !ids.has(i) && !dynamic.test(i));
  eq(missing.join(','), '', 'HTML\'de olmayan kimlik');
  ok(!ids.has('pw') && !ids.has('s_newpass'), 'eski şifre alanları duruyor');
  ['pwm', 'pwmI', 'p_cur', 'p_new', 'p_new2', 'p_upd', 'wscan', 'tU', 'tL', 'amIn', 'amOut', 'amRst', 'bkDown', 'bkUp', 'bkFile', 'rstl', 'p_st']
    .forEach(i => ok(ids.has(i), i + ' yok'));
  // localStorage yalnız APRS harita görünümü ('amView') için; şifre orada tutulmaz
  const lsKeys = [...script.matchAll(/localStorage\.(?:setItem|getItem|removeItem)\('([^']+)'/g)].map(m => m[1]);
  ok(lsKeys.length >= 2 && lsKeys.every(k => k === 'amView'), 'localStorage anahtarları: ' + lsKeys.join(','));
  ok(!/localStorage\s*\[/.test(script) && !/localStorage\.setItem\('amView',[^;]*\bPW\b/.test(script), 'localStorage kötüye kullanım');
  ok(/sessionStorage/.test(script), 'şifre sessionStorage\'da tutulmalı');
});

t('yetkili_istekler_tek_akistan', () => {
  // fetch yalnız get() ve post() içinde; Authorization başlığı yalnız post()'ta
  const fetches = [...script.matchAll(/\bfetch\(/g)].length;
  const auth = [...script.matchAll(/Authorization/g)].length;
  eq(auth, 1, 'Authorization');
  ok(fetches <= 5, 'beklenmeyen fetch sayısı: ' + fetches);   // get, post, landmask, coast, clockview
  // Saat görünümü şifresiz uç noktadan (Authorization yok, şifre penceresi açılmaz)
  ok(/fetch\('\/api\/clockview'/.test(script) && !/post\('\/api\/clockview'/.test(script), 'clockview şifresiz değil');
  ok(!/post\('\/api\/settings',\{clockView/.test(script), 'saat tıklaması hâlâ yetkili uç noktada');
  // Ayar değiştiren uç noktaların hepsi post() ile çağrılıyor
  for (const u of ['/api/settings', '/api/wifi/add', '/api/wifi/delete', '/api/wifi/scan', '/api/portal', '/api/cluster/reconnect', '/api/screen/wake'])
    ok(new RegExp("post\\('" + u.replace(/\//g, '\\/') + "'").test(script), u + ' post() ile çağrılmıyor');
  // Yedek uç noktaları da aynı yetkili akıştan (areq)
  ok(/areq\('\/api\/backup',\{m:'GET'\}\)/.test(script), 'yedek indirme areq ile değil');
  ok(/areq\('\/api\/restore',\{body:t,ct:'application\/json'\}\)/.test(script), 'geri yükleme areq ile değil');
});

t('sifre_penceresi_yalniz_401de', () => {
  // Madde 42: şifre boşken sunucu 401 dönmez -> pencere hiç açılmamalı. areq içinde askPw
  // yalnız 401 dalında çağrılır; şifre yoksa istek Authorization'sız gider.
  const ar = script.slice(script.indexOf('async function areq('), script.indexOf('function post('));
  ok(ar.length > 50, 'areq yok');
  const i401 = ar.indexOf('r.status==401'), iAsk = ar.indexOf('askPw(');
  ok(i401 >= 0 && iAsk > i401, 'askPw 401 dalından önce çağrılıyor');
  eq((ar.match(/askPw\(/g) || []).length, 1, 'askPw sayısı');
  ok(/if\(pw!=null&&pw!==''\)h\.Authorization=/.test(ar), 'şifre yokken başlık gitmemeli');
  ok(/st\.authOn/.test(script), 'authOn kullanılmıyor');
  ok(/confirm\('Şifre kaldırılacak; aynı ağdaki herkes ayarları değiştirebilir/.test(script), 'boş şifre onayı yok');
});

t('hata_alani_isaretlenir', () => {
  // Madde 31: sunucu {"field":k} dönünce o kutu işaretlenir; kimlikler HTML'de olmalı
  const ids = new Set([...html.matchAll(/\bid="([^"]+)"/g)].map(m => m[1]));
  const keys = [...webCpp.matchAll(/\{"([A-Za-z]+)", "[^"]+", (?:true|false), (?:true|false)\}/g)].map(m => m[1]);
  ok(keys.length >= 41, 'SET_FIELDS okunamadı: ' + keys.length);
  const notOnCard = new Set(['satOn', 'satRem', 'clockView']);   // Uydu sekmesi / saat tıklaması
  const missing = keys.filter(k => !notOnCard.has(k) && !/^s_sg\d$/.test(F.fieldId(k)) && !ids.has(F.fieldId(k)));
  eq(missing.join(','), '', 'kutusu olmayan alan');
  eq(F.fieldId('satGrp'), 's_sg0'); eq(F.fieldId('newpass'), 'p_new'); eq(F.fieldId('aprsWl'), 's_aprsWl');
  ok(/if\(j\.field\)markField\(j\.field\)/.test(script), 'sunucu hatasında alan işaretlenmiyor');
  // Kaydet en altta + açıklama; Cluster yeniden bağlan cluster alanlarının hemen altında
  const iPort = html.indexOf('id="s_cport"'), iRecon = html.indexOf('id="recon"'), iBright = html.indexOf('id="s_bright"'), iSave = html.indexOf('id="saveS"');
  ok(iPort < iRecon && iRecon < iBright && iBright < iSave, 'düğme sırası');
  ok(html.slice(iSave, iSave + 200).includes('Bu karttaki bütün ayarları kaydeder.'), 'Kaydet açıklaması yok');
});

t('yedek_dosyasi', () => {
  eq(F.bkName(1765400000, 180), 'telsiz-panosu-yedek-20251210-2353.json');   // 2025-12-10 20:53 UTC + 3 sa
  eq(F.bkCheck(''), 'Dosya boş');
  eq(F.bkCheck('{'), 'Dosya JSON değil');
  eq(F.bkCheck('[1]'), 'Dosya JSON nesnesi değil');
  eq(F.bkCheck('{"app":"baska","ver":1}'), 'Bu dosya Telsiz Panosu yedeği değil');
  eq(F.bkCheck('{"ver":2}'), 'Yedek sürümü desteklenmiyor');
  eq(F.bkCheck('{"app":"telsiz-panosu","ver":1,"call":"TA1ABC"}'), '');
  eq(F.bkCheck('{"ver":1,"x":"' + 'a'.repeat(9000) + '"}'), 'Dosya çok büyük (en çok 8 KB)');
  eq(F.rstTime(0, 180), 'saat yok');
  eq(F.rstTime(1765400000, 180), '10.12.2025 23:53');
  eq(F.rstTime(1765400000 + 3600, 180), '11.12.2025 00:53');   // gece yarısını aşar
  // Sunucu tarafı (web.cpp putBackup): dosyaya şifre, passcode, Wi-Fi girmez
  const pb = webCpp.slice(webCpp.indexOf('static void putBackup('), webCpp.indexOf('static void hBackup('));
  ok(pb.length > 200, 'putBackup bulunamadı');
  ok(!/webPass|pass|ssid|wifi|passcode/i.test(pb), 'yedekte şifre/Wi-Fi alanı var');
  ok(/\{"newpass", "Yeni şifre", true, false\}/.test(webCpp), 'newpass yedek dışı değil');
  // Geri yükleme şifre boşken kapalı (403) ve OTA için ortak denetim var
  const hr = webCpp.slice(webCpp.indexOf('static void hRestore('), webCpp.indexOf('static void hRestore(') + 200);
  ok(/webAuthRequiredForDanger\(\)/.test(hr), 'restore tehlikeli işlem denetimi yok');
  ok(/sendErr\(403, "Önce bir web şifresi tanımlayın/.test(webCpp), '403 iletisi yok');
});

t('yoklama_az_ve_gizliyken_durur', () => {
  // Titreme düzeltmesi: tek veri zamanlayıcısı (poll) + saat (tick, ağsız); gizli sekmede istek yok
  const iv = [...script.matchAll(/setInterval\(([A-Za-z_]+)\s*,\s*(\d+)\)/g)].map(m => m[1] + '/' + m[2]);
  eq(iv.sort().join(','), 'poll/10000,tick/250');
  ok(/async function poll\(\)\{if\(document\.hidden\)return;/.test(script), 'poll gizli sekmede durmuyor');
  ok(/visibilitychange/.test(script), 'görünür olunca yenileme yok');
  const tick = script.slice(script.indexOf('function tick()'), script.indexOf('function', script.indexOf('function tick()') + 10));
  ok(!/fetch|get\(|post\(/.test(tick), 'tick ağa çıkmamalı');
});

t('harita_gorunumu_kayit', () => {
  const R = 50, v = { z: 3.25, ox: 4.5, oy: -2 };
  const str = F.amViewStr(v, R), back = F.amViewLoad(str, R);
  near(back.z, 3.25, 1e-9); near(back.ox, 4.5, 1e-9); near(back.oy, -2, 1e-9);
  eq(F.amViewLoad(str, 100), null, 'başka yarıçap');                     // yarıçap değişti: sıfırla
  for (const bad of [null, '', '{', 'null', '[]', '"x"', '{"R":50,"z":"2","ox":0,"oy":0}',
                     '{"R":50,"z":0.5,"ox":0,"oy":0}', '{"R":50,"z":99,"ox":0,"oy":0}',
                     '{"R":50,"z":2,"ox":null,"oy":0}', '{"R":50,"z":2,"ox":1e400,"oy":0}'])
    eq(F.amViewLoad(bad, R), null, 'bozuk: ' + bad);
  // Sınır dışı kaydırma kırpılır (görünüm dairenin dışına kaçmaz)
  const c = F.amViewLoad('{"R":50,"z":2,"ox":1000,"oy":0}', R);
  near(c.ox, 25, 1e-9); eq(c.oy, 0);
  ok(!/pw/i.test(str), 'kayıtta şifre olmamalı');
});

t('yerel_saat_etiketi_local', () => {
  ok(!/[ (']TA[ )']/.test(html), 'sayfada "TA" etiketi kaldı');
  ok(/AOS Local/.test(html) && /Gece kapat \(Local\)/.test(html), 'Local etiketleri yok');
});

// Madde 44: takvim ayar seçenekleri lib/contest'teki izinli değerlerle aynı, kaydet/yükle bağlı
t('yarisma_takvimi_ayarlari', () => {
  const h = readFileSync(new URL('../../lib/contest/src/contest.h', import.meta.url), 'utf8')
          + readFileSync(new URL('../../lib/contest/src/contest.cpp', import.meta.url), 'utf8');
  const opts = id => [...html.slice(html.indexOf(`id="${id}"`)).split('</select>')[0].matchAll(/value="(\d+)"/g)].map(m => +m[1]);
  const arr = n => h.match(new RegExp(n + '\\[[^\\]]*\\]\\s*=\\s*\\{([^}]*)\\}'))[1].split(',').map(Number);
  eq(opts('s_ctDays').join(), arr('CT_DAYS_OPT').join());
  eq(opts('s_ctRem').join(), arr('CT_REM_OPT').join());
  eq(opts('s_ctView').join(), '0,1');
  eq((script.match(/\['ctDays','ctView','ctRem'\]/g) || []).length, 2);     // yükle + kaydet
});

t('aprs_passcode_ve_mesaj', () => {
  // Madde 32: yalnız biçim denetimi (passcode HESAPLANMAZ)
  eq(F.apcCheck('0'), ''); eq(F.apcCheck('32767'), ''); eq(F.apcCheck('00012'), '');
  ok(F.apcCheck('32768') !== '', '32768 reddedilmeli');
  ok(F.apcCheck('-1') !== '' && F.apcCheck('12a') !== '' && F.apcCheck('123456') !== '' && F.apcCheck('') !== '', 'bozuk girdi');
  eq(F.msgAckTxt(2), 'gönderildi'); eq(F.msgAckTxt(1), 'gönderilmedi'); eq(F.msgAckTxt(0), '-');
  eq(F.fieldId('aprsPass'), 's_aprsPass');
  // Passcode sayfaya hiçbir yerde doldurulmaz; yedek/geri yükleme alanlarında yok
  ok(!/s_aprsPass'\)\.value=s\./.test(script), 'passcode alanı sunucudan doldurulmamalı');
  ok(/\$\('s_aprsPass'\)\.value=''/.test(script), 'passcode alanı yüklemede boşaltılmalı');
  // Sunucu: passcode SET_FIELDS'te (yedek) değil; yanıtta yalnız aprsPassSet
  const sf = webCpp.slice(webCpp.indexOf('static const SetField SET_FIELDS[]'), webCpp.indexOf('SET_FIELD_COUNT ='));
  ok(sf.length > 0 && !/aprsPass/.test(sf), 'aprsPass yedek alan tablosunda olmamalı');
  const pb = webCpp.slice(webCpp.indexOf('static void putBackup'), webCpp.indexOf('static void hBackup'));
  ok(pb.length > 0 && !/aprsPass/i.test(pb), 'yedekte passcode olmamalı');
  ok(/"\/api\/aprs\/messages"/.test(webCpp), 'mesaj uç noktası yok');
  const hm = webCpp.slice(webCpp.indexOf('static void hAprsMsgs'), webCpp.indexOf('static void hNotify'));
  ok(/checkAuth\(\)/.test(hm), 'mesajlar şifre doluysa yetki istemeli');
});

t('ota_on_denetim', () => {
  // Madde 38: istemci ön denetimi (sunucu da lib/otachk ile denetler)
  const h = new Uint8Array(24); h[0] = 0xE9; h[1] = 6; h[12] = 9; h[13] = 0;
  eq(F.otaPre(h, 1900000, 0x640000), '');
  ok(F.otaPre(null, 0, 0x640000).includes('seçin'), 'dosya yok');
  ok(F.otaPre(h, 1000, 0x640000).includes('küçük'), 'küçük');
  ok(F.otaPre(h, 0x640001, 0x640000).includes('sığmıyor'), 'büyük');
  eq(F.otaPre(h, 0x700000, 0), '');                                  // sınır bilinmiyorsa sunucu karar verir
  const e = Uint8Array.from(h); e[0] = 0x7F;
  ok(F.otaPre(e, 1900000, 0x640000).includes('0xE9'), 'magic');
  const c = Uint8Array.from(h); c[12] = 5;
  ok(F.otaPre(c, 1900000, 0x640000).includes('ESP32-S3'), 'çip');
  const g = Uint8Array.from(h); g[1] = 0;
  ok(F.otaPre(g, 1900000, 0x640000) !== '', 'segment');
  ok(F.otaPre(h.slice(0, 10), 1900000, 0x640000).includes('kısa'), 'kısa başlık');
  // Yükleme yalnız yetkili akıştan (areq), gövde FormData, Content-Type tarayıcıya bırakılır
  ok(/areq\('\/api\/ota',\{body:fd,ct:false\}\)/.test(script), 'OTA areq ile gönderilmeli');
  ok(/if\(opt\.ct!==false\)h\['Content-Type'\]/.test(script), 'areq ct:false desteği yok');
  // Sunucu: aynı tehlikeli işlem denetimi + yükleme işleyicisi
  const hd = webCpp.slice(webCpp.indexOf('static void hOtaDone'), webCpp.indexOf('static void otaRestartTick'));
  ok(/webAuthRequiredForDanger\(\)/.test(hd), 'OTA webAuthRequiredForDanger kullanmalı');
  ok(/"\/api\/ota", HTTP_POST, hOtaDone, hOtaUpload/.test(webCpp), 'OTA rotası yok');
});

console.log('-----------------------');
console.log(`${tests} Tests ${fails} Failures 0 Ignored`);
console.log(fails ? 'FAIL' : 'OK');
process.exit(fails ? 1 : 0);
