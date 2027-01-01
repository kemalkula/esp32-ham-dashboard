# Telsiz İstasyonu Panosu (TA1KE)

*An amateur radio station dashboard for the Waveshare ESP32-S3-Touch-LCD-4.3 (UTC clock, propagation, gray line map, DX cluster, IARU R1 band plan, satellite passes, APRS-IS). Documentation is in Turkish.*

Waveshare **ESP32-S3-Touch-LCD-4.3** (800x480 dokunmatik) için amatör telsiz istasyonu panosu. Karanlık temalı, dokunmatik sekmeli LVGL arayüzü ve aynı bilgileri gösteren bir web paneli:

| Sekme | İçerik |
|---|---|
| SAAT | Büyük UTC ve yerel saat, lokatöre göre gün doğumu/batımı ve gray line durumu, hava durumu (Open-Meteo) |
| YAYILIM | Gray line dünya haritası, SFI / SN / A / K / X-ray, HF bant koşulları (hamqsl.com) |
| DX | Telnet DX cluster spotları: ülke, yön ve mesafe, bant planı segmenti, bant/çağrı/mod filtresi |
| BANT | IARU Bölge 1 bant planı, Türkiye tahsisi, SSB yan bandı (LSB/USB), FT8 frekansı |
| UYDU | 24 saatlik uydu geçişleri (SGP4, Celestrak TLE), hatırlatma, Türksat çanak açıları |
| APRS | APRS-IS'ten yakındaki istasyonlar (yalnız dinleme), yaklaşma alarmı |
| TAKVİM | DX yarışma takvimi (contestclock.com): ajanda ve liste, mod/bant süzgeci, yıldızlı yarışma hatırlatması |
| AYARLAR | İstasyon bilgileri (Türkçe Q klavye), Wi-Fi ağları, ekran koruyucu, parlaklık, bildirimler |

**Yeni başlayanlar için:** [Kullanım kılavuzu](docs/KULLANIM_KILAVUZU.md): her ekranın ne gösterdiği, SFI/A/K değerlerinin anlamı, LSB/USB, uydu ve APRS kullanımı, pil güvenliği.

> **Durum:** Arduino-ESP32 3.3.11 (pioarduino) + ESP-IDF 5.5 + LVGL 8.3.11 ile kartta çalışıyor. Host birim testleri (Unity, MSVC + ASan) temiz. Aşağıdaki teknik ayrıntılar geliştirme sırasında tutulan notlardır; "Donanım test listesi" kartta elle yapılacak kontrolleri sıralar.

## Hızlı başlangıç

1. VS Code + PlatformIO kurun (ayrıntı: "Kurulum").
2. `include/config.example.h` dosyasını `include/config.h` olarak kopyalayın, çağrı işaretinizi, lokatörünüzü ve isterseniz Wi-Fi bilgilerinizi yazın. **`config.h` depoya eklenmez** (`.gitignore`).
3. Derleyip yükleyin: `pio run -t upload`.
4. Wi-Fi bilgisi girmediyseniz kart **TelsizPanosu-Kurulum** adlı bir erişim noktası açar; telefonla bağlanıp `192.168.4.1` adresinden ayarlayın.
5. **Web şifresini değiştirin** (AYARLAR → Sistem → Web paneli). Varsayılan şifre `config.example.h`'de herkese açıktır.

## Lisans ve teşekkürler

Bu projenin kodu **MIT lisansı** ile dağıtılır (bkz. [LICENSE](LICENSE)). Kullanılan üçüncü taraf bileşen ve veriler kendi lisanslarına tabidir:

| Bileşen / veri | Lisans / koşul | Kullanım |
|---|---|---|
| [LVGL](https://lvgl.io/) 8.3 | MIT | Arayüz kütüphanesi |
| [WiFiManager](https://github.com/tzapu/WiFiManager) | MIT | Kurulum portalı |
| [hopperpop/Sgp4](https://github.com/Hopperpop/Sgp4-Library) | MIT | Uydu yörünge hesabı |
| Arduino-ESP32 / ESP-IDF | LGPL-2.1 / Apache-2.0 | Çekirdek |
| [Montserrat](https://github.com/JulietaUla/Montserrat) fontu | SIL Open Font License 1.1 | `src/fonts/` (lv_font_conv ile üretildi) |
| FontAwesome simgeleri (LVGL kopyası) | SIL OFL 1.1 | Font içindeki simgeler |
| [Natural Earth](https://www.naturalearthdata.com/) 1:110m | Kamu malı | Gray line harita maskesi |
| [Natural Earth](https://www.naturalearthdata.com/) 1:10m coastline | Kamu malı | Web panelindeki APRS haritasının kıyı çizgisi (`tools/gen_coast.py`) |
| [Natural Earth](https://www.naturalearthdata.com/) 1:10m land, admin 0/1 | Kamu malı | Cihazdaki APRS haritası: kara, ülke ve il sınırı (`data/harita.bin`) |
| [OpenStreetMap](https://www.openstreetmap.org/copyright) | © OpenStreetMap contributors, [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) | Cihazdaki APRS haritası: yollar, göller, yer adları (`data/harita.bin`; bu dosya MIT değil ODbL altındadır) |
| [Hamlib](https://github.com/Hamlib/Hamlib) `rigs/kenwood/kenwood.c`, `ts480.c` | LGPL-2.1 (yalnız okundu, kod alınmadı) | TS-480 CAT komut biçimlerinin doğrulanması (`lib/cat480`) |
| [Open-Meteo](https://open-meteo.com/) | Veri CC BY 4.0, ücretsiz API yalnız ticari olmayan kullanım | Hava durumu (atıf ekranda) |
| [hamqsl.com](https://www.hamqsl.com/) (N0NBH) | Kamuya açık XML | Güneş ve yayılım verisi |
| [contestclock.com](https://contestclock.com/) | Veri **CC BY 4.0** | Yarışma takvimi (atıf TAKVİM sekmesinin altında: "Kaynak: contestclock.com (CC BY 4.0)"); günde en çok bir başarılı istek |
| [Celestrak](https://celestrak.org/) | Kamuya açık GP verisi | Uydu TLE'leri |
| [AD1C Country Files](https://www.country-files.com/) (cty.dat) | Kullanım koşulları için kaynağa bakın | `lib/ctydb` önek → ülke tablosu |
| APRS-IS ([aprs2.net](http://www.aprs2.net/)) | Yalnız dinleme (`pass -1`) | APRS verisi |
| IARU Bölge 1 bant planı, BTK amatör telsizcilik düzenlemeleri | Kamuya açık belgeler | `lib/bandplan` |

Türk bayrağı ölçüleri 2893 sayılı Türk Bayrağı Kanunu cetvelinden hesaplanır; Wikimedia Commons `Flag_of_Turkey.svg` yalnız testte karşılaştırma için koordinat referansı olarak kullanıldı (dosya depoda yok).

Hazırlayan: TA1KE. Hata bildirimi ve öneriler için GitHub'da "Issue" açabilirsiniz. Kodun büyük bölümü Claude (Anthropic) yardımıyla yazıldı.

## Donanım

| Öğe | Değer |
|---|---|
| Kart | Waveshare ESP32-S3-Touch-LCD-4.3 (ESP32-S3-WROOM-1-N16R8) |
| Flash / PSRAM | 16 MB Quad flash / 8 MB Octal (OPI) PSRAM |
| Ekran | 4.3" 800x480 RGB, ST7262, 16 bit RGB565 paralel arayüz |
| Dokunmatik | GT911 kapasitif, I2C |
| IO genişletici | CH422G (arka ışık, LCD/dokunmatik reset, TF kart CS, USB/CAN seçimi) |
| Besleme | USB-C 5 V (ek bir şey bağlamaya gerek yok) |

Bu sürümde RS485, CAN, TF kart ve sensör girişi kullanılmıyor; pinleri aşağıda yalnızca belge amaçlı.

## Doğrulanmış pin haritası

**Kaynak:** Waveshare'in resmi GitHub deposu `waveshareteam/ESP32-S3-Touch-LCD-4.3` (2026-12-04'te okundu):
- `examples/Arduino/examples/08_DrawColorBar/waveshare_lcd_port.h` (RGB pinleri, zamanlama, EXIO bitleri)
- `examples/Arduino/libraries/ESP32_Display_Panel/src/board/supported/waveshare/BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_4_3.h` (GT911, CH422G, PCLK polaritesi)
- `examples/Arduino/examples/03_SD_Test`, `02_RS485_Test`, `06_TWAItransmit` (SD, RS485, CAN, USB_SEL)
- CH422G register adresleri: `esp-arduino-libs/ESP32_IO_Expander`, `src/port/esp_io_expander_ch422g.c`

Wiki sayfası (waveshare.com/wiki/ESP32-S3-Touch-LCD-4.3) otomatik erişime 403 döndürdüğü için okunamadı; değerler yukarıdaki resmi örnek kodlardan alındı.

### RGB panel (ESP32 GPIO, 3.3 V)

| Sinyal | GPIO | Sinyal | GPIO | Sinyal | GPIO |
|---|---|---|---|---|---|
| DE | 5 | VSYNC | 3 | HSYNC | 46 |
| PCLK | 7 | DISP | – | LCD RST | CH422G EXIO3 |
| B0 | 14 | G0 | 39 | R0 | 1 |
| B1 | 38 | G1 | 0 | R1 | 2 |
| B2 | 18 | G2 | 45 | R2 | 42 |
| B3 | 17 | G3 | 48 | R3 | 41 |
| B4 | 10 | G4 | 47 | R4 | 40 |
|  |  | G5 | 21 |  |  |

Zamanlama (resmi örnek): PCLK 16 MHz, HSYNC pulse 4 / back porch 8 / front porch 8, VSYNC pulse 4 / back porch 8 / front porch 8, PCLK aktif-negatif, HSYNC/VSYNC polaritesi 0.

### I2C hattı ve CH422G

| Öğe | Değer |
|---|---|
| I2C SDA / SCL | GPIO 8 / GPIO 9 (400 kHz) |
| GT911 INT | GPIO 4 |
| GT911 adresi | 0x5D (reset sırasında INT LOW tutulur; kod 0x14'ü de dener) |
| CH422G | Klasik tek adresli bir cihaz değil: 0x24 = sistem ayarı (WR_SET), 0x38 = IO0-7 çıkış (WR_IO), 0x26 = IO giriş. ESP32_Display_Panel bu yonga için "0x20" adresini yazıyor; bu kütüphanenin kendi gösterimi, gerçek I2C trafiği yukarıdaki adreslere gidiyor. |
| EXIO1 | Dokunmatik reset (TP_RST) |
| EXIO2 | Arka ışık (LCD_BL, yalnız aç/kapa, PWM yok) |
| EXIO3 | LCD reset |
| EXIO4 | TF kart CS |
| EXIO5 | USB_SEL: LOW = GPIO19/20 USB'de, HIGH = GPIO19/20 CAN'de. Firmware LOW bırakır. |

### Kullanılmayan çevre birimleri

| Öğe | GPIO |
|---|---|
| TF kart SPI | MOSI 11, CLK 12, MISO 13, CS = EXIO4 |
| RS485 | RX 15, TX 16 (UART1); CAT (TS-480) için kullanılabilir, U7 sökülerek: bkz. "CAT kontrolü" |
| CAN (TWAI) | RX 19, TX 20 (USB_SEL = HIGH iken) |

ESP32-S3 hatırlatmaları: GPIO'lar 3.3 V'tur, 5 V sinyal doğrudan bağlanmaz. GPIO0, 3, 45, 46 strapping pinleridir ve bu kartta ekrana ayrılmıştır; boşta pin pek kalmaz. Wi-Fi açıkken ADC2 kullanılamaz.

## Platform ve ekran sürücüsü

| Öğe | Değer |
|---|---|
| PlatformIO platformu | **pioarduino 55.03.311** (`platform-espressif32.zip`, GitHub sürümü) |
| Arduino çekirdeği | **Arduino-ESP32 3.3.11** |
| ESP-IDF | **5.5** (önceden derlenmiş kütüphaneler `CONFIG_IDF_INIT_VERSION "5.5.5"`) |
| Ekran sürücüsü | Doğrudan ESP-IDF `esp_lcd_new_rgb_panel` (`src/board.cpp`), Arduino_GFX kaldırıldı |
| Çerçeve tamponu | 1 adet (`num_fbs = 1`), PSRAM'de (`flags.fb_in_psram = 1`), 768 000 B |
| Bounce buffer | `bounce_buffer_size_px = 800 * 10` = 8000 px (16 000 B); sürücü **iki** tane ayırır: 32 000 B dahili RAM |
| PCLK | **16 MHz** (`LCD_PCLK_HZ`, config.h) → 800x480 + porch'lar (820x500) ≈ **39 Hz** yenileme |
| Zamanlama | HSYNC pulse 4 / back 8 / front 8, VSYNC pulse 4 / back 8 / front 8, PCLK aktif-negatif |
| LVGL | **8.3.11** (değişmedi), çizim tamponu dahili RAM'de 20 satır (32 000 B) |

**Neden pioarduino 55.03.311:** 2026-12-04 itibarıyla en yeni kararlı pioarduino sürümleri 61.04.00 (ESP-IDF 6.1) ve 55.03.313 (Arduino 3.3.13, ESP-IDF 5.5). İş tanımı ESP-IDF 5.x istediği için 55.x serisi seçildi; ama 55.03.312 ve 55.03.313 `platform.json` içinde PlatformIO Core **>= 6.2.0** istiyor, bu bilgisayarda Core 6.1.19 kurulu. Core'u yükseltmeden çalışan en yeni sürüm 55.03.311 (Core >= 6.1.19). Core'u yükseltirseniz `platformio.ini`'deki adresi `55.03.313` yapabilirsiniz.

**Bounce buffer nasıl çözüyor:** Eski sürücüde (Arduino_GFX 1.4.9, IDF 4.4) LCD DMA'sı her satırı doğrudan PSRAM'deki çerçeve tamponundan okuyordu. LVGL flush'ı PSRAM'e yazarken (özellikle dokunup kaydırırken) PSRAM veri yolu doluyor, DMA zamanında veri alamıyor ve ekranın alt kısmı kayıyor/titriyordu. Bounce buffer modunda DMA yalnız dahili RAM'deki iki küçük tampondan (10'ar satır) okur; bu tamponları sürücünün kesme rutini PSRAM'den CPU ile doldurur. PSRAM yükü artınca kesme biraz gecikse de DMA aç kalmaz.

**Flush ve yırtılma (tearing):** LVGL'in `flush_cb`'si `esp_lcd_panel_draw_bitmap` çağırır. ESP-IDF 5.5'te (kaynak: `components/esp_lcd/rgb/esp_lcd_panel_rgb.c`, `rgb_panel_draw_bitmap`) bu çağrı, verilen tampon çerçeve tamponunun dışındaysa pikselleri CPU ile çerçeve tamponuna **senkron** kopyalar; bounce modunda önbellek geri yazımı gerekmez (kesme rutini PSRAM'i önbellek üzerinden okur). Çağrı dönünce kopya bitmiştir, bu yüzden hemen `lv_disp_flush_ready()` çağrılır. Tek çerçeve tamponu olduğu için tarama sürerken yazılan bölgede yırtılma olabilir; `LCD_FLUSH_WAIT_FRAME 1` (varsayılan) iken her LVGL yenilemesinin ilk parçası, panelin kareyi bitirdiği `on_frame_buf_complete` olayını (en çok 60 ms) bekler. Bu yırtılmayı azaltır, kare hızını panel hızıyla (~39 Hz) sınırlar. Arayüz ağırlaşırsa `0` yapılabilir.

**Kaynak (2026-12-04'te okundu):** Waveshare'in resmi deposu `waveshareteam/ESP32-S3-Touch-LCD-4.3` (dal `master`):
- `examples/ESP-IDF/08_lvgl_v8_demo/components/waveshare_rgb_lcd_port.h`: `EXAMPLE_LCD_PIXEL_CLOCK_HZ (16 * 1000 * 1000)`, `EXAMPLE_RGB_BOUNCE_LINES 10`, `EXAMPLE_RGB_BOUNCE_BUFFER_SIZE (H_RES * 10)`.
- `examples/ESP-IDF/08_lvgl_v8_demo/components/waveshare_rgb_lcd_port.c`: `esp_lcd_rgb_panel_config_t` (zamanlama 4/8/8, 4/8/8, `pclk_active_neg = 1`, `data_width 16`, `fb_in_psram = 1`, `bounce_buffer_size_px`).
- `examples/Arduino/libraries/ESP32_Display_Panel/src/board/supported/waveshare/BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_4_3.h`: `ESP_PANEL_BOARD_LCD_RGB_CLK_HZ (16 * 1000 * 1000)`, `ESP_PANEL_BOARD_LCD_RGB_BOUNCE_BUF_SIZE (ESP_PANEL_BOARD_WIDTH * 10)`.
- Waveshare örneği 08_lvgl_v8_demo, LVGL'i `esp_lv_adapter` ile ve yırtılma önleme için **2 çerçeve tamponuyla** sürüyor; biz bellek ve basitlik için 1 tampon + çerçeve sonu beklemesi kullanıyoruz.

**Neden LVGL 9'a geçilmedi:** Bu işin amacı yalnız ekran sürücüsünü değiştirip titremeyi gidermekti. LVGL 9 ekran/girdi API'sini (`lv_display_t`, `lv_indev_t`, stil ve font adları, `lv_table`/`lv_msgbox`) değiştiriyor; `src/ui.cpp`'nin büyük kısmı yeniden yazılmalı ve tüm sekmeler yeniden test edilmeli. İki değişikliği aynı anda yapmak, kartta bir sorun çıkarsa nedenini ayırt etmeyi zorlaştırır. LVGL 8.3.11 IDF 5.5 ile sorunsuz derleniyor.

GT911 ve CH422G için küçük, bağımlılıksız sürücüler `src/board.cpp` içinde (doğrudan `Wire`); değişmedi.

## Kullanılan kütüphaneler (platformio.ini `lib_deps`)

| Kütüphane | Sürüm | Görev |
|---|---|---|
| lvgl/lvgl | 8.3.11 | Arayüz |
| tzapu/WiFiManager | 2.0.17 | İlk kurulum portalı (AP + web) |
| (çekirdekle gelen) WiFi, HTTPClient, WiFiClientSecure, Preferences, Wire | Arduino-ESP32 3.3.11 | Ağ, NVS, I2C |
| (ESP-IDF) `esp_lcd` RGB panel | ESP-IDF 5.5 | RGB panel sürücüsü, bounce buffer |
| (çekirdekle gelen) WebServer, ESPmDNS | Arduino-ESP32 3.3.11 | Web paneli (port 80, Basic Auth), `telsiz-panosu.local` |
| Montserrat Medium (SIL OFL 1.1) + FontAwesome (LVGL kopyası) | lv_font_conv 1.5.3 ile üretildi | `src/fonts/` Türkçe glifli fontlar |
| AD1C cty.dat | 2026-11-30 sürümü | `lib/ctydb` önek -> ülke tablosu (`tools/gen_cty.py`) |
| hopperpop/Sgp4 (MIT) | 1.0.3 | Uydu yörüngesi (SGP4). Yalnız alt düzey `twoline2rv`, `sgp4`, `rv2azel`, `getJulianFromUnix` çağrılır (`lib/satpass/src/satlook.cpp`) |
| Natural Earth 1:110m land (kamu malı) | GitHub nvkelso/natural-earth-vector master, VERSION 5.2.0-pre, `geojson/ne_110m_land.geojson` (2026-12-06) | Gray line haritasının kara/deniz maskesi; derleme anında `tools/gen_landmask.py` ile `lib/graymap/src/landmask_data.cpp`'ye çevrildi (ham dosya depoda yok) |

Web için AsyncWebServer yerine çekirdekteki `WebServer` seçildi: ek kütüphane (AsyncTCP) gerektirmiyor, Basic Auth hazır, ayrı bir FreeRTOS görevinde LVGL'den bağımsız çalışıyor.

WiFiManager 2.0.17, Arduino-ESP32 3.3.11 ile uyarısız derleniyor (kendi kodumuzda API değişikliği gerekmedi: `esp_wifi_get_config`, `WiFi.disconnect(true)`, `ESP.restart`, `heap_caps_*`, `configTzTime`, `Preferences`, `Wire`, FreeRTOS çağrıları aynı kaldı).

PlatformIO bunları ilk derlemede kendisi indirir.

## Proje yapısı

```
telsiz-panosu/
├─ platformio.ini          platform (pioarduino), kart, PSRAM/flash, bölümlendirme, kütüphaneler
├─ include/
│  ├─ config.example.h     örnek ayarlar (depoya girer)
│  ├─ config.h             sizin ayarlarınız (.gitignore'da)
│  └─ lv_conf.h            LVGL ayarları
├─ lib/pano_parse/         donanımsız ayrıştırma: hamqsl XML, "DX de" satırı, frekans->bant,
│                          telnet satır okuyucu, cluster giriş istemi/doğrulama
├─ lib/bandplan/           IARU R1 bant planı tablosu (const), frekans->segment arama, kısa satırlar (bpTicker*, ekranda artık kullanılmıyor)
├─ lib/hamcalc/            lokatör <-> enlem/boylam, büyük daire yön/mesafe, gün doğumu/batımı (NOAA), gray line
├─ lib/ctydb/              cty.dat önek tablosu (üretilmiş, flash'ta) ve çağrı -> ülke arama
├─ lib/phoneloc/           telefondan konum: tek kullanımlık kod, veri denetimi; ev/saha lokatörü (qth.h)
├─ docs/pages/konum/       telefonun açtığı HTTPS sayfa (GitHub Pages, `gh-pages` dalından yayında)
├─ lib/spotgeo/            spot -> ülke + konum (yorumdaki lokatör öncelikli) + yön/mesafe
├─ lib/dxfilter/           DX filtreleri: bant VE çağrı alt dizesi VE mod (HEPSİ/CW/SSB/DİJİTAL/FT8)
├─ lib/wifilist/           kayıtlı Wi-Fi listesi (en çok 10), doğrulama, bağlanma sırası planı, tarama listesi, ekranda gösterilen ad
├─ lib/netguard/           internet çekiminde sessizlik (15 sn) ve toplam süre (120 sn) sınırı
├─ lib/autonav/            otomatik sekme gezinme kararı
├─ lib/flaggeo/            Türk bayrağı geometrisi ve kenar yumuşatma (açılış ekranı)
├─ lib/jsonw/              küçük JSON yazıcı (web uç noktaları)
├─ lib/wxparse/            Open-Meteo: istek adresi, JSON ayrıştırma, WMO -> Türkçe metin, derece -> pusula,
│                          WMO + gündüz/gece -> ikon (wxIconFor / wxIconParts / emoji)
├─ lib/opinfo/             açılış ekranı ad soyad / e-posta temizleme ve doğrulama (UTF-8, bayt sınırı)
├─ lib/trkb/               Türkçe Q ekran klavyesi haritaları, Türkçe büyük/küçük harf (i↔İ, ı↔I),
│                          çağrı/sunucu/ASCII doğrulaması (ekran, web ve portal ortak)
├─ lib/dispset/            yazılım parlaklığı (örtü saydamlığı), SAAT görünümü (iki saat / tek saat), üst çubuk saati,
│                          ekran koruyucu kararları (süre, gece aralığı, SS:DD ayrıştırma), sekme yazılarının tazelenme kuralı
├─ lib/battery/            Li-ion gerilim -> yüzde eğrisi, bölücü oranı, yumuşatma (EMA), histerezis, şarj/dolu/düşük tahmini
├─ lib/graymap/            gray line haritası: 1 bit kara maskesi (RLE), güneş konumu, piksel rengi, parça parça çizim, zamanlama
├─ lib/satpass/            uydu kataloğu, TLE ayrıştırma/sağlama, geçiş arama, GEO az/el, hatırlatma; satlook = SGP4 sarmalayıcı
├─ lib/aprs/               APRS-IS satırı çözümleyici (sıkıştırılmamış, sıkıştırılmış, Mic-E, nesne/öğe, üçüncü taraf),
│                          istasyon tablosu, yaklaşma alarmı kararı, izleme listesi, giriş satırı
├─ lib/aprsmap/            APRS haritası: azimuthal equidistant izdüşüm, ölçek/halkalar, kıyı verisi (Natural Earth 1:10m,
│                          üretilmiş), kırpma ve RGB565 çizim, etiket çakışma önleme, soluklaşma, zamanlama
├─ lib/cat480/             Kenwood TS-480 CAT: komut izin listesi (tek kapı), komut üretici, ';' akış çözücü,
│                          IF/FA/MD/ID çözümü, QSY bant planı uyarısı, spot -> mod önerisi
├─ lib/notify/             ortak bildirim halkası, gece sessiz kararı, tekrar bekleme (cooldown), UTF-8 kısaltma
├─ lib/aprsmsg/            APRS mesajları: alıcı eşleme, ayrıştırma, tekrar eleme, ack hız sınırı, ack satırı, GÖNDERME İZNİ (madde 32)
├─ lib/otachk/             OTA ön denetimleri: ESP uygulama başlığı (0xE9, segment, çip), boyut, ilerleme (madde 38)
├─ lib/contest/            yarışma takvimi: akış JSON ayrıştırıcı, tarih, süzgeç, gün grupları, metinler, yıldız/hatırlatma,
│                          önbellek paketi (CRC, iki yuva), istek aralığı (madde 44)
├─ lib/webcfg/             web şifresi kuralları (boş = şifresiz, 4-32, tehlikeli işlem), yedek JSON ayrıştırıcı
├─ lib/rstlog/             açılış nedeni Türkçe metinleri, son 5 açılış halka listesi
├─ tools/gen_fonts.ps1     Türkçe fontları üretir (lv_font_conv)
├─ tools/gen_cty.py        cty.dat -> lib/ctydb/src/cty_data.cpp
├─ tools/gen_coast.py      Natural Earth 1:10m coastline -> lib/aprsmap/src/coast_data.cpp (bölge kırpma, sadeleştirme)
├─ tools/gen_map.py        Natural Earth + OpenStreetMap -> data/harita.bin (sadeleştirme, bölünmüş yolları birleştirme, parçalama)
├─ data/harita.bin         APRS haritasının vektör verisi (~1,6 MB, firmware'e gömülür; ODbL)
├─ tools/gen_landmask.py   Natural Earth 1:110m land -> lib/graymap/src/landmask_data.cpp (yalnız Python stdlib)
├─ test/
│  ├─ fixtures/            gerçek hamqsl solarxml.php (2026-12-04) ve Open-Meteo (2026-12-05) yanıtları
│  ├─ test_parse/          Unity birim testleri: ayrıştırıcılar, telnet, giriş doğrulama
│  ├─ test_bandplan/       Unity birim testleri: bant planı tablosu, arama, biçimlendirme, UTF-8
│  ├─ test_hamcalc/        lokatör, yön/mesafe, gün doğumu/batımı referansları
│  ├─ test_cty/            önek arama, çağrı normalleştirme, spot konumu
│  ├─ test_dxfilter/       mod tespiti ve filtre birleşimi
│  ├─ test_wifilist/       liste ekle/sil/güncelle, doğrulama, bağlanma sırası
│  ├─ test_netguard/       çekimde sessizlik ve toplam süre sınırı
│  ├─ test_misc/           otomatik gezinme, JSON yazıcı, bayrak geometrisi
│  ├─ test_weather/        Open-Meteo ayrıştırma (gerçek yanıt), WMO metinleri, pusula, istek adresi
│  ├─ test_opinfo/         operatör adı/e-posta doğrulama, UTF-8'i bölmeden kısaltma
│  ├─ test_uiset/          Türkçe klavye haritası, büyük/küçük harf, çağrı/sunucu doğrulama, parlaklık, saat görünümü,
│  │                       üst çubuk saati, ekran koruyucu
│  ├─ test_battery/        pil eğrisi, bölücü, yumuşatma, histerezis, şarj eğilimi
│  ├─ test_graymap/        maske noktaları (Edirne/Ankara kara, Karadeniz/Atlantik deniz), güneş konumu, renk, zamanlama
│  ├─ test_satpass/        TLE sağlama/epoch/yanıt, geçiş arama, GEO açıları; SGP4 ile ISS ve Türksat 4A (fixtures/celestrak_tle_2026-12-06.txt)
│  ├─ test_aprs/           APRS101 örnek paketleri, Mic-E, sıkıştırılmış, tablo, alarm kuralları
│  ├─ test_cat480/         izin listesi (TX/PS/PC/AN/EX/AI reddi, kaba kuvvet), akış sınırları/taşma, IF/FA/MD/ID, QSY uyarısı
│  ├─ test_aprsmap/        izdüşüm (hamcalc ile), halkalar, kapsama, kırpma/çizim taşması, kıyı verisi, etiketler
│  ├─ test_vmap/           vektör harita: kara/deniz/göl doğruluğu, görünümler arası tutarlılık, bozuk veri, yer adları
│  ├─ test_notify/         halka, sessiz aralık, cooldown, UTF-8 kısaltma
│  ├─ test_aprsmsg/        alıcı eşleme (TA1KEA/TA1KE1 ret), msgno, ack/rej, süzgeç, tekrar, hız sınırı, gönderme izni, logresp
│  ├─ test_otachk/         uygulama başlığı, boyut, yüzde
│  ├─ test_contest/        parçalı/kesik/bozuk JSON, kaçışlar, yıl geçişi, Local gün sınırı, süzgeç, önbellek, hatırlatma
│  ├─ test_webcfg/         web şifresi kuralları, yedek JSON ayrıştırıcı (kaçış, bozuk girdi, sınır), açılış nedeni listesi
│  └─ test_web_js/         web sayfası JS'i (node): saf fonksiyonlar, kimlikler, yetkili istek akışı, yedek
└─ src/
   ├─ main.cpp             setup/loop, LVGL döngüsü
   ├─ board.h/.cpp         pinler, CH422G, RGB panel (esp_lcd + bounce buffer), GT911, LVGL sürücüleri
   ├─ app_state.h/.cpp     görevler arası paylaşılan veri, mutex, NVS ayarları
   ├─ net.h/.cpp           Wi-Fi (çoklu ağ, tarama) + NTP + portal, çekim görevi (hamqsl + Open-Meteo, sırayla), DX cluster
   ├─ battery_mon.h/.cpp   pil ölçümü: IO6 analogReadMilliVolts ortalaması (ayar kapalıyken okunmaz)
   ├─ wifi_store.h/.cpp    kayıtlı ağ listesi NVS'te (isim alanı "wifinet"), eski IDF kaydının taşınması
   ├─ ota.h/.cpp           Wi-Fi ile güncelleme (Update kütüphanesi, web görevinde), rollback "sağlam" işareti
   ├─ reset_log.h/.cpp     açılış nedeni (esp_reset_reason), son 5 açılış NVS'te (isim alanı "rstlog", yalnız setup()'ta yazılır)
   ├─ station.h            istasyon konumu ve güneş bilgisi (UI ve web ortak)
   ├─ web.h/.cpp           web paneli: WebServer görevi, JSON uç noktaları, Basic Auth, mDNS
   ├─ web_page.h           tek sayfalık web arayüzü (HTML/CSS/JS, flash'ta)
   ├─ splash.h/.cpp        açılış ekranı: solda bayrak, sağda çağrı işareti / ad soyad / e-posta
   ├─ sat.h/.cpp           uydu: TLE deposu (PSRAM), "sat" hesap görevi (PSRAM yığını), hatırlatma
   ├─ cat.h/.cpp           CAT (TS-480) görevi (PSRAM yığını, UART1, varsayılan kapalı), onaylı QSY kuyruğu
   ├─ contest_cal.h/.cpp   yarışma takvimi deposu (PSRAM), flash önbelleği, yıldızlar (NVS), hatırlatma
   ├─ aprs_is.h/.cpp       APRS-IS dinleme görevi (PSRAM yığını), istasyon tablosu, yaklaşma alarmı
   ├─ fonts/               Türkçe glifli Montserrat Medium (16/20/24/28 px; 48 px yalnız rakam, A-Z, / ve °)
   │                       + Montserrat Bold (font_trb_48/28: - . / 0-9 : A-Z; font_trb_140: - 0-9 :)
   └─ ui.h/.cpp            sekmeler ve ekran güncellemesi
```

Görev yerleşimi: LVGL, Arduino `loop()` içinde çekirdek 1'de ve özyinelemeli bir mutex (`g_lvglMutex`) altında çalışır. Wi-Fi, çekim (hamqsl + Open-Meteo) ve cluster görevleri çekirdek 0'da çalışır, LVGL'e hiç dokunmaz: solar ve hava verisini (`g_solar`, `g_wx`) `g_dataMutex` altında yazar, spotları PSRAM'deki bir halkaya (`spotRingPush`, 60 spot) yazar ve sürüm sayacını artırır. Arayüz 250 ms'lik bir `lv_timer` ile sürüm sayaçlarına (`g_spotVersion`, `g_solarVersion`, `g_wxVersion`, `g_settingsVersion`, `g_wifiListVersion`) bakıp yalnız değişeni tazeler. Web görevi (çekirdek 0) de LVGL'e dokunmaz; ayar değiştirince `settingsApply()` sürüm sayacını artırır, ekran kendini LVGL görevinde günceller. Portal veya TLS isteği uzun sürse bile ekran donmaz.

## Kurulum

1. VS Code + PlatformIO eklentisi kurulu olmalı (PlatformIO Core 6.1.19 ile denendi).
   - **Ayrı çekirdek klasörü:** `platformio.ini`'de `core_dir = %USERPROFILE%\.pio-arduino3`. pioarduino platformu ilk derlemede kendi Python ortamını kurar ve içine PlatformIO'nun "pioarduino" çatalını yükler. Ana kurulumda (`~\.platformio\penv`) denendiğinde Windows'ta çalışan `pio.exe`'nin üzerine yazmaya çalıştı, yarıda kaldı ve PlatformIO'yu bozdu (`No module named 'urllib3'`; `pip install platformio==6.1.19` ile onarıldı). Ayrı klasör sayesinde platform, araç zinciri ve penv orada durur; ana PlatformIO, VS Code eklentisi ve diğer projeler (yedek dahil, `espressif32@6.13.0`) etkilenmez. Komutlar aynı: `& "$HOME\.platformio\penv\Scripts\pio.exe" run`.
   - İlk derleme platformu, Arduino 3.3.11 ve IDF kütüphanelerini indirir: **~35-40 dk** sürdü, sonrakiler ~1.5 dk.
2. Ayar dosyasını oluşturun (bu klasörde zaten bir `config.h` var; yoksa):
   ```powershell
   Copy-Item include\config.example.h include\config.h
   ```
3. `include\config.h` içinde Wi-Fi SSID ve şifresini yazın. Çağrı işareti (TA1KE), lokatör (KN40GX) ve cluster girişi hazır.

### Ayarlar (config.h)

| Ayar | Varsayılan | Açıklama |
|---|---|---|
| `WIFI_SSID` / `WIFI_PASS` | yer tutucu | Yer tutucu kalırsa kart NVS'te kayıtlı ağı dener, o da yoksa portal açar |
| `STATION_CALLSIGN` | TA1KE | Başlıkta görünür |
| `STATION_LOCATOR` | KN40GX | Başlıkta görünür |
| `CLUSTER_HOST` / `CLUSTER_PORT` | dxc.ve7cc.net / 23 | Telnet DX cluster |
| `CLUSTER_LOGIN` | TA1KE | Cluster'ın `login:` / `call:` istemine gönderilir |
| `LOCAL_TZ` | `<+03>-3` | Türkiye, sabit UTC+3 |
| `SOLAR_REFRESH_MIN` | 20 | hamqsl yenileme süresi (dk) |
| `WEATHER_URL` | `https://api.open-meteo.com/v1/forecast` | Hava durumu kaynağı. `http://` de çalışır (TLS'siz, dahili RAM'i daha az yorar; istek şifresiz gider) |
| `WEATHER_REFRESH_MIN` | 15 | Hava durumu yenileme süresi (dk); hata olursa 2 dk sonra yeniden denenir |
| `OPERATOR_NAME` | "AD SOYAD" | Açılış ekranındaki ad soyad **varsayılanı** (asıl değer NVS `opname`, AYARLAR / web'den değişir). En çok 40 bayt |
| `OPERATOR_EMAIL` | config.h: kendi adresiniz, config.example.h: "ornek@eposta.com" | Açılış ekranındaki e-posta **varsayılanı** (NVS `opmail`). En çok 64 bayt |
| `TLS_BUFFERS_IN_PSRAM` | 1 | mbedTLS'in 1 KB ve üstü tamponları PSRAM'den (bkz. "Bilinen sınırlamalar" → Dahili RAM) |
| `PORTAL_AP_NAME` / `PORTAL_AP_PASS` | TelsizPanosu-Kurulum / telsiz73 | Kurulum portalı AP'si |
| `LCD_PCLK_HZ` | 16000000 | Waveshare resmi örneğindeki değer (bounce buffer ile). Kayma/titreme olursa 14 MHz deneyin; 10 MHz'in altına inmeyin (2.x sürümünde 10 MHz'te panel görüntü vermedi) |
| `WEB_PASS` | telsiz73 | Web panelinde ayar değiştirmek için şifre (kullanıcı adı `admin`). AYARLAR → Sistem → Web paneli'nden değiştirilebilir (NVS `wpass`) |
| `WEB_HOSTNAME` | telsiz-panosu | mDNS adı: `http://telsiz-panosu.local/` |
| `LOCAL_TZ_SHORT` | "Local" | Yerel saatin kısa etiketi: üst çubuk (SAAT tek UTC görünümündeyken), doğuş/batış satırı, UYDU "AOS Local", web (`/api/state` `tzShort`). `LOCAL_TZ_LABEL` varsayılanı "Local (UTC+3)" (2026-12-07 öncesi "TA") |
| `BAT_ADC_PIN` / `BAT_DIV_RATIO` | 6 / 2.0 | Pil ölçümü: J6 AD ucu (IO6, ADC1) ve dış bölücü oranı (R_üst + R_alt) / R_alt. Bkz. "Pil gerilimi (isteğe bağlı)" |
| `LCD_FLUSH_WAIT_FRAME` | 1 | 1: LVGL yenilemesi panel kare sonunu bekler (yırtılma azalır). 0: beklemeden yazar |

### Ekrandan düzenlenen ayarlar (NVS)

| Ayar | NVS anahtarı | Varsayılan | Nerede |
|---|---|---|---|
| Çağrı işareti, lokatör, cluster sunucu/port/giriş | mevcut anahtarlar | `config.h` | AYARLAR → İstasyon (klavye), web, portal. Çağrı ve cluster girişi 3-15 karakter, yalnız ASCII A-Z 0-9 / -; lokatör 4 ya da 6 karakter; sunucu 3-63 karakter harf/rakam/. - (Türkçe harf her üç yerde de reddedilir, ekran klavyesi bu kutulara zaten yazdırmaz); cluster değişirse yeniden bağlanır |
| Saha lokatörü (telefondan konum) | `floc` | boş (evde) | AYARLAR → İstasyon → Telefondan al / Eve dön; web Ayarlar → Eve dön. `loc` ev lokatörüdür; yedeğe yalnız o girer |
| Otomatik gezinme açık/kapalı | `anOn` | **kapalı** | AYARLAR anahtarı, web |
| Otomatik gezinme süresi | `anSec` | 20 sn (5-300) | AYARLAR kaydırıcısı (anahtar açıkken görünür), web |
| Web şifresi | `wpass` | `WEB_PASS` | AYARLAR → Sistem → Web paneli, web |
| Açılış ekranı ad soyad / e-posta | `opname` / `opmail` | `OPERATOR_NAME` / `OPERATOR_EMAIL` | AYARLAR → İstasyon (çağrı işaretinin hemen altı, aynı "Kaydet"), web → Ayarlar (aynı grup). Ad ≤ 40, e-posta ≤ 64 bayt; e-postada `@` olmalı, boşluk olmamalı; boş bırakılırsa satır gizlenir. Ekran klavyesi Türkçe Q: ç ğ ı ö ş ü / Ç Ğ I İ Ö Ş Ü yazılabilir. **Değişiklik bir sonraki açılışta görünür** |
| Ekran parlaklığı | `bright` | %100 (%30-100) | AYARLAR → Ekran → Ekran parlaklığı (kaydırıcı; bırakınca kaydedilir), web → Ayarlar. **Yazılımla karartmadır**, aşağıya bakın |
| Ekran koruyucu süresi | `ssMin` | **0 = kapalı** (0-60 dk) | AYARLAR → Ekran → Ekran koruyucu (kaydırıcı; bırakınca kaydedilir), web |
| Ekran koruyucu gece aralığı | `ntOn`, `ntS`, `ntE` | **kapalı**, 23:00-07:00 (yerel saat, gün dakikası) | AYARLAR → Ekran → Ekran koruyucu (anahtar + iki açılır liste, 30 dk adım), web (SS:DD, dakika hassasiyeti) |
| Pil ölçümü | `batOn` | **kapalı** | AYARLAR → CAT, pil → Pil ölçümü, web |
| SAAT görünümü | `clkview` | 0 = iki saat | SAAT sekmesinde saat bloğuna dokunarak (1 = yalnız UTC, 2 = yalnız yerel). Web'de yok |
| Kayıtlı Wi-Fi ağları (en çok 10) | isim alanı `wifinet`, `list10` (eski 5'lik `list` okunur, silinmez) | boş (ilk açılışta IDF'deki eski kayıt, 2026-12-07 sonrası ilk açılışta 5'lik `list` taşınır) | AYARLAR → Wi-Fi, web, portal |
| Gray line haritası yenileme | `gmMin` | 5 dk (1-30) | AYARLAR → Yayılım ve uydu → Gray line haritası, web |
| Uydu grupları | `satGrp` | 0x0F (hepsi) | AYARLAR → Yayılım ve uydu (kutular), web |
| Uydu başına göster / hatırlat | `satOn` / `satRem` | katalogdaki varsayılan / yalnız ISS | web → Uydu → Uydu seçimi; hatırlatma ayrıca UYDU sekmesinde satıra dokunarak |
| Uydu en düşük tepe / hatırlatma | `satEl` / `satRmin` | 20° (0-60) / 5 dk (1-60) | AYARLAR → Yayılım ve uydu, web |
| APRS-IS açık | `aprsOn` | **kapalı** | AYARLAR → APRS, web |
| APRS filtre / alarm yarıçapı | `aprsRad` / `aprsAl` | 50 km (5-500) / 10 km (0 = kapalı, en çok 100) | AYARLAR, web |
| APRS tekrar alarm / listeden düşme | `aprsCd` / `aprsAge` | 30 dk (1-240) / 60 dk (10-180) | AYARLAR, web |
| APRS yalnız hareket edenler / kendi çağrını hariç tut | `aprsMov` / `aprsXs` | kapalı / açık | AYARLAR, web |
| APRS izleme listesi | `aprsWl` | boş (= hepsi) | yalnız web (en çok 63 karakter, A-Z 0-9 - / , boşluk) |
| Bildirim gece sessiz | `nfQOn`, `nfQS`, `nfQE` | açık, 23:00-07:00 (yerel) | AYARLAR → Bildirim, takvim (30 dk adım), web (SS:DD) |
| Bildirim şeridi yanıp sönsün | `nfBlink` | açık | AYARLAR → Bildirim, takvim, web |
| CAT (TS-480) açık | `catOn` | **kapalı** | AYARLAR → CAT, pil, web |
| CAT seri hız | `catBaud` | 9600 | AYARLAR → CAT, pil, web (4800 ... 115200) |
| Bant dışı QSY uyarısı | `catWarn` | **açık** | AYARLAR → CAT, pil, web (kapatırken onay) |
| Takvim süresi | `ctDays` | 31 gün (7, 14, 31, 62, 92) | AYARLAR → Bildirim, takvim, web |
| Takvim açılış görünümü | `ctView` | 0 = Ajanda (1 = Liste) | AYARLAR → Bildirim, takvim, web |
| Yıldızlı yarışma hatırlatması | `ctRem` | 60 dk (0 = kapalı, 1440 = 1 gün) | AYARLAR → Bildirim, takvim, web |
| Yıldızlı yarışmalar | `ctStar` (blob) | boş, en çok 32 | TAKVİM → yarışma penceresi (yedeğe girmez) |

**Ekran parlaklığı (yazılım karartması — gerçek arka ışık kısma DEĞİL):** bu kartta (ESP32-S3-Touch-LCD-4.3, "B" olmayan) arka ışık, CH422G IO genişleticinin EXIO2 çıkışıyla MP3302 arka ışık sürücüsünün DISP/EN ucuna bağlıdır (Waveshare belgesi: "EXIO2 | DISP | Backlight enable pin") ve yalnız **açık/kapalı** olabilir; PWM ile sürülebilen bir uç yoktur (CH422G'nin çıkışları PWM üretmez; I2C ile hızlı aç/kapa titreşir ve dokunmatikle aynı hattı tıkar, denenmedi). Bu yüzden kaydırıcı, ekranın en üst sistem katmanına (`lv_layer_sys`) konan tıklanamaz, yarı saydam siyah bir örtünün saydamlığını değiştirir: %100'de örtü gizlidir (ek çizim yükü yok), %30'da %70 siyahtır (en düşük değer okunabilir kalsın diye alt sınır). Dokunmalar örtüden geçer; klavye ve ileti kutuları da kararır. **Arka ışık her zaman tam parlaklıkta yanar: güç tüketimi ve ısınma değişmez, gece kör eden parlama yalnız kısmen azalır.** Gerçek kısma isteniyorsa "B" sürümü kart (PWM'li arka ışık) ya da donanım değişikliği gerekir.

**SAAT tek saat görünümü:** SAAT sekmesinde UTC ya da yerel saat bloğuna dokununca üst alan (760 x 168) yalnız o saati kalın 140 px rakamlarla gösterir; etiket (UTC / Local (UTC+3)) üstte, tarih altta küçük yazılır. Tekrar dokununca iki saatli görünüme dönülür. Seçim NVS'te saklanır. Dokunma, otomatik gezinmenin "dokunulunca 60 sn duraklar" kuralını normal şekilde tetikler; gezinme sekmeleri değiştirse de seçilen görünüm korunur.

**Ekran klavyesi (Türkçe Q):** `lv_keyboard_set_map` ile küçük/büyük harf haritaları değiştirildi (`lib/trkb`):
`1# q w e r t y u ı o p ğ ü ⌫` / `ABC a s d f g h j k l ş i ↵` / `_ - z x c v b n m ö ç . , @` / `⌨ ← boşluk → ✓`. "ABC" büyük harfe geçer (i → İ, ı → I), "abc" geri döner; "1#" LVGL'in sayı/sembol sayfasıdır. Düğmeler `font_tr_20` ile çizilir (Türkçe glifler + simgeler). Çağrı işareti, lokatör, cluster girişi/sunucusu ve DX çağrı filtresi kutuları `lv_textarea_set_accepted_chars` ile yalnız ASCII kabul eder (Türkçe harfe basılırsa kutuya yazılmaz); kaydederken de `callValid` / `locValid` / `hostValid` ile denetlenir. Web şifresi yalnız ASCII olabilir (HTTP Basic'te ASCII olmayan şifreyi tarayıcılar farklı kodlar). Klavye 230 px yüksekliktedir; AYARLAR'da odaklanan kutu klavyenin altında kalacaksa bölüm, kutu başlığıyla en üste gelecek kadar yukarı kayar (`setKbShift`; klavyenin üstünde 140 px açık alan); klavye kapanınca yerine döner.

**Otomatik gezinme:** açıkken SAAT → YAYILIM → DX → BANT → UYDU → APRS → TAKVİM arasında seçilen sürede döner (2026-12-06'dan beri sekme adları kısaldı, yedi sekme tek satıra sığsın); AYARLAR'a hiç geçmez, AYARLAR açıkken bekler; ekrana dokunulunca 60 sn duraklar; klavye açıkken ilerlemez. Kapalıyken hiçbir zamanlayıcı yoktur.

**Çoklu Wi-Fi:** açılışta tarama yapılır; kayıtlı ağlardan görülenler sinyal gücüne (RSSI) göre, görülmeyenler en son eklenene göre, `config.h` ağı en sonda denenir. Hiç ağ yoksa portal açılır. Portaldan girilen ağ listeye eklenir (liste doluysa en eski çıkar).

**Üst çubuk (2026-12-06):** sol üstte çağrı işareti (28 px) ve hemen sağında lokatör (20 px, çağrının ~3/4'ü; mevcut fontlardan en yakını), ikisinin **taban çizgisi aynı hizada** (fontun `base_line` farkı kadar kaydırılır). Ortadaki saat (`lib/dispset` `hdrClockMode`, testli):

| Sekme / görünüm | Üst çubuk saati |
|---|---|
| SAAT, iki saat | gizli (iki saat zaten ekranda) |
| SAAT, yalnız UTC (büyük) | yerel saat, `SS:DD Local` |
| SAAT, yalnız yerel (büyük) | `SS:DD UTC` |
| diğer sekmeler | `SS:DD UTC` (eskisi gibi) |

Elle sekme değişiminde, otomatik gezinmede (`lv_tabview_set_act` olay üretmediği için elle tazelenir) ve saat bloğuna dokunup görünüm değişince hemen güncellenir. Kısa etiket `config.h` `LOCAL_TZ_SHORT`.

### Ekran koruyucu (arka ışığı kapatır)

Arka ışık (MP3302, EN ← CH422G EXIO2) ekran koruyucu devreye girince **gerçekten kapatılır** (parlaklık kaydırıcısından farklı olarak güç tasarrufu sağlar). AYARLAR → Ekran → Ekran koruyucu ve web → Ayarlar:
- **Dokunulmazsa kapat:** Kapalı (varsayılan) ya da 1-60 dk.
- **Gece kapat (Local, yerel saat):** isteğe bağlı aralık (varsayılan kapalı, 23:00-07:00). Aralık gece yarısını geçebilir; başlangıç = bitiş ise boş sayılır. Aralıktayken 1 dk dokunulmazsa ekran kapanır; aralıkta dokunulursa açılır ve 1 dk sonra yeniden kapanır. Aralık bitince ekran **kendiliğinden açılır** (süre kuralı da doluysa kapalı kalır). NTP saati yoksa gece kuralı çalışmaz. Ekranda 30 dk adımlı liste, web'de dakika hassasiyeti.
- **İlk dokunuş yalnız ekranı açar:** dokunmatik okuma geri çağrısı (`lv_indev_drv_t.read_cb`) `ui.cpp`'de sarmalanır; ekran kapalıyken gelen basma arka ışığı açar ve parmak kalkana kadar LVGL'e "bırakıldı" bildirilir, hiçbir düğmeye basılmaz. (`board.cpp` değişmedi.)
- Kapalıyken veri çekimi, DX cluster ve web paneli sürer; otomatik gezinme durur (açılınca kaldığı sekmeden devam eder).
- **Web:** Ayarlar'da "Ekranı şimdi aç" düğmesi (`POST /api/screen/wake`, şifreli); `/api/state` içinde `screenOn`, web başlığında "Ekran kapalı".
- **I2C:** CH422G ve GT911 aynı I2C hattında (GPIO8/9). `Wire`'a yalnız LVGL görevi dokunur (dokunmatik okuma ve arka ışık; `g_lvglMutex` altında) — mevcut kilit budur. Web görevi I2C'ye dokunmaz, yalnız `g_screenWakeRequest` bayrağını koyar; bayrak 250 ms içinde LVGL görevinde uygulanır.
- Karar mantığı `lib/dispset` (`ssShouldBeOff`, `ssInWindow`, `ssParseHHMM`), `test/test_uiset`'te testli. Seri log: `[EKRAN] arka isik KAPATILDI (ekran koruyucu)` / `ACILDI`.

### Hava durumu ikonları

SAAT hava panelinde şimdiki durum için **44 px**, sonraki 4 saat sütununda **24 px** ikon (eski renk çubuğunun yerinde). Eşleme `lib/wxparse` `wxIconFor(wmo, isDay)` (saf, testli): açık, az bulutlu, parçalı bulutlu (bu üçü ve sağanak / kar sağanağı **gündüz güneşli, gece aylı**), kapalı, sis, çisenti, donan çisenti/yağmur (yağmur + kar), yağmur, sağanak, kar, kar sağanağı, gök gürültülü, gök gürültülü + dolu; bilinmeyen kod için "?". Saatlik gündüz/gece için Open-Meteo isteğine `hourly=...,is_day` eklendi (yoksa gündüz sayılır). Şimdiki durum ikonu solda, sıcaklık sağına kaydı (x 52); panel yerleşimi ve alt satır yerinde, taşma yok.

**Biçim seçimi ve lisans:** İş tanımında tercih edilen yol, Weather Icons (Erik Flowers; font SIL OFL 1.1) TTF'sinden `lv_font_conv` ile tek renk ikon fontuydu. Bu oturumda TTF dosyasını indirmek için kullanıcı onayı alınamadığından (alt ajan dosya indirmez) ikonlar **hiçbir dış dosya kullanmadan, kodla** çizildi: `ui.cpp` `wxIconDraw`, `lib/wxparse`'taki parça tanımına (`wxIconParts`: güneş/ay, bulut türü, yağış türü, şimşek, sis) göre LVGL canvas'a daire, yuvarlak dikdörtgen ve çizgilerle, kenar yumuşatmalı çizer. Lisans yükümlülüğü yok, renkler kodda, flash maliyeti yalnız kod (~6 KB), RAM: 5 canvas tamponu PSRAM'de ~8.5 KB; ikon yalnız değişince yeniden çizilir. `tools/gen_fonts.ps1` değişmedi (ikon fontu yok). İleride font yoluna geçilmek istenirse: Weather Icons TTF'si (`weathericons-regular-webfont.ttf`, github.com/erikflowers/weather-icons) kullanıcı tarafından indirilir, lisansı (font OFL 1.1, kod MIT) depodaki dosyadan doğrulanır, `lv_font_conv` ile gereken ~20 glif 24/44 px üretilir ve `wxIconDraw` yerine glif etiketi konur; eşleme (`wxIconFor`) aynı kalır.

**Web:** hava kartında aynı eşlemeden emoji (`/api/weather` `emoji`, `icon` alanları): şimdiki durumda büyük, saat sütunlarında küçük. Emoji tarayıcının fontuyla çizilir; gece sürümleri için ay emojisi kullanılır.

### Pil gerilimi (isteğe bağlı)

Kartın J5 pil girişi (CS8501 şarj + 5 V yükseltici) pil gerilimini hiçbir GPIO'ya bağlamaz. Ölçüm için J6 "Sensor AD" soketine **dışarıdan** bir gerilim bölücü bağlanır. **Bölücü henüz takılı değil; AYARLAR → CAT, pil → "Pil ölçümü" varsayılan KAPALI** ve kapalıyken IO6 hiç okunmaz, üst çubukta/AYARLAR'da değer görünmez.

**IO6 doğrulaması:** Waveshare şeması (`ESP32-S3-Touch-LCD-4.3-Sch.pdf`, sayfa 1, "Sensor AD" bloğu ve WROOM-1 pin tablosu): J6 (Header 3) uçları **3V3 / GND / AD** (kart üstü yazısı "Sensor AD 3V3 GND AD"), AD = **IO6**. ESP32-S3'te ADC1 = GPIO1-10, ADC2 = GPIO11-20: **IO6 = ADC1_CH5**; ADC1 Wi-Fi'yle çakışmaz (ADC2 Wi-Fi açıkken kullanılamaz). IO6 strapping pini değil (S3 strapping: 0, 3, 45, 46). Kartta IO6'ya başka bir şey bağlı değil.

```
 Pil + (VBAT, J5 "+")  ──┬───────────────── (karta giden J5 hattı, değişmez)
                         │
                       [100 kΩ]   R_üst
                         │
 J6 "AD"  (IO6)  ────────┤──[100 nF]──┐   (isteğe bağlı, gürültü için)
                         │            │
                       [100 kΩ]   R_alt
                         │            │
 J6 "GND"  ──────────────┴────────────┘   (J6 "3V3" ucu KULLANILMAZ)
```

- Bölücü 4.2 V → 2.1 V; `BAT_DIV_RATIO 2.0` (config.h). Başka dirençlerde oran = (R_üst + R_alt) / R_alt. %1 direnç önerilir; oran sapmasını bir multimetreyle pil gerilimini ölçüp `BAT_DIV_RATIO`'yu düzelterek giderin.
- Bölücü pilden sürekli ~21 µA çeker (100k + 100k); aylarca beklemede pili boşaltabilir, uzun depolamada pili ayırın.
- Ölçüm: 2 sn'de bir 16 `analogReadMilliVolts` ortalaması (eFuse kalibrasyonlu mV, 11 dB zayıflatma ~0-3.1 V) × oran, EMA ile yumuşatılır (~15 sn), gösterilen yüzde 3 puanlık histerezisle değişir. Eğri: tek hücre Li-ion yüksüz gerilim tablosu (4.20 V %100 … 3.84 V %50 … 3.27 V %0), `lib/battery`, testli.
- **Durum:** son örneklerde en az 3 ardışık yükseliş ve toplam ≥ 30 mV varsa "Şarj oluyor" (yük kalkınca görülen tek seferlik toparlanma şarj sayılmaz) (USB takılıyken ölçülen gerilim şarj gerilimidir, yüzde gerçekten yüksek görünür); ≥ 4.17 V ve yükseliş yoksa "Dolu / şarjda"; < 3.5 V "Düşük" (kırmızı); < 2.5 V "Pil bağlı değil" (`--`). Yük altında (ekran açık ~0.65 A) gerilim düşer, yüzde biraz düşük görünür. Kaba göstergedir, yakıt göstergesi değildir.
- Gösterim: üst çubukta pil simgesi + yüzde (şarjda şimşek), AYARLAR → CAT, pil → Pil ölçümü'nde gerilim, yüzde ve durum, `/api/state` → `battery`, web başlığında.

**Uyarılar (Li-ion/LiPo):**
- **J5 (PH2.0) kutup yönü satıcıya göre değişir ve kartta ters bağlantı koruması yok:** pili takmadan önce soketin `+` ucunu ve pil fişini multimetreyle ölçün. Ters takılan pil kartı ve pili yakabilir.
- **Koruma devreli (PCM: aşırı şarj/deşarj/kısa devre) tek hücre** LiPo/Li-ion kullanın; korumasız hücre kullanmayın.
- Pil kablosuna bir **açma/kapama anahtarı** ve mümkünse ince bir sigorta koyun; bölücüyü anahtardan sonra (kart tarafına) bağlayın ki kapalıyken pili boşaltmasın.
- Bölücüyü bağlarken pil takılı olmasın. J6'nın 3V3 ucuna VBAT bağlamayın; AD ucuna bölücüsüz pil (4.2 V) vermeyin: ESP32 girişleri en çok 3.3 V'tur.
- Şişmiş, ısınan, ezilmiş pili kullanmayın; şarjı gözetimsiz ve yanıcı yüzeyde yapmayın. Kart şarj akımı R45 = 1.2 kΩ ile ~580 mA: 600 mAh altı pillerde bu akım fazla olabilir.


### Web paneli

Wi-Fi bağlanınca `http://<IP>/` veya `http://telsiz-panosu.local/` (mDNS; Windows'ta Bonjour/yeni sürümlerde yerleşik). Sekmeler ekrandakiyle aynı: Saat, Yayılım, DX Cluster (filtreler, 10 sn'de bir yenilenir), Bant Planı, Ayarlar. Okuma şifresizdir; ayar değiştiren her istek HTTP Basic Auth ister (kullanıcı `admin`, şifre `WEB_PASS` / AYARLAR'dan değiştirilen). Şifreler hiçbir JSON yanıtında dönmez. **Şifre akışı (2026-12-07):** yetki gereken bir işlemde (ayar kaydet, uydu seçimi, Wi-Fi ekle/sil/tara, portal, cluster, ekranı aç) şifre bilinmiyorsa sayfa o anda bir pencerede sorar; doğruysa işlem sürer ve şifre yalnız o tarayıcı sekmesinin `sessionStorage`'ında kalır (sekme kapanınca silinir, `localStorage`'a yazılmaz); 401 gelirse silinip pencere yeniden açılır. Şifre değiştirme AYARLAR → **Şifre** bölümünde (mevcut, yeni, yeni tekrar, Güncelle). Sunucu `WWW-Authenticate` göndermez (tarayıcının kendi kutusu açılmaz). **Az istek (titreme düzeltmesi, 2026-12-07):** sayfa 10 sn'de bir yalnız `/api/state` çeker; açık sekmenin verisi yalnız `ver` sayaçları değişince (ya da en geç 30-300 sn'de bir) istenir; tarayıcı sekmesi gizliyken hiç istek gitmez. Büyük flash yanıtları (`/`, `/api/coast`, `/api/landmask`) 1 KB'lık parçalarla, aralarında 1 ms beklemeyle gönderilir ve `ETag` ile önbelleklenir. Kurulum portalı açılınca (o da port 80) web paneli durur, portal kapanınca yeniden başlar.

**Şifresiz kullanım (madde 42, 2026-12-10):** web şifresi boş bırakılabilir (AYARLAR → Şifre'de yeni şifreyi boş bırakıp Güncelle, onay sorusu gelir; cihazda AYARLAR → Sistem → Web paneli'nde kutu boşken "Değiştir", onaylı). Şifre boşken hiçbir işlemde şifre sorulmaz (sunucu 401 dönmez, şifre penceresi açılmaz); `/api/state` → `authOn:false`. Geçerli uzunluk: 0 ya da 4-32. NVS'te kayıt yoksa `config.h` `WEB_PASS` geçerlidir; boş kaydedilmişse boş kalır. **İstisna:** şifre boşken yedekten geri yükleme (ve ileride Wi-Fi ile yazılım güncelleme) kapalıdır (403 "Önce bir web şifresi tanımlayın"); sunucuda ortak denetim `webAuthRequiredForDanger()`. Kurulum portalı (AP) şifresi bundan etkilenmez.

**Ayar yedeği (madde 39):** Ayarlar → "Ayar yedeği": "Yedek indir" `telsiz-panosu-yedek-YYYYMMDD-SSDD.json` dosyası verir; "Yedekten yükle" seçilen dosyayı onay sorup yükler. Dosyada **hiçbir şifre yok** (web şifresi, Wi-Fi ağ adları ve şifreleri, APRS-IS passcode girmez). Yüklemede her alan ayar formuyla aynı doğrulayıcıdan geçer, bilinmeyen alan yok sayılır, `ver` 1 olmalı; bir alan hatalıysa hiçbiri yazılmaz ve hata alanın adını söyler.

**Yazılım güncelleme (OTA, madde 38, 2026-12-11):** Ayarlar → "Yazılım güncelle (OTA)": PlatformIO'nun ürettiği `firmware.bin` (`%USERPROFILE%\.pio-ws\telsiz-panosu\build\waveshare-s3-lcd43\firmware.bin`) seçilip "Yazılımı yükle". Web şifresi gerekir; **şifre boşken 403** (yedekten yüklemeyle aynı `webAuthRequiredForDanger()` kuralı). Kurulum portalında (AP) web sunucusu durduğu için OTA da kapalıdır; Wi-Fi bağlı değilse 503. Sayfa önce dosyayı denetler (boyut, ilk bayt `0xE9`, ESP32-S3 çip kimliği), kart da aynısını flash'a yazmadan önce `lib/otachk` ile yapar; sonda ESP-IDF görüntüyü doğrular (`Update.end`). Yükleme web görevinde yazılır (yığını **dahili RAM**'de; PSRAM yığınlı görevden flash yazılmaz). Ekranda ilerleme penceresi (LVGL görevinden), yükleme sürerken gray line ve APRS haritası çizimi ile hava/güneş/TLE çekimleri bekler. Bitince kart 1,5 sn sonra yeniden başlar. **Geri dönüş:** Arduino-ESP32 3.3.11 ön derlemesinde `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`; yazılım `verifyRollbackLater()`'ı `true` döndürür ve yeni sürümü **ekran açılıp arayüz 60 sn çökmeden çalışınca** (Wi-Fi'dan bağımsız; `lib/otachk` `otaValidDue`) `esp_ota_mark_app_valid_cancel_rollback()` ile "sağlam" işaretler. Bundan önce yeniden başlarsa (çökme, watchdog, güç kesilmesi) önyükleyici önceki sürüme döner. Modem kapalıyken yapılan bir yeniden başlatma artık çalışan yeni sürümü geri almaz. Ayarlar kartında çalışan bölüm (`app0`/`app1`) ve durumu görünür. USB ile yükleme eskisi gibi çalışır (yeni sürümü her zaman USB ile de yükleyebilirsiniz).

**Ayarlar kartı (madde 31):** "Cluster yeniden bağlan" cluster girişi/sunucusu/portu alanlarının hemen altında; tek "Kaydet" kartın en altında ("Bu karttaki bütün ayarları kaydeder."). Hatalı alan varsa ileti alanın adıyla başlar (sunucu yanıtı `{"error":"Lokatör: ...","field":"loc"}`), sayfa o kutuyu kırmızı çerçeveyle işaretler, görünür yere kaydırır ve odaklar. Cihaz ekranında da aynı düzen ve işaretleme.

| Uç nokta | Yöntem | Açıklama |
|---|---|---|
| `/` | GET | Tek sayfalık arayüz |
| `/api/state` | GET | Saat (epoch), Wi-Fi/cluster durumu, IP, RSSI, boş RAM, istasyon; `screenOn` (ekran koruyucu), `battery` (`enabled`; açıkken `mv`, `pct`, `status`, `statusText`); `clockView` (SAAT görünümü: 0 iki saat, 1 yalnız UTC, 2 yalnız yerel); `tzLabel`, `tzShort` (yerel saat etiketleri, "Local (UTC+3)" / "Local"); `ver` (veri sürüm sayaçları: `solar`, `wx`, `spot`, `nf`, `sat`, `aprs`, `set`, `cat`); `authOn` (web şifresi tanımlı mı; şifrenin kendisi asla gönderilmez); `resetReason` (bu açılışın nedeni, Türkçe metin), `resetFault` (çökme/bekçi/güç sorunu) |
| `/api/solar` | GET | hamqsl verisi + gün doğumu/batımı (UTC ve yerel), sivil alacakaranlık, güneş yüksekliği, gray line |
| `/api/landmask` | GET | Gray line haritasının kara/deniz maskesi, ikili: 241 x uint16 LE satır ofseti + RLE baytları (~3,9 KB, `ETag` ile önbellek). Web paneli YAYILIM sekmesinde haritayı bununla ve `/api/solar` `map` alanıyla (güneş deklinasyonu, subsolar boylam, istasyon konumu, `gmMin`) cihazdakiyle aynı formül ve renklerle tarayıcıda çizer |
| `/api/weather` | GET | Open-Meteo: anlık sıcaklık, hissedilen, WMO kodu + Türkçe metin, nem, rüzgar (km/s, derece, pusula), basınç, bugünün en düşük/en yüksek ve yağış olasılığı, sonraki 4 x 3 saat (her birinde `isDay`); şimdiki durum ve her saat için `icon` (ör. `partly-night`) ve `emoji`; `fetchedAt`, `error`, `attribution` |
| `/api/spots?band=20&call=JA&mode=FT8` | GET | Filtreli spotlar (ülke, segment, mod, yön, mesafe) |
| `/api/bandplan` , `/api/bandplan?band=20m` | GET | Bant listesi / bandın segmentleri ve TR tahsisi |
| `/api/settings` | GET / POST* | Ayarlar (şifresiz) / değiştir (`newpass` ile web şifresi, yalnız ASCII; `opname`, `opmail` açılış ekranı bilgisi, gönderilirse doğrulanır, boş = temizle; `bright` yazılım parlaklığı %30-100, sınır dışı kırpılır; `ssMin` 0-60, `ntOn` 0/1, `ntStart`/`ntEnd` "SS:DD" (geçersiz -> 400); `batOn` 0/1; `clockView` 0/1/2 (cihazda saate dokunmakla aynı ayar; web sayfası artık şifresiz `/api/clockview` kullanır); `call`/`clog` yalnız A-Z 0-9 / -, `chost` harf/rakam/. -). `newpass` boş = şifreyi kaldır (0 ya da 4-32). Hatada 400 + `error` ("Alan adı: ...") ve `field` (anahtar); hiçbir alan yazılmaz. GET ayrıca `authOn` ve `resetLog` (son 5 açılış, en yeni ilk: `code`, `text`, `t` UTC sn, 0 = saat yok, `fault`) döner Madde 32: `aprsPass=0..32767` APRS-IS passcode kaydeder, `aprsPassClear=1` siler; değer HİÇBİR yanıtta dönmez, yalnız `aprsPassSet` true/false. Madde 38: GET yanıtında `otaPart`, `otaState`, `otaMax`. Takvim: `ctDays`, `ctView`, `ctRem` |
| `/api/backup` | GET* | Ayar yedeği (düz JSON: `app`, `ver`=1, `saved` ve ayar alanları; şifre, Wi-Fi, APRS-IS passcode YOK). Şifre boşsa serbest |
| `/api/restore` | POST* | Gövde: yedek JSON (`Content-Type: application/json`, en çok 8 KB). Şifre boşken **403**. Alanlar `/api/settings` doğrulayıcısından geçer; bilinmeyen alan yok sayılır; hata -> 400 + `field`; yanıt `applied` (yazılan alan sayısı) |
| `/api/clockview` | POST (şifresiz) | Yalnız SAAT görünümü: `clockView=0/1/2` (0 iki saat, 1 yalnız UTC, 2 yalnız yerel; `parseUIntRange`, başka değer 400). Başka hiçbir ayarı değiştirmez. Görünüm hemen uygulanır (cihaz ekranı da), NVS'e son değişiklikten **3 sn sonra** ve yalnız kayıtlıdan farklıysa yazılır (art arda tıklamada flash aşınmaz; `lib/dispset` `DeferSave`, yazımı web görevi yapar). Yanıt `{"ok":true,"clockView":n}` (2026-12-07) |
| `/api/wifi` | GET | Kayıtlı ağlar (SSID, son RSSI; şifresiz), `max` (10) |
| `/api/wifi/add`, `/api/wifi/delete` | POST* | Ağ ekle / sil |
| `/api/wifi/scan` | POST* | `start=1`: cihazda Wi-Fi taraması başlat (Wi-Fi görevinde asenkron, bağlıyken de çalışır); parametresiz: durum ve liste. Yanıt `state` (`idle`/`running`/`done`/`failed`), `ageSec`, `nets` (`ssid`, `rssi`, `open`, `saved`; tekil SSID, en güçlü önce, en çok 24; gizli ağ yok). Sayfa `running` bitene kadar 1 sn'de bir yoklar. |
| `/api/portal`, `/api/cluster/reconnect` | POST* | Kurulum portalını aç / cluster'a yeniden bağlan |
| `/api/aprs/messages` | GET (şifre doluysa *) | Madde 32: çağrınıza gelen son 20 APRS mesajı, en yeni önce: `from`, `to` (hangi SSID'ye), `no` (msgno, boş = numarasız), `text`, `t` (epoch, 0 = saat yok), `ack` (0 numarasız, 1 gönderilmedi, 2 gönderildi). Mesajlar kişisel olabileceği için web şifresi doluysa yetki ister, boşsa açık |
| `/api/ota` | POST* | Madde 38: multipart, alan `fw` = `firmware.bin`. Şifre boşken **403**, Wi-Fi yoksa 503, başka yükleme sürerken 409; hatalı dosya 400 + Türkçe neden. Başarıda `{"ok":true}` ve 1,5 sn sonra yeniden başlatma |
| `/api/screen/wake` | POST* | Ekran koruyucuyu kapat, arka ışığı hemen aç (bayrak; LVGL görevi uygular) |

\* Basic Auth gerekir (web şifresi boşsa gerekmez; bkz. "Şifresiz kullanım"). **Not:** HTTP şifrelenmemiştir; şifre yerel ağda açık gider. Paneli yalnız güvendiğiniz ağda kullanın, internete port yönlendirmesi yapmayın.

### Hava durumu kaynağı, kullanım koşulları ve atıf

- **Kaynak:** [Open-Meteo](https://open-meteo.com/) Forecast API, `https://api.open-meteo.com/v1/forecast` (API anahtarı yok). İstek: `current` (sıcaklık, nem, hissedilen, gündüz/gece, WMO kodu, deniz seviyesi basıncı, 10 m rüzgar hızı/yönü), `hourly` (sıcaklık, WMO kodu, yağış olasılığı; `forecast_hours=13`: şimdiki saatten 12 saat), `daily` (en yüksek/en düşük, en yüksek yağış olasılığı; `forecast_days=1`), `timezone=Europe/Istanbul`. Konum lokatörün merkezinden, 2 ondalıkla (~1 km). Yanıt ~1.5 KB.
- **Kullanım koşulları (open-meteo.com/en/terms, 2026-12-05'te okundu):** ücretsiz API yalnız **ticari olmayan** kullanım içindir; sınırlar günde 10 000, saatte 5 000, dakikada 600 çağrı (aylık 300 000). Bu pano 15 dk'da bir = **günde 96 çağrı** (hata durumunda 2 dk'da bir = en çok 720/gün). Kişisel amatör telsiz panosu bu kapsamdadır; ticari bir üründe kullanılacaksa ücretli API gerekir.
- **Lisans/atıf:** Open-Meteo verisi **CC BY 4.0** lisanslıdır ve atıf ister. Ekranda hava panelinin alt satırında "Kaynak: Open-Meteo (CC BY 4.0)", web panelinde "Kaynak: Open-Meteo.com (CC BY 4.0)" bağlantısı, `/api/weather` yanıtında `attribution` alanı vardır. Bu atıfları kaldırmayın.
- Gerçek bir yanıt `test/fixtures/openmeteo_2026-12-05.json` olarak saklandı (CC BY 4.0, Open-Meteo.com); `test/test_weather` bunu kullanır.

### Açılış ekranı

Kart açılırken ~2.5 sn açılış ekranı görünür; ağ görevleri bu sırada arka planda başlar, ana arayüz kurulup yumuşak geçişle (fade) açılır.

- **Sol ~3/5:** Türk bayrağı, en G = 320 px, boy 1.5G = 480 px (uçkurluk dahil; uçkurluk çizilmez, görünen alan **470 x 320**), sola dayalı, dikeyde ortalı (y = 80).
- **Sağ ~2/5 (x 470..800):** dikeyde ortalı sütun: çağrı işareti (**kalın** Montserrat Bold 48 px, mavi; sığmazsa kalın 28 px, o da sığmazsa normal 24 px), kırmızı vurgu çizgisi, ad soyad (28 → 24 → 20 px, yine sığmazsa satır kaydırır), e-posta (20 → 16 px; 16 px'te de sığmazsa `@` önünden ikiye bölünür), en altta küçük "KN41GX · Telsiz Panosu". Ad ve e-posta AYARLAR / web'den değişir (NVS), varsayılanları `config.h`'deki `OPERATOR_NAME` / `OPERATOR_EMAIL`; boşsa o satır yok.

Ölçüler 2893 sayılı Türk Bayrağı Kanunu cetveli ve Türk Bayrağı Tüzüğü madde 3'ten (G = en): boy 1.5G, uçkurluk G/30, ay dış çapı 0.5G (merkezi uçkurluktan 0.5G), iç çapı 0.4G (0.0625G kaymış), yıldız çevrel çapı 0.25G, iç çemberden yıldız ucuna G/3; renk #E30A17. Geometri `lib/flaggeo`'da (değişmedi, yalnız G 400 → 320), testi `test/test_misc`'te. Bayrak PSRAM'deki bir canvas'a imzalı mesafeyle kenar yumuşatılarak çizilir: tampon 470 x 320 x 2 = **300 800 B** (önce 587 x 400 x 2 = 469 600 B, -168 800 B); kapsama hesaplanan alan da ~%36 küçüldü, çizim süresi orantılı kısalmalı (seri logda `[SPLASH] bayrak 470x320, canvas PSRAM 300800 B, cizim ... ms`). Geçişten sonra tampon serbest bırakılır.
### İlk açılış ve kurulum portalı

Wi-Fi'ye bağlanılamazsa kart **TelsizPanosu-Kurulum** adlı bir erişim noktası açar (şifre `telsiz73`). Telefonla bu ağa bağlanıp `192.168.4.1` adresini açın. Buradan Wi-Fi ağını, çağrı işaretini, lokatörü, cluster sunucusunu, portu ve giriş çağrısını girebilirsiniz. Değerler NVS'e kaydedilir ve `config.h` varsayılanlarının önüne geçer. Portaldan girilen ağ kayıtlı ağ listesine eklenir. Portala sonradan **AYARLAR → Sistem → Kurulum portalı** düğmesiyle (veya web panelinden) de girebilirsiniz. Portal 5 dakika sonra kendiliğinden kapanır.

### DX cluster sunucusunu değiştirmek

İki yol var:
- `include\config.h` içinde `CLUSTER_HOST` ve `CLUSTER_PORT` değerlerini değiştirip yeniden yükleyin. NVS'te portaldan girilmiş bir değer varsa o önceliklidir.
- Kart çalışırken **AYARLAR → İstasyon** alanlarından ekran klavyesiyle, web panelinden ya da kurulum portalından girin. Kayıttan sonra cluster bağlantısı kendiliğinden yenilenir.

Varsayılan olarak VE7CC CC-Cluster düğümü (`dxc.ve7cc.net:23`) seçildi: yaygın kullanılıyor ve giriş için yalnızca çağrı işareti istiyor. Başka seçenekler de var; adres ve portları kullanmadan önce kontrol edin:
- `w3lpl.net` port 7373 (W3LPL)
- `dxc.nc7j.com` port 7373 (NC7J)
- `telnet.reversebeacon.net` port 7000 (RBN skimmer spotları, çok yoğun akış)

Avrupa'ya yakın bir DXSpider düğümü de kullanabilirsiniz. Ayrıştırıcı standart `DX de ...` satır biçimini bekliyor.

## Derleme ve yükleme (PowerShell)

PlatformIO PATH'te değil, tam yolla çağırın:

```powershell
cd <proje klasörü>\telsiz-panosu

# Derle
& "$HOME\.platformio\penv\Scripts\pio.exe" run

# Bağlı seri portları listele (kartın COM numarasını bulun)
& "$HOME\.platformio\penv\Scripts\pio.exe" device list

# Yükle (COM5 yerine kendi portunuz)
& "$HOME\.platformio\penv\Scripts\pio.exe" run -t upload --upload-port COM5

# Seri monitör (115200)
& "$HOME\.platformio\penv\Scripts\pio.exe" device monitor -p COM5 -b 115200
```

Yükleme başlamazsa **BOOT** düğmesini basılı tutup **RESET**'e basıp bırakın, ardından BOOT'u bırakın ve komutu tekrar çalıştırın.

**Not (uzun yol):** Proje derin bir klasörde (`AppData\Roaming\...`) olduğu için Windows'taki 260 karakter yol sınırı LVGL derlemesini bozuyordu. Bu yüzden `platformio.ini` içindeki `workspace_dir` ayarı derleme çıktısını `%USERPROFILE%\.pio-ws\telsiz-panosu` klasörüne alıyor. Projeyi kısa bir yola taşırsanız (ör. `C:\proj\telsiz-panosu`) bu satırı silebilirsiniz.

**AYARLAR ölçümü (madde 46):** normal derlemede hiç kod üretmeyen `SCROLL_BENCH` bayrağı, ayrı derleme klasörüyle (iki derlemeyi aynı anda çalıştırmayın: çerçeve betiğinin ortak geçici dosyası çakışıyor):

```powershell
$env:PLATFORMIO_BUILD_FLAGS = "-DSCROLL_BENCH"
$env:PLATFORMIO_BUILD_DIR = "$HOME\.pio-ws\telsiz-panosu\build-bench"
& "$HOME\.platformio\penv\Scripts\pio.exe" run -t upload --upload-port COM5
Remove-Item Env:PLATFORMIO_BUILD_FLAGS, Env:PLATFORMIO_BUILD_DIR   # sonra normal sürümü yeniden yükleyin
```

Açılıştan ~35 sn sonra AYARLAR açılır, 8 bölüm sırayla iki tur gösterilir (~18 sn), SAAT'e dönülür; bu sırada ekrana dokunmayın. Her geçiş için bir satır yazılır, örnek biçim: `[BENCH] bolum 3 Yayilim: 142 ms, tasan 0, ortusen 0`; sonda `[BENCH] bitti`. Süre, menü düğmesine tıklamadan çizimin bitmesine kadardır. `tasan`: kartın iç alanından çıkan nesne ya da yüksekliğine sığmayan yazı; `ortusen`: birbirinin üstüne binen iki nesne. Sıfırdan büyükse ilk turda nesnenin adı ve koordinatları ayrı satırda yazılır.

### Bölümlendirme

**Wi-Fi ile güncelleme (madde 38):** iki uygulama bölümü (`app0`, `app1`) ve `otadata` OTA'yı mümkün kılar; web panelinden yüklenen sürüm boştaki bölüme yazılır. **Elle geri dönüş:** yeni sürüm açılıp Wi-Fi'a bağlandıysa "sağlam" işaretlenir ve otomatik geri dönüş olmaz; sorunlu bir sürümden kurtulmak için eski `firmware.bin`'i yine "Yazılım güncelle" ile ya da USB ile (`pio run -t upload`, her zaman çalışır) yükleyin. USB yüklemesi uygulamayı `app0`'a yazar ve `0xe000`'a `boot_app0.bin` yazarak `otadata`'yı sıfırlar: OTA'dan sonra `app1`'den açılan kart da USB yüklemesinden sonra `app0`'daki yeni sürümle açılır (NVS ayarları korunur).

`default_16MB.csv`: OTA için iki adet 6.25 MB uygulama bölümü ve yaklaşık 3.4 MB SPIFFS. Firmware şu an yaklaşık 1.61 MB (bölümün %24.6'sı; Arduino 2.x sürümünde 1.43 MB), yani bol yer var.

## Derleme sonucu

2026-12-04, PlatformIO Core 6.1.19, espressif32 6.13.0 (Arduino-ESP32 2.0.17): `pio run` **SUCCESS**. Statik RAM 53 772 B (%16.4), Flash 1 418 609 B (6.25 MB uygulama bölümünün %21.6'sı). Kendi kaynak dosyalarımızda derleyici uyarısı yok. Kartta çalıştırılmadı.

Bağımsız test (2026-12-04): ayrıştırıcılar `lib/pano_parse`'a taşındıktan sonra `pio run` yine **SUCCESS** (RAM 53 772 B, Flash 1 417 645 B). `-Wall -Wextra` ile tek uyarı `ui.cpp` içindeki zararsız bir `snprintf` kısaltma uyarısı. `pio check` (cppcheck) yüksek/orta önemde bulgu vermedi. Birim testleri ESP32 için derleniyor; bu bilgisayarda `g++` olmadığı için native olarak henüz çalıştırılmadı.

Bant planı + test raporu düzeltmeleri sonrası (2026-12-04): `pio run` **SUCCESS**. Statik RAM 54 196 B (%16.5), Flash 1 429 197 B (%21.8). Kendi dosyalarımızda derleyici uyarısı yok. `pio test -e waveshare-s3-lcd43 --without-uploading --without-testing`: `test_parse` ve `test_bandplan` ESP32 için derleniyor. Bu bilgisayarda `g++` olmadığı için native testler **çalıştırılmadı**; ilk fırsatta `pio test -e native` ile çalıştırın. Kartta çalıştırılmadı.

**Arduino-ESP32 3.x + bounce buffer geçişi (2026-12-05):** PlatformIO Core 6.1.19, pioarduino 55.03.311 (`framework-arduinoespressif32 @ 3.3.11`, `framework-arduinoespressif32-libs @ 5.5.5`), lvgl 8.3.11, WiFiManager 2.0.17: `pio run` **SUCCESS**. Statik RAM 57 740 B (%17.6), Flash 1 613 551 B (6.25 MB uygulama bölümünün %24.6'sı). Kendi kaynak dosyalarımızda derleyici uyarısı yok (LVGL'in kendi başlığında zararsız bir uyarı var). `pio test -e waveshare-s3-lcd43 --without-uploading --without-testing`: `test_bandplan` ve `test_parse` ESP32 için derleniyor (PASSED = derlendi; çalıştırılmadı). `lib/pano_parse` ve `lib/bandplan` değişmedi. Dahili RAM'e eklenen dinamik yük: bounce buffer 2 x 16 000 B + LVGL çizim tamponu 32 000 B = 64 000 B (gerçek boş değer açılışta `[MEM]` satırında). Kartta çalıştırılmadı.

**Türkçe font + ayarlar + gray line + çoklu Wi-Fi + gezinme + web + açılış bayrağı (2026-12-05):** aynı ortam, `pio run` **SUCCESS**. Statik RAM 56 236 B (%17.2; önce 57 740 B, -1 504 B: spot kuyruğu yerine PSRAM halkası), Flash 1 614 603 B (%24.6; önce 1 613 551 B, +1 052 B). Flash neredeyse değişmedi çünkü yerleşik Montserrat fontları kapatıldı; yerine gelenler: Türkçe font bitmapleri ~64 KB, cty önek tablosu 38.5 KB + ülke tablosu 5.5 KB, web sayfası 14 KB, WebServer/mDNS kodu. Kendi kaynak dosyalarımızda derleyici uyarısı yok. Dinamik ek yük: spot halkası, DX tablo kopyası, web JSON tamponu (24 KB) ve açılış bayrağı canvas'ı (~470 KB, geçişten sonra serbest) PSRAM'de; web görevi yığını 6 KB dahili RAM. Kartta çalıştırılmadı.

**Hava durumu + yeni açılış ekranı + operatör bilgisi (2026-12-05):** aynı ortam, `pio run` **SUCCESS**. Statik RAM 57 196 B (%17.5; önce 56 236 B, +960 B: `g_wx` hava verisi, 512 B istek adresi tamponu, Settings'e ad/e-posta alanları), Flash 1 642 111 B (%25.1; önce 1 615 071 B, +27 040 B: 48 px fonta A-Z ve ° (~+70 KB kaynak, ~16 KB bitmap), lib/wxparse, lib/opinfo, web sayfası eklemeleri). Kendi kaynak dosyalarımızda derleyici uyarısı yok (yalnız LVGL'in kendi başlığındaki eski uyarı). MSVC birim testleri: `test_parse` 36, `test_bandplan` 26, `test_hamcalc` 9, `test_cty` 6, `test_dxfilter` 6, `test_wifilist` 7, `test_misc` 8, `test_referans` 4, `test_sinir` 5, **`test_weather` 9, `test_opinfo` 5**: **toplam 121 test, 0 hata**. Dinamik: açılış canvas'ı 300 800 B PSRAM (önce 469 600 B), hava yanıt tamponu 6 KB PSRAM, çekim görevi yığını 12 KB PSRAM'e taşındı, TLS tamponları PSRAM'de. Kartta çalıştırılmadı.

**Kalın çağrı + Türkçe klavye + AYARLAR gruplaması + tek saat + yazılım parlaklığı (2026-12-05):** aynı ortam, `pio run` **SUCCESS**. Statik RAM 57 260 B (%17.5; önce 57 196 B, +64 B), Flash 1 714 843 B (%26.2; önce 1 642 111 B, +72 732 B: kalın fontlar `font_trb_140` ~42 KB, `font_trb_48` ~20 KB, `font_trb_28` ~7 KB bitmap; lib/trkb, lib/dispset, klavye haritaları). Kendi kaynak dosyalarımızda derleyici uyarısı yok. `src/board.cpp` değişmedi. MSVC birim testleri: `test_parse` 36, `test_bandplan` 26, `test_hamcalc` 9, `test_cty` 6, `test_dxfilter` 6, `test_wifilist` 7, `test_misc` 8, `test_referans` 4, `test_sinir` 5, `test_weather` 9, `test_opinfo` 5, `test_wx_sinir` 9, **`test_uiset` 11 (yeni)**: **toplam 141 test, 0 hata**; `test_wx_sinir` ve `test_uiset` ayrıca AddressSanitizer ile de temiz. Dinamik: karartma örtüsü tek bir LVGL nesnesi (~100 B); klavye haritaları flash'ta. Kartta çalıştırılmadı.

**Üst çubuk saati + lokatör boyu + hava ikonları + ekran koruyucu + pil ölçümü (2026-12-06, "Sonraki adımlar" 13, 14, 12, 11, 10):** aynı ortam, `pio run` **SUCCESS**. Statik RAM 58 252 B (%17.8; bu işten önceki ilk derleme 57 508 B, +744 B), Flash 1 740 823 B (%26.6; önce 1 715 579 B, +25 244 B: ADC kalibrasyon sürücüsü (`analogReadMilliVolts`) ~14 KB, ikon çizimi + eşleme ~6 KB, ekran koruyucu/pil arayüzü ve web eklemeleri). Kendi kaynak dosyalarımızda derleyici uyarısı yok (yalnız LVGL başlığındaki eski uyarı). `src/board.cpp` **değişmedi** (dokunmatik sarmalama ve arka ışık çağrısı `ui.cpp`'de). Dinamik: 5 ikon canvas tamponu ~8.5 KB PSRAM. MSVC birim testleri: `test_parse` 36, `test_bandplan` 26, `test_hamcalc` 9, `test_cty` 6, `test_dxfilter` 6, `test_wifilist` 7, `test_misc` 8, `test_referans` 4, `test_sinir` 5, `test_weather` **12** (+3: ikon eşlemesi, ikon parçaları/adları, saatlik is_day), `test_opinfo` 5, `test_wx_sinir` 9, `test_uiset` **15** (+4: üst çubuk saati, ekran koruyucu sınırları/aralığı/kararı), `test_font_klavye` 5, `test_dogrulama_tm` 11, **`test_battery` 7 (yeni)**: **171 test, 0 hata**; AddressSanitizer ile ayrıca `test_weather`, `test_wx_sinir`, `test_opinfo`, `test_uiset`, `test_dogrulama_tm`, `test_battery` (59 test) temiz — toplam 230 koşu, 0 hata. Kartta çalıştırılmadı.

**Güneş etiketi + bayrak düzeltmesi + gray line haritası + uydu geçişleri + APRS-IS + bildirimler (2026-12-06, "Sonraki adımlar" 15-19):** aynı ortam + hopperpop/Sgp4 1.0.3, `pio run` **SUCCESS**. Statik RAM 59 620 B (%18.2; önce 58 252 B, +1 368 B: yeni nesne işaretçileri, küçük durum değişkenleri; büyük çalışma dizileri PSRAM'e taşındı), Flash 1 830 035 B (%27.9; önce 1 740 823 B, +89 212 B: SGP4 kütüphanesi, kara maskesi 3.4 KB, lib/aprs, lib/satpass, lib/graymap, lib/notify, iki sekme, web eklemeleri). Kendi kaynak dosyalarımızda derleyici uyarısı yok. `src/board.cpp` **değişmedi**. Dinamik PSRAM: harita tamponu 300 KB + bağlam 2.6 KB, TLE deposu + görünüm + SGP4 durumları ~30 KB, APRS tablosu ~7.5 KB, sekme metin tamponları ~45 KB, bildirim halkası 2.3 KB; "sat" (8 KB) ve "aprs" (6 KB) görev yığınları PSRAM'de, bu görevler NVS/flash'a yazmaz. **Dahili RAM tahmini:** yeni görevler ve tamponlar dahili RAM kullanmaz; ama UYDU/APRS sekmeleri, yeni ayar bölümleri ve şerit ~80 LVGL nesnesi ekledi. 4 KB altı ayırmalar dahili RAM'e düştüğü için bu, tahminen **10-15 KB** demek; APRS TCP soketi açıkken lwIP birkaç KB daha kullanır. Kartta en düşük değer 47 KB'ın altına düşerse `include/lv_conf.h` `LVGL_OBJ_IN_PSRAM 1` yapın: tüm LVGL nesneleri PSRAM'e gider (derlendi, kartta denenmedi). MSVC birim testleri: önceki gruplar + **`test_graymap` 7, `test_satpass` 8 (SGP4 dahil), `test_aprs` 8, `test_notify` 5 (yeni)**, `test_misc` bayrak referans testleri, `test_font_klavye` sekme/güneş satırı genişliği: **322 koşu (ASan dahil), 0 hata**. Kartta çalıştırılmadı.

**APRS haritası + CAT kontrolü, Kenwood TS-480 (2026-12-06, "Sonraki adımlar" 20 ve 1):** aynı ortam, `pio run` **SUCCESS**. Yalnız APRS haritasıyla: statik RAM 59 828 B (%18.3; önce 59 620 B, +208 B), Flash 1 865 547 B (%28.5; +35 512 B: `aprsmap.cpp` 6,9 KB, kıyı verisi 13,6 KB, harita arayüzü, web). CAT eklenince: statik RAM **60 292 B** (%18.4; +464 B: CAT nesne işaretçileri, `CatView` kopyası, akış tamponu), Flash **1 876 911 B** (%28.6; +11 364 B: `cat.cpp` 3,6 KB, `cat480.cpp` 2,5 KB, UART sürücüsü bağlantısı, arayüz ve web). Kendi kaynak dosyalarımızda derleyici uyarısı yok (yalnız LVGL başlığındaki eski uyarı). `src/board.cpp` ve `include/lv_conf.h` (`LVGL_OBJ_IN_PSRAM 1`) **değişmedi**. Dinamik: harita tuvali 278 080 B + çalışma alanı ~2 KB PSRAM (harita ilk açıldığında); `CatView` ~150 B ve "cat" görev yığını 4 KB PSRAM'de; CAT açıkken UART1 sürücüsü (256 B alma tamponu + kuyruk) ~1 KB dahili RAM. **Dahili RAM tahmini:** açılıştaki `[MEM] ... en dusuk` bu işlerden önce ~121 KB'tı; CAT kapalıyken (varsayılan) yeni LVGL nesneleri PSRAM'de olduğu için en çok 1-2 KB, CAT açıkken ~1 KB daha düşmesi beklenir (~118 KB). 90 KB sınırının çok üstünde; **kartta ölçülmedi** (test listesi 131 ve 145). MSVC birim testleri: önceki gruplar + **`test_aprsmap` 11, `test_cat480` 12 (yeni)**, ikisi de AddressSanitizer ile de: **375 koşu, 0 hata**. Kartta çalıştırılmadı.

**Lokatör KN40GX + web paneli şifre/saat/zoom/Wi-Fi tarama + web titreme önlemleri (2026-12-07, "Sonraki adımlar" 21-26):** aynı ortam, `pio run` **SUCCESS**. Statik RAM **60 364 B** (%18.4; +72 B), Flash **1 894 763 B** (%28.9; +17 852 B: kıyı verisi 13,6 → 16,7 KB, web sayfası JS, tarama/ETag kodu). Tarama tamponları (~3,9 KB) PSRAM'de, ilk taramada ayrılır. Host testleri: `tools\hosttest
unall.ps1` 388 test 0 hata (yeni: `test_wifilist/test_tarama_tekillestirme`, `test/test_web_js/web_js_test.mjs` 10 test, Node ile).

**Saat şifresiz, Local etiketi, APRS görünümü, 10 Wi-Fi ağı (2026-12-07, madde 27-30):** `pio run` **SUCCESS**, statik RAM **60 692 B** (%18.5), Flash **1 897 859 B** (%29.0). Dahili RAM etkisi: `wifi_store` listesi 528 → 1 048 B (+520), RSSI önbelleği +180 B, AYARLAR satır dizileri +225 B; `connectRound` aday dizisi (1,1 KB) ve liste kopyası PSRAM'e taşındı (statikten −624 B, Wi-Fi görev yığınından −528 B), web ve LVGL görevlerindeki liste kopyaları da PSRAM'de (yığın artışı yok). `wlPlan` aday havuzu Wi-Fi görev yığınında ~0,6 KB büyüdü (8 KB yığın). `runall.ps1` **396 test 0 hata** (yeni: `test_wifilist` `test_v1_gecis`, `test_plan_on_ag`, `test_wl_max_metni`; `test_uiset` `test_gecikmeli_kayit`; `test_font_klavye` `test_local_etiketi_sigar`; web JS 12 test).

**Ayarlar düzeni, saat görünümü yarışı, açılış nedeni, ayar yedeği, boş web şifresi (2026-12-10, madde 31, 33, 37, 39, 42):** `pio run` **SUCCESS**, statik RAM **60 740 B** (%18.5; +48 B: son 5 açılış listesi), Flash **1 908 647 B** (%29.1; +10 788 B: web sayfası, yedek/geri yükleme, JSON ayrıştırıcı). Kendi dosyalarımızda derleyici uyarısı yok (yalnız LVGL başlığının bilinen `-Wdeprecated-enum-enum-conversion` uyarısı). Host testleri: **425 test, 0 hata** (yeni `test_webcfg` 13 test MSVC + ASan, web JS 15 test).

**APRS mesajları + ack, cihazda APRS harita zoom, Wi-Fi ile güncelleme (2026-12-11, madde 32, 34, 38):** `pio run` **SUCCESS**, statik RAM **60 964 B** (%18.6; +224 B: madde 32 +152 B, madde 34 + 38 +72 B), Flash **1 929 595 B** (%29.4; +20 948 B: `lib/aprsmsg`, `Update` kütüphanesi, web sayfası, OTA penceresi). Çalışma anında: mesaj listesi ~3,5 KB + tekrar eleme ~1 KB + metin tamponu 6 KB **PSRAM**'de; OTA sırasında `Update` kütüphanesinin 4 KB sektör tamponu dahili RAM'den (yalnız yükleme süresince). Kendi dosyalarımızda derleyici uyarısı yok (yalnız LVGL başlığının bilinen `-Wdeprecated-enum-enum-conversion` uyarısı). Host testleri: **469 test, 0 hata** (yeni `test_aprsmsg` 14, `test_otachk` 3, `test_aprsmap` +4; MSVC + ASan; web JS 17 test).

**DX yarışma takvimi (2026-12-26, madde 44):** `pio run` **SUCCESS**, statik RAM **61 524 B** (%18.8), Flash **1 953 335 B** (%29.8). Çalışma anında ~250 KB **PSRAM** (üç tablo, ayrıştırıcı, satır dizini). Kendi dosyalarımızda derleyici uyarısı yok. Host testleri: **513 test, 0 hata** (yeni `test_contest` 20, MSVC + ASan; web JS 18). Ekran ayrıca gerçek LVGL 8.3 ile bilgisayarda çizdirilip düğme ve metin sığması gözle denetlendi.

**Wi-Fi tarama, çekim koruması, AYARLAR kaydırması (2027-01-01, madde 43, 45, 46):** `pio run` **SUCCESS**, statik RAM **61 660 B** (%18.8), Flash **1 957 687 B** (%29.9). Host testleri 527/527. Karta yüklendi; açılış temiz, dahili RAM en düşük 118 924 B. Asıl neden kartta ölçülerek bulundu: uydu geçiş hesabı (`sat` görevi, ~50 sn, açılışta ve 10 dk'da bir) ortak önbelleği doldurup çizimi 7-8 kat yavaşlatıyordu; artık ekrana dokunulurken bekliyor (`src/sat.cpp` `lookYield`, hesap başına en çok 120 sn). Ölçüm: 0,8-1,8 kare/sn -> 6,4-6,5 kare/sn, en uzun kare 1348 ms -> 192 ms. `-O2` ve IRAM denendi: %10-15 kazanç, ~20 KB dahili RAM kaybı; alınmadı.

**AYARLAR menüsü (2027-01-01, madde 46c):** `pio run` **SUCCESS**, statik RAM **61 740 B**, Flash **1 957 367 B**. Kendi dosyalarımızda derleyici uyarısı yok. Host testleri: **529 test, 0 hata** (yeni: `test_uiset` `test_klavye_kaydirmasi`). `src/ui.cpp` ayrıca gerçek LVGL 8.3.11 ile bilgisayarda çalıştırıldı: sekiz bölüm, klavye, açılır liste, tarama penceresi ve hatalı kayıt denendi; ölçüm kodu taşan 0, örtüşen 0 verdi. Kartta ölçüldü: bölüm geçişi 115-162 ms, taşan/örtüşen nesne 0, dahili RAM en düşük ~116 KB.

### Font ve ülke tablosu üretimi

```powershell
# Türkçe fontlar (Node.js gerekir; Montserrat TTF'yi indirir, npx lv_font_conv@1.5.3 çalıştırır)
powershell -ExecutionPolicy Bypass -File tools\gen_fonts.ps1

# cty.dat -> lib/ctydb/src/cty_data.cpp (country-files.com'dan indirir; ya da yerel dosya yolu verin)
python tools/gen_cty.py --download
```

Fontlar: 16 ve 20 px ASCII + `° ± ·` + Türkçe harfler + LVGL simgeleri (FontAwesome); 24 ve 28 px simgesiz; 48 px yalnız rakam, `- . / : ?`, A-Z ve `°` (saat, YAYILIM, hava sıcaklığı, açılış ekranındaki çağrı işareti; 2026-12-05'te A-Z ve ° eklendi, satır yüksekliği 34 → 48 px; diğer fontlar baytı baytına aynı üretildi). Hepsi 4 bpp. Not: fontlarda `â` yok, ekranda "Rüzgar" yazılır.

**Kalın fontlar (2026-12-05):** aynı depodan (github.com/JulietaUla/Montserrat, SIL OFL 1.1, `src/fonts/OFL-Montserrat.txt`) `Montserrat-Bold.ttf` ile, yalnız gereken glifler: `font_trb_48` ve `font_trb_28` = `- . / 0-9 : A-Z` (açılış ekranı çağrı işareti; çağrı işareti yalnız ASCII olabildiği için Türkçe harf gerekmez; 48 px SAAT iki saatli görünüm rakamları), `font_trb_140` = `- 0-9 :` (SAAT tek saat görünümü; rakam yüksekliği ~100 px, satır 103 px, "00:00:00" ~644 px). Kalın 28 px eklendi çünkü uzun çağrı (ör. `TA1ABC/P`, 48 px'te ~300 px'i aşar) 28 px'e düştüğünde de kalın görünsün; maliyeti küçük (~7 KB). Mevcut Medium fontlar baytı baytına aynı üretildi.

### Birim testleri (kartsız)

Ayrıştırma kodu `lib/pano_parse` içinde, Arduino'ya bağımlı değil. Testler bilgisayarda çalışır:

```powershell
& "$HOME\.platformio\penv\Scripts\pio.exe" test -e native
```

Bunun için PATH'te `gcc`/`g++` olmalı (ör. MSYS2 UCRT64 veya w64devkit). Derleyici yoksa testlerin en azından ESP32 için derlendiğini şöyle kontrol edebilirsiniz (karta yüklemez):

```powershell
& "$HOME\.platformio\penv\Scripts\pio.exe" test -e waveshare-s3-lcd43 --without-uploading --without-testing
```

`pio run` yalnızca kart ortamını derler (`default_envs`).

**MSVC ile (bu bilgisayarda kullanılan yol, 2026-12-05):** `g++` olmadığı için testler Visual Studio Build Tools'un `cl.exe`'siyle Unity kaynakları doğrudan derlenerek çalıştırıldı (`/DUNITY_INCLUDE_DOUBLE`). Sonuç: `test_parse` 36, `test_bandplan` 26, `test_hamcalc` 9, `test_cty` 6, `test_dxfilter` 6, `test_wifilist` 7, `test_misc` 8 test; **toplam 98 test, 0 hata**. Hava durumu + açılış ekranı sürümünde (2026-12-05) iki test grubu eklendi: `test_weather` 9 test (gerçek Open-Meteo yanıtı `test/fixtures/openmeteo_2026-12-05.json`), `test_opinfo` 5 test; sonuçlar "Derleme sonucu" bölümünde. 2026-12-06'da `test_battery` (lib/battery, 7 test) eklendi: `cl /nologo /EHsc /W3 /utf-8 /I<Unity/src> /Ilib/battery/src test/test_battery/test_battery.cpp lib/battery/src/battery.cpp <Unity/src>/unity.c`. Türkçe klavye sürümünde `test_uiset` (lib/trkb + lib/dispset, 11 test) eklendi; MSVC'de: `cl /nologo /EHsc /W3 /utf-8 /I<Unity/src> /Ilib/trkb/src /Ilib/dispset/src test/test_uiset/test_uiset.cpp lib/trkb/src/trkb.cpp lib/dispset/src/dispset.cpp <Unity/src>/unity.c`.

## Ekranlar

- **Başlık:** çağrı işareti (28 px) + lokatör (20 px, taban çizgisi hizalı), saat (SAAT sekmesinde görünüme göre gizli / Local / UTC, diğer sekmelerde UTC), pil (ölçüm açıksa), Wi-Fi ve DXC durumu (yeşil, sarı veya kırmızı).
- **SAAT:** büyük UTC ve Local (UTC+3) saati (kalın 48 px font; bir bloğa dokununca yalnız o saat kalın 140 px, tekrar dokununca iki saat — seçim NVS'te), gün adı ve tarih, yılın kaçıncı günü, NTP durumu. Altında istasyon lokatörü için **gün doğuşu/batışı** (TA ve UTC) ve **GÜNDÜZ / GRAY LINE / GECE** durumu (güneş yüksekliği -6°..+6° arası gray line) ile anlık güneş yüksekliği. Altta **hava durumu paneli** (eski bant planı şeridinin yeri; 760 x 124 px, tüm satırlar sabit konumda, kırpılma yok): solda hava ikonu (2026-12-06) ve büyük anlık sıcaklık, hava durumu (WMO kodundan kısa Türkçe metin: Açık, Az bulutlu, Parçalı bulutlu, Kapalı, Sis, Çisenti, Yağmur, Sağanak, Kar, Gök gürültülü ...; renkli: sarı açık, gri bulutlu, mavi yağmur, beyaz kar, mor fırtına) ve hissedilen sıcaklık; ortada bugünün en düşük / en yüksek sıcaklığı, bugünkü en yüksek yağış olasılığı, rüzgar (km/s ve Türkçe 8 yönlü pusula: K, KD, D, GD, G, GB, B, KB; rüzgarın geldiği yön), nem ve basınç (hPa, deniz seviyesi); sağda sonraki 4 x 3 saat (saat, sıcaklık, yağış olasılığı, küçük hava ikonu; 2026-12-06 öncesi renk çubuğu); en altta son güncelleme saati ve "Kaynak: Open-Meteo (CC BY 4.0)" atfı. Veri 15 dk'da bir yenilenir; çekim başarısız olursa son veri kalır ve alt satır kırmızıyla "Güncellenemedi: ... · son veri SS:DD" yazar, hiç veri yoksa "Hava durumu alınamadı: ...". 1 saatten eski veride "(eski)" eklenir. Konum AYARLAR'daki lokatörden (KN41GX ≈ 41.98 K, 28.54 D); lokatör değişince hava durumu hemen yenilenir.
- **UYDU (2026-12-06):** 24 saatlik geçiş listesi, Türk GEO uyduları için çanak yönü; bkz. "Uydu geçişleri".
- **APRS (2026-12-06):** yakındaki APRS istasyonları (yalnız dinleme, varsayılan kapalı); bkz. "APRS-IS ve bildirimler". **Harita / Liste** düğmesiyle lokatöre göre ortalanmış harita; bkz. "APRS haritası".
- **TAKVİM (2026-12-26):** DX yarışma takvimi, ajanda ya da liste; bkz. "Yarışma takvimi". Sekme sayısı 8 olduğu için sekme adları 20 yerine 16 px yazılır.
- **YAYILIM:** 2026-12-06'dan beri solda gray line haritası, kutucuklar sağda dikey sütunda (bkz. "Gray line haritası"). SFI, SN, A, K, X-ray kutuları (renk kodlu; hamqsl sayı yerine "No Report" gibi bir metin gönderirse kutu gri `--` gösterir, gerçek 0 değeri renkli `0` kalır), 80-40 / 30-20 / 17-15 / 12-10 m için gündüz ve gece bant durumu (Good yeşil, Fair sarı, Poor kırmızı), veri zamanı ve hata durumu.
- **DX CLUSTER:** bant filtresi (HEPSİ, 160...6, 4, 2 m, 70 cm), **çağrı işareti filtresi** (alt dize, ekran klavyesi), **mod filtresi** (HEPSİ / CW / SSB / DİJİTAL / FT8; FT8 = yorumda FT8 ya da FT8 frekansının ±3 kHz'i, DİJİTAL FT8'i de kapsar); üç filtre VE ile birleşir. Tablo: UTC, kHz, DX, **ÜLKE** (cty.dat öneki), **YÖN/MESAFE** (KN41GX'ten büyük daire, ör. `37° 2150km`; spot yorumunda lokatör varsa o kullanılır), SEG, spotter, yorum. SEG, spot frekansının IARU R1 bant planındaki segmentidir: `CW`, `DIG` (dar bant/dijital), `SSB` (tüm modlar, ses segmenti), `ALL`, `BCN` (beacon), `SAT`, `FM`, `RPT` (röle), `ATV`, `GRD` (koruma kanalı); planda karşılığı yoksa boş. Not: FT8 7.074 R1 planında SSB segmentine düşer, tabloda bu yüzden `SSB` görünür. En yeni spot üstte durur, son 60 spot tutulur; tablo yeni spot geldikçe en çok saniyede bir yenilenir. Bağlantı koparsa 5 s'den 120 s'ye kadar artan aralıklarla yeniden bağlanır. **CAT açıkken (2026-12-06):** filtrelerin altında telsizin frekansı, modu ve bant planı segmenti (TR durumu ile) görünür; bir spota dokununca Evet/Hayır onaylı QSY penceresi açılır (bkz. "CAT kontrolü").
- **BANT PLANI:** üstte bant düğmeleri (160, 80, 60, 40, 30, 20, 17, 15, 12, 10, 6, 2m, 70cm; açılışta 20 seçili), altında seçili bandın kaydırılabilir segment tablosu: MHz aralığı, en büyük bant genişliği (BW; `-` = belirtilmemiş/sınırsız), tür etiketi ve kullanım (CW, dar bant dijital, SSB, beacon, uydu, röle giriş/çıkış, aktivite merkezleri). Üstteki bilgi satırında bant sınırları, SSB yan bandı (`lib/bandplan` `bpSsbSideband`: 10 MHz altı LSB, üstü USB, 60 m USB, 30 m ve 630 m `yok`; web'de `/api/bandplan?band=..` `ssb` alanı) ve o bandın FT8 frekansı yer alır.
- **AYARLAR** (2027-01-01'den beri menülü, sayfa kaymaz): solda 8 düğmeli menü, sağda yalnız seçili bölüm. **İstasyon** (çağrı/lokatör, ad soyad/e-posta; DX cluster sunucusu/port/giriş, yeniden bağlan; tek Kaydet), **Ekran** (parlaklık, ekran koruyucu, otomatik gezinme), **Yayılım ve uydu** (gray line yenileme, uydu grupları, tepe, hatırlatma), **Wi-Fi** (kayıtlı ağlar, ekleme, tarama), **APRS** (APRS-IS, passcode), **Bildirim, takvim**, **CAT, pil**, **Sistem** (web paneli, durum, kurulum portalı, yeniden başlatma). Son seçilen bölüm kart yeniden başlayana kadar hatırlanır (NVS'e yazılmaz). Kaydedilmemiş İstasyon alanları bölüm değişince silinmez. Gizli bölümün yazıları tazelenmez, açılınca hemen yazılır.
- **Başlık DXC durumu:** yeşil `DXC` = spot ya da cluster istemi/karşılaması görüldü (oturum açık); sarı `DXC` = bağlanıyor/giriş; sarı `DXC LOGIN?` = giriş gönderildi ama 15 sn içinde cluster ne spot ne istem gönderdi (çağrı işareti reddedilmiş olabilir); kırmızı = bağlantı yok.

## Gray line haritası

- **Yerleşim (YAYILIM):** solda 640×240 harita; sağda SFI/SN/A/K/X-RAY kutucukları dikey sütunda (28 px değer, renk kodu aynı); altta bant tablosu (sütun = bant, satır = gündüz/gece) ve küçük bilgi paneli (veri zamanı, çekim, durum, harita saati).
- **Maske:** Natural Earth 1:110m land (kamu malı, <https://www.naturalearthdata.com/about/terms-of-use/>). Kaynak dosya: GitHub `nvkelso/natural-earth-vector` master, `geojson/ne_110m_land.geojson`, VERSION 5.2.0-pre, SHA-256 `9E0729EE…35D9`, indirme 2026-12-06. `tools/gen_landmask.py` (yalnız Python standart kütüphanesi) çokgenleri tek-çift kuralıyla tarar ve satır RLE'si üretir: 3 399 B, karanın payı %31.0. Ham dosya depoda yok; yeniden üretmek için:
  ```powershell
  python tools/gen_landmask.py --download      # ya da: python tools/gen_landmask.py <yerel ne_110m_land.geojson>
  python tools/gen_landmask.py --ascii ...     # kontrol için ASCII önizleme
  ```
- **Projeksiyon:** eşdikdörtgen, boylam −180…180, enlem 78°K…57°G (kutuplar kırpıldı; 1,78 px/°, oran korunur).
- **Renk:** her piksel için güneş yüksekliğinin sinüsü (NOAA güneş denklemleri, çizim başına bir kez güneş konumu + sütun başına cos tablosu). Gündüz / gray line (0° ile −6° arası, amber) / gece; kara, deniz ve kıyı (denize komşu kara pikseli) ayrı tonda.
- **İşaretler:** kırmızı nokta = istasyon (lokatörün merkezi), sarı nokta = güneşin tepede olduğu nokta.
- **Not:** KN40GX karesinin merkezi (40,98°K 28,54°D) Büyükçekmece koyunun ağzında, 1:10m kıyıya ~1 km; 1:110m maskenin kaba pikselinde (~0,56°) kara olarak görünür (`test_graymap`). Eski (yanlış) lokatör KN41GX'in merkezi Karadeniz'deydi; test onu bilinen deniz noktası olarak korur.
- **Zamanlama:** AYARLAR ya da web'den 1–30 dk (varsayılan 5, NVS `gmMin`). Yalnız YAYILIM sekmesi açık ve ekran açıkken çizilir; sekmeye girildiğinde süre dolmuşsa hemen çizilir. Çizim LVGL görevinde, 250 ms'de bir 24 satır (10 adımda ~2,5 sn); bitince tek seferde ekrana basılır.
- **Bellek:** tampon 640×240×2 = 307 200 B ve çizim bağlamı ~2,6 KB PSRAM'de; dahili RAM'e statik ek ~300 B.

## Uydu geçişleri

- **Sekme UYDU:** önümüzdeki 24 saatteki geçişler (uydu, AOS saati yerel — başlık "AOS Local", süre, en yüksek açı, yön AOS › tepe › LOS, hatırlatma zili). Şu an süren geçiş yeşil `ŞİMDİ`. Satıra dokununca o uydunun hatırlatması açılır/kapanır. Sağda Türk GEO uydularının KN41GX'ten azimut/yükseklik açısı (çanak yönü) ve "şimdi yukarıda" olan alçak yörünge uyduları.
- **Hesap:** `src/sat.cpp` "sat" görevi (çekirdek 0, öncelik 1, 8 KB yığın PSRAM'de). SGP4: Hopperpop Sgp4 1.0.3 (MIT) alt düzey fonksiyonları; geçiş arama `lib/satpass` (60 sn kaba adım, ikiye bölme ile 1 sn AOS/LOS, tepe arama). Liste değişiklikte (TLE, lokatör, eşik, seçim) hemen, sonra 10 dk'da bir yeniden hesaplanır; anlık bakış açıları 10 sn'de bir.
- **TLE:** Celestrak `https://celestrak.org/NORAD/elements/gp.php?CATNR=<NORAD>&FORMAT=TLE`, çekim görevinde (hamqsl ve Open-Meteo ile sırayla, aynı anda değil), tek TLS oturumu (keep-alive), 12 saatte bir (hepsi başarısızsa 30 dk). Satır sağlamaları ve NORAD numarası denetlenir. "No GP data found" yanıtı → "yörüngede değil". **TLE yalnız PSRAM'de tutulur, NVS'e yazılmaz** (PSRAM yığınlı görevden flash yazmak yasak); açılışta yeniden çekilir.
- **Ayarlar (NVS):** grup maskesi `satGrp` (Hava / Amatör / Yerli / Yerli GEO), uydu başına göster `satOn` ve hatırlat `satRem` (katalog sırasıyla bit maskesi; web Uydu sekmesi), en düşük tepe açısı `satEl` 0–60° (varsayılan 20), hatırlatma `satRmin` 1–60 dk önce (varsayılan 5; varsayılan yalnız ISS hatırlatılır).

**Uydu tablosu (2026-12-06'da doğrulandı).** NORAD numaraları ve adlar Celestrak GP verisinden (<https://celestrak.org/NORAD/elements/gp.php?CATNR=...>), amatör uyduların durumu AMSAT durum sayfasından (<https://www.amsat.org/status/>; mavi = etkin, sarı = yalnız telemetri, mor = duyulmadı) kontrol edildi. "?" = durumu ya da frekansı kesin değil, ekranda da `?` ile gösterilir.

| Grup | Uydu | NORAD | Frekans / mod | Varsayılan | Not |
|---|---|---|---|---|---|
| Hava | Meteor-M2 3 | 57166 | 137.1 / 137.9 MHz LRPT | açık | **?** hangi frekansta yayın yaptığı dönemsel değişir; yayın öncesi kontrol edin |
| Hava | Meteor-M2 4 | 59051 | 137.1 / 137.9 MHz LRPT | açık | **?** aynı not |
| Amatör | ISS | 25544 | 145.800 FM ses, APRS 145.825 | açık, hatırlatma açık | |
| Amatör | SO-50 | 27607 | 436.795 FM (çıkış 145.850, 67 Hz) | açık | **?** AMSAT'ta son 6 günde rapor yoktu |
| Amatör | AO-123 (ASRTU-1) | 61781 | FM | açık | **?** AMSAT'ta yalnız telemetri raporu |
| Amatör | AO-91 | 43017 | 145.960 FM (çıkış 435.250, 67 Hz) | kapalı | **?** yalnız gün ışığında çalıştığı biliniyor (pil); bu çalışmada AMSAT'ta etkin görünmedi |
| Yerli | İMECE | 56178 | X bandı (görüntü) | açık | |
| Yerli | Göktürk-1 | 41875 | - | açık | Celestrak adı `GOKTURK 1A` |
| Yerli | Göktürk-2 | 39030 | - | açık | |
| Yerli | RASAT | 37791 | S bandı | açık | |
| Yerli | Türksat-3USAT | 39152 | küp uydu | açık | **?** yayın durumu bilinmiyor |
| Yerli | Connecta T1.2 (Plan-S) | 55012 | IoT | açık | Connecta IoT 1-16 eklenmedi |
| Yerli | ITUpSAT1 | 35935 | 437.325 MHz CW / GMSK | açık | **?** İTÜ küp uydusu (2009); yörüngede, yayın durumu bilinmiyor. Katalogda en sonda (seçim maskesi sıraya bağlı) |
| Yerli GEO | Türksat 4A | 39522 | Ku/Ka | açık | 42°D |
| Yerli GEO | Türksat 4B | 40984 | Ku/Ka | açık | 50°D |
| Yerli GEO | Türksat 5A | 47306 | Ku | açık | 31°D |
| Yerli GEO | Türksat 5B | 50212 | Ku/Ka | açık | 42°D |
| Yerli GEO | Türksat 6A | 60233 | Ku | açık | 42°D |

Listeye alınmayanlar: **NOAA-15/18/19** (2025'te emekliye ayrıldıkları bilgisiyle; bu çalışmada çevrimiçi yeniden doğrulanmadı), **SO-131 / SO-132** (Celestrak'ta NORAD kaydı bulunamadı), **GRIZU-263A** (Celestrak'ta veri yok, yörüngeden düşmüş). Liste `lib/satpass/src/satpass.cpp` `SAT_CATALOG` içinde; sırası NVS bit maskesinin sırasıdır, **sona ekleyin, araya eklemeyin**. Maske kaydedilirken katalog uzunluğu da `satCnt` anahtarına yazılır; açılışta katalog büyümüşse (`spMigrateOnMask`) yalnız yeni uyduların varsayılan-açık bitleri eklenir, eski seçimler değişmez (`satCnt` yoksa eski kayıt 17 uyduluk sayılır).

Doğrulama: `test_satpass` SGP4 ile Türksat 4A için az 160,30° / el 39,64°, küresel GEO formülüyle 160,31° / 39,61° (fark < 0,05°); ISS için 24 saatte 7 geçiş (`test/fixtures/celestrak_tle_2026-12-06.txt`).

## Yarışma takvimi

- **Kaynak:** `https://contestclock.com/api/contests?from=...&to=...` (JSON, CC BY 4.0; adres `CONTEST_URL`). Aralık bugünden 6 gün öncesi (süren yarışmalar için) ile seçilen sürenin sonu. User-Agent `TelsizPanosu/1.0 (ESP32)`, kişisel bilgi yok.
- **İstek sıklığı:** 24 saatte en çok bir başarılı istek; süre ayarı büyütülürse bir ek istek. Hata olursa 5, 15, 60, 180, 360 dk sonra; sunucu reddederse (401/403/429/451) 12 saat sonra. Saat senkronu yoksa istek yapılmaz.
- **Görev:** `src/net.cpp` "fetch" görevi, solar, hava ve TLE'den sonra SIRAYLA (iki TLS hiç birlikte açılmaz); OTA sürerken başlamaz, OTA başlarsa yarıda bırakır. Yanıt (1 ay ~140 KB) belleğe alınmaz, `lib/contest` akış ayrıştırıcısı parça parça işler. Kesik ya da bozuk yanıtta eski takvim kalır.
- **Bellek:** kayıt başına 192 B, en çok 400 yarışma (fazlası kesilir, seri loga yazılır); üç tablo ~230 KB, hepsi PSRAM.
- **Çevrimdışı:** son takvim flash'ta saklanır. Varsayılan bölümleme tablosunun `spiffs` alanı **ham** kullanılır (dosya sistemi ve biçimlendirme yok), iki 128 KB yuva dönüşümlü yazılır, CRC'li başlık en son yazılır; yarım kalan yazımda öbür yuva geçerlidir. Yazım LVGL görevinde (dahili yığın), 250 ms'de bir 4 KB, günde en çok bir kez ve yalnız içerik değiştiyse; OTA sırasında bekler. 1 aylık takvim ~6 KB (2 sektör), 3 aylık ~20 KB. **Bu alanı başka bir şey için (SPIFFS/LittleFS) kullanmayın.**
- **Ekran:** Ajanda (güne göre kartlar) ve Liste. Süren yarışma bugünün altında, yeşil "SÜRÜYOR, 23 sa kaldı". Sol şerit mod rengi: CW mavi, SSB sarı, dijital mor, karışık yeşil. Büyük yarışmaların adı mavi. Kart başına LVGL nesnesi yoktur; tek nesne yalnız görünen satırları çizer ve kaydırmayı kendisi yapar (3 aylık ajanda ~17 000 px, LVGL'in 16 bit koordinatı yetmez).
- **Süzgeçler:** SSB düğmesi AM ve FM'i de (sesli modlar), DİJİTAL düğmesi Digital, RTTY, FT8/FT4'ü gösterir; "Mixed" her süzgeçten geçer. Bant seçiliyken bandı bildirilmemiş yarışmalar gizlenir, alt satır sayısını yazar. Bandı bilinmeyenlerde "?" görünür.
- **Büyükler:** `lib/contest/src/contest.cpp` içindeki 52 kimlikli sabit tablo. Kimlikler kaynağın bir yıllık verisinde tek tek doğrulandı; **hangi yarışmaların "büyük" sayılacağı geliştirme sırasında seçildi, gözden geçirilmeli.**
- **Yıldız ve hatırlatma:** yıldız yarışmanın kimliğine bağlıdır (gelecek yılın aynı yarışması ve haftalık yarışmaların her tekrarı da yıldızlıdır), en çok 32. Her başlangıç için bir kez bildirim şeridi; pano geç açılırsa yarışma başlamadıysa yine gösterilir, yeniden açılışta tekrarlanmaz.
- **Metinler:** fontta olmayan harfler karşılığıyla (á → a), karşılığı yoksa `?` ile yazılır.
- Yarışma kuralları ve saatleri için düzenleyenin sayfası esastır.

## APRS-IS ve bildirimler

- **Yalnız dinleme:** `rotate.aprs2.net:14580`, giriş `user <çağrı> pass -1 vers TelsizPanosu 1.0 filter r/<enlem>/<boylam>/<yarıçap>`. `pass -1` doğrulanmamış giriştir; sunucu bu bağlantıdan paket kabul etmez, kod da hiçbir şey göndermez (RF'e de iletim yok). Varsayılan **kapalı** (AYARLAR ya da web).
- **Görev:** `src/aprs_is.cpp` "aprs" (çekirdek 0, 6 KB yığın PSRAM'de, düz TCP). Kopunca 10 sn'den 5 dk'ya artan beklemeyle yeniden bağlanır; 2 dk veri gelmezse bağlantıyı yeniler. Çağrı, lokatör ya da yarıçap değişince yeniden giriş yapar.
- **Çözümleme:** `lib/aprs` (APRS101): sıkıştırılmamış, sıkıştırılmış (base91), Mic-E, nesne, öğe ve üçüncü taraf (`}`) paketleri; sembol Türkçe adla (Araç, Motosiklet, Ev, Röle…), hız km/s. Mesaj/telemetri/durum paketleri atlanır.
- **Sekme APRS:** çağrı, tür, mesafe, yön, hız, son duyulma, yorum; "Mesafe / Son duyulan" düğmesiyle sıralama. Alarm yarıçapı içindekiler sarı. Tablo en çok 64 istasyon (PSRAM), `aprsAge` dakikadan eski olanlar düşer.
- **Yaklaşma alarmı:** istasyon alarm yarıçapına **girince** ya da ilk kez yarıçap içinde ve **hareket ederken** duyulunca; aynı istasyon `aprsCd` dk içinde tekrar etmez. İlk kez içeride duyulan sabit istasyonlar (ev, röle) alarm vermez. Süzgeçler: yalnız hareket edenler, kendi çağrını (tüm SSID'ler) hariç tut, izleme listesi (web).
- **Ayarlar (NVS):** `aprsOn`, `aprsRad` 5–500 km (50), `aprsAl` 0 = kapalı … 100 km (10), `aprsCd` 1–240 dk (30), `aprsAge` 10–180 dk (60), `aprsMov` (kapalı), `aprsXs` (açık), `aprsWl` (en çok 63 karakter, A-Z 0-9 - / , boşluk).
- **Ortak bildirim (`lib/notify`, `notifyPost`):** son 20 bildirim PSRAM'de. Sessiz olmayan yeni bildirimde: ekran koruyucu açıksa ekran uyanır, üstte 30 sn mavi şerit (dokununca kapanır), `nfBlink` açıksa çerçeve ilk 10 sn yanıp söner. Gece sessiz aralığında (`nfQOn`, `nfQS`–`nfQE`, varsayılan 23:00–07:00 TA) bildirim yalnız listeye yazılır. Web → Saat sekmesinde "Son bildirimler". AYARLAR'daki "Deneme bildirimi" düğmesi şeridi denemek içindir.
- **Uydu hatırlatması** da aynı altyapıyı kullanır: hatırlatması açık uydunun geçişinden `satRmin` dk önce bir kez ("ISS 5 dk sonra: 14:05 KB'den, tepe 47° G").
- Buzzer yok (ikinci aşama).
- **Mesajlar ve alındı onayı (madde 32, 2026-12-11):** sunucu filtresine `g/<TEMEL>*` eklenir (ör. `r/41.98/28.54/50 g/TA1KE*`; temel = ayardaki çağrının SSID'siz hâli). Gelen mesajın alıcı alanı (9 karakter, boşluklar kırpılır, büyük harf) **ya tam temel çağrı ya da `TEMEL-` + 1-2 harf/rakam SSID** olmalı; TA1KEA, TA1KE1, TA1KEX-5 elenir (`lib/aprsmsg` `amsgForMe`, testli). `ackNN`/`rejNN` ve telemetri tanımları (`PARM.`, `UNIT.`, `EQNS.`, `BITS.`; izleyicinin kendine gönderdiği) mesaj olarak gösterilmez. Aynı gönderen + msgno bir kez gösterilir (numarasız mesajda metin özeti; 1 sa sonra yeniden "yeni"). Metin ekran fontunun kapsamına süzülür (ASCII + Türkçe harfler + ° ± ·; diğerleri `?`), en çok 67 karakter.
  - **Gösterim:** bildirim şeridi ("APRS mesajı TA2ABC > TA1KE-5: ..."), APRS sekmesinde **Mesajlar** düğmesi (son 20, PSRAM'de; kimden, hangi SSID'ye, yerel saat, ack durumu, metin; "Geri" ile listeye dönülür), web APRS sekmesinde "Mesajlar" tablosu (`GET /api/aprs/messages`; web şifresi doluysa "Şifre gir" düğmesi, yenileme döngüsünde kendiliğinden şifre penceresi açılmaz).
  - **Ack:** numaralı mesaja (`{NN` ya da yeni biçim `{NN}AA`) `:<GÖNDEREN 9 kar.>:ackNN` gönderilir; kaynak, mesajın adreslendiği SSID'li çağrı (TA1KE-5'e geldiyse TA1KE-5'ten). Satır: `TA1KE-5>APZTPN,TCPIP*::TA2ABC-9 :ack42`. **TOCALL `APZTPN`** deneysel aralıktandır (`APZxxx`, APRS tocalls listesinde deneysel yazılımlar için ayrılmış; kayıtlı bir TOCALL değildir). Gönderenin ack'i kaybetmiş olma ihtimaline karşı her kopyaya ack gider ama hız sınırlı: aynı mesaja en sık 30 sn'de bir, genel en çok dakikada 10 paket.
  - **Passcode:** AYARLAR → APRS (cihazda sayı kutusu + Kaydet/Sil) ya da web Ayarlar → "APRS-IS passcode". **Yalnız NVS'te** (`pano`/`aprsPc`) saklanır; `Settings` yapısında değildir, yedeğe (`/api/backup`) ve hiçbir API yanıtına girmez (yalnız `aprsPassSet`), seri loga yazılmaz. Kod passcode **hesaplamaz**; kullanıcı kendisi girer (0-32767 denetlenir). Passcode yoksa giriş `pass -1`: kart yalnız dinler, mesajları gösterir ama ack göndermez ("Yalnız dinleme (passcode yok)"). Passcode varsa onunla giriş yapılır; sunucunun `# logresp ... verified` yanıtı okunur, **unverified ise ack gönderilmez** ("Passcode doğrulanmadı: yalnız dinleme, ack yok").
  - **Gönderme sınırı:** kart APRS-IS'e **yalnız ack** gönderir; konum, serbest mesaj ya da başka paket göndermez. Bu kodla da garanti edilir: giriş satırı dışında sunucuya giden her satır `amsgTxAllowed()`'dan geçer ve `^<TEMEL>(-SSID)?>APZ…,TCPIP\*::<9 kar.>:ack[A-Za-z0-9]{1,5}$` kalıbına uymayan satır gönderilmez (seri loga "GONDERILMEDI" yazılır). Ack'ler iGate'ler üzerinden RF'e de aktarılabilir: bu sizin çağrı işaretinizle, lisansınız kapsamındadır.
  - **Sınırlar:** kart kapalıyken gelen mesajlar görünmez (APRS-IS mesaj saklamaz); RF'ten gelen mesaj ancak bir iGate APRS-IS'e aktarırsa ulaşır; mesaj listesi yeniden başlatınca silinir.

## APRS haritası

- **Görünüm:** APRS sekmesinde sağ üstteki **Harita / Liste** düğmesi (seçim RAM'de, açılışta liste). Solda 440×316 tuval, sağda açıklama paneli (halkalar, alarm yarıçapı, renkler, istasyon sayısı, en yakın 4 istasyon, çizim saati, kıyı verisi durumu).
- **İzdüşüm:** merkezden eşit uzaklıklı (azimuthal equidistant), merkez lokatörün merkezi (kırmızı artı), kuzey yukarı ("K"). Haritadaki her nokta merkezden gerçek büyük daire mesafesi ve kerterizinde (küre R = 6371 km, `lib/hamcalc` ile aynı; test: 400 rastgele noktada fark < 50 m + %0,01 ve < 0,1°).
- **Ölçek ve halkalar:** dış halka = APRS-IS `r/` filtre yarıçapı (`aprsRad`, 150 px). İç halkalar R/4 ve R/2'nin altındaki en yakın 1-2-2,5-5 değerleri (ör. 50 km → 10 / 25 / 50; 100 km → 25 / 50 / 100; 500 km → 100 / 250 / 500). Alarm yarıçapı (`aprsAl`) sarı halka; dış halkadan büyükse çizilmez ("harita dışı" yazar).
- **İstasyonlar:** nokta + çağrı etiketi. Sarı = alarm yarıçapı içinde (çevresinde halka), mavi = hareketli, beyaz = sabit. Hareketli ve rotası bilinen istasyonda 16 px'lik yön oku. Eski paketler soluk: `aprsAge` süresinin ilk %25'inde tam parlak, sonra doğrusal olarak ~%30'a iner. Etiket çakışma önleme: en yakın istasyon önce, 8 aday konum (sağ, sol, üst, alt, çaprazlar); başka etiket ya da noktayla çakışmayan ilk konum; hiçbiri yoksa yalnız nokta. Dış halkanın dışındaki (ör. yarıçap küçültülünce eskiden kalan) istasyonlar çizilmez, sayısı panelde yazılır.
- **Vektör altlık (cihaz, madde 47, 2027-01-01):** cihazdaki harita artık `lib/aprsmap/src/vmap.{h,cpp}` ile çizilir; aşağıdaki kıyı çizgisi yalnız web panelinde kullanılır. Veri `data/harita.bin` (1,57 MB, `board_build.embed_files`): kara 30–48° K / 10–70° D; yol, göl, sınır ve 12 759 yer adı Türkiye ve çevresi (34,8–43,8° K / 23,8–45,8° D). Üç ayrıntı düzeyi var (0,95 ve 4,5 px/km'de geçer). Dolgu tek-çift kuralıyla, çizgiler kenar yumuşatmalı. PSRAM'de 3 tampon (altlık, hazırlanan ve gösterilen kare; 1,47 MB): altlık yalnız görünüm ya da konum değişince, istasyonlar her yeni pakette çizilir; yarım kare görünmez; yakınlık değişince eski kare hemen ölçeklenip gösterilir. Kartta ölçülen çizim 0,36–0,54 sn (açılıştaki ilk dakikada 1–2,5 sn), en uzun LVGL dilimi 27 ms. Yeniden üretim: `python -I -X utf8 tools/gen_map.py <ham veri klasörü>` (kaynak adresleri ve sorgular betikte).
- **Kıyı çizgisi (vektör):** Natural Earth 1:10m coastline (kamu malı). Kaynak dosya: GitHub `nvkelso/natural-earth-vector` master, `geojson/ne_10m_coastline.geojson` (10 110 735 B), VERSION 5.2.0-pre, SHA-256 `6f75ae0e0de157b14946e2255eb1f5486d9a13819032e26d4610852d296788f6`, indirme 2026-12-06. `tools/gen_coast.py` (yalnız Python standart kütüphanesi) sabit bir bölgeyi kırpar: merkez 40,98°K 28,54°D (KN40GX; 2026-12-07'de 41,98°K'den taşındı, bkz. "Sonraki adımlar" 21), 520 km'lik dairenin kutusu (enlem 36,30…45,66, boylam 21,85…35,23); Liang-Barsky kırpma, Douglas-Peucker 10 m, 0,00025° nicemleme, fark kodlaması (int8, sığmazsa kaçış + int16). Sonuç: 74 çizgi, 6 669 nokta, **16 685 B** (`lib/aprsmap/src/coast_data.cpp`; üretim: `python -I tools/gen_coast.py tools/data/ne_10m_coastline.geojson --center=40.98,28.54`, aynı kaynak dosya, SHA-256 aynı; eski merkezle yeniden üretim depodaki eski dosyayı birebir verdi). Ham dosya depoda yok; yeniden üretmek için:
  ```powershell
  python tools/gen_coast.py --download          # ya da: python tools/gen_coast.py <yerel ne_10m_coastline.geojson>
  python tools/gen_coast.py <dosya> --stats     # yalnız boyut; --ascii kaba önizleme
  python tools/gen_coast.py <dosya> --center=39.9,32.8 --radius=520   # başka bölge için
  ```
  `--radius=900 --unit=40` ile kutu 900 km'ye çıkar (~27 KB).
- **Bölge dışı:** kıyı verisi sabit bir bölge için üretilir. Lokatör bu kutunun **dışındaysa** harita kıyısız çizilir ve panelde **"Bu bölge için kıyı verisi yok"** yazar (web'de de). Merkez içeride ama daire kutudan taşıyorsa kıyı çizilir, panelde "Kıyı verisi kısmi" yazar. Lokatör geçersizse merkez 0,0 olur, kıyı çizilmez. Çökme/yanlış çizim yok: kod çözücü ofset ve akış sınırlarını denetler (test: kesik/bozuk veri).
- **Çizim ve zamanlama:** LVGL görevinde, 250 ms'lik `uiTick` başına bir dilim: zemin (3 dilim, halka içi koyu lacivert), kıyı (dilim başına 1 200 nokta; satır kutusu dairenin kutusuyla kesişmeyen çizgiler atlanır), halkalar + istasyonlar + etiketler (1 dilim). Toplam ~1-1,5 sn. Yalnız APRS sekmesi + harita görünümü açık ve ekran açıkken çizilir. Yeni paket gelirse **en çok 15 sn'de bir**, veri gelmezse dakikada bir (soluklaşma), görünüm açılınca ya da ayar değişince 2 sn içinde.
- **Bellek:** tuval 440×316×2 = 278 080 B + çalışma alanı ~2 KB **PSRAM**'de, harita görünümü ilk açıldığında ayrılır (ayrılamazsa panelde "PSRAM ayrılamadı", liste çalışır). Dahili RAM'e statik ek ~200 B; yeni LVGL nesneleri (panel, 2 etiket, düğme, tuval) `LVGL_OBJ_IN_PSRAM 1` ile PSRAM'de. Flash: `aprsmap.cpp` 6,9 KB + kıyı verisi 16,7 KB.
- **Web:** APRS sekmesinde aynı harita (560×560 canvas, tarayıcı çizer). Kıyı verisi `GET /api/coast` (ikili, 16 137 B, `ETag` + `Cache-Control: no-cache`: tarayıcı her açılışta yalnız doğrular, değişmediyse 304; 1 KB'lık parçalarla gönderilir; başlık "CST1" + kutu/orijin/birim + satır ofsetleri + akış), istasyonlar `GET /api/aprs` (yeni alanlar `myLat`, `myLon`, `posOk`, `loc`, `maxAge`). APRS verisi değişince (en geç 60 sn'de bir) yenilenir. İzdüşüm, halka ve kapsama hesabı cihazla aynı. **Yakınlaştırma (yalnız web, 2026-12-07):** haritanın üstünde −/+ ve Sıfırla, fare tekerleği (imlecin altındaki nokta sabit kalır), yakınken sürükleyerek kaydırma, dokunmatikte iki parmak; ölçek ×1-×16, görünüm filtre dairesinin dışına kaçmaz; yakınken ek ara halkalar (ör. ×4'te 2,5/5 km); filtre yarıçapı değişince sıfırlanır. Görünüm (yalnız ölçek ve kaydırma; şifre değil) tarayıcının `localStorage`'ında `amView` anahtarında saklanır, sayfa yenilenince/yeniden açılınca geri gelir; kayıtla birlikte o anki filtre yarıçapı tutulur, yarıçap değiştiyse ya da kayıt bozuk/sınır dışıysa ×1 ve merkeze dönülür (2026-12-07).
- **Yakınlaştırma ve kaydırma (cihaz, madde 34, 2026-12-11):** harita görünümünde sol üstte **−** / **+** (×1,5 adım, ×1–×16) ve **x1** (sıfırla) düğmeleri; ×1'den büyükken parmakla sürükleyerek kaydırma (sürüklerken tuval kayar, bırakınca yeniden çizilir). Kural web'dekiyle aynı (`amZoomAt`, `amZoomPanBy`, `amZoomClamp`: görünüm merkezi dış halkanın R·(1−1/z) dairesinden çıkamaz); çizim yine `lib/aprsmap` ile, mevcut tuval tamponuna (`amViewApplyZoom` yalnız merkez/ölçeği değiştirir). Görünüm RAM'de tutulur; NVS'e (`pano`/`amView`, 16 bayt: yarıçap, z, ox, oy) **yalnız değişince**, son dokunuştan **10 sn** sonra ve **en sık 60 sn'de bir**, yalnız LVGL görevinden yazılır. Filtre yarıçapı değişince ya da kayıt bozuk/sınır dışıysa ×1'e döner. Ekran fontunda `×` olmadığı için cihazda "x2" yazar. **Bellek:** statik dahili RAM +~60 B (görünüm durumu); düğme/etiket nesneleri LVGL yığınında (PSRAM, `LV_OBJ_IN_PSRAM`); tuval tamponu değişmedi. Tek parmak: iki parmakla yakınlaştırma yok (dokunmatik sürücüsü LVGL'e tek nokta verir).
- **Saf hesap:** `lib/aprsmap` (Arduino'suz), test `test/test_aprsmap` (16 test; yakınlaştırma 4 test, , MSVC + ASan; uçtan uca yön testi: kıyı ayna görüntüsü değil).

## CAT kontrolü (Kenwood TS-480)

"Sonraki adımlar" 1 (2026-12-06). Telsizin frekansı/modu ekranda, DX spotuna dokununca **onaylı QSY**. Varsayılan **KAPALI**.

> TS-480'in RS-232 hattı ±12 V seviyesindedir; bu gerilim telsizin kendi beslemesinden gelir. ESP32'nin 3,3 V UART uçlarına doğrudan bağlanmaz, arada MAX3232 gibi bir seviye dönüştürücü gerekir. **Test edilmedi:** Bu bağlantı gerçek bir TS-480 ve seviye dönüştürücüyle denenmedi.

**Güvenlik kuralı (değişmez):**
- Telsize giden her komut `lib/cat480` `catCmdAllowed()` izin listesinden geçer; UART'a yazan tek fonksiyon (`src/cat.cpp` `catSendCmd`) bunu çağırır. Listede **yalnız** okuma komutları `FA;` `MD;` `IF;` `ID;` ve ayar komutları `FA` + 11 hane + `;` ile `MD1;`…`MD7;`, `MD9;` vardır.
- Yayına geçirme (`TX`, `TX0/1/2`), `RX`, güç (`PC`), anten (`AN`), menü (`EX`), açma/kapama (`PS`), otomatik bilgi (`AI`), VFO B (`FB`) ve diğer her şey reddedilir; birleştirilmiş komutlar (`FA;TX;`) da. `test_cat480` bunu tek tek ve 26×26 harf × 12 son ek kaba kuvvet taramasıyla doğrular (yalnız 7 komut geçer).
- Her QSY ekranda **Evet/Hayır** onayıyla yapılır. QSY web panelinden yapılamaz.

**Bant dışı frekans (kullanıcı kararı, 2026-12-06):** FA/MD hiçbir frekans için **engellenmez**; Türkiye'de yasak olan bazı frekanslar başka ülkelerde yasal olabilir. Onay penceresi her QSY'de gelir; hedef kurala uymuyorsa pencerede ayrıca bir uyarı satırı görünür:

**Yayındayken QSY yok (2026-12-06, bağımsız test bulgusu):** QSY öncesi `IF;` ile durum okunur; telsiz elle PTT ile yayındaysa (IF TX alanı) ya da durum okunamazsa `FA`/`MD` gönderilmez, ekranda "QSY yapılmadı: telsiz yayında" yazar. Böylece süren bir yayın başka bir frekansa kaydırılmaz. Split açıkken `FA` yalnız VFO A'yı değiştirir.
- IARU R1 amatör bandı içinde ama Türkiye tahsisi dışında (`bpTrAllowedKHz`; ör. 1,900 MHz, 52,5 MHz, 4 m): "Türkiye tahsisi dışında. Bulunduğunuz ülkenin kurallarını kontrol edin."
- Amatör bant planı dışında (ör. 7,250 MHz, 11 MHz, CB): "Amatör bant dışı. Yayın yapmadan önce yasal durumu kontrol edin."
- AYARLAR'daki **"Bant dışı QSY uyarısı"** anahtarı (varsayılan AÇIK, NVS `catWarn`) kapatılırsa bu satırlar gösterilmez, onay penceresi yine gelir. Kapatırken bir kez Evet/Hayır sorulur: "Uyarılar kapatılacak. Telsizin hangi frekansta yayın yaptığından siz sorumlusunuz." Web'de aynı soru `confirm()` ile.
- Bu bir yasal sınır değil, **cihaz** sınırıdır: TS-480'in ayarlayamadığı frekansta (0,03-60 MHz dışı, ör. 2 m / 70 cm spotu) onay yerine bilgi penceresi açılır, komut gönderilmez.

**Ekran:**
- **DX:** CAT açıkken filtrelerin altında bir satır: `TS-480: 14.074.000 MHz USB · 20m DIG: <kullanım> · TR: Evet` (telsiz yayındaysa kırmızı `YAYINDA`; yalnız gösterilir). Bant planı dışında sarı "bant planı dışı". Tablo 30 px aşağı kayar.
- **Spota dokunma:** "DX / Frekans / Mod / Telsiz bu frekansa ayarlansın mı?" + gerekirse sarı uyarı satırı + telsiz yanıt vermiyorsa gri not. Önerilen mod (`catModeForSpot`): spot modu CW → CW; FT8/dijital → USB; SSB ya da bilinmiyor → bandın yan bandı (10 MHz altı LSB, üstü USB, 60 m USB); bilinmiyor + FM/röle segmenti → FM; bilinmiyor + CW segmenti → CW. CAT kapalıyken dokunuş eskisi gibi hiçbir şey yapmaz.
- **Başlık:** CAT açıkken Wi-Fi simgesinin solunda `14.074 USB` (mavi; yayında kırmızı), bağlanırken sarı `CAT`, yanıt yoksa kırmızı `CAT`.
- **AYARLAR → CAT, pil:** açma anahtarı, hız (4800/9600/19200/38400/57600/115200), "Bant dışı QSY uyarısı" anahtarı, durum satırı (durum, hız, ID, sorgu/yanıt sayısı, son QSY sonucu). Web Ayarlar'da aynı alanlar ve durum (`/api/settings`: `catOn`, `catBaud`, `catWarn`, `catState`, `catHz`, `catMode`, `catId`).

**Görev (`src/cat.cpp`):** "cat", çekirdek 0, 4 KB yığın **PSRAM**'de; NVS/flash'a yazmaz, LVGL'e ve I2C'ye dokunmaz; paylaşılan veri `g_dataMutex` altında, `g_catVersion` ile duyurulur. Kapalıyken UART hiç açılmaz (`Serial1.begin` çağrılmaz); kapatılınca `Serial1.end()`. Açıkken: önce `ID;`, sonra saniyede bir `IF;` (yanıt bekleme 300 ms). Art arda 3 sorgu yanıtsızsa durum **"Telsiz yanıt vermiyor"**, 3 sn'de bir sessizce yeniden dener; arayüz hiç beklemez. ID dakikada bir yeniden sorulur; 020 değilse durum satırında "(TS-480 değil?)". QSY: `FA…;`, 60 ms sonra `MD…;`, ardından `IF;` ile geri okunup "QSY tamam / doğrulanamadı / telsiz yanıt vermedi" yazılır. Telsizde AI açıksa kendiliğinden gelen `FA`/`MD`/`IF` çerçeveleri de işlenir (biz `AI` göndermeyiz).

**Bağlantı (şemadan, `ESP32-S3-Touch-LCD-4.3-Sch.pdf`):** kartta serbest bir UART TTL ucu **yok**. Soketlerin hepsi bir alıcı-vericinin arkasında (J1/J2 RS485 A/B, J4/J7 CAN H/L) ya da başka işe ayrılmış (H7 = I2C, J6 = IO6 pil ölçümü). UART uçları: IO43/44 USB-UART (CH343, log), IO19/20 USB/CAN (FSUSB42 + TJA1051), **IO15/16 RS485** (SP3485, U7; IO15 = `RS485_TXD` ağı U7 pin 1 RO'dan sürülür, IO16 = `RS485_RXD` ağı U7 pin 4 DI'ya gider, R64/R66 4,7 kΩ yukarı çekme). Seçenekler:
1. **Önerilen:** U7'yi (SP3485) sökün, MAX3232 modülünü U7'nin pedlerine bağlayın. Firmware varsayılanı budur: `CAT_UART_NUM 1`, `CAT_RX_PIN 15`, `CAT_TX_PIN 16` (`config.h`). RS485 bu projede kullanılmıyor. **U7 takılıyken bağlamayın:** U7'nin RO çıkışı IO15'i sürer, MAX3232'nin çıkışıyla çakışır.
2. Lehim istemeyen: H7'ye I2C-UART köprüsü (SC16IS750). I2C'ye yalnız LVGL görevinden dokunma kuralı nedeniyle ayrı görev mimarisine uymuyor; bu sürümde yok.
3. IO6 (J6) yalnız dinleme için kullanılabilir, ama pil ölçümüne ayrılmış ve QSY yapılamaz.
4. CAN yolu (U12 sökülür, USB_SEL HIGH): daha karmaşık, önerilmez.

```
 ESP32-S3 kartı (U7 sökülmüş)        MAX3232 modülü (3,3 V ile besleyin)     TS-480 COM (RS-232)
 U7 pin 4 pedi (DI) = IO16 (TX) ---> T1IN      T1OUT ---------------------> telsiz RXD
 U7 pin 1 pedi (RO) = IO15 (RX) <--- R1OUT     R1IN  <--------------------- telsiz TXD
 3V3 (J6 ya da H7)               ---> VCC
 GND                             ---- GND  -------------------------------- GND
```
DB9 uç numaraları bu işte araştırılmadı (RS-232 tarafı kapsam dışı bırakıldı): kabloyu telsizin kılavuzuna göre yapın ?.

**Protokol ve kaynaklar** (2026-12-06; Kenwood'un PC komut kılavuzu okunamadı: kenwood.com 403 döndü, bir kılavuz sitesi insan doğrulaması istedi, belge indirilmedi):
- Hamlib `rigs/kenwood/ts480.c` (https://github.com/Hamlib/Hamlib/blob/master/rigs/kenwood/ts480.c): TS-480 seri hızı **4800-115200**, **8 veri biti, 1 stop biti, eşliksiz**, el sıkışma **yok** (`RIG_HANDSHAKE_NONE`), zaman aşımı 500 ms.
- Hamlib `rigs/kenwood/kenwood.c` (https://github.com/Hamlib/Hamlib/blob/master/rigs/kenwood/kenwood.c): komutlar `;` ile biter; `ID` yanıtı `020` = TS-480 (`kenwood_id_string_list`); mod tablosu 1 LSB, 2 USB, 3 CW, 4 FM, 5 AM, 6 FSK, 7 CW-R, 9 FSK-R (8 yok); IF yanıtı `;` hariç **37 karakter** (`if_len` varsayılanı), frekans `info[2..12]` (11 hane Hz), TX/RX `[28]`, mod `[29]`, VFO `[30]`, split `[32]`, RIT `[17..22]`, bellek `[26..27]`; PTT `TX0`/`TX1` (biz göndermeyiz); hata yanıtı `?;`; Hamlib açılışta AI'yı kapatır (biz AI hiç göndermeyiz).
- **Doğrulanmamış (?):** varsayılan hız 9600 ? (Hamlib yalnız aralığı verir; firmware varsayılanı 9600, AYARLAR'dan değişir); TS-480 menüsünün sunduğu hızlar ?; 4800 baud'da 2 stop biti gerekip gerekmediği ?; RTS/CTS'nin telsiz tarafında gerçekten gerekmediği ? (Hamlib el sıkışmasız kullanır; firmware RTS/CTS kullanmaz); IF'teki 13..27 arası alanların tam dağılımı ? (firmware bunları okumaz); FA/MD ayar komutlarına telsizin yanıt vermediği ? (firmware yanıt beklemez, IF ile geri okur); AI0/1/2 anlamları ?; cihaz ayar aralığı 0,03-60 MHz ?.

**Saf hesap ve test:** `lib/cat480` (Arduino'suz), test `test/test_cat480` (12 test, MSVC + ASan): izin listesi, üreticiler, akış (`;` sınırları, kesik satır, `;;`, CR/LF, taşma, yazdırılamaz bayt, küçük tampon), IF/FA/MD/ID geçerli/geçersiz, QSY uyarısı (engel değil), mod önerisi, biçim, hız.

## Bant planı verisi ve kaynağı

Veri `lib/bandplan/src/bandplan.cpp` içinde sabit (`const`, flash'ta) bir tablo; Arduino'ya bağımlı değil. `bpFind(kHz)` frekansın segmentini, `bpTagOfKHz()` DX tablosundaki kısa etiketi verir. Testler `test/test_bandplan` içinde.

Kaynak: 2026-12-04'te **iaru-r1.org**'dan indirilip satır satır okunan resmî IARU Region 1 belgeleri:

| Bölüm | Belge | Adres |
|---|---|---|
| HF (630m, 160-10m) | IARU Region 1 HF Band Plan, *Effective from 16 OCT 2020* | https://www.iaru-r1.org/wp-content/uploads/2021/06/hf_r1_bandplan.pdf |
| 6m, 4m, 2m | IARU Region 1 VHF band plan, *Effective December 2020 (VGC Novi Sad)* | https://www.iaru-r1.org/wp-content/uploads/2020/12/VHF-Bandplan.pdf |
| 70cm | IARU Region 1 UHF band plan, *Effective December 2020 (VGC Novi Sad)* | https://www.iaru-r1.org/wp-content/uploads/2021/03/UHF-Bandplan.pdf |

Bunlar iaru-r1.org "Band Plans" sayfasında bağlantısı verilen en güncel sürümler. Sadeleştirmeler:

- Kullanım metinleri Türkçe (ASCII) kısaltmadır; aktivite merkezleri parantez içinde verilir. Tam metin için belgelere bakın.
- 80m'de belgede 3600-3620 (dijital, otomatik istasyon) ve 3600-3650 (SSB yarışma) satırları çakışıyor; arama tek sonuç versin diye ikincisi 3620-3650 yazıldı.
- 6m'de belge 50.500-52.000 için ayrıca alt bölümlü bir seçenek gösteriyor; burada tek "tüm modlar, 12 kHz" satırı kullanıldı.
- 10m'de 29.600 (FM çağrı) ve 29.610 (simpleks röle) tek kanal olarak var.
- Belgede bant genişliği "none" ya da boş olan satırlar `-` olarak gösterilir.
- 630m ve 4m tabloda var (DX tablosundaki SEG sütunu için) ama BANT PLANI sekmesinde düğmesi yok.
- **FT8 frekansları IARU planında yoktur.** Bilgi satırında gösterilen FT8 frekansları WSJT-X'in varsayılan çağrı (dial) frekanslarıdır ve "plan disi" diye işaretlenir.

**Türkiye:** Kaynak: BTK *Milli Frekans Planı* (Spektrum Yönetimi Dairesi, 23.01.2023, "MFP+Türkçe"), "Uygulama" sütunundaki "Amatör ... Aralığında" satırları. Bu aralıklar `lib/bandplan` içinde ayrı bir tablo (`BpTrRange`) olarak tutulur; BANT PLANI sekmesinde her segment için **TR** sütunu (`Evet`, `Evet(S)` = ikincil, `Kismi`, `YOK`), bilgi satırında bandın TR aralıkları gösterilir (`bpTickerLine` satırlarındaki `[TR YOK]` / `[TR kismi]` işareti kütüphanede ve testlerde duruyor; şerit ekrandan kaldırıldı).

| Bant | IARU R1 | Türkiye (MFP 2023) |
|---|---|---|
| 630m | 472-479 kHz | aynı |
| 160m | 1810-2000 kHz | **1810-1840 (P), 1840-1850 (S)**; 1850-2000 yok |
| 80m | 3500-3800 kHz | 3500-3610 (P), 3610-3800 (S) |
| 60m, 40m, 30m, 20m, 17m, 15m, 12m, 10m | — | R1 ile aynı |
| 6m | 50-54 MHz (VHF planı) | **50-52 MHz** |
| 4m | 70.0-70.5 MHz | **tahsis yok** |
| 2m | 144-146 MHz | aynı |
| 70cm | 430-440 MHz | **yalnız** 430.200-430.700, 431.550-431.825, 432.000-432.975, 433.400-433.575, 435.000-437.975, 439.150-439.425 |

Notlar: (P)/(S) ayrımı belgede yalnız 160m ve 80m için yazılıdır, diğerleri birincil girildi. 70cm'de R1'in röle giriş (433.000-433.375) ve çıkış (434.594-434.981) segmentleri TR'de "YOK" görünür; TR'deki 431.550-431.825 / 439.150-439.425 aralıkları 7.6 MHz kaydırmalı röle düzenine karşılık gelir. Sınıf (A/B) kısıtlamaları ve güç sınırları bu belgede yoktur: Amatör Telsizcilik Yönetmeliğinden kontrol edin. `bandOfKHz()` ve DX tablosundaki SEG sütunu dünya geneli spotlar için R1 sınırlarını kullanmaya devam eder.

## Test raporu düzeltmeleri (2026-12-04)

| # | Sorun | Düzeltme | Dosya |
|---|---|---|---|
| 1 | Spot tablosu her satırda `lv_table_set_row_cnt` çağırıyordu (O(N²)) | Eşleşen satırlar önce sayılıyor, satır sayısı bir kez ayarlanıyor, sonra hücreler dolduruluyor. Yeni spot "dirty" bayrağı koyuyor, tablo en çok saniyede bir yenileniyor (filtre değişince hemen). | `src/ui.cpp` |
| 2 | LVGL çizim tamponu dahili RAM'den alınıyordu, TLS'i sıkıştırıyordu | İlk düzeltmede tampon PSRAM'e alındı; kartta alt kısımda kayma yaptığı için yeniden dahili RAM'e (20 satır, 32 KB) alındı, PSRAM yalnız yedek; ikisi de yoksa seri loga hata yazılıp ağ görevleri başlatılmadan durulur. Bkz. "Bilinen sınırlamalar". | `src/board.cpp`, `src/board.h`, `src/main.cpp` |
| 3 | Giriş başarısız olsa da 15 sn sonra `CL_ONLINE` oluyordu | Gerçek spot, cluster istemi (`CALL de NODE ... >`) veya karşılama (`Hello CALL`) gelince ONLINE; ret ifadeleri ("invalid", "sorry", "denied" ...) yok sayılır. 15 sn'de doğrulama yoksa yeni durum `CL_LOGIN_UNCONFIRMED` ("LOGIN?"). | `src/net.cpp`, `src/app_state.h`, `src/ui.cpp`, `lib/pano_parse` |
| 4 | Portal zaman aşımından sonra IP `192.168.4.1` kalıyordu | Portal başarısız kapanınca ve Wi-Fi koptuğunda IP `-` yapılır. | `src/net.cpp` |
| 5 | hamqsl "No Report" vb. değerler 0 olarak gösteriliyordu | Ayrıştırıcı `sfiValid/ssnValid/aValid/kValid` bayraklarını doldurur; geçersiz değer gri `--`. | `lib/pano_parse`, `src/ui.cpp` |
| 6 | Yeniden başlat düğmesi onaysızdı | `lv_msgbox` ile Evet/Hayir onayı. | `src/ui.cpp`, `include/lv_conf.h` |
| 7 | Telnet: IAC IAC, IAC SB...IAC SE, tek baytlık komutlar (GA, NOP) yanlış atlanıyordu; 255 karakteri aşan satır karakter kaybediyor ve sonraki satırı bölüyordu | Durum makineli `TelnetReader` (WILL/WONT/DO/DONT + seçenek, SB...SE, IAC IAC). Uzun satır 255 karakterde kesilir, fazlası `\n`'e kadar atılır, sonraki satır bozulmaz. | `lib/pano_parse`, `src/net.cpp` |
| 8 | `bandOfKHz` 630m, 4m, 2m, 70cm tanımıyordu | `"630"` (472-479 kHz), `"4"` (70.0-70.5 MHz), `"2"` (144-146 MHz), `"70cm"` (430-440 MHz) eklendi; DX filtresine 4, 2, 70cm düğmeleri eklendi. | `lib/pano_parse`, `src/ui.cpp` |

## Bilinen sınırlamalar

- **Ekran parlaklığı yazılımla karartmadır:** bu kartta arka ışık yalnız aç/kapa (CH422G EXIO2); kaydırıcı yarı saydam siyah örtü kullanır, arka ışığı kısmaz, güç tasarrufu sağlamaz (ayrıntı: "Ekrandan düzenlenen ayarlar").

- **Kartta test edilmedi.** Pinler ve zamanlama resmi örnekten alındı ama dokunmatik eksenleri, renk sırası ve büyütülmüş saat görünümü ilk açılışta kontrol edilmeli.
- **Türkçe karakter:** çözüldü (2026-12-05). Fontlar `src/fonts/` altında, yerleşik Montserrat fontları kapatıldı. Fontta olmayan bir karakter (ör. spot yorumunda Kiril/Japonca) boş kutu ya da hiç görünmez. 48 px font yalnız rakam, `:`, `.`, `-`, `?` ve A B C M X harflerini içerir (saat ve X-ray).
- **En büyük yerleşik font 48 px.** Saat rakamları önce `transform_zoom` ile 1.5 kat büyütülüyordu; kartta etiket hiç çizilmediği için kaldırıldı, rakamlar dönüşümsüz font_tr_48 (Montserrat Medium, yalnız rakam ve birkaç işaret). Daha büyük rakam için `lv_font_conv` ile özel bir rakam fontu üretilebilir.
- **Görüntü kayması/titreme (Arduino 2.x sürümünde kartta görüldü):** Arduino_GFX 1.4.9 + IDF 4.4'te bounce buffer yoktu; PCLK 16 MHz'te alt kısım kayıyordu, 12 MHz + dahili LVGL tamponuyla durdu ama dokunup kaydırırken alt kısım titriyordu. Bu sürümde ESP-IDF 5.5 RGB sürücüsü bounce buffer ile kullanılıyor ve PCLK yeniden 16 MHz. **Kartta doğrulanacak** (test listesi madde 4 ve 40).
- **Flash yazarken kısa kayma olabilir:** Arduino-ESP32 3.3.11'in hazır IDF kütüphanelerinde `CONFIG_SPIRAM_XIP_FROM_PSRAM` ve `CONFIG_LCD_RGB_ISR_IRAM_SAFE` kapalı (Waveshare'in IDF örneği XIP'i açıyor). Flash'a yazılırken (NVS: portal kaydı, Wi-Fi bilgisinin kaydı; OTA) önbellek kapanır, bounce kesmesi bekler ve ekran bir an kayabilir. `CONFIG_LCD_RGB_RESTART_IN_VSYNC=y` açık olduğu için görüntü sonraki karede kendiliğinden düzelir. Kalıcı kayma görülürse pioarduino'nun `custom_sdkconfig` seçeneğiyle bu iki ayar açılabilir (IDF kütüphaneleri yeniden derlenir, derleme uzar).
- **Veri önbelleği 32 KB:** Arduino'nun hazır yapılandırması 32 KB / 32 B satır kullanıyor (Waveshare örneği 64 KB / 64 B). Bounce kesmesinin PSRAM okuma hızı biraz düşük olabilir; 16 MHz'te yeterli olması beklenir.
- **Tek çerçeve tamponu:** Yırtılma `LCD_FLUSH_WAIT_FRAME` ile azaltıldı ama tamamen yok değil (tarama ile yazma aynı tamponda). Tam çözüm 2 çerçeve tamponu + LVGL "direct mode"; ek 768 KB PSRAM ve `ui.cpp`'de değişiklik gerektirmez ama flush mantığı değişir.
- **Dahili RAM:** Bounce buffer'lar (32 000 B) + LVGL çizim tamponu (32 000 B) dahili RAM'de. Açılışta seri logda `[MEM] Dahili RAM: bos ... B, en buyuk blok ... B` yazılır; TLS (hamqsl, mbedTLS) için en az ~50 KB boş ve ~30 KB'lık tek blok kalmalı. `[SOLAR] HATA HTTP hata -1` görülürse önce bu değerlere bakın.
  - **Ölçüm (önceki sürüm, kartta):** arayüz sonrası dahili boş ~89 KB, hamqsl HTTPS sırasında en düşük ~23 KB. Hazır derlenmiş Arduino-ESP32 3.3.11'in sdkconfig'inde `CONFIG_MBEDTLS_INTERNAL_MEM_ALLOC=y` (doğrulandı: `framework-arduinoespressif32-libs/esp32s3/sdkconfig`), yani mbedTLS **yalnız dahili RAM** kullanıyordu; `CONFIG_MBEDTLS_SSL_MAX_CONTENT_LEN=16384` ile bir oturumun giriş/çıkış tamponları ~2 x 16.7 KB.
  - **Bu sürümdeki önlemler (2026-12-05):** (1) `TLS_BUFFERS_IN_PSRAM 1`: açılışta `mbedtls_platform_set_calloc_free()` ile mbedTLS ayırıcısı değiştirilir; 1 KB ve üstü bloklar PSRAM'e, küçükler (bignum) hız için dahili RAM'e gider, biri doluysa diğerine düşer (seri log: `[MEM] mbedTLS tamponlari PSRAM'de`). (2) hamqsl ve Open-Meteo **tek görevde sırayla** çekilir (`fetch`), iki TLS oturumu asla aynı anda açılmaz. (3) Bu görevin 12 KB yığını PSRAM'de (`xTaskCreatePinnedToCoreWithCaps`, görev flash'a yazmadığı için güvenli; `FETCH_STACK_IN_PSRAM` net.cpp'de). (4) Open-Meteo yanıtı String yerine doğrudan 6 KB'lık PSRAM tamponuna okunur. (5) Eski `solar` görevi (12 KB dahili yığın) kaldırıldı. Beklenen: arayüz sonrası dahili boş ~89 → ~100 KB, HTTPS sırasında en düşük ~23 → ~55 KB civarı (tahmin; kartta her çekimden sonra `[MEM] solar: ... en dusuk ... B` / `[MEM] hava: ...` satırları yazılır, `cekim yigini kalan` değeri de görülür).
  - Web görevi (6 KB) ve mDNS görevi (4 KB, IDF içinde sabit) yığınları değiştirilmedi: web görevi NVS'e yazdığı için PSRAM yığını kullanamaz; ölçülmeden küçültmek riskli.
  - HTTPS sırasında ekranda titreme görülürse (PSRAM bant genişliği: bounce buffer + TLS) `TLS_BUFFERS_IN_PSRAM 0` yapın ya da `WEATHER_URL`'i `http://` yapın (Open-Meteo düz HTTP de veriyor; hamqsl yine HTTPS).
- **TLS sertifikası doğrulanmıyor:** hamqsl, Open-Meteo ve Celestrak (TLE) istekleri `setInsecure()` ile yapılıyor. APRS-IS düz TCP'dir (şifresiz; zaten herkese açık veri). Veri herkese açık ve salt okunur olduğu için risk düşük, ama araya girmeye (MITM) karşı korumalı değil.
- **Seri log portu:** `ARDUINO_USB_CDC_ON_BOOT=0` olduğu için `Serial` UART0'a (GPIO43/44) gidiyor; bu ayar kartın USB-C portunun USB-UART köprüsü üzerinden geldiğini varsayıyor. Seri monitörde hiçbir şey görmezseniz `platformio.ini` içinde bu değeri `1` yapın (yerel USB-CDC).
- Arka ışık yalnızca açılıp kapatılabiliyor (CH422G çıkışı); parlaklık ayarı yok. Kapatma ekran koruyucuyla yapılır (2026-12-06).
- **Pil yüzdesi yaklaşık:** gerilimden tahmin; yük ve şarj gerilimi yüzdeyi saptırır. "Şarj oluyor" tespiti eğilime dayanır (ilk ~6 dk görünmeyebilir).
- **Üst çubukta uzun çağrı işareti:** çağrı + lokatör saatin soluna sığmazsa önce lokatör gizlenir, yine sığmazsa çağrı "…" ile kısaltılır. Sağdaki durum metni saatin sağındaki alanla sınırlıdır (portal modunda kısaca "Portal"); taşarsa soldan kırpılır.
- **Hava ikonları kodla çizildi:** Weather Icons fontu kullanılmadı (TTF indirmek için onay gerekti); 24 px ikonlar sade.
- Ekrandan ayar düzenleme eklendi (2026-12-05). Wi-Fi şifresi ekran klavyesiyle girilirken şifre modunda gizlenir.
- **Yön/mesafe yaklaşık:** spot yorumunda lokatör yoksa ülkenin cty.dat merkez koordinatı kullanılır (büyük ülkelerde, ör. W, VK, UA9, yüzlerce km sapabilir). cty.dat'taki `=` ile başlayan tek çağrı istisnaları alınmadı. DX spot satırının sonundaki lokatör spotter'a aittir, kullanılmaz.
- **Gray line tanımı:** güneş yüksekliği -6° ile +6° arası (sivil alacakaranlık bandı). Doğuş/batış resmi zenit 90.833°.
- **Web paneli düz HTTP:** Basic Auth şifresi şifrelenmeden gider; yalnız güvenilen yerel ağda kullanın. Sayfa gzip'lenmedi (~14 KB).
- `pio run` derlemesi geçti, ancak hamqsl XML biçimi veya cluster istemi değişirse ayrıştırıcıların uyarlanması gerekebilir.

## Donanım test listesi

Kart gelince sırayla yapın, her maddenin sonucunu (tarih, geçti/kaldı, not) yazın. Seri monitörü (`device monitor`, 115200) baştan sona açık tutun ve logu kaydedin.

**A. Açılış ve donanım**
1. Seri logda `=== Telsiz Panosu basliyor ===` ve `PSRAM: ~8000 KB bos` görünüyor. PSRAM 0 KB ise `memory_type`/`psram_type` ayarı yanlıştır.
2. `[EXIO] CH422G yanit vermedi`, `[LCD] begin() basarisiz`, `[TP] GT911 bulunamadi` satırlarından **hiçbiri** yok. `[TP] GT911 adres 0x5D, ID 911` görünüyor.
3. Arka ışık yanıyor, ekran siyah değil. Başlıktaki çağrı işareti **açık mavi**. Turuncu görünüyorsa kırmızı/mavi kanallar ters bağlanmıştır.
4. Görüntü sabit: kenarlarda kayma, titreme veya kar yok. 10 dakika Wi-Fi trafiği altında (DX akışı + solar çekimi) tekrar bakın. Kayma varsa `LCD_PCLK_HZ` değerini 14, sonra 12 MHz yapın (bkz. madde 40).
5. SAAT sekmesindeki büyütülmüş rakamlar okunaklı ve kesik değil. Saniye değişirken ekran takılmıyor.

**B. Dokunmatik**
6. Üstteki beş sekme düğmesinin her birine dokunun; dokunduğunuz sekme açılmalı. Sağdaki sekme açılıyorsa X ekseni, hiçbiri tepki vermiyorsa Y ekseni ters veya ölçek yanlış.
7. DX CLUSTER sekmesinde en soldaki `ALL` ve en sağdaki `70cm` düğmelerine dokunun; doğru düğme seçili olmalı. Dört köşede sapma 1 cm'den az olmalı.
8. Spot tablosu parmakla kaydırılabiliyor. Dokunmayı bırakınca "hayalet" dokunma olmuyor.

**C. Wi-Fi ve kurulum portalı**
9. `config.h` içindeki ağla 20 s içinde bağlanıyor. AYARLAR'da SSID, IP ve RSSI doğru, başlıktaki Wi-Fi simgesi yeşil.
10. NVS'i silin (`pio run -t erase` ve yeniden yükleme) ve `WIFI_SSID` yer tutucu kalsın. `TelsizPanosu-Kurulum` AP'si açılmalı. Telefonla `192.168.4.1`'e girip ağ, çağrı işareti, lokatör ve cluster bilgilerini kaydedin. Kart ağa bağlanmalı, değerler AYARLAR'da görünmeli.
11. Kartı yeniden başlatın; portal değerleri korunuyor (NVS).
12. Portalda hiçbir şey kaydetmeden 5 dakika bekleyin. Portal kapanınca durum `Baglanamadi` olmalı, ardından **AYARLAR → Sistem → Kurulum portali** ile portal yeniden açılabilmeli.
13. Bağlıyken AYARLAR'dan portalı açın, yalnızca cluster portunu değiştirip kaydedin. Wi-Fi bağlantısı 1-2 saniye içinde yeniden `Bagli` olmalı, cluster yeni ayarla bağlanmalı.

**D. Saat (NTP, UTC+3)**
14. Bağlantıdan sonra 1 dakika içinde `NTP senkron` yazıyor.
15. UTC saati, telefondaki UTC saatiyle (ör. time.is/UTC) en fazla 1 s farklı. Yerel saat tam olarak UTC+3.
16. Tarih ve gün adı doğru. UTC 21:00'i geçerken yerel (Local) tarih bir gün ileri gidiyor, UTC tarihi gitmiyor.

**E. Yayılım (hamqsl)**
17. YAYILIM'daki SFI, SN, A, K, X-ray ve 8 bant hücresi, tarayıcıda açılan https://www.hamqsl.com/solarxml.php ile aynı. `Durum: OK` yazıyor.
18. `Son cekim` saati yaklaşık 20 dakikada bir ilerliyor. Seri logda `[SOLAR] OK` görünüyor.
19. Router'ın internetini kesin: bir sonraki çekimde `Durum: HTTP hata ...` görünmeli, eski değerler ekranda kalmalı. İnternet gelince 2 dakika içinde `OK`'a dönmeli.

**F. DX cluster**
20. Bağlantıdan sonra 15 s içinde başlıkta `DXC` yeşil, seri logda `[DXC] Giris gonderildi`. Spotlar tabloya düşüyor, en yeni en üstte.
21. Ekrandaki birkaç spotu cluster'ın web sayfası veya bir PC telnet istemcisiyle karşılaştırın: frekans, DX, spotter, yorum ve saat sütunları doğru.
22. Bant filtreleri: `20`'ye basınca yalnızca 14000-14350 kHz spotları kalıyor. Sayaç `x / y spot` mantıklı. 60'tan fazla spot birikince en eskiler düşüyor.
23. AYARLAR → İstasyon → `Yeniden bağlan` düğmesi bağlantıyı 1-2 s içinde yeniliyor.

**G. Kopma ve toparlanma**
24. Router'ı 2 dakika kapatıp açın. Wi-Fi ve DXC kırmızıya dönmeli, router açıldıktan sonra 2 dakika içinde ikisi de kendiliğinden yeşile dönmeli. Kart yeniden başlamamalı.
25. Cluster sunucusunu var olmayan bir adrese ayarlayın (portaldan). Durum `Hata / bekliyor` olmalı, seri logda deneme aralığı 5 s'den 120 s'ye kadar artmalı, arayüz donmamalı.

**H. Yük, bellek ve uzun süre**
26. Yoğun akış testi: cluster olarak `telnet.reversebeacon.net:7000` girin. Sekme değiştirme ve kaydırma akıcı kalmalı (dokunma tepkisi yarım saniyenin altında). Takılma varsa bkz. test raporundaki "spot tablosu" bulgusu.
27. AYARLAR'daki `Bos RAM` (dahili) ve `PSRAM` değerlerini açılışta, 1 saat ve 24 saat sonra not edin. Dahili RAM sürekli düşüyorsa sızıntı veya parçalanma var. Solar çekimi `HTTP hata -1` vermeye başlarsa TLS için dahili RAM yetmiyor olabilir.
28. 24 saat kesintisiz çalışma: seri logda `Guru Meditation`, `Task watchdog got triggered`, `Brownout detector was triggered` veya beklenmeyen `rst:` satırı olmamalı. Olursa `esp32_exception_decoder` çıktısıyla birlikte kaydedin.
29. RF etkisi: telsiz tam güçte yayındayken (her bant) ekran bozulmamalı, kendiliğinden dokunma olmamalı, kart yeniden başlamamalı.
30. `Yeniden baslat` düğmesi önce onay kutusu açıyor. `Hayir` kutuyu kapatıyor ve hiçbir şey olmuyor; `Evet` kartı yeniden başlatıyor. Ayarlar korunuyor, saat NTP gelmeden de doğru kalıyor.

**I. Bu sürümdeki düzeltmeler ve yeni özellikler**
31. Seri logda `[LVGL] Cizim tamponu 20 satir, 32000 B, dahili RAM` görünüyor. Madde 4'teki kayma testini bu sürümle tekrarlayın (özellikle DX tablosunu kaydırırken).
32. ~~SAAT bant planı şeridi~~ (2026-12-05'te kaldırıldı, yerine hava durumu paneli: bkz. bölüm L).
33. BANT PLANI sekmesi: 13 bant düğmesinin her biri doğru tabloyu açıyor; uzun tablolar (80m, 10m, 2m, 70cm) parmakla kaydırılabiliyor. Birkaç satırı IARU belgeleriyle karşılaştırın (ör. 20m 14.070-14.089 500 Hz, 2m 144.800 APRS).
34. DX CLUSTER: SEG sütunu görünüyor ve sığıyor (ör. 14025 -> CW, 14074 -> DIG, 14200 -> SSB). `4`, `2`, `70cm` filtreleri çalışıyor (2m spotu için cluster'da `sh/dx on 2m` ile kontrol).
35. Yoğun akış (RBN, madde 26) altında tablo saniyede en çok bir kez yenileniyor; dokunma tepkisi önceki sürümden iyi ya da aynı.
36. Cluster girişini bilerek yanlış yapın (portaldan geçersiz bir çağrı, ör. `XX0XX`): başlık 15-20 sn sonra sarı `DXC LOGIN?` göstermeli, yeşile **dönmemeli**. Doğru çağrıyla `Yeniden bağlan`: istem ya da ilk spot gelince yeşil `DXC`, seri logda `[DXC] Oturum dogrulandi`.
37. Wi-Fi'siz açılış: portal 5 dk sonra kapanınca AYARLAR'da `IP: -` görünmeli (eskiden `192.168.4.1` kalıyordu).
38. YAYILIM: hamqsl K veya A için sayı göndermediğinde kutu gri `--` göstermeli (gözlemlemek zor; seri logda XML'i görmek için geçici log eklenebilir). K=0 iken kutu yeşil `0` göstermeli.
39. Telnet: çağrı işaretinizle bir PC telnet istemcisinden aynı cluster'a bağlanıp `sh/dx 50` gibi uzun çıktılı komutlar karşılaştırın; panoda bölünmüş/bozuk spot satırı olmamalı. Seri logda `[DXC] Uzun satir kesildi` nadiren görünebilir, sorun değil.

**J. Arduino-ESP32 3.x + bounce buffer sürümü (2026-12-05)**
40. **Titreme testi:** Seri logda `[LCD] RGB panel: PCLK 16000000 Hz, bounce 8000 px x2 (32000 B dahili), fb 1 x 768000 B PSRAM` görünüyor. DX CLUSTER tablosunu ve BANT PLANI tablosunu parmakla 30 sn boyunca hızlıca aşağı yukarı kaydırın, sekmeler arasında hızlı geçin; bunu Wi-Fi bağlıyken ve DX akışı sürerken yapın. Ekranın **alt kısmında** (ve her yerde) kayma, yatay titreme, kar veya kaydırma sırasında kalıcı yatay çizgi olmamalı; parmağı kaldırınca da düzgün kalmalı. Sonuç kötüyse sırayla: `LCD_FLUSH_WAIT_FRAME 0` (yalnız yırtılma/yavaşlık varsa), `LCD_PCLK_HZ` 14 MHz, 12 MHz. Her denemenin sonucunu yazın.
41. Seri logda `[MEM] Dahili RAM: bos ... B, en buyuk blok ... B, DMA bos ... B` satırını not edin; Wi-Fi bağlandıktan ve ilk `[SOLAR] OK`'tan sonra AYARLAR'daki `Bos RAM` değerini de yazın. Solar çekimi `HTTP hata -1` vermemeli.
42. Portalda ayar kaydederken (NVS yazımı) ekran bir an kayabilir; 1 sn içinde kendiliğinden düzelmeli (bkz. "Bilinen sınırlamalar"). Kalıcı kalırsa not edin.
43. Davranış aynı kaldı mı: tüm sekmeler, bant planı TR sütunu, SAAT şeridi, DX tablosu, Wi-Fi yeniden deneme (kayıtlı ağ varken portala düşmeme), `Yeniden baslat` (önce `WiFi.disconnect(true)`) madde 9-37'deki gibi çalışıyor. Saat rakamları font_tr_48, kesik değil.

**K. Türkçe font, ayarlar, gray line, çoklu Wi-Fi, gezinme, web, açılış bayrağı (2026-12-05)**
44. Açılış: ~2.5 sn Türk bayrağı; ay ve yıldız kenarları pürüzsüz, yıldızın bir ucu sola (aya) bakıyor, renk koyu turuncu değil al. Altında "Telsiz Panosu" ve "TA1KE · KN40GX". Ardından yumuşak geçişle ana ekran. Seri logda `[SPLASH] bayrak 587x400 ... ms` ve `[SPLASH] canvas tamponu serbest`. Geçiş sırasında kayma/titreme yok.
45. Türkçe karakterler: sekme adları, AYARLAR (Çağrı işareti, Lokatör, Bağlı, Boş RAM), YAYILIM (GÜNDÜZ, İyi/Orta/Zayıf), DX mod düğmeleri (HEPSİ, DİJİTAL), BANT PLANI kullanım sütunu ve SAAT hava durumu paneli (ı, İ, ş, ğ, ç, ö, ü) eksiksiz görünüyor; `°` ve `·` doğru. Kesik/boş kutu yok.
46. AYARLAR → İstasyon: lokatöre `KN40G` yazıp Kaydet → kırmızı hata; `KN40GX` → "Kaydedildi", başlık güncellenir. Cluster portunu değiştirince seri logda yeniden bağlanma. Yeniden başlatınca değerler korunuyor.
47. DX: çağrı filtresine `JA` yazın → yalnız JA içeren spotlar; mod `CW` / `FT8` / `DİJİTAL` doğru süzüyor; bant + çağrı + mod birlikte (VE) çalışıyor; `X` düğmesi çağrı filtresini temizliyor.
48. DX tablosu: ÜLKE ve YÖN/MESAFE sütunları dolu; birkaç spotu bir azimut haritası/QRZ ile karşılaştırın (ör. JA ~ 50° 8700km civarı, W1 ~ 310°). Yorumunda lokatör olan spotta (FT8) mesafe o lokatöre göre.
49. SAAT: doğuş/batış saatleri bir güneş tablosuyla (ör. timeanddate, Büyükçekmece/KN40GX) ±2 dk uyumlu; akşamüstü güneş batarken GÜNDÜZ → GRAY LINE → GECE geçişi.
50. Wi-Fi taşıma: bu sürümü ilk yüklemede seri logda eski IDF kaydının listeye taşındığı satırı görün; AYARLAR → Wi-Fi'de `EvAgi_2G` ve RSSI görünüyor. Telefon hotspot'unu ekleyin, modemi kapatın, `Yeniden başlat` → hotspot'a bağlanmalı. Modem açılınca yeniden başlatınca sinyali güçlü olana bağlanmalı. Silme onay kutusu çalışıyor.
51. PMF/yeniden deneme: kayıtlı ağ varken kart yeniden başladığında portala düşmeden 1-2 tur içinde bağlanıyor (eski davranış).
52. Otomatik gezinme: varsayılan kapalı (sekmeler kendiliğinden değişmez). Açıp 10 sn seçin → SAAT, YAYILIM, DX, BANT PLANI dönüyor, AYARLAR'a gitmiyor; AYARLAR açıkken bekliyor; ekrana dokununca 60 sn duruyor. Kapatınca hemen duruyor. Yeniden başlatınca ayar korunuyor.
53. Web: telefondan `http://telsiz-panosu.local/` ve `http://<IP>/` açılıyor; 5 sekme veriyi gösteriyor; DX filtreleri çalışıyor. Ayarlar'da yanlış şifreyle kaydet → hata; `telsiz73` ile kaydet → ekrandaki AYARLAR birkaç saniyede güncelleniyor (ekran donmadan). Web'den Wi-Fi ekle/sil ekrana yansıyor.
54. Web açıkken AYARLAR'dan Kurulum portalı: web durur, portal 192.168.4.1'de açılır; portal kapanınca web yeniden erişilebilir.
55. Bellek: `[MEM] Arayuz sonrasi ...` satırındaki dahili boş RAM ve en büyük blok değerini not edin; web paneli açıkken solar çekimi `HTTP hata -1` vermemeli.

**L. Hava durumu, yeni açılış ekranı, operatör bilgisi (2026-12-05)**
56. Açılış: bayrak solda (sol kenara dayalı, üstte/altta ~80 px boşluk, oran 1:1.5 bozulmamış, ay-yıldız yuvarlak ve pürüzsüz); sağda dikeyde ortalı TA1KE (büyük, mavi), kırmızı çizgi, "AD SOYAD", "kemalkula@gmail.com", altta küçük "KN41GX · Telsiz Panosu". Metin sağ kenardan taşmıyor. ~2.5 sn sonra yumuşak geçiş. Seri logda `[SPLASH] bayrak 470x320, canvas PSRAM 300800 B, cizim ... ms, toplam ... ms` ve geçişten sonra `[SPLASH] canvas tamponu serbest`. Çizim süresini not edin (önceki 587x400 sürümünden kısa olmalı).
57. AYARLAR → İstasyon: Ad Soyad'a ekran klavyesiyle bir ad yazıp Kaydet → yeşil "Kaydedildi"; yeniden başlatınca açılış ekranında yeni ad. E-postaya `abc` yazınca kırmızı hata; boş bırakınca açılışta e-posta satırı yok.
58. Web → Ayarlar: Ad Soyad'a Türkçe harfli bir ad (ör. "Şükrü Öztürk") yazıp kaydet → ekrandaki AYARLAR alanı güncellenir; yeniden başlatınca açılış ekranında Türkçe harfler doğru. 21 Türkçe harf (42 bayt) → hata. Uzun bir e-posta (ör. 50+ karakter) → açılışta küçük fontla ya da `@` önünden iki satır, taşma yok.
59. SAAT: hava durumu paneli saat blokları ve doğuş/batış satırının altında, sekme alt kenarında kesilmiyor; panelde yarım görünen satır yok. Değerleri https://open-meteo.com/ (ya da tarayıcıda `http://<IP>/api/weather`) ile karşılaştırın: sıcaklık, hissedilen, nem, rüzgar yönü (ör. 3° → K), basınç, en düşük/en yüksek, 4 saat sütunu (şimdiki saat + 3/6/9/12).
60. Seri logda açılıştan sonra `[SOLAR] OK` ardından (aynı anda değil) `[WX] OK ...` ve her birinin ardından `[MEM] solar: ...` / `[MEM] hava: ... en dusuk ... B` görünüyor. **En düşük dahili boş değerini raporlayın** (önce ~23 KB). `cekim yigini kalan` 1 KB'ın altındaysa bildirin.
61. HTTPS çekimi sırasında (açılıştan ~10-20 sn sonra ve 15/20 dk'da bir) ekranda titreme/kayma yok. Varsa `TLS_BUFFERS_IN_PSRAM 0` ile karşılaştırın.
62. Hata durumu: modemin internetini kesin (Wi-Fi bağlı kalsın) → 15 dk içinde alt satır kırmızı "Güncellenemedi: Bağlantı hatası (-1) · son veri SS:DD"; internet gelince 2 dk içinde normal satıra döner. Hiç veri yokken açılışta "Hava durumu alınamadı: ...".
63. AYARLAR'da lokatörü değiştirin (ör. KM38) → birkaç saniye içinde hava durumu yeni konum için yenilenir; geri KN40GX yapın.
64. Web → Saat: hava durumu kartı, 4 saat sütunu ve "Kaynak: Open-Meteo.com (CC BY 4.0)" bağlantısı görünüyor.

**M. Kalın çağrı, Türkçe klavye, AYARLAR gruplaması, tek saat, parlaklık (2026-12-05)**
65. Açılış ekranı: çağrı işareti öncekinden belirgin **kalın** (Montserrat Bold), harfler pürüzsüz, kırpılmış/eksik harf yok. Web'den çağrıyı geçici olarak `TA1ABC/P` yapıp yeniden başlatın: daha küçük (28 px) ama yine kalın, sağ kenara taşmıyor. Geri alın.
66. SAAT: iki saatli görünümde rakamlar kalın; blokların içinde ortalı, tarih satırıyla çakışmıyor.
67. SAAT: UTC bloğuna dokunun → üst alanda yalnız UTC, rakamlar ~100 px kalın, yatayda ortalı; üstte küçük "UTC", altta küçük tarih; rakamlar etiketle/tarihle çakışmıyor, alt satırdaki NTP ve doğuş/batış satırı ile hava paneli yerinde. `23:58:58` gibi geniş bir saatte de sağ/sol kenara taşmıyor. Tekrar dokunun → iki saat. Yerel bloğa dokunun → yalnız TA (UTC+3) (beyaz rakam).
68. Tek saat görünümündeyken kartı yeniden başlatın → aynı görünümle açılıyor (NVS). Otomatik gezinme açıkken: saate dokununca gezinme 60 sn duruyor, sonra sekmeler dönüyor; SAAT'e dönüldüğünde seçilen görünüm korunuyor.
69. AYARLAR → İstasyon: üst kartta Çağrı işareti + Lokatör, **hemen altında** Ad Soyad + E-posta; alt kartta cluster sunucusu + port + giriş çağrısı, Yeniden bağlan ve Kaydet. Alanlar/etiketler/düğmeler üst üste binmiyor; durum satırı en uzun hata iletisinde de kartın içinde kalıyor (en çok 2 satır).
70. Ekran klavyesi: Ad Soyad'a dokunun → klavye Türkçe Q (üst satır `q w e r t y u ı o p ğ ü`, orta `a s d f g h j k l ş i`, alt `z x c v b n m ö ç . , @`); tüm harfler ve simgeler (⌫ ↵ ⌨ ← → ✓) düzgün çiziliyor (kutu/boşluk yok). `ABC` → `Q W E R T Y U I O P Ğ Ü` / `A S D F G H J K L Ş İ` / `Z X C V B N M Ö Ç`; `abc` geri döner; `1#` sayı/sembol sayfası (`abc` ile dönüş). "Işık İğdır Çöl Şükrü" yazıp Kaydet → açılış ekranında doğru.
71. Klavye açılınca odaklanan kutu ve başlık etiketi klavyenin üstünde görünüyor (özellikle en alttaki Web şifresi ve Wi-Fi SSID/Şifre kutularında); ✓ ya da ⌨ ile klavye kapanınca sayfa normale dönüyor.
72. Çağrı işareti kutusunda klavye büyük harf açılır; `Ç Ğ İ Ö Ş Ü` tuşlarına basınca kutuya **hiçbir şey yazılmıyor** (lokatör, cluster girişi/sunucusu ve DX çağrı filtresi kutularında da). Web'den çağrıya "TAÇ1" gönderin → 400 "çağrı işareti geçersiz"; web şifresine "şifre1" → 400 "yalnız ASCII".
73. Parlaklık: AYARLAR → Ekran → Ekran parlaklığı kaydırıcısını sola çekin → ekranın tamamı (başlık, sekmeler, açık klavye, ileti kutusu) birlikte kararıyor; %30'da metinler hâlâ okunuyor; karartılmışken düğmelere/sekmelere dokunma normal çalışıyor. %100'de fark yok. Bırakınca kaydedilir: yeniden başlatınca aynı parlaklık (açılış bayrağı da karartılmış görünebilir — beklenen). Web → Ayarlar → Işık değiştirip Kaydet → ekran birkaç saniyede değişir. **Not:** arka ışık kısılmaz; kart akımı (USB ölçerle) %30 ve %100'de aynı olmalı — farklıysa not edin.
74. Karartma açıkken (ör. %50) DX CLUSTER tablosu akarken ve SAAT her saniye güncellenirken ekranda titreme/kayma yok; `[LVGL]`/görüntü takılması yok (örtü her yeniden çizimde harmanlanır, küçük bir CPU yükü).

**N. Üst çubuk, hava ikonları, ekran koruyucu, pil ölçümü (2026-12-06)**
75. Üst çubuk saati: YAYILIM / DX / BANT PLANI / AYARLAR'da `SS:DD UTC`. SAAT sekmesinde iki saatli görünümde üst çubukta saat **yok**. UTC bloğuna dokunun (büyük UTC) → üstte `SS:DD Local` (yerel saat, UTC+3); tekrar dokunup yerel bloğa dokunun (büyük Local) → üstte `SS:DD UTC`. Sekmeyi değiştirince hemen UTC'ye döner, SAAT'e dönünce görünüme göre değişir.
76. Otomatik gezinme açıkken (10 sn) SAAT'e gelindiğinde üst çubuk saati 1 sn beklemeden görünüme göre gizlenir/değişir; diğer sekmeye geçince UTC görünür. NTP yokken `--:-- UTC` / `--:-- Local`.
77. Lokatör: çağrının sağında, belirgin şekilde küçük (~3/4), **harflerin alt çizgisi çağrıyla aynı hizada** (lokatör yukarıda/aşağıda kaymış değil). AYARLAR'dan çağrıyı uzun bir değere (ör. `TA1ABC/P`) ve lokatörü 4 karaktere değiştirince lokatör yine çağrının hemen sağında, saatle çakışmıyor. Geri alın.
78. SAAT hava paneli: şimdiki durum ikonu solda (44 px), sıcaklık sağında; durum metni ve "Hissedilen" satırı ikonla çakışmıyor. Saat sütunlarında renk çubuğu yerine küçük ikon; alt satır (Son güncelleme / Kaynak) ikonlarla çakışmıyor, kesik yok.
79. İkonlar anlamlı: açık havada güneş, gece (gün batımından sonra) ay; bulutlu/kapalı (iki bulut); yağmurda mavi çizgiler; kar/dolu beyaz noktalar; fırtınada sarı şimşek. Gece saat sütunlarında (ör. 21:00) güneş yerine ay. `http://<IP>/api/weather` içindeki `icon` adlarıyla karşılaştırın.
80. Web → Saat: hava kartında büyük emoji + saat sütunlarında küçük emoji; renk çubuğu yok. Telefonda ve PC'de görünüyor.
81. İkonlar çizilirken (yeni hava verisi, 15 dk'da bir) ekranda takılma/titreme yok.
82. Ekran koruyucu varsayılan **kapalı**: AYARLAR → Ekran → Ekran koruyucu "Kapalı", gece anahtarı kapalı; uzun süre dokunmayınca ekran kapanmıyor.
83. Süreyi 1 dk yapın (kaydırıcıyı bırakın), 1 dk dokunmayın → arka ışık **tamamen söner** (ekran siyah, ışık sızması yok). Seri logda `[EKRAN] arka isik KAPATILDI`. USB akım ölçerle kart akımı belirgin düşmeli (değeri not edin; arka ışık ~en büyük tüketici).
84. Ekran kapalıyken bir **düğmenin üstüne** dokunun (ör. AYARLAR → Sistem → Yeniden başlat ya da bir DX bant düğmesi) → ekran açılır, **düğmeye basılmamış** olmalı (ileti kutusu açılmaz, filtre değişmez). Parmağı kaldırıp ikinci dokunuş normal çalışmalı. Kaydırma hareketiyle uyandırmada da sayfa kaymamalı.
85. Ekran kapalıyken DX spotları ve hava/yayılım verisi gelmeye devam ediyor (açınca tablo güncel; seri logda `[DXC]`/`[WX]` satırları sürüyor). Otomatik gezinme açıksa kapalıyken sekme değiştirmiyor; açınca devam ediyor.
86. Web → Ayarlar → "Ekranı şimdi aç" (şifreyle): ekran 1 sn içinde açılıyor, web başlığındaki "Ekran kapalı" yazısı kayboluyor. Yanlış şifre → hata, ekran kapalı kalır.
87. Gece aralığı: anahtarı açın, başlangıcı şimdiki saatten 30 dk öncesine, bitişi 30 dk sonrasına koyun → 1 dk dokunmayınca kapanır; dokununca açılır, 1 dk sonra yine kapanır. Bitiş saatini geçince (ya da bitişi şimdiye çekince) ekran **kendiliğinden açılır**. 23:00-07:00 gibi gece yarısını geçen aralık web'den girilebiliyor; web'den `07:15` gibi 30 dk dışı bir değer girince ekrandaki liste en yakın alt yarım saati gösteriyor, ekrandan diğer uç değiştirilince bu değer bozulmuyor.
88. Ayarlar NVS'te: yeniden başlatınca süre ve gece aralığı korunuyor. Web'den `ntStart=25:00` → 400 hata.
89. Ekran koruyucu açıp kapanırken dokunmatik takılmıyor (I2C çakışması yok): kapalıyken art arda hızlı dokunuşlar, açıkken hızlı kaydırma; seri logda I2C hatası (`i2c`/`Wire` uyarısı) yok, GT911 yanıt vermeye devam ediyor.
90. Pil ölçümü varsayılan **kapalı**: üst çubukta pil simgesi yok, AYARLAR → CAT, pil → Pil ölçümü "Kapalı: IO6 okunmuyor", `/api/state` → `"battery":{"enabled":false}`. (Bölücü takılı değilken bu durumda kalın.)
91. **Bölücü takılmadan** anahtarı açın: üst çubukta gri `--`, AYARLAR'da "Pil bağlı değil" (yüzen giriş birkaç yüz mV okuyabilir); kart yeniden başlamıyor, Wi-Fi/HTTPS etkilenmiyor. Kapatın: simge hemen kayboluyor, seri logda `[BAT] Pil olcumu KAPALI`.
92. Bölücüyü (100k/100k, şemadaki gibi; pil **takılı değilken**) J6 AD-GND'ye bağlayın, pili J5'e kutbunu ölçerek takın. Açın: ~10-20 sn içinde gerilim, multimetreyle ölçülen pil gerilimine ±50 mV yakın olmalı; uzaksa `BAT_DIV_RATIO`'yu oranlayarak düzeltin (yeni = eski × multimetre / ekran).
93. USB'yi çıkarıp pilden çalıştırın: durum "Pilden", yüzde makul (dolu pilde %90+); yüzde saniyede bir oynamıyor (histerezis). Telsiz yayınındaki kısa gerilim düşüşleri yüzdeyi zıplatmıyor.
94. USB'yi takın (pil şarjda): 6 dk içinde üst çubukta şimşek simgesi ve "Şarj oluyor"; kart CHG LED'i yanıyor olmalı. Dolunca (DONE LED) "Dolu / şarjda".
95. Wi-Fi açıkken (HTTPS çekimi sırasında) gerilim okuması bozulmuyor (IO6 = ADC1, Wi-Fi'den etkilenmez); `/api/state` → `battery.mv` ile ekrandaki değer aynı.

**O. Güneş etiketi, bayrak, gray line haritası, uydu geçişleri, APRS-IS, bildirimler (2026-12-06, "Sonraki adımlar" 15-19)**
96. SAAT: doğuş/batış satırının sonu `GECE · Güneş -70°` biçiminde (gündüz `GÜNDÜZ · Güneş +25°` gibi); satır sağdan kesilmiyor.
97. Açılış bayrağı: yıldız ayın açıklığının hemen önünde, ayın iç çemberine yakın (önceki sürümde bayrağın ucuna kaymıştı). Bir telefon ekranındaki resmi bayrakla yan yana fotoğraflayın: yıldızın sol ucu ile ayın iç kenarı arasındaki boşluk küçük; yıldızın bir ucu sola (aya) bakıyor.
98. Sekme çubuğu: `SAAT YAYILIM DX BANT UYDU APRS AYARLAR` yedi sekme tek satıra sığıyor, adlar kesik değil. Otomatik gezinme açıkken SAAT → … → APRS dönüyor, AYARLAR'a geçmiyor.
99. YAYILIM: solda dünya haritası (kıtalar tanınabilir; Türkiye, Karadeniz, Akdeniz yerinde), sağda 5 küçük kutucuk (değerler okunaklı, renkler eski kurala göre), altta bant tablosu (sütunlar 80-40m … 12-10m, satırlar GÜNDÜZ/GECE, renkli) ve bilgi paneli; hiçbir şey sekmenin alt kenarında kesilmiyor.
100. Harita: gündüz tarafı açık, gece tarafı koyu, arada amber gray line bandı; o anki saatte terminatörün yeri https://www.timeanddate.com/worldclock/sunearth.html ile kabaca aynı. Sarı nokta güneşin tepede olduğu yer (Aralık'ta ~23°G enleminde), kırmızı nokta istasyon (Trakya kıyısının hemen açığında, Karadeniz'de görünür — beklenen, bkz. "Gray line haritası").
101. Harita saati: bilgi panelinin altında `Harita SS:DD UTC · her 5 dk`. 5 dk bekleyin → saat ilerliyor. Başka sekmeye geçip 6 dk sonra dönün → hemen yeniden çiziliyor. Ekran koruyucu kapalıyken çizilmiyor (seri logda bir şey yazmaz; açınca YAYILIM'daysa hemen çizer).
102. Harita çizilirken (~2,5 sn) dokunma, kaydırma, saat güncellemesi takılmıyor; ekranda titreme/kayma yok. AYARLAR → Yayılım ve uydu → Gray line haritası kaydırıcısı 1-30 dk, bırakınca kaydedilir; web'den `gmMin=0` ve `31` → 400 hata.
103. **Bellek:** açılıştan 5 dk sonra AYARLAR → Sistem → Durum "Boş RAM" ve web Ayarlar altındaki "Boş dahili RAM ... (en düşük ...)" değerini not edin. **En düşük dahili boş değer ~47 KB'ın altına düşmemeli** (önceki ölçüm). Seri logdaki `[MEM] tle: ...` satırını da not edin.
104. Seri logda açılıştan ~1 dk sonra `[UYDU] TLE: 18/18 tamam` (ya da yörüngede olmayanlar kadar eksik) ve `[UYDU] N gecis hesaplandi (24 sa, en az 20 derece)`. Hata varsa satırı kaydedin.
105. UYDU: geçiş listesi dolu; ISS'in bir sonraki geçişini https://www.heavens-above.com/ (KN40GX konumu) ya da bir uydu uygulamasıyla karşılaştırın: AOS saati ±1 dk, en yüksek açı ±2°, yönler aynı.
106. UYDU sağ panel: Türksat 4A/5B/6A için azimut ~160°, yükseklik ~40° civarı; 4B (50°D) azimutu daha büyük, 5A (31°D) daha küçük. `~` işareti yok (TLE alındı).
107. Bir satıra dokunun → zil simgesi açılıp kapanıyor (yalnız o uydu için); web Uydu sekmesindeki "Hatırlat" kutusu da değişiyor. Yeniden başlatınca korunuyor (NVS).
108. Hatırlatma: AYARLAR → Yayılım ve uydu → Hatırlatma'yı, en yakın geçişin AOS'una kalan dakikadan büyük bir değere getirin (ya da yakında geçişi olan uydunun zilini açın) → şerit `ISS N dk sonra: SS:DD ..'den, tepe ..°` çıkıyor; ekran koruyucu kapalıysa ekran açılıyor. Aynı geçiş için ikinci kez çıkmıyor.
109. AYARLAR → Yayılım ve uydu: grup kutuları (Hava/Amatör/Yerli/Yerli GEO), en düşük tepe açısı ve hatırlatma kaydırıcıları; değişiklikten birkaç sn sonra UYDU listesi yenileniyor (seri logda yeni `gecis hesaplandi` satırı).
110. Web → Uydu: geçiş tablosu ekranla aynı; GEO tablosu; "Uydu seçimi" tablosunda bir uydunun Göster kutusunu kaldırıp "Uydu seçimini kaydet" → ekranda o uydu listeden çıkıyor. `?` işaretli uydular README tablosundakilerle aynı.
111. TLE çekimi sırasında ekran titremiyor, hamqsl/Open-Meteo çekimleri bozulmuyor (`[SOLAR] OK`, `[WX] OK` sürüyor).
112. APRS varsayılan **kapalı**: APRS sekmesinde "APRS-IS kapalı" yazıyor; seri logda `[APRS]` satırı yok.
113. AYARLAR → APRS anahtarını açın → seri logda `[APRS] rotate.aprs2.net:14580 baglaniliyor`, `[APRS] giris: user TA1KE pass -1 vers TelsizPanosu 1.0 filter r/40.98/28.54/50` ve `# logresp TA1KE unverified, server ...`. APRS sekmesinin durum satırında `Çevrimiçi · <sunucu>`.
114. Birkaç dakika içinde (bölgede trafik varsa) liste doluyor; mesafe/yön https://aprs.fi üzerinde aynı istasyonla karşılaştırıldığında ±1 km / ±5° içinde. Mic-E (çoğu araç telsizi) ve sıkıştırılmış konumlu istasyonlar da görünüyor. "Mesafe/Son duyulan" düğmesi sıralamayı değiştiriyor.
115. Yaklaşma alarmı: alarm yarıçapını geçici olarak 50 km yapın → yarıçap içinde hareket eden bir istasyon ilk duyulduğunda şerit `APRS: <çağrı> (<tür>) N km <yön>, N km/s` çıkıyor; çağrı sarı. Aynı istasyon 30 dk içinde tekrar uyarı vermiyor. Ev/röle gibi sabit istasyonlar ilk duyulduğunda uyarı vermiyor. Kendi çağrınızın SSID'li bir istasyonu (ör. TA1KE-9) uyarı vermiyor (anahtar açıkken).
116. Filtre yarıçapını değiştirin → seri logda bağlantı kapanıp yeni `filter r/.../<yeni>` ile yeniden giriş. Lokatörü değiştirince liste temizlenip yeni merkeze göre doluyor. Anahtarı kapatınca bağlantı kapanıyor, liste boşalıyor.
117. Wi-Fi'yi kesip geri getirin (modemi kapatıp açın) → APRS kendiliğinden yeniden bağlanıyor; DX cluster ve çekimler etkilenmiyor.
118. Bildirim şeridi: AYARLAR → Bildirim, takvim → "Deneme bildirimi" → üstte mavi şerit, çerçeve 10 sn yanıp sönüyor, 30 sn sonra kayboluyor; dokununca hemen kapanıyor. "Şerit yanıp sönsün" kapalıyken çerçeve sabit.
119. Gece sessiz: sessiz aralığı şimdiki saati kapsayacak şekilde ayarlayın → "Deneme bildirimi" şerit çıkarmıyor, ekranı uyandırmıyor; web → Saat → "Son bildirimler"de `(sessiz)` etiketiyle görünüyor.
120. Ekran koruyucu 1 dk, ekran kapalıyken (sessiz aralık dışında) bir bildirim gelince ekran açılıyor ve şerit görünüyor.
121. Web → Ayarlar: yeni alanlar (harita, uydu grupları/eşik/hatırlatma, APRS, bildirimler) yükleniyor ve kaydediliyor; geçersiz değerler 400 ile reddediliyor (ör. `aprsRad=1`, `aprsWl=TA1KE;rm`, `nfQS=25:00`, `satEl=61`). Yeniden başlatınca hepsi korunuyor.

**P. APRS haritası (2026-12-06, "Sonraki adımlar" 20)**
122. APRS sekmesi: üstte durum satırı, sağda **Harita** ve **Mesafe** düğmeleri; durum satırı düğmelere taşmıyor. **Harita**'ya dokunun → düğme "Liste" olur, liste/başlıklar/sıralama düğmesi gizlenir, solda dairesel harita, sağda açıklama paneli. Seri logda bir kez `[UI] APRS haritasi: tuval 440x316, ... B PSRAM`. **Liste** → eski görünüm aynen döner.
123. Harita ~1-1,5 sn içinde çizilir: koyu lacivert daire, yeşil kıyı çizgisi (KN40GX, 50 km: Marmara'nın kuzey kıyısı Silivri-Büyükçekmece-Küçükçekmece hemen artının kuzeyinden geçer, Büyükçekmece Gölü ve İstanbul'un Avrupa yakası kıyısı halkanın içinde), ortada kırmızı artı, üstte "K", halkalar `10 km`, `25 km`, `50 km` etiketli. Kıyıyı bir haritayla karşılaştırın: kara kuzeyde, Marmara güneyde olmalı (ayna görüntüsü ya da dönük değil).
124. Çizim sırasında dokunma, kaydırma, saat güncellemesi takılmıyor; ekranda titreme/kayma yok.
125. AYARLAR → APRS filtre yarıçapını 100, sonra 500 km yapın → APRS haritasına dönünce (2 sn içinde) halkalar `25/50/100`, sonra `100/250/500`; kıyı Marmara, Ege kuzeyi, Karadeniz'in tamamına yakını görünür, harita ölçeği değişir. 5 km'de halkalar `1/2.5/5` ve kıyı ayrıntılı ama kırık/zikzak değil.
126. Alarm yarıçapı 10 km iken sarı halka 50 km'lik haritada iç halkanın (10 km) üstünde; alarmı 0 yapınca sarı halka yok, panelde "alarm kapalı"; alarm > filtre yarıçapı ise panelde "(harita dışı)".
127. APRS açık, bölgede trafik varken: istasyon noktaları ve çağrı etiketleri görünüyor; etiketler birbirinin üstüne binmiyor (kalabalıkta bazı noktalar etiketsiz kalabilir). Bir istasyonun konumunu https://aprs.fi ile karşılaştırın: yön ve mesafe listedekiyle aynı. Hareketli bir araçta (rota bilgisi varsa) mavi nokta + yön oku, ok aprs.fi'deki gidiş yönünü gösteriyor. Alarm yarıçapı içindeki istasyon sarı ve çevresinde halka.
128. Eskiyen paketler: `aprsAge` 10 dk yapın; ~3 dk'dan eski istasyonlar dakikalar içinde soluklaşıyor, 10 dk'yı geçince listeden ve haritadan düşüyor. Veri gelmese de harita dakikada bir yeniden çiziliyor (panelde "Çizim SS:DD:SS UTC" ilerliyor); yeni paketler varken en çok 15 sn'de bir.
129. Bölge dışı: AYARLAR'da lokatörü geçici olarak `JO31` yapın → APRS haritasında kıyı yok, panelin altında sarı **"Bu bölge için kıyı verisi yok"**; çökme/yeniden başlama yok. `KM39` (İzmir-Balıkesir) → kıyı çizilir; 500 km'de "Kıyı verisi kısmi". Lokatörü geri KN40GX yapın.
130. Web → APRS: listenin üstünde aynı harita (halkalar, kıyı, artı, istasyonlar, alt satırda açıklama); `JO31` denemesinde kırmızı "Bu bölge için kıyı verisi yok". Tarayıcı geliştirici araçlarında `/api/coast` bir kez indiriliyor (~13 KB, önbellekten geliyor).
131. **Bellek:** harita görünümünü açıp 5 dk çalıştırdıktan sonra seri logdaki `[MEM] ... en dusuk` ve web Ayarlar'daki "Boş dahili RAM (en düşük ...)" değerini not edin. Bu işten önce ~121 KB'tı; harita tamponu PSRAM'de olduğu için **en çok 1-2 KB** düşmesi beklenir, 90 KB'ın altına inmemeli.

**Q. CAT kontrolü, Kenwood TS-480 (2026-12-06, "Sonraki adımlar" 1)**
Önce telsizsiz (132-135), sonra U7 sökülmüş kart + MAX3232 + TS-480 ile (136-145). Telsizi denemelerde **sahte yüke** bağlayın ya da gücü en aza alın; firmware yayına geçirmez ama elle PTT'ye basılırsa telsiz yayın yapar.
132. İlk açılış: AYARLAR → CAT, pil anahtarı **kapalı**, "Bant dışı QSY uyarısı" **açık**, hız 9600. Seri logda `[CAT]` satırı yok (UART açılmadı). DX sekmesi eskisi gibi (CAT satırı yok); spota dokununca hiçbir şey olmuyor. Başlıkta CAT yazısı yok.
133. Telsiz bağlı değilken CAT'i açın → seri logda `[CAT] UART1 acik: 9600 baud 8N1, RX 15 TX 16`; başlıkta sarı `CAT`, ~3-4 sn sonra kırmızı `CAT`; DX satırı "TS-480: Telsiz yanıt vermiyor (9600 baud) · yeniden deneniyor"; seri logda bir kez `[CAT] Telsiz yanit vermiyor`. Bu sırada dokunma, sekme geçişi, saat ve DX tablosu takılmıyor.
134. Hızı 19200 yapın → seri logda UART yeniden açılıyor (`19200 baud`). CAT'i kapatın → `[CAT] Kapatildi (UART kapali)`, DX satırı ve başlıktaki CAT kayboluyor. Web Ayarlar'da aynı alanlar ve durum satırı görünüyor; web'den açıp kapatmak ekrana 1-2 sn içinde yansıyor.
135. "Bant dışı QSY uyarısı"nı kapatın → Evet/Hayır penceresi ve tam metin "Uyarılar kapatılacak. Telsizin hangi frekansta yayın yaptığından siz sorumlusunuz."; **Hayır** → anahtar açık kalır; **Evet** → kapanır, yeniden başlatınca da kapalı (NVS). Web'de kutuyu kaldırınca aynı soru `confirm()` ile; İptal → kutu işaretli kalır. Sonra anahtarı yeniden açın (sorusuz açılır).
136. Bağlantı: U7 sökülmüş, MAX3232 3,3 V ile beslenmiş, TS-480 menüsünde PC hızı firmware ile aynı. CAT açınca başlıkta mavi `14.074 USB` gibi telsizin frekansı/modu; DX satırında `TS-480: <frekans> MHz <mod> · <bant> <segment>: <kullanım> · TR: ...`. AYARLAR durum satırında `ID 020`, sorgu ve yanıt sayıları artıyor. ID 020 değilse "(TS-480 değil?)" yazdığını not edin.
137. Telsizin düğmesiyle frekansı ve modu değiştirin → en çok ~1 sn içinde başlık ve DX satırı güncelleniyor; mod adları LSB/USB/CW/FM/AM/FSK/CW-R/FSK-R telsizdekiyle aynı. Segment ve TR durumu BANT sekmesindekiyle uyumlu.
138. DX'te 20 m bir CW spotuna dokunun → pencere: DX, frekans (ör. `14.025.000 MHz`), Mod: CW, "Telsiz bu frekansa ayarlansın mı?", uyarı satırı **yok**. **Hayır** → telsiz değişmiyor. **Evet** → telsiz o frekansa ve CW'ye geçiyor; AYARLAR durumunda "QSY tamam: 14.025.000 CW".
139. FT8 spotu (ör. 7.074) → Mod: USB; 40 m SSB spotu → LSB; 20 m SSB → USB; 60 m → USB. Evet sonrası telsizde aynı mod.
140. 160 m'de 1,900 MHz ya da 6 m'de 52,5 MHz bir spot (cluster'da böyle bir spot görülene kadar bekleyin; bant filtresi yardımcı olur) → pencerede sarı "Türkiye tahsisi dışında. Bulunduğunuz ülkenin kurallarını kontrol edin."; **Evet** ile QSY yine yapılıyor (engel yok).
141. Amatör bant dışı bir spot (ör. 7,2 MHz üstü R2 SSB, yayın bandı) → sarı "Amatör bant dışı. Yayın yapmadan önce yasal durumu kontrol edin."; Evet ile QSY yapılıyor. Uyarı anahtarı kapalıyken aynı spotta uyarı satırı **yok**, pencere yine geliyor.
142. 2 m / 70 cm spotu → "TS-480 bu frekansı ayarlayamaz" bilgi penceresi, tek "Tamam"; telsiz değişmiyor, seri logda QSY satırı yok.
143. **Yayına geçirme yok:** CAT açık, 10 dk boyunca (QSY'ler dahil) telsiz bir kez bile yayına geçmiyor, güç/anten/menü ayarı değişmiyor. Mümkünse bir seri dinleyiciyle (USB-RS232 + terminal, yalnız RX bağlı) giden baytları izleyin: yalnız `ID;`, `IF;`, `FA...;`, `MD...;` görünmeli.
144. Telsizi kapatın (ya da kabloyu çekin) → ~3-4 sn'de "Telsiz yanıt vermiyor", arayüz akıcı; telsizi açınca 3 sn içinde yeniden "Bağlı" ve frekans görünüyor. Yanıt yokken QSY denemesi: pencerede gri "Not: telsiz şu an yanıt vermiyor."; Evet → durum "QSY gönderildi (...), telsiz yanıt vermedi".
145. **Bellek:** CAT açık 10 dk çalıştıktan sonra `[MEM] ... en dusuk` değerini not edin; CAT görevi yığını ve tamponları PSRAM'de, UART sürücüsü ~1 KB dahili RAM kullanır: önceki değerden **en çok 2-3 KB** düşmesi beklenir, 90 KB'ın altına inmemeli.
146. Telsizde PTT basılıyken bir DX spotuna dokunup Evet deyin: frekans değişmemeli, "QSY yapılmadı: telsiz yayında" görünmeli, seri logda `[CAT] QSY reddedildi: telsiz yayinda`. **Denemeyi sahte yükle ve en düşük güçle yapın.**

**R. Lokatör KN40GX ve web paneli (2026-12-07, "Sonraki adımlar" 21-26)**
Web denemelerini bilgisayarda ve telefonda yapın; tarayıcı geliştirici araçlarının Ağ sekmesi açık olsun.
147. AYARLAR → İstasyon'da lokatörü `KN40GX` yapın (NVS; depodaki varsayılan yalnız ilk kurulumda geçerli). Başlıkta `KN40GX`; SAAT'teki doğuş/batış Büyükçekmece için bir tabloyla (timeanddate) ±2 dk uyumlu.
148. APRS haritası (ekran ve web): artı Büyükçekmece koyunun ağzında, kıyı hemen kuzeyinde; 50 km'de Marmara'nın kuzey kıyısı ve İstanbul Avrupa yakası görünür, panelde "Kıyı verisi kısmi" **yok**; 500 km'de de kısmi yazmaz. APRS-IS açıksa seri logda `filter r/40.98/28.54/<yarıçap>`.
149. UYDU → GEO tablosu: Türksat 4A (42°D) azimut ~160°, yükseklik ~40,6°. YAYILIM gray line haritasında kırmızı nokta Marmara kıyısında (Trakya'da).
150. Web: AYARLAR sekmesinde eski "Ayar şifresi" ve "Yeni ayar şifresi" alanları yok. Yeni bir tarayıcı sekmesinde UYDU → bir kutuyu değiştirip "Uydu seçimini kaydet" → aynı yerde şifre penceresi açılır (AYARLAR'a gitmeden). Yanlış şifre → pencerede "Şifre yanlış, yeniden deneyin"; İptal → "İptal edildi", hiçbir şey kaydedilmez; doğru şifre → "Uydu seçimi kaydedildi", ekranda uydu listesi değişir.
151. Aynı sekmede başka bir yetkili işlem (AYARLAR Kaydet, Wi-Fi ekle/sil, Cluster yeniden bağlan, Ekranı şimdi aç) şifre sormadan çalışır. Sekmeyi kapatıp yeni sekme açınca ilk yetkili işlemde yeniden sorar. "Bu sekmedeki şifreyi unut" → sonraki işlemde yeniden sorar. Geliştirici araçları → Application → Local Storage'da şifre **yok**.
152. AYARLAR → Şifre: iki yeni şifre farklı → "Yeni şifreler aynı değil" (istek gitmez); 3 karakter ya da Türkçe harf → uyarı; mevcut şifre yanlış → "Mevcut şifre yanlış"; doğru → "Şifre güncellendi", sonraki işlemler yeni şifreyle sorusuz yürür. Yeniden başlatınca yeni şifre geçerli (NVS). Denemeden sonra şifreyi isterseniz eski hâline döndürün.
153. Başka bir sekmede (ya da cihazdan sonra) şifre değiştiyse, eski şifreyi saklayan sekmede ilk yetkili işlem 401 alır ve pencere yeniden açılır; doğru şifreyle işlem tamamlanır.
154. Web SAAT: UTC kutusuna tıklayın (2026-12-07 sonrası şifre sorulmaz, bkz. 160) → web'de yalnız UTC büyük, üst çubukta Local saati; **cihaz ekranında da** SAAT yalnız UTC büyük görünür. Büyük saate tıklayınca iki saate dönülür, üst çubuktaki saat gizlenir (cihazdaki gibi). Cihazda saate dokunun → en geç 10 sn içinde web aynı görünüme geçer.
155. Web APRS: +/− ve fare tekerleği ölçeği ×1-×16 arasında değiştirir (etiket `×2.3` gibi), tekerlekte imlecin altındaki nokta yerinde kalır; ×1'deyken tekerlek sayfayı kaydırır. Yakınken sürükleyince harita kayar, filtre dairesinin dışına kaçmaz; Sıfırla → ×1 ve merkez. Telefonda iki parmakla yakınlaşır; ×1'de tek parmakla sayfa aşağı kayar. 10 sn'lik yenilemede yakınlık korunur.
156. Web AYARLAR → Kayıtlı Wi-Fi ağları → "Ağları tara": Wi-Fi bağlıyken 2-5 sn içinde liste (SSID, dBm ve çubuk, Açık/Şifreli, kayıtlı olanlarda "(kayıtlı)"), en güçlü önce, aynı SSID bir kez; seri logda `[WiFi] Ag taramasi: N kayit, M ag`. Tarama sırasında panel bağlantısı kopmaz, ekran takılmaz, DX cluster sürer. "Seç" → SSID kutuya dolar, imleç şifrede; açık ağda şifre kutusunda "açık ağ: boş bırakın".
157. Seçilen ağı şifresiyle ekleyin → kayıtlı listede görünür; tarama sonrası kayıtlı ağların "Son RSSI" sütunu da tazelenir. Taramayı arka arkaya iki kez başlatın → ikinci istek yeni tarama açmaz, ilkinin sonucunu bekler.
158. **Titreme (web sekmesi açıkken):** önce eski yazılımla, sonra bununla: web panelini SAAT sekmesinde açık bırakıp ekranı 2 dk izleyin. Titreme 10 sn'lik aralıklarla mı geliyordu, not edin. Yeni yazılımda: (a) normal açıkken titreme ya yok ya da belirgin azalmış; (b) tarayıcı sekmesini arka plana alınca (başka sekmeye geçin) Ağ sekmesinde hiç istek yok; (c) sayfayı yenileyince `/` ve (APRS'te) `/api/coast` 304 döner. Hâlâ titriyorsa hangi web sekmesinde (Saat/DX/APRS…) ve sayfa ilk yüklenirken mi, sürekli mi olduğunu not edin.
159. **Bellek:** web paneli açıkken 5 dk sonra web Ayarlar'daki "Boş dahili RAM (en düşük ...)" değerini not edin; tarama tamponları PSRAM'de, bu işten önceki değerden en çok 1-2 KB düşmesi beklenir.
160. **Saat görünümü şifresiz (web):** yeni bir tarayıcı sekmesinde (şifre girilmemiş) SAAT'te UTC kutusuna tıklayın → şifre penceresi **çıkmaz**, web ve cihaz ekranı yalnız UTC büyük gösterir. Büyük saate tıklayın → iki saat. Art arda hızlıca 10 kez tıklayın → ekran her tıklamayı izler; NVS'e en çok bir yazım, son tıklamadan ~3 sn sonra. Son tıklamadan 3 sn sonra kartı yeniden başlatın → son görünüm korunmuş. AYARLAR'da Kaydet ve Wi-Fi ekle hâlâ şifre ister. `curl -X POST -d clockView=7 http://<IP>/api/clockview` → 400.
161. **"Local" etiketi:** cihazda SAAT iki saatli görünümde sağ blok başlığı `Local (UTC+3)`; yerel bloğa dokununca büyük saat üstünde `Local (UTC+3)`, üst çubukta `SS:DD UTC`; UTC'ye dokununca üst çubukta `SS:DD Local` — çağrı işareti/lokatör ve pil/Wi-Fi simgeleriyle çakışmıyor. SAAT alt satırı `Local: Doğuş SS:DD (SS:DDZ) · Batış ...` tek satıra sığıyor. UYDU sütun başlığı `AOS Local`, AYARLAR'da "Gece kapat (Local)". Web'de aynı etiketler (SAAT kutusu, üst çubuk, DX/bildirim saat sonekleri, uydu listesi). Hiçbir yerde "TA" kalmamış.
162. **APRS görünümü hatırlanır (web):** APRS'te ×4'e yakınlaşıp biraz kaydırın, sayfayı yenileyin (F5) → aynı ölçek ve konum. Tarayıcıyı kapatıp açın → yine aynı. AYARLAR'da APRS filtre yarıçapını değiştirip kaydedin → APRS haritası ×1 ve merkezde, yeniledikten sonra da öyle. Tarayıcı geliştirici araçlarında `localStorage`'da yalnız `amView` var, şifre yok.
163. **Wi-Fi 10 ağ ve NVS geçişi:** bu yazılımı **eski 5'lik listesi dolu** kartta ilk açtığınızda seri logda `[WiFi] Eski 5'lik ag listesi yeni bicime tasindi (N ag)` ve `[WiFi] Kayitli ag: N` (eski sayı) görülür; AYARLAR'da aynı ağlar aynı sırada, Wi-Fi aynı ağa bağlanır. İkinci açılışta taşıma satırı **çıkmaz**. 10 ağa kadar ekleyin → hiçbiri silinmez; AYARLAR listesi 5 satır gösterir, parmakla kaydırınca 10'u da görünür, her satırın Sil düğmesi çalışır. 11. ağ eklenince en eski çıkar. Web'de liste 10 satır, üstte `kayıtlı 10/10`.
164. **En güçlü sinyal (10 ağ) ve bellek:** listede 6'dan fazla ağ varken kartı yeniden başlatın → seri logda `Tur 1: taramada .. ag, .. aday` ve ilk denenen ağ, taramada RSSI'si en yüksek kayıtlı ağ. Web Ayarlar'daki "Boş dahili RAM" değeri bu sürümden önceki değere göre en çok ~1,5 KB düşük. Eski yazılıma dönülürse o da kendi 5'lik listesini (taşıma anındaki hâli) bulur.
165. **Ayarlar düzeni (madde 31):** cihazda AYARLAR → İstasyon: cluster alanlarının altında solda "Yeniden bağlan", sağda yeşil "Kaydet" (iki kartı birlikte kaydeder). Web Ayarlar kartında "Cluster yeniden bağlan" cluster alanlarının altında, Kaydet en altta. "Yeniden bağlan" → seri logda yeniden bağlanma, DXC durumu birkaç saniyede "Çevrimiçi".
166. **Hatalı alan (madde 31):** cihazda lokatöre `KN4` yazıp Kaydet → "Lokatör geçersiz: ..." iletisi, lokatör kutusu kırmızı çerçeveli ve görünür; düzeltip Kaydet → çerçeve kalkar, "Kaydedildi". Web'de İzlenen çağrılar'a `TA1ABC;` yazıp Kaydet → "İzlenen çağrılar: ..." iletisi, sayfa o kutuya kayar, kutu kırmızı çerçeveli ve imleç içinde; hiçbir ayar değişmez (ör. parlaklığı da değiştirdiyseniz o da kaydedilmez). Web'de port alanına 70000 yazıp Kaydet → sunucudan "Cluster portu: 1-65535 olmalı", port kutusu işaretli.
167. **Saat görünümü yarışı (madde 33):** web'de UTC saatine tıklayın ve 3 sn dolmadan cihazda AYARLAR'da parlaklığı değiştirin (ya da APRS anahtarını açın). 5 sn bekleyip kartı yeniden başlatın → hem saat görünümü hem parlaklık/APRS değişikliği korunmuş.
168. **Açılış nedeni (madde 37):** kartı USB'den çekip takın → AYARLAR → Sistem → Durum "Son açılış: Güç verildi", web Ayarlar altında "Son açılış: Güç verildi", `/api/state` → `"resetReason":"Güç verildi"`. AYARLAR'dan "Yeniden başlat" → "Yazılımla yeniden başlatma"; RST düğmesi → "Reset düğmesi / dış reset". Seri logda açılışta `[RST] Acilis nedeni: N (...)`.
169. **Son açılışlar listesi (madde 37):** web Ayarlar → "Son açılışlar": en çok 5 satır, en yeni kalın ve "(bu açılış)"; güç verilerek açılanlarda zaman "saat yok", yazılımla yeniden başlatmada genellikle saat görünür. 6. açılışta en eski satır düşer. Çökme/bekçi/güç düşmesi kırmızı yazılır.
170. **Şifreyi kaldırma (madde 42, web):** Ayarlar → Şifre: mevcut şifreyi girin, yeni şifre ve tekrarını boş bırakıp Güncelle → onay sorusu "Şifre kaldırılacak; aynı ağdaki herkes ayarları değiştirebilir...". İptal → değişmez. Tamam → "Şifre kaldırıldı"; bölümde "Şifre YOK" yazısı, "Mevcut şifre" kutusu pasif. Yeni bir tarayıcı sekmesinde Kaydet, Wi-Fi ekle, Ekranı şimdi aç, Uydu seçimini kaydet → hiçbirinde şifre penceresi **açılmaz**. Cihazda Web paneli satırında "(şifresiz: herkes değiştirebilir)". Kartı yeniden başlatın → yine şifresiz (NVS'te boş kayıt; `config.h` varsayılanına dönmez).
171. **Şifreyi yeniden tanımlama (madde 42):** şifresizken Ayarlar → Şifre'de yeni şifre (4-32) iki kez → "Şifre güncellendi"; yeni bir sekmede ilk yetkili işlemde pencere açılır. Cihazda: AYARLAR → Sistem, Web paneli kutusu boşken "Değiştir" → onay penceresi; Hayır → değişmez; Evet → "Web şifresi kaldırıldı". 1-3 karakterlik şifre her iki yerde reddedilir.
172. **Yedek indir (madde 39):** Ayarlar → Ayar yedeği → "Yedek indir" → `telsiz-panosu-yedek-YYYYMMDD-SSDD.json` iner. Dosyayı açın: `app`, `ver`, çağrı, lokatör, cluster ve diğer ayarlar var; web şifresi, Wi-Fi ağ adı/şifresi, passcode **yok** ("pass", "ssid" geçmiyor). Şifre tanımlıyken yeni sekmede indirme şifre sorar; şifresizken sormaz.
173. **Yedekten yükle (madde 39):** lokatörü ve parlaklığı değiştirip kaydedin, sonra az önceki dosyayı seçip "Yedekten yükle" → onay → "Yüklendi: N alan"; lokatör ve parlaklık eski hâline döner, cihaz ekranı da güncellenir, Wi-Fi ağları ve şifre değişmez. Dosyada lokatörü `XX` yapıp yükleyin → "Lokatör: geçersiz ..." ve hiçbir alan değişmez. `ver` değerini 2 yapın → sayfa "Yedek sürümü desteklenmiyor" der (istek gitmez). Dosyaya `"bilinmeyen":1` ekleyin → sorunsuz yüklenir.
174. **Şifresizken yükleme kapalı (madde 39 + 42):** şifreyi kaldırın → "Yedekten yükle" düğmesi pasif, "Önce bir web şifresi tanımlayın". `curl -X POST -H "Content-Type: application/json" --data @yedek.json http://<IP>/api/restore` → **403** ve aynı Türkçe ileti. Yedek indirme şifresizken de çalışır.
175. **Bellek:** bu sürümle açılıştan 5 dk sonra web Ayarlar'daki "Boş dahili RAM (en düşük ...)" değerini önceki sürümle karşılaştırın; en çok ~1 KB düşmesi beklenir (yedek/geri yükleme tamponları geçici, JSON tamponu PSRAM'de).
176. **APRS mesajı, passcode yok (madde 32):** passcode'u silin, APRS-IS açık. Başka bir istasyondan (ör. aprs.fi mesaj ya da bir arkadaşın telsizi) `TA1KE-5`'e numaralı mesaj gönderin → bildirim şeridi "APRS mesajı ... > TA1KE-5: ...", APRS → Mesajlar'da satır (kimden, TA1KE-5, yerel saat, "ack gönderilmedi"), başlıkta "Yalnız dinleme (passcode yok)". Seri logda `[APRS] giris: ... passcode yok` ve sunucuya hiçbir satır gitmez (gönderen tarafta ack gelmez, tekrar dener).
177. **Tekrar eleme (madde 32):** gönderen aynı mesajı tekrar yolladığında listeye ikinci satır eklenmez, şerit ikinci kez çıkmaz.
178. **Yanlış alıcı (madde 32):** `TA1KEA` ya da `TA1KE1`'e mesaj gönderilirse (varsa böyle bir çağrı yoksa test için kendi `TA1KE-xx`'inizden başka bir adı deneyin) listede görünmez.
179. **Passcode kaydı (madde 32):** cihazda AYARLAR → APRS kutusuna kendi passcode'unuzu girip Kaydet → "Passcode kaydedildi", birkaç sn içinde "Passcode doğrulandı: mesajlara ack gönderilir"; seri logda `# logresp TA1KE verified`. Yanlış bir sayı girin → "Passcode doğrulanmadı: yalnız dinleme, ack yok" ve ack gönderilmez. `40000` ya da harf → "0-32767 arası sayı olmalı".
180. **Ack (madde 32):** doğrulanmışken `TA1KE-5`'e numaralı mesaj gönderin → seri logda `[APRS] ack gonderildi: TA1KE-5>APZTPN,TCPIP*::<GÖNDEREN>:ackNN`, gönderen tarafta "acked", listede "ack gönderildi". aprs.fi'de `TA1KE-5`'in ham paketlerinde yalnız bu ack satırı görünür (konum yok).
181. **Ack hız sınırı (madde 32):** gönderen aynı numaralı mesajı 30 sn içinde birkaç kez yollarsa seri logda 30 sn'de en çok bir ack görünür.
182. **Passcode gizliliği (madde 32):** web Ayarlar'da passcode kutusu her zaman boş, yanında "kayıtlı (değeri gösterilmez)"; `/api/settings` yanıtında yalnız `aprsPassSet`, indirilen yedek dosyasında passcode yok; seri logda passcode yazmıyor. Web'de passcode girip Kaydet → aynı davranış; "Passcode'u sil" + Kaydet → silinir.
183. **Mesajlar web'de (madde 32):** web şifresi doluyken yeni sekmede APRS → Mesajlar "Mesajlar web şifresi ister" + "Şifre gir"; şifreyle liste görünür. Şifre boşken doğrudan görünür. Türkçe harfli mesaj doğru, emoji `?` görünür.
184. **Harita zoom düğmeleri (madde 34):** APRS → Harita → `+` iki kez → "x2.3", harita merkezden büyür; `−` ile geri, en çok x16 / en az x1; `x1` sıfırlar. Panelde "Yakınlık x..." satırı.
185. **Sürükleme (madde 34):** x2'den büyükken haritayı parmakla sürükleyin → tuval parmakla kayar, bırakınca yeniden çizilir; dış halkanın çok dışına çıkılamaz. x1'de sürükleme bir şey yapmaz; sürükleme sekme değiştirmez.
186. **Görünüm kaydı (madde 34):** x4'e yakınlaşıp kaydırın, 10 sn bekleyin → seri logda bir kez `APRS harita gorunumu kaydedildi`; ardışık sürüklemelerde 60 sn'de birden sık yazmaz. Kartı yeniden başlatın → harita aynı ölçek/konumla açılır. AYARLAR'da APRS filtre yarıçapını değiştirin → harita x1'e döner.
187. **Bellek (madde 34):** harita görünümünde sık zoom/sürükleme sonrası AYARLAR → Sistem → Durum boş dahili RAM önceki sürümle aynı düzeyde (fark < 1 KB) ve ekran akıcı.
188. **OTA şifresiz kapalı (madde 38):** web şifresi boşken Ayarlar → "Yazılımı yükle" → "Önce bir web şifresi tanımlayın"; `curl -F fw=@firmware.bin http://<IP>/api/ota` → 403.
189. **OTA yanlış dosya (madde 38):** şifre tanımlıyken `firmware.elf` ya da bir `.json` seçin → sayfa reddeder; sayfayı atlayıp `curl -u admin:<şifre> -F fw=@firmware.elf http://<IP>/api/ota` → 400 "Uygulama dosyası değil (ilk bayt 0xE9 ...)", ekranda kırmızı hata 8 sn, kart eski sürümle çalışmaya devam eder.
190. **OTA başarılı (madde 38):** yeni `firmware.bin`'i yükleyin → cihazda "Yazılım güncelleniyor" penceresi ve ilerleme çubuğu; bitince "Tamamlandı ve doğrulandı", kart yeniden başlar. Web Ayarlar'da "Çalışan bölüm" `app0` ↔ `app1` değişmiş olmalı, durum kısa süre "Doğrulama bekliyor", Wi-Fi bağlanınca "Sağlam (doğrulandı)"; seri logda `[OTA] Yeni surum (app1) saglam isaretlendi: tamam`.
191. **OTA ekran (madde 38):** yükleme sırasında ekran titremesi/kayması olursa not edin (flash yazımı PSRAM'deki çerçeve tamponuyla aynı veri yolunu kullanır); yükleme bitip kart yeniden başladıktan sonra görüntü düzgün olmalı.
192. **Rollback (madde 38):** OTA bitip kart yeniden başlarken, Wi-Fi bağlanmadan (ör. modemi kapatıp) kartın gücünü kesip verin → kart önceki sürümle açılmalı (seri logda önyükleyici geri dönüşü, web'de eski bölüm). Modem açıkken normal açılışta geri dönüş olmamalı.
193. **USB yükleme ve portal (madde 38):** OTA'dan sonra `pio run -t upload` ile USB yüklemesi çalışmalı (bkz. "Bölümlendirme" notu). Kurulum portalı açıkken web paneli (ve OTA) erişilemez.
194. **Takvim ilk açılış (madde 44):** Wi-Fi bağlandıktan sonra TAKVİM sekmesinde "Takvim indiriliyor..." → liste. Seri logda `[TAKVIM] OK ... yarisma` ve `[TAKVIM] Onbellek yazimi: tamam`; "en uzun adim" değerini not edin.
195. **Sekme çubuğu (madde 44):** 8 sekme adı 16 px ile okunuyor ve dokunması rahat mı; AYARLAR yazısı kesilmiyor.
196. **Kaydırma (madde 44):** 3 ay seçiliyken ajandada hızlı kaydırma akıcı mı, en alta ve en üste ulaşılıyor mu; savrulurken dokunmak yalnız durduruyor, pencere açmıyor.
197. **Titreme (madde 44):** önbellek yazılırken (ilk indirmeden hemen sonra birkaç saniye) ekranda kayma/titreme var mı.
198. **Süzgeçler (madde 44):** CW / SSB / DİJİTAL, Bant (hepsi, 160 ... 2 m), Büyükler, Local/UTC. Bant seçiliyken alt satırda "n yarışmanın bandı bilinmiyor".
199. **Birkaç yarışmayı karşılaştırın (madde 44):** ad, başlangıç, bitiş (Local = UTC+3) ve bant, kaynak sitedekiyle aynı.
200. **Ayrıntı ve yıldız (madde 44):** karta dokununca pencere; "Yıldızla ve hatırlat" → yıldız görünür, kart yeniden başlayınca kalır; "Yıldızı kaldır" çalışır.
201. **Hatırlatma (madde 44):** hatırlatma "1 gün önce" iken 24 saat içinde başlayacak bir yarışmayı yıldızlayın → birkaç saniyede bildirim şeridi, yalnız bir kez; kartı yeniden başlatınca tekrarlanmaz.
202. **Çevrimdışı (madde 44):** modem kapalıyken kartı yeniden başlatın → son takvim görünür, sarı "Son güncelleme ... saat ayarlı değil" satırı var, kalan süre yazmaz. Açılış logunda `[TAKVIM] Onbellek: ... (n ms)` değerini not edin.
203. **Ayarlar (madde 44):** süre, açılış görünümü, hatırlatma cihazdan ve webden değişiyor, iki tarafta aynı; yedek dosyasında `ctDays`, `ctView`, `ctRem` var ve geri yükleniyor. Süreyi 1 aydan 3 aya alınca bir ek indirme yapılır, geri alınca yapılmaz.
204. **Dahili RAM (madde 44):** seri logda `takvim` etiketli bellek satırı; en düşük dahili boş değer önceki sürümle (~139 KB) karşılaştırılmalı.
205. **OTA ile birlikte (madde 44):** takvim indirildikten hemen sonra OTA başlatın → OTA sorunsuz bitmeli, takvim sonraki açılışta görünmeli.

**U. Wi-Fi tarama, çekim koruması, AYARLAR kaydırması (2027-01-01, "Sonraki adımlar" 43, 45, 46)**

206. **Cihazda tarama (madde 43):** AYARLAR → Wi-Fi → "Ağları tara": pencere açılır, "Taranıyor...", 2-5 sn sonra liste (ad, renkli Wi-Fi simgesi, dBm, Açık/Şifreli, "kayıtlı"), en güçlü önce, aynı ad bir kez, en çok 20. Seri logda `[WiFi] Ag taramasi: N kayit, M ag`. "Yeniden tara" ve "Kapat" çalışır.
207. **Listeden ekleme (madde 43):** şifreli bir ağa dokunun → klavye açılır, şifre gizli, "Göster/Gizle" çalışır; 8 karakterden kısa şifre reddedilir; Kaydet → "Kaydedildi", satırda "kayıtlı", AYARLAR listesinde görünür, kart yeniden başlayınca kalır. Seri logda şifre **görünmemeli**. Kayıtlı ağda yeni şifre eskisinin yerine geçer. Açık ağda şifre sorulmaz.
208. **Liste dolu (madde 43):** 10 kayıt varken kayıtlı olmayan bir ağa dokunun → "liste dolu" uyarısı, hiçbir kayıt silinmez.
209. **Bağlı değilken tarama (madde 43):** modem kapalıyken "Ağları tara" → liste yine gelir (süren bağlanma denemesi kesilir), seçilen ağ kaydedilince kart ona bağlanır. Web ve cihazdan aynı anda tarama: ikisi de aynı sonucu gösterir.
210. **Ağ adındaki özel karakter (madde 43):** emojili bir erişim noktası adı `?` ile görünür, kaydedilince yine de bağlanır.
211. **Çekimler (madde 45):** `[SOLAR] OK`, `[WX] OK`, uydu verisi ve `[TAKVIM] OK` eskisi gibi; bir gün boyunca bekçi zamanlayıcı kaynaklı yeniden başlama yok.
212. ~~**AYARLAR kaydırması (madde 46)**~~: sayfa artık kaymıyor, yerine 214-221.
213. **AYARLAR yazıları (madde 46):** bölüm açılınca yazıları (Sistem → Durum, APRS, CAT, pil) hemen güncel; RSSI ve boş RAM 5 sn'de bir değişir. Üst çubuk (saat, Wi-Fi, DXC, pil) her sekmede çalışır. Web'den pil ölçümünü açınca üst çubukta görünür.

**V. AYARLAR menüsü (2027-01-01, "Sonraki adımlar" 46c)**

214. **Menü:** AYARLAR'da solda 8 düğme; her birine dokununca sağda yalnız o bölüm açılır, seçili düğme mavi. Sayfa parmakla kaymıyor. Kesik yazı, üst üste binen ya da taşan nesne yok (sekiz bölümü de tek tek bakın).
215. **Ölçüm:** `SCROLL_BENCH` derlemesinin 16 `[BENCH] bolum` satırını not edin; `tasan` ve `ortusen` hepsinde 0, sonda `[BENCH] bitti`. Sonra normal sürümü yeniden yükleyin.
216. **Hatırlama:** CAT, pil bölümündeyken SAAT'e geçip dönün → yine CAT, pil açık. Kartı yeniden başlatınca İstasyon açılır.
217. **Klavye:** İstasyon'da Çağrı işaretine dokunun → bölüm yerinde, kutu görünür. Cluster sunucusuna, Wi-Fi'de Şifre'ye ve APRS'te passcode'a dokunun → bölüm yukarı kayar, yazılan kutu klavyenin üstünde görünür. Onay tuşuyla kapanınca bölüm yerine döner.
218. **Kaydedilmemiş alan:** çağrıya bir harf ekleyin, klavye açıkken Ekran'a dokunun → klavye kapanır, Ekran açılır; İstasyon'a dönünce harf duruyor. Geçersiz lokatörle Kaydet → kutu kırmızı, ileti yazılır, hiçbir alan kaydedilmez.
219. **Açılır liste:** Bildirim, takvim'de "Süre" listesini açıp başka bölüme dokunun → liste kapanır, ekranda asılı kalmaz.
220. **Wi-Fi:** sağ üstte "n / 10"; 5'ten çok ağ varsa yalnız liste kayar. Ağ ekleme, silme ve "Ağları tara" ile ekleme listeye ve sayıya hemen yansır.
221. **Ayarlar aynı:** bu sürümü yüklemeden önceki değerler (parlaklık, ekran koruyucu, uydu, APRS, bildirim, takvim, CAT, pil) yeni bölümlerde aynen görünür; her birini değiştirip yeniden başlatınca korunur. Dahili RAM en düşük değeri önceki sürümle (~118 KB) karşılaştırın.

**Telefondan konum (madde 48, 2027-01-01)**

222. **Al:** AYARLAR → İstasyon → "Telefondan al", kare kodu okut, konumu gönder → pencerede "Konum güncellendi", üst çubukta turuncu lokatör ve SAHADA.
223. **Yenilenenler:** birkaç dakika içinde hava, uydu geçişleri, APRS listesi, DX yön/uzaklık ve gün doğumu yeni konuma göre.
224. **Yeniden başlatma:** sahadayken kartı kapatıp açın → SAHADA kalır. Ev lokatörü kutusu değişmemiştir.
225. **Eve dön:** cihazda düğme, web Ayarlar'da düğme → lokatör ev değerine döner, SAHADA kalkar.
226. **Tek kullanım:** aynı telefon sayfasından ikinci kez gönderin ya da 5 dakika bekleyin → "Kod geçersiz ya da süresi doldu".
227. **Yedek:** sahadayken alınan yedekte `loc` ev lokatörüdür.

**Y. Şık APRS haritası (madde 47, 2027-01-01)**

228. **Görünüm:** APRS → Harita: dolu kara/deniz, turuncu otoyollar, yer adları; sağ altta "© OpenStreetMap". Kırmızı artı İstanbul'un batısında doğru yerde.
229. **Yakınlaştırma:** + ile her adımda yeni yollar ve ilçe/semt adları açılır; adlar üst üste binmez, düğmelerin altına girmez. Eski görüntü hemen büyür, ayrıntı yaklaşık yarım saniyede gelir (açılıştan sonraki ilk dakikada 2–3 sn sürebilir).
230. **Sürükleme:** x2 ve üstünde parmakla kaydır → bırakınca harita geri zıplamadan yeni yerinde tamamlanır. Arka arkaya hızlı kaydırma ve +/− karışık: takılma, bozuk görüntü yok.
231. **Geniş:** sağ üstteki "Geniş" → harita bütün genişliği kaplar, kırmızı artı aynı yerde kalır; kartı kapatıp açınca geniş kalır (seçimden 10 sn sonra kaydedilir).
232. **Ayrıntı:** istasyona dokun → altta bilgi satırı ve beyaz halka; yeniden dokun ya da boş yere dokun → kapanır.
233. **Sahada:** "Telefondan al" ile başka bir ilde konum alınca harita oranın yolları ve adlarıyla açılır.


## Yapılacaklar (kullanıcının seçtikleri, 2026-12-04)

Aşağıdaki "Sonraki adımlar" listesinden seçildi. 2026-12-05'te hepsi yazıldı, derlendi ve birim testleri geçti; **kartta doğrulanacak** (test listesi K bölümü, madde 44-55).

- [x] **Türkçe glifli font** (madde 2) — *yapıldı, kartta doğrulanacak*: ç, ğ, ı, İ, ö, ş, ü ekranda doğru görünsün; ekran metinleri ASCII'den Türkçeye çevrilsin.
- [x] **Ekrandan ayar düzenleme + DX filtreleri** (madde 4) — *yapıldı, kartta doğrulanacak*: lv_keyboard ile çağrı işareti/lokatör/cluster ayarları; DX listesinde çağrı işareti filtresi ve CW/SSB/FT8 mod filtresi.
- [x] **Gray line ve DX yön/mesafe** (madde 5) — *yapıldı, kartta doğrulanacak*: KN41GX için gün doğumu/batımı; her DX spotu için kerteriz (°) ve mesafe (km).
- [x] **Çoklu Wi-Fi ağı** (madde 9) — *yapıldı, kartta doğrulanacak*: 4-5 kayıtlı ağ, en güçlü sinyale bağlanma, AYARLAR'da liste ve silme.
- [x] **Sekmeler arası otomatik gezinme** — *yapıldı, kartta doğrulanacak*: Tamamen AYARLAR sekmesinden kontrol edilir (kullanıcı isteği, 2026-12-05): **varsayılan kapalı**; kapalıyken hiçbir zamanlayıcı çalışmaz. Anahtar açılınca süre (saniye) ayarı görünür/etkin olur, kapatınca gezinme hemen durur. AYARLAR'da aç/kapa anahtarı ve süre (saniye) ayarı; açıkken SAAT → YAYILIM → DX CLUSTER → BANT PLANI arasında belirlenen sürede bir döner, AYARLAR sekmesine hiç geçmez. Ayar NVS'te saklanır (yeniden başlayınca korunur). Öneri: ekrana dokunulunca gezinme bir süre (ör. 60 sn) duraklasın, böylece bir sekmede işlem yaparken ekran kaçmaz.
- [x] **Bounce buffer ile titremesiz ekran** (madde 7) — *yapıldı ve kartta doğrulandı 2026-12-05* (dokunup kaydırırken titreme yok; açılışta dahili RAM 226 KB boş, HTTPS çalışıyor): pioarduino 55.03.311 (Arduino-ESP32 3.3.11, ESP-IDF 5.5), `esp_lcd_new_rgb_panel` + `bounce_buffer_size_px = 800*10`, 1 çerçeve tamponu PSRAM'de, PCLK 16 MHz, LVGL 8.3.11 kaldı. Doğrulama: "Donanım test listesi" J bölümü (madde 40-43). Sorun olursa: "Sorun olursa yedeğe dönüş". Yedek: `../telsiz-panosu-yedek-arduino2`.
- [x] **Web arayüzü (cihazın IP adresinden)** — *web paneli yapıldı, kartta doğrulanacak*: Tarayıcıda `http://<IP>` (ör. `http://192.168.1.50`, ayrıca `http://telsiz-panosu.local`) açılınca ekrandakiler görülsün ve kontrol edilebilsin. **Seçilen: web paneli** (2026-12-04). Değerlendirilen iki yol:
  - *Ekran aynası:* Kartın çerçeve tamponu (800x480, PSRAM'de) tarayıcıya görüntü olarak gönderilir ve saniyede 1-2 kez yenilenir; görüntüye tıklama karta dokunma olarak iletilir. Ekrandakinin birebir aynısı, uzaktan kumanda gibi. Görüntü başına ~770 KB (sıkıştırmasız), yerel ağda yeterli; akıcı değil.
  - *Web paneli:* Aynı veriler (saat, YAYILIM, DX spotları, bant planı, ayarlar) JSON uç noktalarından okunup tarayıcıya uygun bir HTML sayfada gösterilir; ayarlar ve filtreler buradan da değiştirilir. Telefonda/PC'de daha rahat okunur, ağ yükü düşük.
  - Not: Yerel ağa açık olacağı için ayar değiştiren işlemler en azından basit bir şifreyle korunmalı. *(Yapıldı: HTTP Basic Auth, `WEB_PASS`.)*
- [x] **Açılışta Türk bayrağı** (bonus, 2026-12-05) — *yapıldı, kartta doğrulanacak*: ~2.5 sn tam ekran bayrak, 2893 sayılı Kanun/Tüzük oranları, kenar yumuşatmalı, altında çağrı/lokatör ve "Telsiz Panosu"; ağ arka planda başlar. Geometri `lib/flaggeo` + test.

## Sonraki adımlar

1. ~~**CAT kontrolü (frekans/mod gösterimi, spot'a tıklayınca QSY)**~~ **yapıldı (2026-12-06, Kenwood TS-480; yazılım, telsizle denenmedi: test listesi Q, madde 132-145; ayrıntı "CAT kontrolü")**. Plandan farklar: (1) kartta serbest UART ucu olmadığı için varsayılan uçlar RS485'in IO15/16'sı, U7 (SP3485) sökülerek; (2) RS-232 tarafı (MAX3232, DB9) kapsam dışı, yalnız kısa uyarı notu; (3) bant dışı QSY engellenmiyor, onay penceresinde uyarı gösteriliyor (kullanıcı kararı 2026-12-06); (4) QSY yalnız ekrandan, web'den yok. Diğer telsizler (Yaesu, Icom CI-V) ve USB CAT için yeni iş gerekir.
2. ~~Türkçe glifli font~~ (yapıldı 2026-12-05): `lv_font_conv` ile Montserrat'tan `0x20-0x7F,0xC7,0xD6,0xDC,0xE7,0xF6,0xFC,0x11E,0x11F,0x130,0x131,0x15E,0x15F` aralığını içeren 20/28/48 px fontlar üretip `src/fonts/` altına eklemek.
3. ~~Daha büyük saat rakamları için yalnız-rakam fontu~~ (yapıldı 2026-12-06): SAAT sekmesinde bir saate dokununca kalın Montserrat Bold 140 px rakamlar (`src/fonts/font_trb_140.c`, `tools/gen_fonts.ps1`).
4. ~~Ekran üstü ayar düzenleme~~ (yapıldı 2026-12-05): (lv_keyboard) ve DX listesinde çağrı işareti filtresi, CW/SSB/FT8 mod filtresi.
5. ~~Lokatörden güneş doğuş/batış~~ (yapıldı 2026-12-05): saatleri (gray line), DX spot'u için yön/mesafe hesabı (KN41GX'ten).
6. ~~HTTPS için kök sertifika eklemek (`setCACert`).~~ **Vazgeçildi (2026-12-06, kullanıcı kararı):** bağlantılar `setInsecure()` ile kalır (bkz. "Bilinen sınırlamalar").
7. ~~Arduino-ESP32 3.x'e (pioarduino) geçip bounce buffer ile görüntü kaymasını kökten çözmek.~~ Yapıldı (2026-12-05, LVGL 8.3'te kalındı). Kalan: LVGL 9'a geçiş (ayrı iş; `ui.cpp` yeniden yazılır) ve isteğe bağlı 2 çerçeve tamponlu yırtılmasız çizim.
8. ~~Kutu: masaüstü eğimli muhafaza.~~ **Yapıldı (2026-12-06):** kullanıcı hazır bir kutu tasarımı bulup bastı.
9. ~~**Çoklu Wi-Fi ağı**~~ (yapıldı 2026-12-05): Şu an NVS'te tek ağ (son portal kaydı) + `config.h`'deki ağ tutuluyor; yeni ağ eskisinin üzerine yazılıyor. Hedef: portaldan 4-5 ağ kaydı (NVS'te liste), açılışta tarama yapıp kayıtlılardan en güçlü sinyale bağlanma (ev modemi, telefon hotspot'u, kamp/gezi), AYARLAR sekmesinde kayıtlı ağ listesi ve silme. *(Kullanıcı isteği, 2026-12-04; henüz yapılmadı.)*
10. ~~**Pil gerilimi ve yüzdesi**~~ **yapıldı (2026-12-06, yazılım; bölücü takılı değil, kartta doğrulanacak: test listesi N, madde 90-95; bağlantı: "Pil gerilimi (isteğe bağlı)")** *(kullanıcı isteği, 2026-12-05)*. Kaynak: Waveshare şeması `ESP32-S3-Touch-LCD-4.3-Sch.pdf`.
    - **Mevcut durum:**
      - Kartta J5 (PH2.0 2P) pil girişi ve CS8501 şarj + 5 V yükseltici var.
      - Şarj akımı R45 = 1.2 kΩ ile 580 mA.
      - Pil gerilimi hiçbir GPIO'ya bağlı değil.
    - **Plan:**
      - J6 "Sensor AD" soketinin AD ucuna (IO6) dışarıdan bir gerilim bölücü bağlanacak: VBAT – 100 kΩ – AD – 100 kΩ – GND (4.2 V → 2.1 V).
      - `analogReadMilliVolts` ile ortalama alınacak; ölçüm ham ADC değerinden değil, `analogReadMilliVolts` ile kalibreli olacak.
      - Li-ion eğrisiyle yüzde hesaplanacak (saf fonksiyon, lib'de, testli).
      - Sonuç üst çubukta, AYARLAR'da ve `/api/state` içinde gösterilecek.
      - USB takılıyken gerilim şarj gerilimini gösterir; bu durum "şarjda" olarak belirtilecek (eşik ya da eğilim ile).
    - **Uyarılar:**
      - J5 soketinde kutup yönü satıcıya göre değişebilir ve ters bağlantı koruması yok; pili takmadan önce ölçün.
      - Pil kablosuna açma/kapama anahtarı önerilir.
      - PCM korumalı LiPo kullanın.
11. ~~**Ekran koruyucu: arka ışığı kapatma**~~ **yapıldı (2026-12-06, kartta doğrulanacak: test listesi N, madde 82-89; bkz. "Ekran koruyucu")** *(kullanıcı isteği, 2026-12-05)*.
    - **Neden:**
      - Arka ışık (MP3302, EN ← CH422G EXIO2) yalnız açılıp kapatılabiliyor. Bu yüzden parlaklık kaydırıcısı güç kazandırmıyor.
      - Arka ışık, pilden çekilen tahmini ~650 mA'in en büyük kalemi.
    - **Plan:**
      - AYARLAR'da "dokunulmazsa N dk sonra ekranı kapat" (kapalı / 1–60 dk) ve isteğe bağlı gece saat aralığı (ör. 23:00–07:00 TA).
      - Kapalıyken veri çekme ve DX cluster sürer.
      - İlk dokunuşla ekran yalnız açılır; dokunuş arayüze geçmez, yanlışlıkla düğmeye basılmasın.
      - Web panelinden de ayarlanabilecek.
      - Pil süresi kabaca 1.5 katına çıkabilir (ölçülmedi).
12. ~~**Hava durumu ikonları**~~ **yapıldı (2026-12-06, kartta doğrulanacak: test listesi N, madde 78-81). Not: ikonlar Weather Icons fontu yerine kodla çizildi, gerekçe "Hava durumu ikonları" bölümünde** *(kullanıcı isteği, 2026-12-05)*. SAAT sekmesindeki hava panelinde, şu anki durumun ve saatlik tahmin sütunlarının yanında WMO koduna göre ikon gösterilecek.
    - **İkon seti:** açık, az bulutlu, bulutlu, kapalı, sis, çisenti, yağmur, sağanak, kar, kar sağanağı, dolu, gök gürültülü fırtına.
    - **Gündüz ve gece:** `is_day` alanına göre güneş ya da ay sürümü kullanılacak.
    - **Kaynak ve lisans:** ikonlar açık lisanslı bir setten alınacak (ör. Meteocons ya da Weather Icons; ikisi de MIT/OFL, eklemeden önce lisansı doğrulanacak).
    - **Biçim:**
      - Seçenek 1: `lv_font_conv` ile ikon fontu (tek renk, küçük flash).
      - Seçenek 2: LVGL görüntüsü (renkli, ~48 px).
      - Seçim, flash ve RAM maliyetine göre yapılacak.
    - **Kod eşlemesi:** WMO kodundan ikona eşleme saf bir fonksiyon olacak (lib/wxparse, testli; bilinmeyen kod için "?" ikonu).
    - **Web paneli:** hava kartında aynı ikonlar SVG ya da emoji olarak gösterilecek.
13. ~~**Üst çubuktaki saat**~~ **yapıldı (2026-12-06, kartta doğrulanacak: test listesi N, madde 75-76)** *(kullanıcı isteği, 2026-12-05)*.
    - **SAAT sekmesinde, iki saatli görünümde:** üst çubuktaki saat gizlenir; iki saat zaten ekranda.
    - **SAAT sekmesinde, tek büyük saat görünümünde:** üst çubukta, ekranda gösterilmeyen diğer saat çıkar. Büyük saat UTC ise üstte TA saati, TA ise üstte UTC gösterilir; hangisi olduğu kısa bir etiketle belirtilir.
    - **Diğer sekmelerde:** üst çubuk şimdiki gibi UTC gösterir.
14. ~~**Üst çubukta lokatörün boyutu**~~ **yapıldı (2026-12-06: çağrı 28 px, lokatör 20 px, taban çizgisi hizalı; test listesi N, madde 77)** *(kullanıcı isteği, 2026-12-05)*. Sol üstte çağrı işaretinin yanındaki lokatör, çağrı işaretinin yaklaşık 3/4'ü boyutunda olacak (ör. çağrı 20 px, lokatör 16 px).
15. ~~**Güneş yüksekliği etiketi**~~ **yapıldı (2026-12-06; test listesi O, madde 96):** satır sonu artık `GECE · Güneş -70°` (`test_font_klavye/test_gunes_satiri_genisligi` en uzun hâlin 760 px'e sığdığını doğrular). Web'de satır zaten "Güneş yüksekliği" diyordu, değişmedi. *(kullanıcı isteği, 2026-12-06)*.
    - **Sorun:** SAAT sekmesindeki doğuş/batış satırının sonunda "GECE -70°" yazıyor ve bu değer sıcaklık sanılıyor. Aslında güneşin ufka göre yüksekliği; değer doğru (KN41GX'te Aralık gece yarısında yaklaşık −70,5°).
    - **Yapılacak:** etiket "GECE · Güneş -70°" gibi açık bir hale getirilecek (ui.cpp, sun satırı).
    - **Web paneli:** aynı satır varsa orada da düzeltilecek.
16. ~~**Açılış bayrağında ay ve yıldız ölçüleri**~~ **yapıldı (2026-12-06; test listesi O, madde 97). Bulunan hata:** yıldızın konumu yanlıştı. Cetveldeki F ölçüsü (1/3 G), ay **iç çemberinin uçkur tarafındaki** eksen noktasından ölçülür; `lib/flaggeo` bunu iç çemberin **uçtaki** (sağ) noktasından ölçüyordu. Sonuç: yıldız 0,4 G sağa kaymıştı (G = 320 px'te 128 px), ayın içinden uzaklaşıp bayrağın ucuna yakın duruyordu. Düzeltme tek satır: `starTipX = innerCx - innerR + G/3`. Ay çemberleri, yıldız boyutu ve dönüşü zaten doğruydu (hata çizimde değil hesaptaydı). Doğrulama: Wikimedia Commons `Flag_of_Turkey.svg` (G = 60000 birim) koordinatlarıyla karşılaştırıldı (yıldız ucu 41750, dış merkez 30000, iç merkez 33750, köşeler (55318, ±4408), (46932, ±7133), iç köşe (42675, ±8021)); yeni testler `test_misc/test_bayrak_wikimedia_svg_referansi` ve `test_bayrak_ekran_pikselleri` (G = 320: yıldız ucu x 222,667, yıldız merkezi x 262,667). Kartta önce/sonra fotoğrafı ile bakılacak. *(kullanıcı isteği, 2026-12-06)*. Kullanıcı kartta ay ve yıldız ölçülerinde sorun gördü.
    - **Ölçü kaynağı:** 2893 sayılı Türk Bayrağı Kanunu'na ekli cetvel ve Türk Bayrağı Tüzüğü.
      - G = bayrağın eni (yüksekliği).
      - Ay dış çemberi: merkez uçkurdan 1/2 G, çap 1/2 G.
      - Ay iç çemberi: merkezler arası 1/16 G, çap 0,4 G.
      - Yıldız: iç çemberden 1/3 G uzaklıkta, çevrel çemberinin çapı 1/4 G; bir ucu ay eksenine bakar.
      - Uçkur: 1/30 G.
      - Bayrak oranı: boy/en = 1,5.
    - **Yapılacak:**
      - `lib/flaggeo` ve `src/splash.cpp` bu ölçülerle satır satır karşılaştırılacak; özellikle ay açıklığının yönü, yıldızın konumu ve dönüşü, piksel yuvarlaması kontrol edilecek.
      - Hata hesapta mı, çizimde mi (canvas ölçeği, kenar yumuşatma) bulunacak.
      - Ölçü testleri (test_misc/flaggeo) referans değerlerle güçlendirilecek.
      - Kartta önce/sonra fotoğrafıyla doğrulanacak.
17. ~~**YAYILIM sekmesini yeniden düzenleme ve gray line haritası**~~ **yapıldı (2026-12-06; test listesi O, madde 98-103; ayrıntı: "Gray line haritası" bölümü).** Planla farkı: harita 440×220 yerine **640×240** (kutupsuz 78°K–57°G, oran korunur), çünkü kutucuklar sağda dikey sütuna geçince alan genişledi; tampon 300 KB PSRAM. Kıyı çizgisi vektörü eklenmedi: maskeden kıyı pikseli (denize komşu kara) açık tonla boyanıyor, ayrı veri gerekmedi. *(kullanıcı isteği, 2026-12-06)*.
    - **Göstergeler:** SFI, SN, A, K ve X-ray kutuları sağ kenarda üst üste dizilen dikey bir sütun olacak, kutular daha küçük. Değer okunaklı kalmalı (ör. 28 px), renk kodu korunacak.
    - **Veri bilgisi alanı:** sağdaki kaynak/veri zamanı/durum alanı daha küçük bir alana sığdırılacak (ör. göstergelerin altında 2-3 satır, 16 px).
    - **Bant tablosu:** gündüz/gece bant durumu tablosu (80-40 / 30-20 / 17-15 / 12-10 m) biraz küçültülecek.
    - **Gray line haritası:** açılan alana bir dünya haritası konacak. Yöntem: **1 bitlik kara/deniz maskesi + isteğe bağlı vektör kıyı çizgisi** (kullanıcı onayı, 2026-12-06).
      - **Maske:** eşdikdörtgen (equirectangular) projeksiyon, harita alanı boyutunda (ör. 440×220 → ~12 KB, RLE ile ~3–4 KB), flash'ta `const` dizi.
        - Bilgisayarda bir kez üretilecek: `tools/gen_landmask.py`, kaynak Natural Earth 1:110m land (kamu malı). Kaynak, sürüm ve indirme adresi README'ye yazılacak.
        - Renkli RGB565 bitmap (~190 KB) kullanılmayacak.
      - **Çizim:** PSRAM'deki bir LVGL canvas tamponunda (440×220×2 ≈ 190 KB).
        - Her piksel için güneş yüksekliği `lib/hamcalc` ile hesaplanacak.
        - Kara ya da deniz rengi gündüz, gray line (0° ile −6° arası) ya da gece tonuyla karıştırılacak. Renkler kodda seçilecek.
        - Hız için güneş konumu çizim başına bir kez hesaplanacak; piksel başına yalnız sin/cos tabloları kullanılacak.
      - **Kıyı çizgisi (isteğe bağlı):** Natural Earth 1:110m coastline'dan sadeleştirilmiş int16 nokta listesi (~5 KB), maskenin üstüne yalnız çizgi olarak çizilecek. Çokgen dolgusu kullanılmayacak, çünkü LVGL 8'in içbükey çokgen doldurması güvenilir değil.
      - **İşaretler:** istasyon (KN41GX) ve güneşin tepede olduğu nokta (subsolar) işaretlenecek.
      - **Güncelleme sıklığı:** AYARLAR'dan ve web panelinden ayarlanabilecek (kullanıcı isteği, 2026-12-06).
        - Kaydırıcı ile 1–30 dk, varsayılan **5 dk**; değer NVS'te saklanacak.
        - Neden 5 dk: terminatör dakikada 0,25° boylam kayar. 440 px genişlikte bu 4 dk'da ~1,2 px eder; 5 dk'da bir çizmek gözle fark edilmeyen ~1,5 px'lik adım verir.
        - Yalnız YAYILIM sekmesi görünürken çizilecek. Sekmeye girildiğinde süre dolmuşsa hemen çizilecek.
        - Ekran koruyucu açıkken çizilmeyecek.
      - **Çizim yöntemi:** parça parça, örneğin her çağrıda 20 satır, LVGL görevinde yapılacak ki arayüz takılmasın.
      - **Test:** maskenin bilinen noktaları (ör. İstanbul kara, Karadeniz deniz, Atlantik deniz) ve terminatör hesabı birim testle doğrulanacak.
    - **Bellek ve performans dikkati:**
      - Flash maliyeti ~10–15 KB.
      - Canvas tamponu PSRAM'de ~190 KB.
      - Dahili RAM'e neredeyse ek yük gelmemeli; bu sürümde en düşük değer ~47 KB, bu sayı düşmemeli.
      - PSRAM'den canvas okumak titremeye yol açmamalı; kartta kaydırma ve sekme geçişinde kontrol edilecek.
18. ~~**Uydu geçişleri (lokatöre göre)**~~ **yapıldı (2026-12-06; test listesi O, madde 104-111; ayrıntı ve uydu tablosu: "Uydu geçişleri" bölümü).** Planla farkı: TLE yalnız PSRAM'de (NVS'e yazılmaz, açılışta yeniden çekilir), 12 saatte bir yenilenir; yeni sekme UYDU. *(kullanıcı isteği, 2026-12-06)*.
    - **Veri ve hesap:**
      - TLE, günde bir kez Celestrak'tan NORAD numarasıyla indirilecek (`gp.php?CATNR=...&FORMAT=TLE`). Son başarılı veri NVS'te ya da PSRAM'de tutulacak.
      - Geçişler KN41GX için kartta SGP4 ile hesaplanacak (ör. Hopperpop `Sgp4` Arduino kütüphanesi).
      - Celestrak'ta verisi bulunmayan (yörüngeden düşmüş) uydular otomatik olarak "veri yok" diye işaretlenecek.
    - **Uydu listesi:** gruplar halinde, AYARLAR/web'den açılıp kapatılabilecek. NORAD numaraları ve **güncel durum yapılırken doğrulanacak**.
      - **Hava:** Meteor-M N2-3 ve N2-4 (137 MHz LRPT, SatDump ile çözülür). NOAA-15/18/19'un 2025'te emekliye ayrıldığı biliniyor; güncel durumu doğrulanıp listeye ona göre alınacak.
      - **Amatör:** ISS (145.800 ses / APRS 145.825), SO-50 ve diğer etkin FM uydular. Hangilerinin etkin olduğu AMSAT durum sayfasından doğrulanacak.
      - **Yerli (Türk) uydular:**
        - Alçak yörünge, geçiş hesaplanacak: İMECE, Göktürk-1, Göktürk-2, RASAT, Connecta (Plan-S) uyduları ve varsa yörüngede kalan amatör/üniversite küp uyduları (Türksat 3USAT, GRIZU-263A gibi; düşmüş olanlar otomatik elenir).
        - Yer eşzamanlı (GEO), geçiş değil sabit konum: Türksat 4A, 4B, 5A, 5B, 6A. KN41GX'ten azimut/yükseklik açısı gösterilecek, çanak yönlendirme için.
    - **Ekran:**
      - Sonraki geçişler listesi: uydu, başlangıç saati (TA), en yüksek açı, yön (ör. "KD → GB"), süre ve frekans/mod.
      - Yükseklik eşiği ayarlanabilecek (varsayılan 20°).
      - Yeni sekme ya da YAYILIM'a alt sekme olarak; ileride gray line haritasında iz olarak gösterilebilir.
    - **Hatırlatma:** geçişten N dk önce (varsayılan 5, ayarlanabilir) 19. maddedeki ortak bildirim altyapısıyla haber verilecek. Uydu başına açık/kapalı.
    - **Maliyet:** ~30 KB flash, TLE'ler ve geçiş tablosu için birkaç KB (PSRAM). SGP4 hesabı ayrı görevde, arayüzü takmadan yapılacak.
19. ~~**APRS: yakındaki istasyonlar ve yaklaşma alarmı + ortak bildirim altyapısı**~~ **yapıldı (2026-12-06; test listesi O, madde 112-121; ayrıntı: "APRS-IS ve bildirimler" bölümü).** Buzzer (ikinci aşama) yapılmadı. *(kullanıcı isteği, 2026-12-06)*.
    - **Bağlantı:**
      - APRS-IS sunucusu (`rotate.aprs2.net:14580`), yalnız dinleme: `user TA1KE pass -1 vers TelsizPanosu 1.0 filter r/41.98/28.54/50`.
      - Hesap ya da API anahtarı gerekmez.
      - Yarıçap ayarlanabilecek (varsayılan 50 km). Filtre sunucuda uygulandığı için trafik düşük kalır.
      - DX cluster'a benzer ayrı bir telnet görevi olacak. Kopunca yeniden bağlanacak.
    - **Çözümleme:** konum paketleri (sıkıştırılmamış, sıkıştırılmış, Mic-E), sembol, hız/yön ve yorum çözülecek; saf C++ lib, testli. Mesafe/yön `lib/hamcalc` ile hesaplanacak.
    - **Ekran:** yakındaki istasyonlar listesi; çağrı, sembol (araç/motosiklet/ev/röle…), mesafe, yön, hız, son görülme. Uzaklığa ya da zamana göre sıralanacak; eskiyenler (ör. 60 dk) listeden düşecek.
    - **Yaklaşma alarmı:**
      - Bir istasyon alarm yarıçapına (varsayılan 10 km) girince bildirim verilecek.
      - Aynı istasyon için bildirim belirlenen süre içinde (varsayılan 30 dk) tekrarlanmayacak.
      - İsteğe bağlı süzgeçler: yalnız hareket edenler, izlenen çağrı listesi, kendi çağrımızı (SSID'li hâlleri dahil) hariç tutma.
    - **Ortak bildirim altyapısı (18 ve 19 kullanır):**
      - Ekranın üstünde birkaç saniyelik bildirim şeridi ve isteğe bağlı çerçeve yanıp sönmesi.
      - Ekran koruyucu açıksa ekran uyanır. Gece aralığında bildirim sessiz kalır, ayarlanabilir.
      - Web panelinde son bildirimler listesi.
      - Ses için kartta buzzer yok. İkinci aşamada küçük bir aktif buzzer için boş pin şemadan bulunacak (IO6 pil ölçümüne ayrıldı); CH422G'nin OC çıkışları da değerlendirilecek.
    - **Maliyet:** ~10–20 KB RAM (istasyon tablosu PSRAM'de), bir TCP bağlantısı.
    - **Kullanım koşulu:** APRS-IS yalnız dinleme için kullanılacak; RF'e geri iletim (igate) yapılmayacak.
20. ~~**APRS haritası (lokatöre göre ortalanmış, dinleme yarıçapına göre ölçekli)**~~ **yapıldı (2026-12-06; test listesi P, madde 122-131; ayrıntı: "APRS haritası" bölümü).** Planla farkı: (1) tuval gray line tamponuyla **paylaşılmadı** (ayrı 440×316, 278 KB PSRAM, harita ilk açılınca ayrılır); paylaşılsaydı her YAYILIM ↔ APRS geçişinde gray line 2,5 sn yeniden çizilir ve o arada bozuk görüntü görünürdü, PSRAM'de ~6 MB boş var. (2) Bölgedeki 1:10m kıyı verisi beklenenden az (5 349 nokta): sadeleştirme 10 m'de bırakıldı, flash 13,6 KB (hedef 20-40 KB'ın altında). (3) Kıyı yalnız dış halkanın içinde çizilir (radar görünümü). *(kullanıcı isteği, 2026-12-06)*
    - **Görünüm:** APRS sekmesinde liste ile harita arasında geçiş (ya da yan yana). Ortada istasyonun konumu (KN41GX) artı işaretiyle. Mesafe halkaları (ör. 25 / 50 / 100 km); dış halka APRS-IS `r/` filtresinin yarıçapına eşit, yarıçap değişince harita kendiliğinden yakınlaşır/uzaklaşır. Yaklaşma alarmı sınırı ayrı renkte bir halka.
    - **İstasyonlar:** çağrı işaretli nokta; hareket edenlerde yön oku (APRS rota bilgisi varsa); eski paketler soluk renkte; çok yakın etiketler üst üste binmesin diye basit çakışma önleme.
    - **İzdüşüm:** merkezden eşit uzaklıklı (azimuthal equidistant); haritadaki her nokta merkezden gerçek mesafe ve yönü verir.
    - **Arka plan:** kıyı çizgileri vektör olarak (bitmap değil, çünkü ölçek değişiyor). Natural Earth 1:10m kıyı çizgisinin yalnız bölgeyi kapsayan ~400 km'lik parçası (Marmara, Karadeniz kıyısı, Boğaz). Tahmini 2-5 bin nokta, flaşta 20-40 KB. Üretim betiği `tools/` altında (gray line maskesindeki gibi).
    - **Maliyet:** gray line haritası kadar bir tuval (~300 KB, PSRAM; 6,5 MB boş). İki harita aynı anda görünmediği için tuval paylaşılabilir. Dahili RAM'e yük yok denecek kadar az. Yeniden çizim her pakette değil, en çok 10-30 s'de bir ve yalnız sekme açıkken. Ek ağ trafiği yok.
    - **Not:** Türkiye'de APRS trafiği seyrek; harita çoğu zaman az istasyon gösterecek, yarıçapı büyütmek işe yarar.

21. ~~**Lokatör düzeltmesi: KN41GX → KN40GX**~~ **yapıldı (2026-12-07), kartta doğrulanacak** (test listesi R, madde 147-149; depodaki varsayılan, örnekler, kıyı verisi ve testler; kartın NVS'teki lokatörünü AYARLAR'dan siz değiştirin). Testler: `test_satpass` Türksat 4A ve meridyen açıları KN40GX için bağımsız yöntemle (ECEF vektörü → yerel doğu/kuzey/yukarı) yeniden hesaplandı (az 159,95°, el 40,65°; aynı yöntem eski KN41GX değerlerini 160,31°/39,61° verir); `test_aprsmap` merkez KN40GX'e alındı, eski KN41GX 500 km'de "kısmi" olarak denetlenir; `test_graymap` KN40GX kara, KN41GX deniz noktası olarak kalır. Lokatör dönüşümü ve gün doğumu referans testleri (`test_hamcalc`, `test_referans`, `test_aprs` filtre satırı) KN41GX'i yalnız bilinen bir girdi noktası olarak kullanır; dış kaynaklı referans değerleri bozulmasın diye değiştirilmedi. *(kullanıcı isteği, 2026-12-07)*. Doğru lokatör **KN40GX** (merkez ~40,98° K, 28,54° D, Büyükçekmece civarı); KN41GX karesi Karadeniz'de, Trakya kıyısının ~60 km açığında. APRS haritasının merkezi bu yüzden denizde göründü (kod hatası değil, harita kayıtlı lokatörü merkez alıyor).
    - **Kartta:** AYARLAR → İstasyon'dan (ya da web panelinden) lokatörü KN40GX yapın. Hava durumu, gün doğumu/batımı, uydu geçişleri, DX yön/mesafe, gray line ve APRS mesafeleri hemen düzelir.
    - **Depoda:** `include/config.example.h` ve yerel `config.h` varsayılanı (`STATION_LOCATOR`), README ve `docs/KULLANIM_KILAVUZU.md` içindeki KN41GX ve "41,98 K" örnekleri; gray line bölümündeki "istasyon noktası Karadeniz'de" notu.
    - **APRS kıyı verisi:** `lib/aprsmap/src/coast_data.cpp` 41,98 K merkezli 520 km kutuyla üretildi; yeni merkez 111 km güneyde. `python tools/gen_coast.py <ne_10m_coastline.geojson> --center=40.98,28.54` ile yeniden üretilmeli (büyük yarıçapta güney kenarı kutu dışında kalabilir).
    - **Testler:** KN41GX'e göre hesaplanmış beklenen değerler (ör. `test_satpass` Türksat 4A açıları, `test_graymap` istasyon noktası) bilinen bir nokta olarak kalabilir ya da yeni konuma göre yeniden hesaplanır; karar verilecek.
22. ~~**Web paneli, UYDU sekmesi: uydu seçimini kaydederken şifre akışı yeniden tasarlanmalı**~~ **yapıldı (2026-12-07), kartta doğrulanacak** (test listesi R, madde 150-153; sunucu tarafı oturum/token eklenmedi, Basic Auth kaldı; şifre sekmenin `sessionStorage`'ında) *(kullanıcı notu, 2026-12-07)*. Sekmenin altındaki uydu listesinde Kaydet'e basınca şifre isteniyor, ama şifre alanı AYARLAR sekmesinde. Şimdiki sıra: önce AYARLAR'a gidip şifreyi yazmak, sonra UYDU'ya dönüp kaydetmek. Bu hatalı bir tasarım.
    - **Öneri:** Kaydet'e basınca şifreyi aynı yerde soran bir pencere (modal) açılsın. Şifre doğruysa oturum boyunca tekrar sorulmasın (oturum/token). Şifre AYARLAR sekmesine bağlı olmasın.
    - 26. maddeyle birlikte ele alınacak.
23. ~~**Web paneli, SAAT sekmesi: UTC ya da TA saatine tıklayınca hiçbir şey olmuyor**~~ **yapıldı (2026-12-07), kartta doğrulanacak** (test listesi R, madde 154). Cihazda bir saate dokunmak NVS'teki `clockView` ayarını değiştirir (iki saat → yalnız dokunulan saat büyük; büyük saate dokununca iki saate dönüş; üst çubukta diğer saat). Web de aynı ayarı değiştirir (ilk sürümde `POST /api/settings`, şifre penceresiyle; 2026-12-07 sonrası şifresiz `POST /api/clockview`, test 160), tek saati büyük gösterir ve üst çubuğu aynı kurala göre gösterir; cihazdaki değişiklik `/api/state` ile web'e de yansır. *(kullanıcı notu, 2026-12-07)*. Web arayüzü cihazdaki davranışın aynısını yapmalı.
24. ~~**Web paneli, APRS sekmesi: haritaya yakınlaştırma ve uzaklaştırma (zoom) eklenmeli**~~ **yapıldı (2026-12-07), kartta doğrulanacak** (test listesi R, madde 155; yalnız tarayıcı tarafı, ayrıntı "APRS haritası" → Web) *(kullanıcı notu, 2026-12-07)*.
25. ~~**Web paneli, AYARLAR sekmesi: Wi-Fi tarama eklenmeli**~~ **yapıldı (2026-12-07), kartta doğrulanacak** (test listesi R, madde 156-157; `POST /api/wifi/scan`, tekilleştirme `lib/wifilist` `wlScanMerge`, test `test_wifilist`) *(kullanıcı notu, 2026-12-07)*. Yeni ağ eklerken SSID şimdi elle yazılıyor. Tarama ile bulunan ağlar listelensin; bir ağ seçilince SSID kendiliğinden dolsun, yalnız şifre girilsin.
26. ~~**Web paneli, AYARLAR sekmesi: düzgün bir Şifre bölümü olmalı**~~ **yapıldı (2026-12-07), kartta doğrulanacak** (test listesi R, madde 151-152) *(kullanıcı notu, 2026-12-07)*. Şimdi mevcut şifrenin girildiği yer ile yeni şifrenin belirlendiği yer birbirinden ayrı ve alakasız yerlerde. Hepsi tek bir Şifre bölümünde toplansın:
    - mevcut şifre;
    - yeni şifre;
    - yeni şifre (tekrar);
    - Güncelle düğmesi.

    Madde 22 ile birlikte ele alınacak.
27. ~~**Saate tıklama şifre sormasın**~~ **yapıldı (2026-12-07), kartta doğrulanacak** (test listesi R, madde 160): yalnız `clockView` kabul eden şifresiz `POST /api/clockview`; NVS'e 3 sn gecikmeli ve yalnız değişince yazılır. Diğer ayarlar şifreli kaldı.
28. ~~**"TA" yerine "Local"**~~ **yapıldı (2026-12-07), kartta doğrulanacak** (test listesi R, madde 161): cihaz (SAAT etiketi, üst çubuk, doğuş/batış satırı "Local: Doğuş ...", UYDU "AOS Local", gece aralığı etiketleri) ve web aynı etiketi `LOCAL_TZ_SHORT`/`LOCAL_TZ_LABEL`'dan alır; genişlikler `test_font_klavye/test_local_etiketi_sigar` ile ölçülür.
29. ~~**APRS haritası görünümü hatırlansın**~~ **yapıldı (2026-12-07), kartta doğrulanacak** (test listesi R, madde 162): `localStorage` `amView` (yalnız ölçek/kaydırma + o anki yarıçap); yarıçap değişince ya da bozuk kayıtta varsayılan.
30. ~~**Kayıtlı Wi-Fi ağı sayısı 5 → 10**~~ **yapıldı (2026-12-07), kartta doğrulanacak** (test listesi R, madde 163-164): yeni NVS anahtarı `list10`; eski 5'lik `list` ilk açılışta okunup taşınır, silinmez (eski yazılıma dönüş güvenli). AYARLAR'da 5 satırlık kaydırmalı kutu, web'de `kayıtlı n/10`.
31. ~~**Ayarlar kartı: "Cluster yeniden bağlan" cluster alanlarının yanına, tek Kaydet en altta, hatalı alan işaretlensin**~~ **yapıldı (2026-12-10), kartta doğrulanacak** (test listesi, madde 165-166). Sorun web'deydi (düğme kartın en altında, Kaydet'in yanında); cihazda düğme Durum bölümündeydi. İkisi de aynı düzene getirildi. Sunucu doğrulaması tek tabloya alındı (`src/web.cpp` `SET_FIELDS` + `applyField`); hata yanıtında `field`.
32. ~~**APRS mesajlarını alma ve alındı onayı (ack)**~~ **yapıldı (2026-12-11), kartta doğrulanacak** (test listesi, madde 176-183): `g/TEMEL*` filtresi, `lib/aprsmsg` (alıcı eşleme, msgno `{NN`/`{NN}AA`, ack/rej ve telemetri ayıklama, tekrar eleme, hız sınırı, ack satırı, gönderme izni; `test_aprsmsg` 14 test), passcode yalnız NVS'te (cihaz + web; geri okunmaz, yedekte yok), `logresp verified` okunur, unverified/ passcode yoksa yalnız dinleme. TOCALL deneysel `APZTPN`. Ayrıntı: "APRS-IS ve bildirimler".
33. ~~**Saat görünümü kaydı eşzamanlı ayar kaydını ezebilir**~~ **yapıldı (2026-12-10), kartta doğrulanacak** (test listesi, madde 167): `/api/clockview` ve cihazdaki saat dokunuşu artık `settingsSetClockView()` ile yalnız `clockView` alanını kilit altında değiştirir; NVS'e o anki tam ayar yazılır.
34. ~~**Cihaz ekranındaki APRS haritasına zoom ve kaydırma**~~ **yapıldı (2026-12-11), kartta doğrulanacak** (test listesi, madde 184-187): −/+/x1 düğmeleri (×1–×16), parmakla sürükleme; görünüm RAM'de, NVS'e değişince 10 sn hareketsizlik sonrası ve en sık 60 sn'de bir (LVGL görevinden); yarıçap değişince sıfırlanır. `lib/aprsmap` `amZoom*` + `test_aprsmap` 4 yeni test. Ayrıntı: "APRS haritası".
37. ~~**Yeniden başlama nedeni**~~ **yapıldı (2026-12-10), kartta doğrulanacak** (test listesi, madde 168-169): `esp_reset_reason()` açılışta okunur, seri loga basılır; AYARLAR → Sistem → Durum "Son açılış", `/api/state` `resetReason`; son 5 açılış NVS `rstlog`/`log` blob'unda (yalnız `setup()` içinde bir kez yazılır; saat yoksa "saat yok"), web Ayarlar → "Son açılışlar" (`/api/settings` `resetLog`). Saf mantık `lib/rstlog`, test `test/test_webcfg`.
38. ~~**Wi-Fi üzerinden güncelleme (OTA)**~~ **yapıldı (2026-12-11), kartta doğrulanacak** (test listesi, madde 188-193): `POST /api/ota` (multipart), şifre boşken 403, portalda kapalı, `lib/otachk` başlık/boyut denetimi (`test_otachk` 3 test), web görevinde (dahili yığın) `Update` ile yazım, ekranda ilerleme, yükleme sırasında harita ve TLS çekimleri bekler. Rollback: çerçevede `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y` bulundu; `verifyRollbackLater()` + ekran/Wi-Fi sonrası `esp_ota_mark_app_valid_cancel_rollback()`. Elle geri dönüş notu: "Bölümlendirme".
39. ~~**Ayar yedeği (dışa/içe aktarma)**~~ **yapıldı (2026-12-10), kartta doğrulanacak** (test listesi, madde 172-174): `GET /api/backup`, `POST /api/restore`; şifre/Wi-Fi/passcode dosyaya girmez; şifre boşken geri yükleme 403. JSON ayrıştırıcı `lib/webcfg` `wcJsonEach` (host testli).
42. ~~**Boş web şifresi = şifre sorulmaz**~~ **yapıldı (2026-12-10), kartta doğrulanacak** (test listesi, madde 170-171, 174): geçerli uzunluk 0 ya da 4-32; boşa geçerken onay (web `confirm`, cihazda pencere); `authOn` `/api/state` ve `/api/settings`'te. Tehlikeli işlemler (geri yükleme, ileride OTA - madde 38) için ortak denetim `webAuthRequiredForDanger()`; şifre boşken kapalı.
43. ~~**Cihaz ekranında Wi-Fi tarama**~~ **yapıldı (2027-01-01), kartta doğrulanacak** (test listesi, madde 206-210): "Ağları tara" penceresi, web paneliyle ortak tarama (`wifiScanRequest`), listeden seçip şifreyle ekleme, liste doluysa uyarı.
44. ~~**DX yarışma takvimi**~~ **yapıldı (2026-12-26), kartta doğrulanacak** (test listesi, madde 194-205): TAKVİM sekmesi, bkz. "Yarışma takvimi". Açık nokta: "Büyükler" listesinin seçimi kullanıcı tarafından onaylanmadı.
45. ~~**Diğer internet çekimlerinde bekleme ve süre sınırı**~~ **yapıldı (2027-01-01), kartta doğrulanacak** (test listesi, madde 211): hava, TLE, solar ve takvim ortak `GuardSink` / `httpBodyTo` (`src/net.cpp`) ile iner; sınırlar `lib/netguard`.
46. ~~**AYARLAR kaydırmasındaki takılma**~~ **yapıldı (2027-01-01), kartta doğrulanacak** (test listesi, madde 212-213): AYARLAR yazıları yalnız sekme açıkken, metin değişince ve kaydırma yokken yazılır; DX tablosu ve flash önbelleği kaydırma bitene kadar bekler; `SCROLL_BENCH` ölçümü. Uydu hesabı dokunma sırasında bekler (asıl neden). Kalan ~150 ms/kare tam sayfa çiziminden geliyordu. **46c, AYARLAR menüsü: yapıldı (2027-01-01), kartta doğrulanacak** (test listesi, madde 214-221): uzun sayfa yerine solda menü, sağda tek bölüm; `SCROLL_BENCH` artık bölüm geçiş süresini ve taşan/örtüşen nesneleri ölçer.

## Sorun olursa yedeğe dönüş

Bu sürüm kartta sorun çıkarırsa (görüntü yok, açılışta sürekli yeniden başlama, dokunmatik ya da Wi-Fi çalışmıyor) çalışan Arduino-ESP32 2.0.17 sürümüne dönün. Yedek klasör kendi `platformio.ini`'siyle (`espressif32@6.13.0`, ana PlatformIO kurulumu) derlenir; bu klasörle hiçbir şey paylaşmaz:

```powershell
cd <proje klasörü>\..\telsiz-panosu-yedek-arduino2
& "$HOME\.platformio\penv\Scripts\pio.exe" run -t upload --upload-port COM9
```

Uygulama ayarları (portal değerleri) iki sürümde de aynı `Preferences` anahtarlarıyla tutulur; silmeye gerek yok. Wi-Fi kaydı ESP-IDF'nin kendi NVS alanındadır; dönüşten sonra bağlanmazsa portaldan yeniden girin. Dönmeden önce seri logu (özellikle `[LCD]`, `[MEM]` satırları ve varsa `Guru Meditation` çıktısı) kaydedin. Bu sürümün ayrı çekirdek klasörünü (`%USERPROFILE%\.pio-arduino3`, ~6 GB) artık istemezseniz silebilirsiniz.

## Güvenlik

Kart USB 5 V ile beslenir. İstasyonda 13.8 V hattan beslemek isterseniz sigortalı, kaliteli bir 5 V DC-DC dönüştürücü kullanın. Kartın 5 V girişine 13.8 V **bağlamayın**, ters kutup koruması da ekleyin. Telsiz yüksek güçte yayın yaparken RF'nin USB kablosu üzerinden ekrana ya da dokunmatiğe karışabileceğini unutmayın; ferrit halka faydalı olur.
