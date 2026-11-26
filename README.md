# ESP32-S3 Akıllı Ev İzleme ve Kontrol Sistemi

ESP32-S3 tabanlı bu proje; TFT ekran, web arayüzü, çevresel sensör takibi, akıllı aydınlatma kontrolü ve gerçek zamanlı dış ortam hava durumu bilgilerini bir araya getiren modüler bir akıllı ev sistemidir.

Sistem, cihazla etkileşim kurmak için iki farklı arayüz sunar:

- **TFT Ekran:** Dokunmatik ekran üzerinden cihaz menülerinde gezinme ve önceden tanımlanmış şehirler arasından hava durumu konumu seçme.
- **Web Arayüzü:** Sensör verilerini izleme, aydınlatmayı kontrol etme, dünya genelindeki şehirleri arama ve hava durumu konumunu güncelleme.

## Özellikler

### 1. Çevresel Sensör Takibi
- Bağlı sensörlerden sıcaklık ve nem ölçümlerini görüntüleme.
- Dış ortam sıcaklığı ve nemini takip etme.
- Cihazın tarih ve saat bilgilerini görüntüleme.
- NTP üzerinden zaman senkronizasyonu.
- Web arayüzünde sıcaklık geçmişini grafik üzerinde görüntüleme.

### 2. Hava Durumu Bilgileri
- Open-Meteo API üzerinden güncel hava durumu bilgilerini alma.
- Open-Meteo Geocoding API üzerinden şehir koordinatlarını elde etme.
- Dış ortam sıcaklığı, nem ve rüzgâr hızını görüntüleme.
- IP tabanlı yaklaşık konum tespiti ile otomatik konum desteği.
- Enlem ve boylam bilgileriyle manuel şehir seçimi.
- Seçilen konumu ESP32 Preferences kullanarak kalıcı olarak saklama.

### 3. Konum Yönetimi

Hava durumu konumu iki farklı arayüz üzerinden yapılandırılabilir.

**TFT Ekran**

Aşağıdaki şehirler önceden tanımlanmıştır:

- İstanbul
- Ankara
- İzmir
- Bursa

Kullanıcı ayrıca otomatik konum modunu seçebilir veya farklı şehirleri aramak için web arayüzüne yönlendirilebilir.

**Web Arayüzü**

- Dünya genelindeki şehirleri isimlerine göre arama.
- Eşleşen şehirleri ülke ve bölge bilgileriyle listeleme.
- Arama sonuçlarından istenilen şehri seçme.
- Seçilen şehrin coğrafi koordinatlarını kullanarak cihazın hava durumu konumunu güncelleme.

Her iki arayüz de aynı Weather Manager modülünü kullanır. Böylece konum bilgisi ve hava durumu ayarları sistem genelinde tutarlı kalır.

### 4. Web Arayüzü
- Sensör verilerini düzenli olarak güncelleme.
- Dış ortam hava durumu bilgilerini görüntüleme.
- Aktif konumu ve koordinatlarını gösterme.
- Şehir arama ve konum seçme.
- Akıllı aydınlatmayı açma ve kapatma.
- Sıcaklık geçmişini grafik üzerinde görüntüleme.
- Cihaz bağlantı durumunu takip etme.
- Tarih ve saat bilgilerini görüntüleme.

### 5. Akıllı Aydınlatma
- Web arayüzü üzerinden aydınlatmayı kontrol etme.
- ESP32'ye açma ve kapatma komutları gönderme.
- Aydınlatmanın mevcut durumunu görüntüleme.

## Sistem Mimarisi

Proje; donanım işlemlerini, uygulama mantığını ve kullanıcı arayüzlerini birbirinden ayıran modüler bir mimariyle geliştirilmiştir.

```text
esp_env_controller (Workspace)
├── esp_env_controller/
│   ├── test/
│   ├── esp_env_controller.code-workspace
│   └── README.md
└── esp32_wifi/
    ├── .pio/
    ├── .vscode/
    ├── include/
    │   ├── config.h             # AP şifresi, zaman aşımı ve genel sabitler
    │   └── pins_config.h        # LCD arka aydınlatma (LCD_BL), dokunmatik ve donanım pinleri
    ├── lib/
    ├── src/
    │   ├── core/
    │   ├── display/
    │   │   ├── display_manager.cpp
    │   │   ├── display_manager.h
    │   │   └── LovyanGFX_Driver.h
    │   ├── network/
    │   │   ├── weather_providers/
    │   │   │   ├── mgm.cpp
    │   │   │   ├── mgm.h
    │   │   │   ├── open_meteo.cpp
    │   │   │   ├── open_meteo.h
    │   │   │   ├── open_weather.cpp
    │   │   │   ├── open_weather.h
    │   │   │   └── weather_provider.h
    │   │   ├── weather_manager.cpp
    │   │   ├── weather_manager.h
    │   │   ├── web_server.cpp
    │   │   ├── web_server.h
    │   │   ├── wifi_manager.cpp
    │   │   └── wifi_manager.h
    │   ├── sensor/
    │   └── main.cpp
    ├── test/
    ├── .gitignore
    └── platformio.ini
```

### Temel Modüller

| Modül | Sorumluluk |
|---|---|
| Main Application | Modülleri başlatır ve ana program döngüsünü yönetir. |
| WiFi Manager | WiFi bağlantısını yönetir. |
| Web Server | Web arayüzünü ve API endpoint'lerini sunar. |
| Weather Manager | Hava durumu sağlayıcılarını, konum bilgilerini ve güncellemeleri yönetir. |
| Open-Meteo Provider | Hava durumu verilerini alır. |
| Display Manager | TFT ekranları ve dokunmatik etkileşimleri yönetir. |
| Sensor Manager | Çevresel sensör ölçümlerini gerçekleştirir. |
| Device Manager | Cihaz seviyesindeki ortak işlevleri yönetir. |

## Hava Durumu Konum Yönetimi

Weather Manager, sistemdeki aktif konum bilgisinin tek bir kaynaktan yönetilmesini sağlar.

```text
        Kullanıcı Konum Seçer
                 |
        +--------+--------+
        |                 |
     TFT Ekran        Web Arayüzü
        |                 |
        +--------+--------+
                 |
          Weather Manager
                 |
          Preferences'a Kaydet
                 |
          Koordinatları Güncelle
                 |
          Hava Durumunu Al
                 |
          Ortak Verileri Güncelle
                 |
        +--------+--------+
        |                 |
     TFT Ekran        Web Arayüzü
```

### Konum Modları

| Mod | Açıklama |
|---|---|
| AUTO | IP tabanlı konum tespiti kullanılarak yaklaşık konum belirlenir. |
| MANUAL | Kullanıcının seçtiği şehir ve koordinatlar kullanılır. |

Manuel konum ayarları ESP32 Preferences kullanılarak saklanır ve cihaz yeniden başlatıldığında korunur.

## API Endpoint'leri

ESP32 Web Server aşağıdaki endpoint'leri sağlar.

| Metot | Endpoint | Açıklama |
|---|---|---|
| GET | `/` | Dashboard sayfasını sunar. |
| GET | `/setup` | WiFi kurulum sayfasını sunar. |
| POST | `/connect` | Cihazı WiFi ağına bağlar. |
| GET | `/status` | WiFi bağlantı durumunu döndürür. |
| GET | `/api/sensors` | Sensör, hava durumu ve cihaz verilerini döndürür. |
| POST | `/api/light/on` | Aydınlatmayı açar. |
| POST | `/api/light/off` | Aydınlatmayı kapatır. |
| GET | `/api/cities/search?q={city}` | Şehir araması gerçekleştirir. |
| POST | `/api/weather/location` | Hava durumu konumunu günceller. |

### Şehir Arama

Örnek istek:

```http
GET /api/cities/search?q=Berlin
```

Örnek yanıt:

```json
{
  "results": [
    {
      "name": "Berlin",
      "country": "Germany",
      "admin1": "State of Berlin",
      "latitude": 52.52437,
      "longitude": 13.41053
    }
  ]
}
```

Aynı isimde farklı ülke veya bölgelerde bulunan şehirler için birden fazla sonuç döndürülebilir.

### Hava Durumu Konumunu Güncelleme

Örnek istek:

```http
POST /api/weather/location
Content-Type: application/json
```

İstek gövdesi:

```json
{
  "city": "Berlin",
  "latitude": 52.52437,
  "longitude": 13.41053
}
```

Başarılı yanıt:

```json
{
  "success": true,
  "message": "Weather location updated."
}
```

## Kullanılan Harici Servisler

| Servis | Kullanım Amacı |
|---|---|
| Open-Meteo Forecast API | Güncel hava durumu verilerini almak. |
| Open-Meteo Geocoding API | Şehir aramak ve koordinatlarını elde etmek. |
| IP-API | IP adresi üzerinden yaklaşık konum tespiti yapmak. |
| NTP | Cihazın tarih ve saat senkronizasyonunu sağlamak. |

### Alınan Hava Durumu Verileri

Open-Meteo entegrasyonu aşağıdaki güncel hava durumu parametrelerini kullanır:

- Sıcaklık (`temperature_2m`)
- Bağıl nem (`relative_humidity_2m`)
- Rüzgâr hızı (`wind_speed_10m`)
- Hava durumu kodu (`weather_code`)

## Donanım Gereksinimleri

- ESP32-S3 geliştirme kartı
- Dokunmatik TFT ekran
- Uyumlu çevresel sensörler
- WiFi bağlantısı
- Uygulamaya bağlı olarak ek aydınlatma kontrol donanımı

**Not:** Sensör modelleri, ekran bağlantı pinleri ve kablolama detayları kullanılan gerçek donanım yapılandırmasına göre eklenmelidir.

## Yazılım Gereksinimleri

- Visual Studio Code
- PlatformIO IDE eklentisi
- PlatformIO Espressif32 platformu
- Arduino Framework
- Programlama ve seri haberleşme için USB bağlantısı

### Bağımlılıklar

Proje aşağıdaki PlatformIO kütüphanelerini kullanır:

```ini
lib_deps =
    lovyan03/LovyanGFX@1.2.25
    bblanchon/ArduinoJson@^7.0.0
```

## Kurulum ve Çalıştırma

### 1. Repoyu Klonlama

```bash
git clone <GITHUB_REPOSITORY_URL>
```

Proje dizinine geçin:

```bash
cd <PROJECT_DIRECTORY>
```

### 2. Projeyi Açma

Proje klasörünü Visual Studio Code üzerinden açın. PlatformIO IDE eklentisinin kurulu olduğundan emin olun.

### 3. PlatformIO Yapılandırması

Mevcut ESP32-S3 yapılandırması:

```ini
[env:esp32-s3-devkitc-1]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino

board_build.flash_mode = qio
board_upload.flash_size = 16MB
board_build.arduino.memory_type = qio_opi
board_build.psram_type = opi
board_build.partitions = default_16MB.csv

build_flags =
    -DBOARD_HAS_PSRAM
    -DARDUINO_USB_CDC_ON_BOOT=0
    -Isrc

monitor_speed = 115200
```

### 4. Derleme ve Firmware Yükleme

Projeyi derlemek için:

```bash
pio run
```

Firmware'i ESP32'ye yüklemek için:

```bash
pio run --target upload
```

Seri monitörü açmak için:

```bash
pio device monitor
```

ESP32-S3 kartınızın doğru seri portunun seçildiğinden emin olun.

### 5. WiFi Bağlantısı

1. ESP32-S3 kartını çalıştırın.
2. Cihazın WiFi kurulum sayfasını açın.
3. WiFi ağ bilgilerinizi girin.
4. Cihazın ağa bağlanmasını bekleyin.
5. ESP32'ye atanan IP adresini bir web tarayıcısında açın.

Cihaz ağa bağlandığında dashboard kullanılabilir hâle gelir.

## Güvenlik Notları

- WiFi şifrelerini, API anahtarlarını ve diğer gizli bilgileri GitHub reposuna yüklemeyin.
- Yerel yapılandırma dosyalarını ve kimlik bilgilerini `.gitignore` aracılığıyla sürüm kontrolü dışında tutun.
- Mevcut HTTPS prototipinde `WiFiClientSecure::setInsecure()` kullanıldığı için TLS sertifika doğrulaması devre dışıdır. Üretim ortamına geçmeden önce sertifika doğrulaması eklenmelidir.
- Web sunucusu şu anda yerel ağ üzerinde çalışmaktadır. Uygun kimlik doğrulama ve güvenlik önlemleri olmadan doğrudan internete açılmamalıdır.

## Gelecekte Eklenmesi Planlanan Özellikler

- Farklı odalarda bulunan birden fazla akıllı cihazın desteklenmesi.
- Merkezi cihaz keşif ve yönetim mekanizması.
- Her oda için bağımsız aydınlatma kontrolü.
- Yeni sensör türlerinin sisteme eklenmesi.
- Hava durumu sağlayıcılarının daha esnek yönetilmesi.
- Web arayüzüne kimlik doğrulama ve erişim kontrolü eklenmesi.
- Daha gelişmiş otomasyon senaryolarının oluşturulması.
