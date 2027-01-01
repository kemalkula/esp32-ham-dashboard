# =====================================================================
#  gen_fonts.ps1 — Türkçe glifli LVGL 8 fontlarını üretir (src/fonts/)
#
#  Gerekenler: Node.js (npx), internet (ilk çalıştırmada lv_font_conv ve
#  Montserrat indirilir). Kullanım (proje klasöründe):
#     powershell -ExecutionPolicy Bypass -File tools\gen_fonts.ps1
#
#  Kaynaklar:
#   - Montserrat-Medium.ttf: github.com/JulietaUla/Montserrat (SIL OFL 1.1).
#     LVGL'in yerleşik Montserrat fontları da bu kesimden üretilir.
#   - Simgeler (LV_SYMBOL_*): LVGL deposundaki
#     scripts/built_in_font/FontAwesome5-Solid+Brands+Regular.woff
#     (yalnız 16 ve 20 px'e eklenir; klavye, Wi-Fi, düğme simgeleri).
#   - lv_font_conv 1.5.3 (npm, lvgl/lv_font_conv)
# =====================================================================
$ErrorActionPreference = "Stop"
$proj   = Split-Path -Parent $PSScriptRoot
$out    = Join-Path $proj "src\fonts"
$work   = Join-Path $env:TEMP "telsiz-panosu-fontgen"
New-Item -ItemType Directory -Force $out, $work | Out-Null

$ttf = Join-Path $work "Montserrat-Medium.ttf"
if (-not (Test-Path $ttf)) {
    Invoke-WebRequest -UseBasicParsing -OutFile $ttf `
        "https://raw.githubusercontent.com/JulietaUla/Montserrat/master/fonts/ttf/Montserrat-Medium.ttf"
}
# Kalın kesim (açılış çağrı işareti, SAAT rakamları): aynı depo, aynı lisans (OFL)
$ttfB = Join-Path $work "Montserrat-Bold.ttf"
if (-not (Test-Path $ttfB)) {
    Invoke-WebRequest -UseBasicParsing -OutFile $ttfB `
        "https://raw.githubusercontent.com/JulietaUla/Montserrat/master/fonts/ttf/Montserrat-Bold.ttf"
}
# FontAwesome: PlatformIO'nun indirdiği LVGL kopyasından
$fa = Join-Path $env:USERPROFILE ".pio-ws\telsiz-panosu\libdeps\waveshare-s3-lcd43\lvgl\scripts\built_in_font\FontAwesome5-Solid+Brands+Regular.woff"
if (-not (Test-Path $fa)) { throw "FontAwesome bulunamadi: once 'pio run' ile LVGL'i indirin ($fa)" }

# ASCII 0x20-0x7E + ° ± · + Türkçe (Ç Ö Ü ç ö ü Ğ ğ İ ı Ş ş)
$latin = "0x20-0x7E,0xB0,0xB1,0xB7,0xC7,0xD6,0xDC,0xE7,0xF6,0xFC,0x11E,0x11F,0x130,0x131,0x15E,0x15F"
# LVGL 8.3 yerleşik fontlarındaki simge listesi (scripts/built_in_font/built_in_font_gen.py)
$syms = "61441,61448,61451,61452,61453,61457,61459,61461,61465,61468,61473,61478,61479,61480,61502,61507,61512,61515,61516,61517,61521,61522,61523,61524,61543,61544,61550,61552,61553,61556,61559,61560,61561,61563,61587,61589,61636,61637,61639,61641,61664,61671,61674,61683,61724,61732,61787,61931,62016,62017,62018,62019,62020,62087,62099,62212,62189,62810,63426,63650"

function Conv($size, $withSyms, $range, $bold = $false) {
    $name = if ($bold) { "font_trb_$size" } else { "font_tr_$size" }
    $src  = if ($bold) { $ttfB } else { $ttf }
    $cargs = @("--yes", "lv_font_conv@1.5.3", "--bpp", "4", "--size", "$size", "--no-compress",
              "--font", $src, "-r", $range)
    if ($withSyms) { $cargs += @("--font", $fa, "-r", $syms) }
    $cargs += @("--format", "lvgl", "--lv-font-name", $name, "-o", (Join-Path $out "$name.c"), "--force-fast-kern-format")
    Write-Host "npx $($cargs -join ' ')"
    & npx @cargs
    if ($LASTEXITCODE -ne 0) { throw "lv_font_conv hata ($size)" }
    # Dosya başlığındaki "Opts:" satırından yerel klasör yollarını temizle
    $f = Join-Path $out "$name.c"
    $txt = [IO.File]::ReadAllText($f)
    $txt = $txt.Replace($ttfB, "Montserrat-Bold.ttf").Replace($ttf, "Montserrat-Medium.ttf").Replace($fa,"FontAwesome5-Solid+Brands+Regular.woff").Replace($f, "$name.c")
    [IO.File]::WriteAllText($f, $txt, (New-Object Text.UTF8Encoding($false)))
}

Conv 14 $false "$latin,0xA9"      # harita yer adlari (madde 47); 0xA9 = telif isareti
Conv 16 $true  $latin
Conv 20 $true  $latin
Conv 24 $false $latin
Conv 28 $false $latin
# 48 px: saat rakamları, YAYILIM kutuları, hava sıcaklığı (°) ve açılış ekranındaki çağrı işareti (A-Z, /)
Conv 48 $false "0x2D-0x3A,0x3F,0x41-0x5A,0xB0"
# Kalın (Montserrat Bold) — yalnız gereken glifler, flash'ı şişirmemek için:
#   48 / 28 px: - . / 0-9 : A-Z  (açılış çağrı işareti; çağrı işareti yalnız ASCII
#               A-Z 0-9 / - olabilir, Türkçe harf girilemez -> Türkçe glif gerekmez;
#               48 px ayrıca SAAT sekmesindeki iki saatli görünümün rakamları)
#   140 px    : - 0-9 :      (SAAT sekmesi tek saat görünümü, "--:--:--" dahil)
Conv 48  $false "0x2D-0x3A,0x41-0x5A" $true
Conv 28  $false "0x2D-0x3A,0x41-0x5A" $true
Conv 140 $false "0x2D,0x30-0x3A"      $true
Write-Host "Tamam: $out"
