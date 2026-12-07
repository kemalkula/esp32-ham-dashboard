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
  '\nreturn {b64,pwCheck,clkOnTap,hdrMode,amClamp,amZoomAt,amPanBy,amViewStr,amViewLoad,AMZ_MIN,AMZ_MAX};')();

t('sifre_denetimi', () => {
  eq(F.pwCheck('abcd', 'abcd'), '');
  eq(F.pwCheck('a'.repeat(32), 'a'.repeat(32)), '');
  eq(F.pwCheck('abcd', 'abce'), 'Yeni şifreler aynı değil');           // önce eşleşme
  eq(F.pwCheck('abc', 'abc'), 'Yeni şifre 4-32 karakter olmalı');
  eq(F.pwCheck('a'.repeat(33), 'a'.repeat(33)), 'Yeni şifre 4-32 karakter olmalı');
  ok(F.pwCheck('şifre1', 'şifre1').includes('ASCII'));
  ok(F.pwCheck('ab\tcd', 'ab\tcd').includes('ASCII'));                  // kontrol karakteri
  eq(F.pwCheck('a b~!', 'a b~!'), '');                                   // 0x20-0x7E (sunucu asciiPrintable)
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
  ['pwm', 'pwmI', 'p_cur', 'p_new', 'p_new2', 'p_upd', 'wscan', 'tU', 'tL', 'amIn', 'amOut', 'amRst']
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

console.log('-----------------------');
console.log(`${tests} Tests ${fails} Failures 0 Ignored`);
console.log(fails ? 'FAIL' : 'OK');
process.exit(fails ? 1 : 0);
