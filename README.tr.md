[English](README.md) | **Türkçe**

# BMW F20 (N13) – Motor Suyu ve Yağ Sıcaklığı Göstergesi

BMW F20'nin gösterge panelinde yağ sıcaklığı yok. Bu proje, WiFi'li bir ELM327 OBD adaptörü (V-Gate / V-LINK) üzerinden motor suyu sıcaklığını, yağ sıcaklığını ve akü voltajını okuyup 1,28" yuvarlak bir ekranda gösteren, ESP32-C3 tabanlı küçük bir cihazdır. Kasa 3D yazıcıyla basıldı, araç çakmak soketinden beslenir.

![Araçta çalışan cihaz](docs/arac_ici.jpg)

▶ **Tanıtım videosu:** https://youtu.be/HbCTfbEP7pc

> **Uyarı:** bu, resmi olmayan bir hobi projesidir ve hiçbir garanti verilmeden, olduğu gibi paylaşılır. Aracının tanılama hattıyla konuşur, aracın elektriğinden beslenir ve sürerken dikkatini dağıtabilecek bir ekranı vardır. Bir güvenlik cihazı **değildir**. Her şey kendi sorumluluğundadır. Yapmadan ya da kullanmadan önce [Sorumluluk ve sınırlar](#sorumluluk-ve-sınırlar) bölümünü oku.

## Nasıl çalışır?

1. ESP32-C3, adaptörün WiFi ağına (`V-LINK`) bağlanır, `192.168.0.10:35000` adresiyle TCP üzerinden konuşur.
2. Su sıcaklığı standart OBD-II PID ile, yağ sıcaklığı BMW'ye özel tanılama sorgusuyla okunur (ECU 18, DID `DA25`). Akü voltajı da okunur.
3. Değerler yuvarlak ekranda iki yay ve büyük rakamlarla çizilir. İsteğe bağlı olarak ESP32 kendi WiFi ağını da açar ve telefondan web gösterge sayfası sunar (varsayılan: kapalı).

Yağ sıcaklığı sorgusu **N13 motorlu F20'de test edildi**. Başka motor veya model için doğrulanmadı.

## Donanım

| Parça | Not |
|---|---|
| ESP32-C3 SuperMini | Ana denetleyici |
| GC9A01, 1,28" yuvarlak SPI ekran (240×240) | Modülde CS ve arka ışık pini yok, CS bağlanmaz |
| WiFi ELM327 OBD adaptörü (V-Gate / V-LINK) | Araçta takılı kalır |
| 12 V → 5 V dönüştürücü (MP1584 veya araç USB şarjı) | Çakmak soketinden besleme. Korumalı (sigortalı), kaliteli olanı kullan |
| 3D baskı kasa | `case/` ve Releases |

### Ekran bağlantısı

| Ekran | ESP32-C3 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SCL | GPIO4 |
| SDA | GPIO6 |
| DC | GPIO7 |
| RST | GPIO5 |
| CS | Bağlı değil |

**GPIO3 ile GND** arasına bir buton bağlanır: kısa basış = sonraki tema, uzun basış = renk teması (yeşil ↔ turuncu).

![Gösterge temaları (bilgisayarda çizilmiş önizleme)](docs/temalar_onizleme.png)

10 gösterge teması, "BMW" yazılı kısa bir açılış ekranı (logo ya da grafik yok), su ≥ 118 °C veya yağ ≥ 120 °C olunca kırmızı alarm.

> **Durum:** yazılım (OBD okuması, 10 tema, buton) ve kasa yapıldı, takıldı ve yapımcının F20'sinde (N13) sorunsuz kullanılıyor. Açılış ekranı "BMW" yazısını gösterir (önceki logo animasyonunun yerine geçti). Bu tek araç ve tek adaptördür; başka araç, motor ya da adaptörde sonuç garanti edilmez. Karşılaştığın sorunları lütfen bildir.

## Yazılım kurulumu

1. Arduino IDE'ye **ESP32 kart paketini** (3.x) kur, kart olarak ESP32C3 Dev Module seç. Tools → Partition Scheme: **"Huge APP (3MB No OTA/1MB SPIFFS)"** önerilir (açılış animasyonu kaldırıldığı için program küçüldü, varsayılan düzen de sığabilir, denenmedi).
2. **GFX Library for Arduino** kütüphanesini kur. Başka kütüphane gerekmez (yazı tipi `ekran_font.h` içinde).
3. `firmware/f20_obd_gauge/` klasörünü aç, `f20_obd_gauge.ino` dosyasını yükle.
4. Gerekirse ayarlar `.ino` dosyasının başında: `OBD_SSID`, `AP_ENABLED`, `AP_PASS`.

Ekran bozuk görünürse `ekran_gauge.h` içindeki `DSP_SPI_HZ` değerini `10000000`'a düşür. İlk ekran testi için `firmware/ekran_testi/` kullanılabilir.

### Isı yönetimi

ESP32-C3 kapalı bir kasada ısınabilir. Aşağıdakiler cihazı arabada ılık tutuyor:
- İşlemci 80 MHz (`setCpuFrequencyMhz(80)`)
- WiFi gücü 7 dBm, `WiFi.setSleep(true)`
- Kendi WiFi ağını yayınlamamak (`AP_ENABLED = false`, yalnızca istemci modu)

## Kasa

Güncel kasa (v4) iki parçadır: ön gövde ve USB-A tutucusu ile tek parça arka kapak (yatay USB-C yuvası, buton cebi). Görseller `case/images/` içinde, STL dosyaları **Releases** bölümünde (dosyalar GitHub'ın dosya sınırından büyük). Gövdenin parametrik kaynağı `case/source/` içindedir. Ayrıntılar için [case/README.tr.md](case/README.tr.md).

## Süreçte öğrendiklerim

- İlk baskıda ekran yuvası küçük çıktı, ekranı zorlayınca zarar verdim. Sonraki baskıda yuvayı ölçüye göre büyüttüm ve 0,1 mm toleransla oturdu.
- Isı sorunu yazılımla çözüldü: hız, WiFi gücü ve AP kapatma.
- Kapak tırnak yuvaları baskıda dar çıktı, kapak yine de kapanıyor ama sıkı tutmuyor. v4 kasa, v3'ün yeniden tasarımıdır. Basıldı ve yapımcının aracında (kapak tırnağı, buton pimi ve USB-C yuvası dahil) sorunsuz kullanılıyor.

## Sorumluluk ve sınırlar

**Projeyi yapmadan ve kullanmadan önce lütfen bunu oku.** Bu, kişisel bir hobi projesidir ve olduğu gibi, hiçbir garanti verilmeden paylaşılır (bkz. [LICENSE](LICENSE)). Yapımı, takılması ve kullanımı tamamen senin kendi riskin ve sorumluluğundadır.

### Güvenlik
- **Sürüş:** Sürerken göstergeye bakmak dikkatini dağıtabilir. Kurulumu araç dururken yap, yalnızca güvenli olduğunda kısa bak ve bulunduğun yerin trafik kurallarına uy. Bazı yerlerde sürücünün görüş alanındaki ekranlar kısıtlanmıştır.
- **Yerleşim:** Cihazı görüşünü, pedalları ya da kumandaları engelleyecek yere veya hava yastığı açılma bölgesine koyma. Ani frenleme ya da kazada yerinden çıkıp kabinde savrulmayacak şekilde sağlam sabitle.
- **Aracın kendi uyarıları önceliklidir.** Bu, resmi olmayan ek bir göstergedir; gösterge panelinin ya da uyarı lambalarının yerine geçmez. Değerler bilgi amaçlıdır, yanlış, gecikmiş ya da eksik olabilir. Alarm sınırları (su ≥ 118 °C, yağ ≥ 120 °C) yapımcının kendi seçimidir, üretici değeri değildir. Aracının kullanım kılavuzuna bak ve motorunu korumak için bu cihaza güvenme.

### Araç ve tanılama
- Yazılım, OBD adaptörü üzerinden aracın tanılama hattıyla konuşur. Yanlış ya da uygun olmayan bir komut **aracın davranışını değiştirebilir veya arıza oluşturabilir**. Yerleşik test sayfasında (`/test`) elle komut kutusu vardır. Yalnızca ne yaptığını bildiğin komutları gönder. Sürüş sırasında kullanma. Kodlama, yazma ya da sıfırlama komutları gönderme.
- Yağ sıcaklığı sorgusu (ECU 18, DID `DA25`) **yalnızca N13 motorlu bir F20'de test edildi**. Başka motor ya da modelde doğrulanmadı, yanlış değer verebilir ya da yanıtsız kalabilir. Gösterilen değerlerin doğruluğu bir referans aletle karşılaştırılmadı.
- Aracına cihaz bağlamak ya da değişiklik yapmak garantini, sigortanı veya muayene durumunu etkileyebilir. Kendi durumun için bunu kontrol et.

### Güvenlik (siber) ve gizlilik
- Çoğu WiFi'li ELM327 adaptörü (V-Gate / V-LINK dahil) **şifresiz, açık bir ağ** kurar. WiFi menzilindeki herkes adaptöre bağlanıp araca komut gönderebilir. ESP32 de o ağdaki adresinde bir web sayfası sunar ve o sayfada da giriş yoktur. Adaptörü gerekmedikçe çıkarılı tut, adaptör izin veriyorsa WiFi ayarlarını değiştir ve yabancıların erişebileceği şekilde bırakma.
- `AP_ENABLED = true` yaparsan (cihaz kendi WiFi ağını açar) `AP_PASS` alanına kendi güçlü şifreni yaz. Varsayılan şifre bilerek bırakılmadı.
- Kod internete bağlanmaz, veri toplamaz ve göndermez. Değerler cihazda kalır.

### Elektrik ve ısı
- Cihaz, aracın 12 V soketinden 12 V → 5 V dönüştürücü ile beslenir. Kaliteli, korumalı (sigortalı) bir dönüştürücü ya da araç USB şarjı kullan; araç kablolarına asla korumasız bağlama. Arızalı dönüştürücü, kısa devre ya da kötü lehim ısınmaya veya yangına yol açabilir.
- Aracına bağlı olarak 12 V soketi kontak kapalıyken de enerjili kalabilir. O durumda cihaz ve adaptör akım çekmeye devam eder ve aküyü boşaltabilir. Araç uzun süre duracaksa ikisini de çıkar.
- Kapalı kasadaki elektronik ısınır. Güneşte kalan sıcak bir arabada **PLA yumuşayıp şekil bozabilir**; kasa için PETG ya da ASA daha güvenlidir. Havalandırma yarıklarını kapatma. Yazılım ısıyı sınırlar (80 MHz, düşük WiFi gücü) ama bu yalnızca yapımcı tarafından tek bir araçta denendi.

### Proje durumu
- Her şey yalnızca yapımcının tek F20'sinde (N13) ve tek bir V-Gate adaptörüyle denendi. Orada sorunsuz çalışıyor, ama başka araç, motor, adaptör ya da ESP32 kartları denenmedi.
- v4 kasa basıldı ve yapımcının aracında sorunsuz kullanılıyor. Bu tek yazıcı, tek araç ve tek baskı ayarıdır; kendi yazıcında ölçüleri kontrol et ve deneme montajı yap.

### Sorumluluk ve markalar
- Bu projenin yapımı, takılması ya da kullanımından veya belge ve koddaki hatalardan doğan araç, adaptör, ekran, diğer ekipman, veri, garanti ya da sigorta kaybı, yaralanma veya başka herhangi bir zarar için yapımcı sorumlu değildir.
- BMW, Bayerische Motoren Werke AG'nin tescilli markasıdır. V-Gate, V-LINK, ELM327, ESP32, Arduino, Inter ve diğer adlar sahiplerine aittir. Bu bağımsız bir projedir; bunların hiçbiriyle bağlantısı yoktur, onaylanmamış ya da desteklenmemiştir. Adlar yalnızca projenin neyle çalıştığını belirtmek için kullanılmıştır.

## Lisans

MIT, bkz. [LICENSE](LICENSE). Ekran yazı tipi olarak Inter (SIL Open Font License) kullanılmıştır, bkz. [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
