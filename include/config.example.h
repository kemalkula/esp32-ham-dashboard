// =====================================================================
//  config.example.h — ÖRNEK ayar dosyası
//  Bu dosyayı "config.h" adıyla kopyalayın ve kendi değerlerinizi yazın:
//      Copy-Item include\config.example.h include\config.h
//  config.h .gitignore'dadır; Wi-Fi şifreniz depoya gitmez.
//
//  Not: İlk açılışta Wi-Fi bağlanamazsa kart bir erişim noktası (AP) açar
//  ve web portalından Wi-Fi + çağrı işareti + lokatör + cluster ayarlarını
//  alır. Portalda girilen değerler NVS'e (kalıcı belleğe) yazılır ve
//  buradaki varsayılanların önüne geçer.
// =====================================================================
#pragma once

// ---------------- Wi-Fi ----------------
// Yer tutucu bırakılırsa ("WIFI_ADINIZ") kart önce NVS'te kayıtlı ağı dener,
// o da yoksa kurulum portalını açar.
#define WIFI_SSID           "WIFI_ADINIZ"
#define WIFI_PASS           "WIFI_SIFRENIZ"

// ---------------- İstasyon ----------------
#define STATION_CALLSIGN    "TA1KE"
#define STATION_LOCATOR     "KN40GX"      // Maidenhead (6 karakter)

// ---------------- DX Cluster (telnet) ----------------
// Varsayılan: VE7CC CC-Cluster düğümü. Alternatifler README'de.
#define CLUSTER_HOST        "dxc.ve7cc.net"
#define CLUSTER_PORT        23
#define CLUSTER_LOGIN       "TA1KE"       // cluster'a girişte gönderilen çağrı işareti

// ---------------- Saat ----------------
#define NTP_SERVER1         "pool.ntp.org"
#define NTP_SERVER2         "time.google.com"
#define LOCAL_TZ            "<+03>-3"     // POSIX TZ: Türkiye, sabit UTC+3 (yaz saati yok)
#define LOCAL_TZ_LABEL      "Local (UTC+3)"
#define LOCAL_TZ_SHORT      "Local"        // üst çubukta yerel saatin kısa etiketi

// ---------------- Açılış ekranı (operatör bilgisi) ----------------
// Yalnız VARSAYILAN değerlerdir: asıl değerler AYARLAR sekmesinden ya da web
// panelinden değiştirilir ve NVS'te saklanır ("opname", "opmail"). Ad en çok
// 40, e-posta en çok 64 bayt (UTF-8; Türkçe harf 2 bayt). Boş bırakılırsa o
// satır açılış ekranında gösterilmez.
#define OPERATOR_NAME       "AD SOYAD"
#define OPERATOR_EMAIL      "ornek@eposta.com"

// ---------------- Hava durumu (SAAT sekmesi) ----------------
// Open-Meteo: API anahtarı yok, ticari olmayan kullanımda ücretsiz (< 10 000
// çağrı/gün). Veri CC BY 4.0: ekranda ve web'de "Open-Meteo" atfı gösterilir.
// Konum istasyon lokatöründen (AYARLAR). "http://" de çalışır (TLS'siz, daha
// az RAM) ama istek ağda şifresiz gider.
#define WEATHER_URL         "https://api.open-meteo.com/v1/forecast"
#define WEATHER_REFRESH_MIN 15            // hata olursa 2 dk sonra yeniden denenir
// ---------------- Yayılım verisi ----------------
#define SOLAR_URL           "https://www.hamqsl.com/solarxml.php"
#define SOLAR_REFRESH_MIN   20            // 15-30 dk arası önerilir; hamqsl verisi ~saatlik güncellenir

// ---------------- Yarışma takvimi (TAKVİM sekmesi) ----------------
// contestclock.com: veri CC BY 4.0, ekranda atıf gösterilir. Günde en çok bir
// başarılı istek; süre AYARLAR'dan seçilir. Bu satır yoksa aynı adres kullanılır.
#define CONTEST_URL         "https://contestclock.com/api/contests"

// ---------------- Kurulum portalı (WiFiManager) ----------------
#define PORTAL_AP_NAME      "TelsizPanosu-Kurulum"
#define PORTAL_AP_PASS      "telsiz73"    // WPA2 için en az 8 karakter
#define PORTAL_TIMEOUT_S    300           // portal bu süre sonunda kapanır, tekrar denenir

// ---------------- Ekran ----------------
// RGB piksel saati. Varsayılan Waveshare resmi örneğindeki değer (16 MHz,
// ESP-IDF 08_lvgl_v8_demo/waveshare_rgb_lcd_port.h). Sürücü artık bounce
// buffer kullanıyor; PSRAM bant genişliği sorunu buradan çözülmeli.
// Kayma/titreme görürseniz 14 MHz deneyin. 10 MHz'te panel görüntü vermedi
// (Arduino-ESP32 2.x sürümünde), 10 MHz'in altına inmeyin.
#define LCD_PCLK_HZ         14000000   // 16 MHz: sol kenarda ara sira karincalanma (bounce dolumu gecikiyor)

// 1: Her LVGL yenilemesinin ilk parçası, panelin bir kareyi bitirmesini
//    (on_bounce_frame_finish) bekleyip yazılır; yırtılmayı (tearing) azaltır,
//    kare hızını panel hızıyla (~39 Hz @16 MHz) sınırlar. 0: beklemeden yaz.
#define LCD_FLUSH_WAIT_FRAME 1

// ---------------- Pil gerilimi (isteğe bağlı, varsayılan KAPALI) ----------------
// Pil gerilimi kartta hiçbir GPIO'ya bağlı değil. J6 "Sensor AD" soketinin AD
// ucuna (IO6 = ADC1_CH5; ADC1 Wi-Fi ile çakışmaz) DIŞARIDAN bir gerilim bölücü
// bağlanır: VBAT - 100k - AD - 100k - GND (4.2 V -> 2.1 V). Ölçüm AYARLAR'daki
// "Pil ölçümü" anahtarı açılınca başlar; kapalıyken IO6 hiç okunmaz.
// Bölücü oranı = (R_üst + R_alt) / R_alt. Ayrıntı ve uyarılar: README "Pil gerilimi".
#define BAT_ADC_PIN         6
#define BAT_DIV_RATIO       2.0f

// ---------------- Web paneli (http://<IP>/ ve http://telsiz-panosu.local/) ----------------
// Okuma serbest; ayar değiştiren istekler HTTP Basic Auth ister: kullanıcı "admin",
// şifre aşağıdaki (AYARLAR'dan ya da web panelinden değiştirilebilir, NVS'te saklanır).
// Yerel ağa açıktır: varsayılan şifreyi değiştirin.
// Bu değer yalnız NVS'te kayıtlı şifre YOKKEN geçerlidir. Boş ("") = şifre
// sorulmaz; o durumda yedekten geri yükleme (ve ileride OTA) kapalıdır.
// AYARLAR'dan boş kaydedilen şifre de boş kalır (bu değere dönmez).
#define WEB_PASS            "telsiz73"
#define WEB_HOSTNAME        "telsiz-panosu"   // mDNS: telsiz-panosu.local

// ---------------- Bellek ----------------
// 1: mbedTLS (HTTPS) tamponları PSRAM'den ayrılır (yer yoksa dahili RAM'e
// düşer). Hazır derlenmiş Arduino-ESP32 3.3.x'te mbedTLS yalnız dahili RAM
// kullanır (CONFIG_MBEDTLS_INTERNAL_MEM_ALLOC); bir HTTPS oturumu ~35-40 KB
// dahili RAM yer. Ekranda HTTPS çekimi sırasında titreme görülürse 0 yapın.
#define TLS_BUFFERS_IN_PSRAM 1

// ---------------- CAT kontrolü (Kenwood TS-480), varsayılan KAPALI ----------------
// AYARLAR > "CAT (TS-480)" açılana kadar UART hiç açılmaz. Gönderilen komutlar
// yalnız okuma + FA (frekans) + MD (mod); yayına geçirme (TX), güç, anten,
// menü komutu GÖNDERİLMEZ (lib/cat480 izin listesi). Kartta serbest UART ucu
// yok: varsayılan uçlar RS485 alıcı-vericisinin (U7, SP3485) uçlarıdır; U7
// sökülmeden bağlamayın. TS-480'in RS-232 hattı ±12 V'tur: arada MAX3232 gibi
// bir seviye dönüştürücü gerekir. Ayrıntı: README "CAT kontrolü".
#define CAT_UART_NUM        1     // UART1
#define CAT_RX_PIN          15    // ESP RX  <- MAX3232 R1OUT (U7 pin 1 RO pedi)
#define CAT_TX_PIN          16    // ESP TX  -> MAX3232 T1IN  (U7 pin 4 DI pedi)
