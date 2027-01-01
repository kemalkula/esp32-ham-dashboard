# Telsiz Panosu — Yeni Amatörler İçin Kullanım Kılavuzu

Bu kılavuz, ESP32-S3 dokunmatik ekranlı **Telsiz Panosu**'nu yeni lisans almış ya da almak üzere olan amatör telsizciler için anlatır. Panonun her ekranında ne gördüğünüzü, o bilginin telsizcilikte ne işe yaradığını ve ayarları nasıl yapacağınızı bulacaksınız.

Kurulum, derleme ve teknik ayrıntılar için ana [README](../README.md) dosyasına bakın.

> Hazırlayan: TA1KE. Sorular ve öneriler için GitHub'da "Issue" açabilirsiniz.

---

## İçindekiler

1. [Pano nedir, ne işe yarar?](#1-pano-nedir-ne-işe-yarar)
2. [İlk açılış](#2-ilk-açılış)
3. [Üst çubuk](#3-üst-çubuk)
4. [SAAT sekmesi](#4-saat-sekmesi)
5. [YAYILIM sekmesi](#5-yayılım-sekmesi)
6. [DX sekmesi (DX cluster)](#6-dx-sekmesi-dx-cluster)
7. [BANT sekmesi (bant planı)](#7-bant-sekmesi-bant-planı)
8. [UYDU sekmesi](#8-uydu-sekmesi)
9. [APRS sekmesi](#9-aprs-sekmesi)
10. [TAKVİM sekmesi (yarışmalar)](#10-takvim-sekmesi-yarışmalar)
11. [AYARLAR sekmesi](#11-ayarlar-sekmesi)
12. [Web paneli](#12-web-paneli)
13. [Pil ile kullanım ve güvenlik](#13-pil-ile-kullanım-ve-güvenlik)
14. [Sık karşılaşılan durumlar](#14-sık-karşılaşılan-durumlar)
15. [Küçük sözlük](#15-küçük-sözlük)

---

## 1. Pano nedir, ne işe yarar?

Telsiz başında çalışırken sık baktığınız bilgileri tek ekranda toplar:

- **UTC saati:** Telsizcilikte log ve QSO saatleri UTC ile tutulur.
- **Bant koşulları:** Hangi HF bandının şu an açık olabileceğini gösterir.
- **DX cluster:** Dünyada şu an hangi istasyonların, hangi frekansta duyulduğunu listeler.
- **Bant planı:** Bir frekansta hangi modla çalışılması gerektiğini gösterir.
- **Uydu geçişleri:** Amatör uyduların ve yerli uyduların ne zaman üstünüzden geçeceğini gösterir.
- **APRS:** Yakınınızdaki APRS istasyonlarını listeler.
- **Hava durumu:** Anten kurarken ya da portatif çalışmaya çıkarken işe yarar.

Pano **yalnız bilgi gösterir ve dinler**. Telsizinize bağlanmaz, yayın yapmaz, APRS ağına paket göndermez. Bu yüzden lisans gerektiren bir işlem yapmaz; ama gösterdiği bilgiyi kullanarak yayın yaparken lisans sınıfınızın kurallarına uymak sizin sorumluluğunuzdadır.

---

## 2. İlk açılış

1. Panoyu USB-C kablosuyla bir USB şarj adaptörüne ya da bilgisayara takın.
2. Açılışta birkaç saniye Türk bayrağı ile çağrı işaretiniz görünür, sonra ana ekran açılır.
3. **Wi-Fi bulunamazsa** pano kendi kablosuz ağını açar: **TelsizPanosu-Kurulum**.
   - Telefonunuzla bu ağa bağlanın. Ağın şifresi `config.h` dosyasındaki `PORTAL_AP_PASS` değeridir.
   - Tarayıcıda `192.168.4.1` adresini açın.
   - Ev Wi-Fi ağınızı, çağrı işaretinizi ve lokatörünüzü girin, kaydedin.
   - Kurulum ekranı 5 dakika sonra kendiliğinden kapanır.
4. Pano internete bağlanınca saat kendiliğinden ayarlanır (NTP). Hava durumu, bant koşulları ve uydu verileri bir iki dakika içinde gelir.

> **Lokatör nedir?** Maidenhead lokatörü, dünya üzerindeki konumunuzu 4 ya da 6 karakterle anlatan bir koddur (ör. `KN40GX`). Pano gün doğumu, hava durumu, uydu açıları ve DX mesafelerini bu koda göre hesaplar. Kendi lokatörünüzü internette "Maidenhead locator" haritalarından bulabilirsiniz. 6 karakter yaklaşık 5 km hassasiyet verir.

---

## 3. Üst çubuk

Her sekmede ekranın üstünde görünür:

| Yer | Ne gösterir |
|---|---|
| Sol | Çağrı işaretiniz ve lokatörünüz |
| Orta | Saat (genelde UTC) |
| Sağ | Wi-Fi durumu, DX cluster bağlantısı (`DXC`), pil (ölçüm açıksa) |

**DXC rengi:**
- **Yeşil:** DX cluster'a bağlı, spotlar geliyor.
- **Sarı:** Bağlanıyor. `DXC LOGIN?` yazıyorsa sunucu çağrı işaretinizi kabul etmemiş olabilir; AYARLAR'da kontrol edin.
- **Kırmızı:** Bağlantı yok.

Bir bildirim geldiğinde (uydu hatırlatması, yaklaşan APRS istasyonu) üstte 30 saniye mavi bir şerit görünür. Dokununca kapanır.

---

## 4. SAAT sekmesi

### UTC ve yerel saat
- **UTC** (Eşgüdümlü Evrensel Zaman) amatör telsizciliğin ortak saatidir. Log defterine, QSL kartlarına ve uydu/yarışma takvimlerine hep UTC yazılır.
- **Local** yerel saattir (Türkiye, UTC+3). Ekranda "Local (UTC+3)" ya da kısaca "Local" yazar (eski sürümlerde "TA").
- Bir saate **dokunursanız** yalnız o saat büyük gösterilir. Tekrar dokununca iki saate döner.

### Gün doğumu ve batımı
Lokatörünüze göre güneşin doğuş ve batış saati, ayrıca **GÜNDÜZ / GRAY LINE / GECE** durumu gösterilir.

- Yanındaki **"Güneş ...°"** değeri, güneşin ufka göre açısıdır. Gece eksi değer görmeniz normaldir: güneş ufkun altındadır. Gece yarısı −70° gibi değerler doğrudur, sıcaklık değildir.
- **Gray line**, gündüz ile gece arasındaki alacakaranlık kuşağıdır (güneş 0° ile −6° arası). Bu kuşak boyunca alçak HF bantlarında (160, 80, 40 m) uzak bağlantılar alışılmadık derecede iyi olabilir. Gün doğumu ve batımı civarında 40 m ve 80 m'yi dinlemeye değer.

### Hava durumu
Anlık sıcaklık, hissedilen sıcaklık, rüzgar, nem, basınç ve sonraki 12 saatin özeti. Veri Open-Meteo'dan gelir ve 15 dakikada bir yenilenir.

Telsizci için pratik kullanımı:
- **Rüzgar:** Direk ya da anten kurarken, portatif (SOTA/POTA) çıkarken.
- **Gök gürültülü fırtına ikonu:** Anteni telsizden ayırın, kabloyu topraklayın. Yıldırım riski varken yayın yapmayın.

---

## 5. YAYILIM sekmesi

HF'te sinyaller iyonosferden (atmosferin üst katmanı) yansıyarak uzağa gider. İyonosfer güneşe bağlı olarak sürekli değişir. Bu sekme bunun özetini verir. Veri hamqsl.com'dan gelir.

### Gösterge kutuları

| Kutu | Anlamı | Nasıl yorumlanır |
|---|---|---|
| **SFI** (Solar Flux Index, güneş akısı) | Güneşin 10,7 cm dalga boyundaki ışıması. İyonosferi ne kadar "doldurduğunun" ölçüsü. | Yüksek olması iyidir. 70 civarı zayıf, 100–150 iyi, 150 üstü çok iyi. Yüksek SFI'de 15, 12 ve 10 m bantları açılır. |
| **SN** (Sunspot Number, güneş lekesi sayısı) | Güneş yüzeyindeki leke sayısı. Güneş etkinliğinin uzun dönemli göstergesi. | Yüksek olması iyidir; SFI ile birlikte artar. |
| **A** (A indeksi) | Son 24 saatteki yer manyetik alanı çalkantısı. | Düşük olması iyidir. 0–7 sakin, 8–15 hafif, 16–29 dalgalı, 30 üstü fırtına. |
| **K** (K indeksi) | Son 3 saatteki manyetik çalkantı. A'nın kısa vadeli karşılığı. | Düşük olması iyidir. 0–2 sakin, 3–4 dalgalı, 5 ve üstü jeomanyetik fırtına: HF'te sinyaller zayıflar, kutup yolları kapanır. |
| **X-ray** | Güneşten gelen X ışını şiddeti (A, B, C, M, X sınıfları). | M ve X sınıfı güneş patlamaları gündüz tarafında HF'yi dakikalarca ya da saatlerce susturabilir ("radio blackout"). |

**Kısa kural:** SFI yüksek, A ve K düşükse HF için iyi bir gündür. K 5'e çıktıysa uzun yolları zorlamayın; yerel ve VHF/UHF çalışmaya ağırlık verin.

### Bant durumu tablosu
80-40, 30-20, 17-15 ve 12-10 m için **gündüz** ve **gece** tahmini:
- **Good** (yeşil): iyi
- **Fair** (sarı): orta
- **Poor** (kırmızı): zayıf

Bu genel bir tahmindir. Gerçek durumu anlamanın en iyi yolu bandı dinlemek ve DX cluster'a bakmaktır.

### Gray line haritası
Dünya haritasında şu an gündüz olan yerler aydınlık, gece olan yerler karanlık, aradaki alacakaranlık kuşağı **amber** renktedir.
- **Kırmızı nokta** sizin konumunuz.
- **Sarı nokta** güneşin tam tepede olduğu yer.

Sizin konumunuz ve uzaktaki bir ülke aynı anda amber kuşaktaysa, aranızda alçak bantlarda bağlantı şansı artar. Harita varsayılan olarak 5 dakikada bir güncellenir (AYARLAR → Yayılım ve uydu'dan 1–30 dk).

---

## 6. DX sekmesi (DX cluster)

**DX cluster**, dünyanın her yerindeki telsizcilerin duydukları istasyonları ("spot") paylaştığı bir ağdır. Bir spot şunu söyler: "Şu istasyon, şu frekansta, şu saatte duyuldu."

Tablodaki sütunlar:

| Sütun | Anlamı |
|---|---|
| UTC | Spotun saati |
| kHz | Frekans |
| DX | Duyulan istasyon |
| ÜLKE | Çağrı işaretinin önekinden bulunan ülke |
| YÖN/MESAFE | Sizden o istasyona yön (derece) ve uzaklık (km). Yönlü anteniniz varsa çevireceğiniz açı budur. |
| SEG | Frekansın bant planındaki bölümü: CW, DIG (dijital), SSB, BCN (beacon) vb. |
| Spotter | Spotu gönderen istasyon |
| Yorum | Mod, sinyal raporu, notlar |

**Filtreler:** bant, çağrı işareti (ör. `JA` yazarsanız Japon istasyonları) ve mod (CW / SSB / DİJİTAL / FT8).

**Yeni başlayanlar için öneriler:**
- Spotta gördüğünüz istasyonu önce **dinleyin**. Duyamıyorsanız o an sizin konumunuzdan yol açık değildir.
- Bir **DXpedition** (nadir bir ülkeden geçici yayın) varsa yığın ("pile-up") olur. Çoğunlukla "split" çalışırlar: kendi frekanslarında dinlemezler, "UP 5" gibi bir notla nerede dinlediklerini söylerler. Yorum sütununa bakın.
- Spot listesi sizin duyabileceğinizi garanti etmez; spotter başka bir kıtada olabilir.

---

## 7. BANT sekmesi (bant planı)

Her amatör bant, modlara göre bölümlere ayrılmıştır: CW bölümü, dar bant dijital bölümü, ses (SSB) bölümü, beacon'lar, uydu bölümleri, röle giriş/çıkışları. Bu düzen **IARU Bölge 1** bant planıdır; Türkiye Bölge 1'dedir.

- Üstteki düğmelerden bandı seçin (160 m … 70 cm).
- Tabloda her bölümün frekans aralığı, izin verilen en büyük bant genişliği (BW) ve kullanım amacı yazar.
- Üst satırda bandın sınırları, o bantta SSB için kullanılan **yan bant (LSB/USB)** ve o banttaki **FT8 frekansı** görünür.

### SSB'de LSB mi, USB mi?

SSB (tek yan bant) sesli yayında iki seçenek vardır: alt yan bant (**LSB**) ve üst yan bant (**USB**). Teknik olarak ikisi de çalışır; ama karşı taraf aynı yan bandı seçmezse sesiniz anlaşılmaz, "Donald Duck" gibi gelir. Bu yüzden dünya genelinde uyulan bir alışkanlık vardır:

| Bant | Yan bant | Not |
|---|---|---|
| 160 m (1,8 MHz) | **LSB** | |
| 80 m (3,5 MHz) | **LSB** | |
| 60 m (5,3 MHz) | **USB** | İstisna: 10 MHz altında olduğu hâlde USB kullanılır |
| 40 m (7 MHz) | **LSB** | |
| 30 m (10,1 MHz) | — | SSB yok; yalnız CW ve dar bant dijital |
| 20 m (14 MHz) | **USB** | |
| 17 m, 15 m, 12 m, 10 m | **USB** | |
| 6 m, 2 m, 70 cm | **USB** | VHF/UHF'te SSB hep USB |

**Kolay kural:** 10 MHz'in altı LSB, üstü USB (60 m hariç).

**Dijital modlarda (FT8, FT4, PSK31, RTTY'nin ses kartıyla yapılanı) her bantta USB** kullanılır, 40 ve 80 m'de de. Program (WSJT-X vb.) bunu bekler; telsizi LSB'de bırakırsanız kod çözülmez.

**Önemli:**
- Bant planı bir "centilmenlik anlaşması"dır; uymak hem kural hem nezakettir. Örneğin CW bölümünde SSB yapmayın, beacon frekanslarında yayın yapmayın.
- Hangi bantları hangi güçle kullanabileceğiniz **lisans sınıfınıza** bağlıdır. Güncel yasal sınırlar için **BTK'nın amatör telsizcilik yönetmeliğine** bakın; panodaki tablo yalnız yol göstericidir.

---

## 8. UYDU sekmesi

Amatör uydular, yerden gönderilen sinyali alıp başka bir frekansta geri yayınlayan uzaydaki rölelerdir. Alçak yörüngedeki uydular birkaç dakika boyunca üstünüzden geçer; o sürede el telsizi ve basit bir yönlü antenle bağlantı kurulabilir.

### Geçiş listesi
Önümüzdeki 24 saatte lokatörünüzden görünecek geçişler:

| Sütun | Anlamı |
|---|---|
| Uydu | Uydunun adı. `?` işareti, uydunun çalışma durumunun ya da frekansının kesin olmadığını belirtir. |
| AOS | Uydunun ufukta belirdiği saat (Acquisition of Signal), yerel saat |
| Süre | Geçişin dakika cinsinden süresi |
| Tepe | Uydunun çıkacağı en yüksek açı. Yüksek açı (40° üstü) daha iyi sinyal demektir. |
| Yön | Nereden doğup (AOS), nerede tepeye çıkıp, nerede batacağı (LOS) |
| Zil | Hatırlatma açık mı |

- Şu an süren geçiş yeşil **ŞİMDİ** ile gösterilir.
- Bir satıra dokununca o uydunun **hatırlatması** açılır/kapanır. Hatırlatma, geçişten birkaç dakika önce üst şeritte bildirim gösterir.
- Varsayılan olarak yalnız 20° ve üstüne çıkan geçişler listelenir (AYARLAR → Yayılım ve uydu'dan değişir).

### Uydu grupları
- **Hava:** Meteor-M2 uyduları 137 MHz'te LRPT yayını yapar. Bu yayından görüntü almak için RTL-SDR alıcı, uygun anten (QFH ya da V-dipol) ve bilgisayarda SatDump gibi bir program gerekir; pano yalnız geçiş saatini gösterir.
- **Amatör:** ISS (Uluslararası Uzay İstasyonu), SO-50, AO-123 gibi FM uydular. ISS'te bazen astronotlarla ARISS bağlantıları yapılır ve 145.825 MHz'te APRS dijipiter çalışır.
- **Yerli:** İMECE, Göktürk, RASAT, Türksat-3USAT, Connecta, ITUpSAT1. Bunlar amatör uydu değildir (ITUpSAT1 ve Türksat-3USAT üniversite küp uydularıdır); hangi saatte üstümüzden geçtiklerini görmek içindir.
- **Yerli GEO:** Türksat uyduları ekvator üzerinde sabit durur. Pano, lokatörünüzden bakınca uydunun **hangi yönde (azimut) ve hangi açıda (yükseklik)** olduğunu gösterir. Çanak anten ayarlarken işe yarar.

### İlk uydu bağlantınız için
1. Yüksek tepe açılı bir **ISS** ya da **SO-50** geçişi seçin.
2. Uydunun frekansını güncel AMSAT durum sayfasından kontrol edin; uydular zamanla bozulabilir ya da modu değişebilir.
3. **Doppler kayması** yüzünden UHF tarafında frekans geçiş boyunca birkaç kHz değişir; geçişin başında yukarıda, sonunda aşağıda dinleyin.
4. Kısa konuşun: çağrı işareti ve lokatör yeterlidir. Uydu herkesin ortak rölesidir.

---

## 9. APRS sekmesi

**APRS** (Automatic Packet Reporting System), telsizcilerin konum, mesaj ve hava verisi paylaştığı dijital bir sistemdir. Türkiye'de ve Avrupa'da 144.800 MHz kullanılır. Telsizle gönderilen paketler internete de aktarılır (APRS-IS).

Pano **APRS-IS'i dinler**. Konum ya da mesaj göndermez. Tek istisna: size gelen numaralı bir mesaja "aldım" demek için kısa bir **alındı onayı (ack)** gönderebilir; bunun için passcode girmeniz gerekir (aşağıda).

- **Varsayılan kapalıdır.** AYARLAR → APRS bölümünden açın.
- Tablo, belirlediğiniz yarıçap (varsayılan 50 km) içindeki istasyonları gösterir: çağrı, tür (araç, ev, röle…), mesafe, yön, hız, son duyulma.
- **Yaklaşma alarmı:** Bir istasyon alarm yarıçapına (varsayılan 10 km) girince bildirim gelir. Örneğin yakınınızdan geçen bir telsizci arkadaşınızı fark etmek için. Ev ve röle gibi sabit istasyonlar sürekli alarm vermesin diye ilk görüldüklerinde alarm vermezler.
- Web panelinden bir **izleme listesi** verebilirsiniz; o zaman yalnız listedeki çağrılar için alarm gelir.

Türkiye'de APRS trafiği seyrektir; listede az istasyon görmeniz normaldir. Yarıçapı büyütmek işe yarar.

**Harita görünümü:** "Harita" düğmesiyle istasyonları kara, deniz, göl, otoyol, ana yol, sınır ve yer adlarıyla birlikte koyu temalı bir haritada görürsünüz. Harita panonun içindedir, internet gerekmez; bütün Türkiye'yi ve yakın çevresini kapsar. Yakınlaştıkça daha çok yol, ilçe ve semt adı açılır.

- **Yakınlık:** sol üstteki **+** ve **−** (en çok x16), **x1** ilk görünüme döner. Yakınken haritayı parmağınızla sürükleyebilirsiniz; bıraktığınız yer kapatıp açınca da hatırlanır.
- **Geniş / Panelli:** sağ üstteki düğme haritayı tam genişliğe açar ya da sağdaki açıklama panelini geri getirir. Konumunuz (kırmızı artı) iki görünümde de aynı yerde durur. Seçiminiz hatırlanır.
- **Ayrıntı:** bir istasyona dokununca altta çağrısı, türü, uzaklığı, yönü, hızı, ne kadar önce duyulduğu ve yorumu yazar. Aynı istasyona ya da boş bir yere dokununca kapanır.
- **Renkler:** turuncu araç ve hareketli, mavi iGate/digi, mor röle, yeşil meteo, beyaz ev ve diğerleri. Sarı halkalı istasyon alarm mesafesindedir; soluk olan uzun süredir duyulmamıştır.

### APRS mesajları

Başka bir telsizci size (çağrı işaretinize, herhangi bir SSID ile: TA1KE, TA1KE-5, TA1KE-9…) APRS mesajı gönderirse:

- Ekranın üstünde bir bildirim şeridi çıkar.
- APRS sekmesinde **Mesajlar** düğmesine basınca son 20 mesaj görünür: kimden geldiği, hangi SSID'nize geldiği, saat (yerel) ve metin. "Geri" ile istasyon listesine dönersiniz. Web panelinin APRS sekmesinde de aynı liste vardır.
- Metindeki ekranda gösterilemeyen karakterler (ör. emoji) **?** olarak görünür.
- Pano kapalıyken gelen mesajları göremezsiniz; APRS-IS mesaj saklamaz.

**Alındı onayı (ack) ve passcode:** Mesajı gönderen cihaz, "aldım" yanıtı gelene kadar mesajı birkaç kez tekrarlar. Panonun bu yanıtı gönderebilmesi için APRS-IS'e **passcode** ile girmesi gerekir. Passcode, çağrı işaretinize özel 5 haneye kadar bir sayıdır; APRS yazılımlarının ve APRS-IS sunucularının sitelerinden öğrenebilirsiniz. Pano passcode'u kendisi hesaplamaz, siz girersiniz:

- Ekranda AYARLAR → APRS → passcode kutusu → **Kaydet** (silmek için **Sil**), ya da web panelinde AYARLAR → "APRS-IS passcode".
- Passcode yalnız panonun belleğinde saklanır; ekranda, web panelinde ve ayar yedeği dosyasında gösterilmez.
- Passcode yoksa pano **yalnız dinler**: mesajları gösterir ama onay göndermez (ekranda "Yalnız dinleme (passcode yok)").
- Passcode yanlışsa sunucu girişi doğrulamaz; ekranda "Passcode doğrulanmadı" yazar ve yine onay gönderilmez.
- Onaylar internetten bir iGate üzerinden telsiz frekansına da aktarılabilir; bu sizin çağrı işaretinizle ve lisansınız kapsamında yapılan bir yayındır.

---

## 10. TAKVİM sekmesi (yarışmalar)

**Yarışma (contest)**, belli bir süre içinde olabildiğince çok istasyonla kısa bağlantı kurma etkinliğidir. Hafta sonları bantlar çoğu zaman bir yarışma yüzünden kalabalıktır; bu sekme hangisinin ne zaman ve hangi bantlarda olduğunu gösterir. Yarışmaya katılmasanız da yeni ülkelerle konuşmak için iyi fırsattır.

- **Ajanda:** yarışmalar güne göre kart kart dizilir. Soldaki ince şeridin rengi modu gösterir: mavi CW, sarı SSB, mor dijital, yeşil karışık. Süren yarışmalar en üstte, yeşil **SÜRÜYOR, … kaldı** etiketiyle durur.
- **Liste:** aynı bilgiler tablo olarak: ad, başlangıç, bitiş, mod, bant. Sürenlerin başlangıcı yeşildir.
- **HEPSİ / CW / SSB / DİJİTAL:** moda göre süzer. SSB düğmesi FM ve AM'i de gösterir; karışık yarışmalar hepsinde görünür.
- **Bant:** her dokunuşta sıradaki bandı seçer (hepsi, 160, 80, 40, 20, 15, 10, 6, 2 m). Bandı bildirilmemiş yarışmalar ("?") o sırada gizlenir; kaç tane oldukları altta yazar.
- **Büyükler:** yalnız çok katılımlı, tanınmış yarışmaları gösterir (adları mavidir).
- **Local / UTC:** saatleri yerel ya da UTC gösterir. Yarışma kuralları ve loglar UTC'dir.
- **Yarışmaya dokununca** ayrıntı penceresi açılır: iki saat türü, bantlar, mod, düzenleyen, log gönderme son tarihi. **Yıldızla ve hatırlat** derseniz yarışma başlamadan önce (varsayılan 1 saat) ekranın üstünde bildirim çıkar. En çok 32 yarışma yıldızlanabilir; haftalık yarışmalarda yıldız her tekrar için geçerlidir.

Takvim günde bir kez internetten yenilenir. İnternet yokken son indirilen takvim gösterilir ve sarı bir satırda tarihi yazar. Kesin kurallar ve saatler için yarışmayı düzenleyenin sayfasına bakın.

---

## 11. AYARLAR sekmesi

Solda sekiz bölümlük bir menü vardır; birine dokununca o bölümün ayarları sağda açılır. Sayfayı kaydırmanız gerekmez. Başka bir sekmeye geçip dönerseniz son açtığınız bölüm açık kalır.

Yazı girilen kutulara dokununca **Türkçe Q klavye** açılır. Kutu klavyenin altında kalacaksa bölüm yukarı kayar, klavye kapanınca yerine döner.

| Menü | Kart | Ne yapar |
|---|---|---|
| **İstasyon** | İstasyon ve DX cluster | Üst kartta çağrı işareti, lokatör, açılış ekranındaki ad soyad ve e-posta; alt kartta DX cluster sunucusu, portu, giriş çağrısı ve **Yeniden bağlan** düğmesi (kayıtlı ayarla bağlanır). Değişikliklerden sonra yeşil **Kaydet**'e basın: iki karttaki bütün alanları birlikte kaydeder. Bir alan hatalıysa hiçbiri kaydedilmez; ileti hatalı alanın adını söyler ve o kutu kırmızı çerçeveyle işaretlenir. Kaydetmeden başka bölüme geçerseniz yazdıklarınız durur. |
| **Ekran** | Ekran parlaklığı | %30–100. Ekranı yazılımla karartır; arka ışık bu kartta yalnız açılıp kapanabildiği için güç tüketimi değişmez. |
|  | Ekran koruyucu | Belirli bir süre dokunulmazsa arka ışığı gerçekten kapatır (güç tasarrufu). İsteğe bağlı gece aralığı. Kapalı ekrana ilk dokunuş yalnız ekranı açar, hiçbir düğmeye basmaz. |
|  | Otomatik gezinme | Sekmeler arasında belirli aralıkla kendiliğinden geçer. Ekrana dokununca 60 saniye bekler. |
| **Yayılım ve uydu** | Gray line haritası | Harita güncelleme aralığı (1–30 dk). |
|  | Uydu geçişleri | Gösterilecek gruplar, en düşük tepe açısı, hatırlatmanın kaç dakika önce geleceği. |
| **Wi-Fi** | Kayıtlı Wi-Fi ağları | En çok 10 ağ (liste 5 satır görünür, parmakla kaydırılır). Liste doluyken yeni ağ eklenirse en eski kayıt çıkar. Pano en güçlü sinyalli kayıtlı ağa bağlanır. Eski sürümden geçerken kayıtlı ağlar korunur. **Ağları tara** düğmesi çevredeki ağları gösterir (aşağıya bakın). Sağ üstte kayıtlı ağ sayısı yazar. |
| **APRS** | APRS-IS | Aç/kapat, dinleme ve alarm yarıçapı, tekrar alarm süresi, listeden düşme süresi, yalnız hareket edenler, kendi çağrınızı hariç tutma, passcode. |
| **Bildirim, takvim** | Bildirimler | Gece sessiz aralığı, şeridin yanıp sönmesi, deneme bildirimi. |
|  | Yarışma takvimi | Ne kadar ilerisinin gösterileceği (1 hafta – 3 ay), sekmenin Ajanda mı Liste mi açılacağı, yıldızlı yarışmaların ne zaman hatırlatılacağı (kapalı, 1 saat, 1 gün önce). Açılış görünümü pano yeniden başlayınca uygulanır. |
| **CAT, pil** | CAT (TS-480) | Telsiz bağlantısını açma, seri hız, bant dışı QSY uyarısı, bağlantı durumu. Pano telsize yayına geçme, güç ya da menü komutu göndermez. |
|  | Pil ölçümü | Yalnız pil gerilimi ölçmek için ek devre taktıysanız açın (bkz. 13. bölüm). |
| **Sistem** | Web paneli | Panelin adresi ve ayar şifresini değiştirme. Kutuyu boş bırakıp düğmeye basarsanız (onay sorulur) şifre kaldırılır: web paneli hiç şifre sormaz, ama yedekten ayar yükleme kapanır. |
|  | Durum | IP adresi, sinyal gücü, pano son açılışta neden yeniden başladı ("Son açılış": güç verildi, yazılımla yeniden başlatma, çökme, güç düşmesi...), kurulum portalını açma, yeniden başlatma. |

---

### Sahada: konumu telefondan alma

Evden uzaktayken panonun lokatörünü telefonunuzun konumuyla güncelleyebilirsiniz. Telefona uygulama kurmak gerekmez.

1. Panoyu ve telefonu aynı ağa bağlayın. Panoyu telefonun paylaştığı internete bağlamak da olur.
2. AYARLAR → İstasyon'da **Telefondan al** düğmesine basın. Ekrana kare kod gelir.
3. Kodu telefonun kamerasıyla okutup bağlantıyı açın, **Konumumu al**'a basın ve konum izni verin.
4. Açılan pano sayfasında **Panoya gönder**'e basın.

Üst çubukta yeni lokatör turuncu renkte ve **SAHADA** yazısıyla görünür (yer darsa yalnız turuncu lokatör). Hava durumu, uydu geçişleri, APRS çevresi, DX yönleri ve gün doğumu yeni konuma göre yenilenir. Ev lokatörünüz değişmez; eve gelince **Eve dön** düğmesine basın. Pano kapanıp açılsa da sahada kalır.

Kare kod 5 dakika ve tek kullanım için geçerlidir. Konumunuz yalnız panonuza gider. Pano konumun kendisini değil, ondan hesaplanan 6 karakterli lokatörü saklar; bu yüzden uzaklıklar birkaç kilometre farklı çıkabilir.

### Çevredeki Wi-Fi ağını ekleme

1. AYARLAR → **Wi-Fi** → **Ağları tara**. Birkaç saniye içinde ağlar, sinyali en güçlü olan üstte listelenir (en çok 20).
2. Eklemek istediğiniz ağa dokunun, şifresini yazın (**Göster** ile kontrol edebilirsiniz), **Kaydet**'e basın. Açık ağda şifre sorulmaz.
3. Yanında "kayıtlı" yazan bir ağa dokunup yeni şifre girerseniz eski şifrenin yerine geçer.

- Tarama sırasında internet bağlantısı birkaç saniye yavaşlayabilir; pano o anda bir ağa bağlanmaya çalışıyorsa deneme kesilip yeniden başlar.
- Kayıtlı ağ listesi doluysa (10) uyarı çıkar; önce listeden bir ağ silin.
- Ağ adında ekranın gösteremediği karakter (ör. emoji) varsa yerine `?` görünür; bağlantı bundan etkilenmez.

## 12. Web paneli

Pano ile aynı ağdaki bir bilgisayar ya da telefondan tarayıcıyla açabilirsiniz:

- `http://telsiz-panosu.local/` ya da
- `http://<panonun IP adresi>/` (IP, panonun ekranında AYARLAR → Sistem → Durum kartında yazar)

TAKVİM dışında ekrandaki sekmelerin hepsi burada da var (takvimin yalnız ayarları webdedir). Ek olarak uydu seçimi, APRS izleme listesi ve son bildirimler buradan yönetilir.

- Bilgileri görmek şifresizdir. **Ayar değiştirmek** için web şifresi gerekir (kullanıcı adı `admin`). Şifre gereken bir düğmeye bastığınızda sayfa şifreyi o anda küçük bir pencerede sorar; doğru girerseniz o tarayıcı sekmesi kapanana kadar bir daha sormaz.
- **Varsayılan web şifresini ilk kullanımda değiştirin:** web panelinde AYARLAR → **Şifre** bölümü (mevcut şifre, yeni şifre, yeni şifre tekrar, Güncelle).
- **Şifresiz kullanım:** yeni şifreyi boş bırakıp Güncelle'ye basarsanız (onay sorulur) şifre kaldırılır; artık hiçbir işlemde şifre sorulmaz. Bu durumda aynı ağdaki herkes ayarları değiştirebilir; yalnız güvendiğiniz ev ağında yapın. Şifre yokken **yedekten yükleme kapalıdır**; açmak için yeniden bir şifre (4–32 karakter) tanımlayın.
- AYARLAR → **Ayar yedeği**: "Yedek indir" ayarları bir dosyaya kaydeder (dosyada hiçbir şifre ve Wi-Fi bilgisi yoktur). "Yedekten yükle" ile aynı dosyayı geri yükleyebilirsiniz; pano her değeri kontrol eder, biri hatalıysa hiçbirini değiştirmez.
- AYARLAR → **Son açılışlar**: panonun son 5 açılışı ve nedeni. Kırmızı satır (çökme, bekçi zamanlayıcı, güç düşmesi) sık görülüyorsa besleme kablosunu ve adaptörü kontrol edin. Pano saati henüz bilmiyorsa zaman yerine "saat yok" yazar.
- AYARLAR kartında bir alan hatalıysa sayfa o kutuya kayar, kutuyu kırmızı çerçeveyle işaretler ve ileti alanın adını söyler.
- SAAT sekmesinde bir saate tıklamak, ekrandaki gibi yalnız o saati büyük gösterir (pano ekranı da aynı görünüme geçer); büyük saate tıklayınca iki saate dönülür. Bunun için şifre sorulmaz.
- APRS haritasını −/+ düğmeleri, fare tekerleği ya da telefonda iki parmakla yakınlaştırabilir, yakınken sürükleyerek kaydırabilirsiniz; "Sıfırla" ilk görünüme döner. Seçtiğiniz görünüm tarayıcıda hatırlanır (sayfayı yenileyince ya da yeniden açınca aynı yerden devam eder); AYARLAR'da APRS filtre yarıçapı değişirse ilk görünüme döner.
- AYARLAR → Kayıtlı Wi-Fi ağları → **Ağları tara**: çevredeki ağlar listelenir; birini "Seç"ince adı kutuya yazılır, yalnız şifresini girip "Ağ ekle"ye basarsınız.
- AYARLAR → **Yazılım güncelle (OTA)**: panoyu USB kablosu takmadan, Wi-Fi üzerinden güncelleyebilirsiniz. Size verilen `firmware.bin` dosyasını seçip "Yazılımı yükle"ye basın. Bunun için bir web şifresi tanımlı olmalıdır (şifre yokken kapalıdır). Yükleme sırasında pano ekranında ilerleme çubuğu görünür; **bitene kadar panonun gücünü kesmeyin.** Bitince pano kendiliğinden yeniden başlar. Yeni sürüm açılıp Wi-Fi'a bağlanamazsa, bir sonraki açılışta pano kendiliğinden eski sürüme döner. Yanlış dosya seçerseniz pano yüklemeyi reddeder, eski sürüm çalışmaya devam eder.
- APRS sekmesindeki **Mesajlar** tablosu, web şifresi tanımlıysa şifre ister ("Şifre gir" düğmesi); mesajlarınızı aynı ağdaki başkaları görmesin diye.
- Bağlantı şifrelenmemiştir (HTTP). Paneli yalnız güvendiğiniz ev ağında kullanın; modeminizden internete port açmayın.

---

## 13. Pil ile kullanım ve güvenlik

Kartın üzerinde tek hücre lityum pil (3,7 V Li-ion / LiPo) girişi ve şarj devresi vardır. Pano USB'den beslenirken pili de şarj eder.

**Mutlaka dikkat edin:**
- **Pil soketinin (+/−) yönü üreticiye göre değişebilir ve kartta ters bağlantı koruması yoktur.** Pili takmadan önce soketi ve fişi multimetreyle kontrol edin. Ters takılan pil kartı yakabilir.
- Yalnız **koruma devreli** (aşırı şarj, aşırı deşarj, kısa devre korumalı) tek hücre pil kullanın.
- Kart pili yaklaşık 580 mA ile şarj eder; 600 mAh'den küçük pil kullanmayın.
- Şişmiş, ısınan ya da ezilmiş pili kullanmayın. Şarjı gözetimsiz ve yanıcı yüzey üzerinde yapmayın.
- Kartta açma/kapama anahtarı yoktur; pil kablosuna bir anahtar eklemek iyi olur.

**Pil yüzdesi göstergesi** için kartın "Sensor AD" soketine iki dirençli bir gerilim bölücü bağlamak gerekir. Bağlantı şeması ve ayrıntılar README'nin "Pil gerilimi" bölümündedir. Bu devre takılı değilse AYARLAR → CAT, pil bölümünde pil ölçümünü kapalı bırakın.

**Telsiz istasyonu güvenliği (genel):**
- Fırtınada dış anteni telsizden ayırın ve topraklayın.
- Yüksek güçle yayın yaparken antenin yakınında durmayın.
- Panoyu verici antenine çok yakın koymayın; güçlü RF, dokunmatik ekranda ve Wi-Fi'de geçici bozulmalara yol açabilir.

---

## 14. Sık karşılaşılan durumlar

| Durum | Ne yapmalı |
|---|---|
| Ekran tamamen karanlık | Ekran koruyucu devrede olabilir: ekrana dokunun. Yine açılmıyorsa USB kablosunu çıkarıp takın. Yazılım yüklenirken kablo çekildiyse yazılımı yeniden yükleyin. |
| Saat yanlış ya da 1970 görünüyor | Pano henüz internete bağlanıp saati alamamıştır. Wi-Fi'yi kontrol edin. |
| `DXC` kırmızı | İnternet yok ya da cluster sunucusu kapalı. AYARLAR → İstasyon → "Yeniden bağlan". |
| `DXC LOGIN?` | Cluster çağrı işaretinizi kabul etmemiş olabilir. AYARLAR → İstasyon'da giriş çağrısını kontrol edin. |
| Hava durumu "Güncellenemedi" | Geçici bağlantı sorunu; pano birkaç dakika içinde yeniden dener. Son veri ekranda kalır. |
| Uydu listesi boş | Yörünge verileri açılıştan 1–2 dakika sonra gelir. AYARLAR → Yayılım ve uydu'da grupların açık olduğunu ve tepe açısı sınırının çok yüksek olmadığını kontrol edin. |
| APRS listesi boş | APRS-IS varsayılan kapalıdır; AYARLAR → APRS'ten açın. Yarıçapı büyütün. |
| Yarışma takvimi boş | İlk indirme Wi-Fi ve saat geldikten sonra yapılır. "Takvim alınamadı" yazıyorsa pano kendiliğinden yeniden dener. Süzgeç düğmelerini HEPSİ ve "Bant: hepsi" yapın. |
| Pano kendiliğinden yeniden başladı | AYARLAR → Sistem → Durum'da "Son açılış" satırına bakın. "Güç düşmesi" ya da "Güç verildi" sık görülüyorsa kabloyu/adaptörü değiştirin; "Çökme" görülüyorsa seri logu saklayıp bildirin. |
| Wi-Fi değişti | AYARLAR → Wi-Fi'den yeni ağı ekleyin ya da kurulum portalını açın. |

---

## 15. Küçük sözlük

| Terim | Anlamı |
|---|---|
| **AOS / LOS** | Uydunun ufukta görünmeye başladığı / kaybolduğu an |
| **APRS** | Konum ve kısa mesaj paylaşılan paket sistemi |
| **Beacon** | Yayılım durumunu izlemek için sürekli yayın yapan otomatik verici |
| **Contest** | Telsiz yarışması: belirli sürede en çok bağlantıyı kurma etkinliği |
| **CW** | Mors kodu ile yayın |
| **DX** | Uzak (genelde başka kıtadaki) istasyon ya da bağlantı |
| **DXpedition** | Nadir bir ülkeye ya da adaya yapılan geçici telsiz yayını gezisi |
| **Doppler kayması** | Uydu yaklaşıp uzaklaştıkça frekansın kayması |
| **FT8** | Çok zayıf sinyallerde bile çalışan, bilgisayarla yapılan dijital mod |
| **Gray line** | Gündüz ile gece arasındaki alacakaranlık kuşağı |
| **HF** | 3–30 MHz arası kısa dalga bantları (160–10 m) |
| **IARU** | Uluslararası Amatör Telsiz Birliği; bant planlarını hazırlar |
| **Lokatör** | Maidenhead konum kodu (ör. KN40GX) |
| **NTP** | Saati internetten ayarlayan protokol |
| **Pile-up** | Nadir bir istasyonu aynı anda çok sayıda telsizcinin çağırması |
| **QSO** | İki istasyon arasındaki bağlantı (görüşme) |
| **QSY** | Frekans değiştirme |
| **Spot** | DX cluster'da paylaşılan "şu istasyon şu frekansta duyuldu" bilgisi |
| **Split** | Bir frekansta yayın yapıp başka bir frekansta dinleme |
| **UTC** | Telsizcilikte kullanılan ortak dünya saati |
| **VHF / UHF** | 2 m (144 MHz) ve 70 cm (430 MHz) bantlarının bulunduğu üst frekanslar |

---

## Veri kaynakları

Pano şu ücretsiz kaynakları kullanır. Hepsine teşekkürler:

- **Open-Meteo** — hava durumu (CC BY 4.0, ticari olmayan kullanım)
- **hamqsl.com (N0NBH)** — güneş ve yayılım verisi
- **Celestrak** — uydu yörünge verileri (TLE)
- **contestclock.com** — yarışma takvimi (CC BY 4.0)
- **APRS-IS (aprs2.net)** — APRS verisi
- **DX cluster** — varsayılan sunucu dxc.ve7cc.net
- **Natural Earth** — dünya haritası (kamu malı)
- **OpenStreetMap** — APRS haritasının yolları, gölleri ve yer adları (© OpenStreetMap contributors, ODbL)

73, iyi yayınlar! — TA1KE
