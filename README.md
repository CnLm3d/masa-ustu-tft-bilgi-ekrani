# ESP32 DeskHub v5.7.0 — Dokunmatik TFT Bilgi İstasyonu, MP3 İnternet Radyosu, CYD 2.8" & WLED

<p align="center">
  <img src="https://img.shields.io/badge/Platform-ESP32%20%7C%20ESP32--C3-00979D?style=for-the-badge&logo=espressif" alt="ESP32">
  <img src="https://img.shields.io/badge/Display-2.4%22%20%7C%202.8%22%20CYD%20%7C%204%22%20Waveshare-3893FF?style=for-the-badge" alt="Display">
  <img src="https://img.shields.io/badge/Radio-PCM5102A%20%7C%20CYD%20DAC%20MP3-1DB954?style=for-the-badge" alt="Radio">
  <img src="https://img.shields.io/badge/LED-WS2812B%20(1--60)%20%2B%2016%20WLED-FFA400?style=for-the-badge" alt="LED">
  <img src="https://img.shields.io/badge/OTA-Wi--Fi%20%26%20GitHub%20OTA%20v5.7.0-2DD264?style=for-the-badge" alt="OTA">
</p>

**2.4" 320×240 (`TJCTM24024-SPI` ILI9341)**, **2.8" CYD (`ESP32-2432S028R` tek micro-USB)** ve **Waveshare 4" 480×320 (`RPi LCD (A)` ILI9486 + XPT2046)** dokunmatik ekranlar, **MP3 İnternet Radyosu**, **1–60 adet WS2812B / WLED efektli LED**, **Wi-Fi OTA güncelleme** ve **Aydınlık / Karanlık tema** destekli masaüstü bilgi ve ses istasyonu.

> 🌐 **[İnteraktif Wiki, Adım Adım Devre Kurulum Animasyonu & Tek Tıkla USB Web Flasher → `cnlm3d.github.io/masa-ustu-tft-bilgi-ekrani`](https://cnlm3d.github.io/masa-ustu-tft-bilgi-ekrani/)**
> Tarayıcıdan (Chrome/Edge) derleme yapmadan doğrudan USB üzerinden firmware yükleyebilir ve adım adım kablolama animasyonunu inceleyebilirsiniz.

![ESP32 DeskHub v5.0.1 Gerçek Donanım Galerisi](docs/media/v5_real_hardware_gallery.png)

---

## Canlı Animasyonlar (GIF)

| Yaprak Saat (3D Gölgeli Dönüş) | Mario Saat (Dakika Zıplama & Kutu Vuruşu) | Tetris Saat (Yalnızca Değişen Hane Düşer) |
|:---:|:---:|:---:|
| ![Yaprak Saat Animasyonu](docs/media/anim_flip_clock.gif) | ![Mario Saat Animasyonu](docs/media/anim_mario_clock.gif) | ![Tetris Saat Animasyonu](docs/media/anim_tetris_clock.gif) |

---

## Özellikler

### 7 Farklı Saat Teması
1. **Yaprak Saat (Flip Clock):** Her dakika/saat değişiminde 3D gölgeli mekanik yaprak dönme animasyonu, Türkçe tarih, alt hava özeti ve 60 sn ilerleme barı.
2. **Nixie Tüp Saat (IN-18):** Üst cam mühür ucu, cam yansımaları, anod kafesi ve ince tel-filament neon parlama.
3. **Dijital 7-Segment LED:** Saniyeli yüksek kontrastlı göstergeler (Aydınlık modda klasik Casio-LCD stili).
4. **Analog Rolex (Submariner):** Zümrüt-siyah/lacivert kadran, Mercedes akrep, büyüteçli tarih penceresi ve sağda dijital özet paneli.
5. **Analog Patek Philippe (Nautilus):** Sekizgen çelik kasa, yatay şeritli kadran ve 6 yönünde ay evresi alt kadranı.
6. **Mario Saat:** Orijinal 16×16 NES Mario piksel karakteri ve 42×42 `?` blokları; dakika başı zıplayarak kutuya vurur.
7. **Tetris Saat:** Sabit rakamlar yerinde kalır; sadece değişen hanenin tetromino blokları düşerek rakamı oluşturur.

![7 Saat Teması](docs/media/clock_themes_all.png)

<details>
<summary>2× Yakın Detay Görseli (Nixie, Mario Bekleme/Vuruş ve Tetris)</summary>

![Yenilenen Saat Temaları Detay](docs/media/refined_themes_detail.png)

</details>

---

### v5.7.0 Yenilikleri: 15 Dakikada Bir 45+45 sn Otomatik Döngü

- **Akıllı Döngü Zamanlaması:** `45sn Döngü` açıkken cihaz **15 dakika** boyunca `Saat` ekranında bekler, ardından **1 kez `Hava` (45 sn) → `Piyasa` (45 sn)** turu atıp `Saat` ekranına döner ve yeni 15 dakikalık sayacı başlatır. Menü düğmesi yerinde bırakılmıştır.

### v5.6.0 Yenilikleri: CYD Dahili LDR Otomatik Parlaklık & Karanlıkta Gece Modu

- **Dahili LDR Sensörü (`GPIO 34` → `GPIO 21` PWM):** CYD 2.8" üzerindeki ışık sensörünü `250 ms` aralıkla EMA filtreleyerek ekran arka ışığını oda ışığına göre yumuşak rampa (`30 ms`) ile otomatik ayarlar.
- **Karanlıkta Otomatik Gece Modu & Web UI Kontrolü:** Ayarlar'dan tek dokunuşla `Işık: Oto / Sabit`, Web UI'dan ise **Oto Parlaklık**, **Karanlıkta Gece Modu**, **Min/Max %** limitleri ve canlı ortam ışığı yüzdesi yönetilir.

### v5.5.0 Yenilikleri: Dünya Saatleri Yerleşim İyileştirmesi

- **Dünya Saatleri Taşma Düzeltmesi:** Şehir adları (`fitUtf8Width`), `42pt` saat rakamları ve alttaki `Bugün/Yarın • UTC+...` satırı şeffaf `L_BASELINE` hizalama ve `84 px` kart yüksekliğiyle çerçeve dışına taşmayacak şekilde yenilendi.

### v5.4.0 Yenilikleri: Cihaz İçi GitHub Güncelleme Kontrolü & Doğrudan HTTPS OTA

- **Otomatik & Manuel GitHub Sürüm Kontrolü:** Cihaz Wi-Fi bağlantısından sonra ve **Ayarlar → Yazılım Güncelleme Kontrolü** üzerinden GitHub `releases/latest` sürümünü denetler.
- **Onay / Atla Penceresi:** Yeni sürüm algılandığında ekranda **`vX.Y.Z → vA.B.C`** onay kutusu açılır; **`[Güncelle]`** kartınıza uygun `*_OTA.bin` imajını doğrudan HTTPS üzerinden indirip yükler, **`[Atla]`** ise NVS'e kaydeder.
- **Titreşimsiz OTA İlerleme Ekranı:** Yükleme sırasında yalnızca yüzde metni ve bar güncellenir.

### v5.3.0 Yenilikleri: 3B Uzayda Birleşen CnLm3D Açılış Ekranı

- **Gerçek Zamanlı 3B Uzay Açılış Animasyonu:** `cnlm3d logo.blend` dosyasından çıkarılan 9 bağımsız 3B parça (`438` köşe, `844` üçgen) derin uzay yıldız alanı içinde dönerek uçuşur, ekranın ortasında kilitlenip camgöbeği şok dalgası ve dinamik **`ESP32 DeskHub v5.3.0`** versiyon yazısıyla açılır.

![CnLm3D 3B Açılış Animasyonu](docs/media/anim_cnlm3d_splash.gif)

### v5.2.0 Yenilikleri: 3 Animasyonlu Hava Stili, 24 Saatlik Tahmin & Piyasa Düzeltmesi

- **3 Seçilebilir Canlı Animasyonlu Hava Durumu Stili (Aydınlık & Karanlık):** Üst bardaki `Stil` veya Web UI üzerinden `0: Gökyüzü Atmosferi`, `1: Neon İstasyon` ve `2: Canlı Manzara` temaları arasında anında geçiş (`TFT_eSprite` ile titreşimsiz canlı güneş ışını, yıldız, bulut, yağmur, kar ve şimşek animasyonları).
- **24 Saatlik Saatlik Tahmin & `< Geri` Butonu:** Hava durumu ana kartına (Bugün) veya alt gün kutularına (`Yarın`, +2, +3) dokunarak saatlik sıcaklık grafiği, yağış olasılığı barları, 8 adet 3 saatlik kart ve `< Geri` / `< Önceki` / `Sonraki >` navigasyonlu alt sayfayı açar.
- **45 sn Otomatik Döngüde Üst Bar Saat Rozeti:** `45sn Döngü` açıkken Hava ve Piyasa sayfalarının sol üst barında canlı `SS:DD` saat rozeti görünür.
- **Piyasa Satır Yerleşimi İyileştirmesi:** `"TCMB Satış"` alt satır taşması düzeltildi (`34 px` satır yüksekliği ve hizalı düzen).

### v5.1.0 Yenilikleri: CYD 2.8", Wi-Fi Tarama Portalı, 81 İl & 16 WLED Efekti

- **CYD (`ESP32-2432S028R`) 2.8" Tek USB Desteği:** Ayrı `VSPI` XPT2046 dokunmatik (`GPIO 25/39/32/33/36`), `ILI9341_2_DRIVER` HSPI ekran + PWM arka ışık (`GPIO 21`), active-LOW dahili RGB LED (`GPIO 4/16/17`) ve `GPIO 26` dahili 8-bit `dac_continuous` hoparlör çıkışı.
- **Wi-Fi Kurulum Portalında Ağ Listesi (`/api/scan`):** Çevredeki Wi-Fi ağları sinyal sırasıyla taranıp tek tıkla seçilir.
- **Türkiye 81 İl + İsteğe Bağlı Koordinat (`/api/cities`):** Tüm 81 il koordinatlarıyla gömülüdür; Enlem/Boylam boş bırakılabilir.
- **Ayarlar Menüsünde Ağ & IP Kartı + Üst Bar Batarya:** Bağlı SSID, `dBm`, yerel `IP`, `deskhub.local` ve `GPIO 35` (`100k/100k` bölücü) batarya `%` göstergesi (pil yoksa `USB` gösterir).
- **Web UI'da Dinamik LED Sayısı (`1–60`) & 16 WLED Efekti:** Çıkış pini seçimi (`Dahili RGB`, `GPIO 27`, `GPIO 22`, `GPIO 4`), hız/parlaklık kontrolü ve `Solid`, `Breathe`, `Rainbow`, `Rainbow Cycle`, `Colorwipe`, `Scanner`, `Comet`, `Theater Chase`, `Fire 2012`, `Twinkle`, `Meteor`, `Aurora`, `Strobe`, `Radio VU`, `Gece Amber`, `Otomatik`.

### v5.0.1 Akıllı Özellikler: İnternet Radyosu, 5× WS2812B LED & Sürgülü Arayüz

- **İnternet Radyosu (`PCM5102A` I2S + `libhelix` MP3):**
  - HTTP/HTTPS canlı MP3 (`audio/mpeg`) yayın çalma, **ICY şarkı/program bilgisi (`StreamTitle`)** ve 16 segment canlı stereo VU metre.
  - **8 canlı test edilmiş varsayılan kanal** (`JoyTürk`, `Süper FM`, `Metro FM`, `JoyTürk Akustik`, `Virgin Radio TR`, `Power Love`, `SomaFM Groove`, `Radio Paradise`).
  - **Web UI (`http://deskhub.local`)** üzerinden **16 kanala kadar** kendi MP3 linklerinizi ekleme, silme ve tek tıkla çalma (NVS kalıcı hafıza).
  - Radyo çalarken ses kesilmesini önlemek için arka plan HTTPS güncellemeleri otomatik duraklatılır.
- **5× Adreslenebilir LED Durum Çubuğu (`WS2812B` · RMT Donanım Sürücüsü):**
  - **Saat Ekranı:** Saniyede 1 kez (`1000 ms`) yumuşak nefes alma efekti.
  - **Hava Durumu Sayfası:** Güneşli (sıcak sarı ışıltı / gece ay mavisi), Bulutlu/Sisli (kayan buz mavisi dalga), Yağmur (koyu mavi üstünde düşen cyan damlalar), Kar (parıldayan kar taneleri), Fırtına (mor bulut + ani beyaz şimşek).
  - **Piyasa Sayfası:** `USD/TRY`, `EUR/TRY`, `GBP/TRY`, `Gram Altın` ve `Ons Altın` satırları sırayla (`2.5 sn`) veya dokunarak vurgulanır; aktif satır artışta **soldan sağa Yeşil dalga**, düşüşte **sağdan sola Kırmızı dalga** üretir.
  - **Alarm Çalıyor:** 5 LED yüksek dikkat **Şimşek efekti** + PCM5102A zil melodisi.
  - **Odak / Geri Sayım (Pomodoro):** Kalan süreye göre `5→1` kademeli bar (`Yeşil → Amber → Kırmızı`), mola modunda nefes alan mavi.
  - **Radyo Çalıyor:** Gerçek zamanlı 5 LED VU seviye çubuğu.
  - **Gece Modu:** Tüm 5 LED aynı anda yanarak `4 sn` periyotta göz yormayan kısık sıcak Amber nefes efekti.
  - **Wi-Fi / OTA:** Bağlantı kopuksa sarı tarama; Wi-Fi OTA yüklenirken mavi ilerleme barı.
- **Altta İnteraktif 9 Sayfalık Sürgü:** `Saat • Hava • Piyasa • Dünya • Alarm • Haber • Odak • Radyo • Menü` arasında parmakla sürükleyip bırakarak anında geçiş.
- **Aydınlık & Karanlık Tema:** TN `ILI9341` LCD için kalibre edilmiş yüksek kontrastlı Aydınlık tema ve Karanlık tema (NVS kalıcı).
- **45 sn Otomatik Döngü:** Ana Menü veya Web UI'dan açılarak `Saat → Hava → Piyasa` arasında her 45 saniyede bir döner.
- **Kablosuz Wi-Fi OTA Güncelleme:** Web UI (`/api/ota`) üzerinden `.bin` yükleme ve PlatformIO `ArduinoOTA` desteği.
- **Diğer Sayfalar:** Open-Meteo 3 günlük Hava Durumu, TCMB/Altın Piyasa, 4 Dünya Şehri, 3 Bağımsız Alarm (`Her Gün / Hafta İçi / Hafta Sonu`, `5 dk Ertele`), Google Haberler TR RSS (`Gündem, Teknoloji, Ekonomi, Bilim, Spor`) ve Pomodoro (`25/5` – `50/10`).

![v5.0 TFT Radyo Karanlık/Aydınlık & 5-LED Önizleme](docs/media/v5_tft_radio_screens.png)

![Tüm Menüler ve Bilgi Sayfaları](docs/media/menus_all.png)

---

### Dahili Web Kontrol Paneli (`http://deskhub.local`)

ESP32 Wi-Fi'a bağlandığında `http://deskhub.local` (veya cihazın yerel IP adresi) üzerinden açılan Aydınlık/Karanlık uyumlu kontrol paneli:
- **İnternet Radyosu:** Canlı parça takibi, çal/durdur, ses slider'ı (`%0–100`), **16 kanala kadar özel MP3 kanal ekleme/silme**
- **5× WS2812B LED Kontrolü:** Aç/Kapat, Mod seçimi (`Otomatik`, `Radyo VU`, `Sabit Renk`, `Gece Amber`, `Kapalı`), Parlaklık limiti (`%10–80`), Renk seçici ve **Gökkuşağı Testi**
- **Sistem & Ekran:** 7 saat teması, 11 sayfa yönlendirme, Aydınlık/Karanlık tema, 45 sn döngü, 3 alarm, şehir/koordinat, haber kategorisi, 4 dünya şehri, Gece Modu, ekran döndürme (`0° / 180°`) ve tarayıcıdan **Wi-Fi OTA (`.bin`) güncelleme**

![Web UI v5.0 Radyo ve LED Paneli](docs/media/v5_webui_radio_led.png)

---

## Sistem Mimarisi

```mermaid
flowchart LR
    subgraph Core0["ESP32 Core 0 (Ağ & Ses Görevleri)"]
        NTP["NTP (pool.ntp.org)"]
        WX["Open-Meteo HTTPS"]
        MK["TCMB XML + Altın API"]
        RSS["Google News TR RSS"]
        RAD["MP3 Radyo + ICY\n(libhelix → I2S PCM5102A)"]
    end
    subgraph Core1["ESP32 Core 1 (UI, LED & Web)"]
        TOUCH["XPT2046 Dokunmatik\n(Dokunma + Sürgü)"]
        TFT["ILI9341 / ILI9486\n(7 Saat + 9 Menü)"]
        LED["5× WS2812B RMT\n(25ms Durum Motoru)"]
        WEB["WebServer + Wi-Fi OTA\n(deskhub.local)"]
        NVS["Preferences (NVS)\nKanal & Ayar Hafızası"]
    end
    Core0 -->|Mutex Korumalı Veri| Core1
    TOUCH --> TFT
    WEB -->|WebAction Kuyruğu| Core1
    WEB --> NVS
```

---

## Donanım Bağlantı Şeması

![Adım Adım Devre Kurulum Animasyonu](docs/media/circuit_assembly_anim.gif)

![Donanım Bağlantı Şeması ve 5-LED Durum Haritası](docs/media/v5_wiring_and_led_map.png)

### 2.8" CYD (`ESP32-2432S028R` Tek Micro-USB — `cyd_2432s028r`)

| CYD Birimi | ESP32 Pinleri | Açıklama |
|---|---|---|
| `ILI9341 TFT (HSPI)` | `MOSI=13, MISO=12, SCK=14, CS=15, DC=2, BL=21` | Dahili 2.8" ekran + PWM arka ışık |
| `XPT2046 Touch (VSPI)` | `CLK=25, MISO=39, MOSI=32, CS=33, IRQ=36` | Ayrı SPI hattı + 4 köşe kalibrasyon |
| `Dahili RGB LED / Harici WS2812B` | `R=4, G=16, B=17` (active-LOW) / `GPIO 27` (`CN1`) | Web UI'dan seçilebilir |
| `Dahili Hoparlör (DAC)` | `GPIO 26` (`dac_continuous`) | MP3 radyo + alarm melodisi |
| `Opsiyonel Batarya ADC` | `GPIO 35` (`P3`, `100kΩ + 100kΩ` bölücü) | Pil yoksa üst barda `USB` gösterir |

### 2.4" TFT (`TJCTM24024-SPI` ILI9341) & Ortak Pinler

| Ekran Pini | ESP32 DevKit (`esp32dev`) | ESP32-C3 Mini (`esp32c3`) | Açıklama |
|---|---|---|---|
| `VCC` | **5V (VIN)** | **5V (VBUS)** | Kart arkasındaki `U1` (3.3V regülatör) için 5V |
| `GND` | `GND` | `GND` | Ortak şase |
| `CS` / `RESET` / `DC` | `GPIO 5` / `17` / `16` | `GPIO 7` / `3` / `2` | TFT kontrol pinleri |
| `MOSI` / `MISO` / `SCK` | `GPIO 23` / `19` / `18` | `GPIO 6` / `5` / `4` | Paylaşılan SPI hattı (TFT + Touch) |
| `LED` | **3.3V** | **3.3V** | Arka ışık |
| `T_CS` | `GPIO 27` | `GPIO 10` | XPT2046 Dokunmatik Chip Select |

### Waveshare 4" RPi LCD (A) `480×320 ILI9486` (`esp32dev_4inch`)

| Waveshare 26-Pin | Sinyal | ESP32 DevKit (`esp32dev_4inch`) |
|---|---|---|
| Pin `1 / 17` (`3.3V`) / Pin `2 / 4` (`5V`) | Besleme | `3.3V` / `5V` |
| Pin `6 / 9 / 14 / 20 / 25` | `GND` | `GND` |
| Pin `18 / 22 / 24 / 26` | `DC / RST / LCD_CS / TP_CS` | `GPIO 16 / 17 / 5 / 27` |
| Pin `19 / 21 / 23` | `MOSI / MISO / SCK` | `GPIO 23 / 19 / 18` |

<details>
<summary>Waveshare 4" Arka 26-Pin Yerleşimi ve Gerçek Kart Haritası</summary>

![Waveshare 4" Arka 26-Pin Yerleşimi](docs/media/waveshare_4inch_back_pinout.png)

![Gerçek Kart Fotoğrafı Üzerinde 26-Pin Haritası](docs/media/waveshare_4inch_real_photo_pinout.png)

</details>

### PCM5102A I2S Stereo DAC & 5× WS2812B LED Bağlantısı

| Modül Pini | ESP32 DevKit (`esp32dev`) | ESP32-C3 (`esp32c3`) | Kritik Not |
|---|---|---|---|
| `PCM5102A VIN / GND` | `5V` / `GND` | `5V` / `GND` | Ortak besleme |
| `PCM5102A SCK` | **`GND`** | **`GND`** | **Mutlaka GND'ye bağlanmalı** (dahili PLL) |
| `PCM5102A BCK / LRCK / DIN` | `GPIO 26 / 25 / 22` | `GPIO 8 / 9 / 20` | I2S Saat, Sol/Sağ, Veri |
| `PCM5102A XSMT / XMT` | **`3.3V` (`A3V3` veya `H3L` köprüsü)** | **`3.3V`** | Mor `GY-PCM5102` kartlarda `XSMT → A3V3` köprüsü gerekir |
| `5× WS2812B DIN` | **`GPIO 4`** (`330Ω` direnç ile) | **`GPIO 1`** (`330Ω` direnç ile) | `+5V` ve `GND` ortak; `5V 2A` adaptör önerilir |

---

## Web UI REST API

| Uç Nokta | Metot | Açıklama |
|---|---|---|
| `/` | `GET` | Tek sayfalık Aydınlık/Karanlık uyumlu Web UI v5.0 |
| `/api/state` | `GET` | Tema, radyo kanalları/çalma durumu, LED, alarmlar, piyasa ve telemetri JSON |
| `/api/radio?act=...` | `POST` | `play&idx=`, `stop`, `toggle`, `next`, `prev`, `vol&v=`, `add` (JSON), `del&idx=`, `reset` |
| `/api/led` | `POST` | `?test=1` gökkuşağı testi veya `{en, mode, bri, col}` JSON kaydı |
| `/api/theme?id=0..6` | `POST` | Saat temasını anlık değiştirir |
| `/api/page?id=0..10` | `POST` | Ekrandaki aktif sayfayı değiştirir |
| `/api/ui?light=0\|1&cyc=0\|1` | `POST` | Aydınlık/Karanlık tema ve 45 sn döngü modunu anlık açar/kapatır |
| `/api/ota` | `POST` | Tarayıcıdan multipart `.bin` firmware yükleyerek Wi-Fi OTA günceller |
| `/api/config` | `POST` | Şehir, koordinat, haber, alarmlar, dünya saatleri, gece modu, yön ve buzzer kaydı |
| `/api/action?cmd=...` | `POST` | `refresh`, `calibrate`, `portal`, `restart` komutları |

---

## 3D Baskı Kutu & LED Difüzör Kapağı (`enclosure/`)

Desteksiz basılabilen `112×66×44 mm` boyutlu, 15° eğimli ön kasa (**üstten 5× WS2812B LED penceresi eklenmiş güncel STL**) ve yarı saydam **LED difüzör kapağı** `enclosure/stl/` içindedir:

![3D Baskı Kutu Önizlemesi](enclosure/enclosure_preview.png)

| Parça | Dosya | Açıklama & Baskı Ayarı |
|---|---|---|
| Ön Gövde (LED Yuvalı) | [`enclosure/stl/deskhub_front_shell.stl`](enclosure/stl/deskhub_front_shell.stl) | `0.20 mm`, `%18` dolgu, **Desteksiz** |
| LED Difüzör Kapağı | [`enclosure/stl/wsled cap.stl`](enclosure/stl/wsled%20cap.stl) | Beyaz/şeffaf PLA/PETG, `0.16–0.20 mm` |
| Arka Kapak | [`enclosure/stl/deskhub_back_cover.stl`](enclosure/stl/deskhub_back_cover.stl) | `0.20 mm`, `%18` dolgu, **Desteksiz** |
| Parametrik SCAD | [`enclosure/deskhub_enclosure.scad`](enclosure/deskhub_enclosure.scad) | OpenSCAD kaynak tasarımı |

---

## Hazır Firmware İndir & Derleme (`Releases` / PlatformIO)

Hazır derlenmiş `.bin` dosyalarını [**GitHub Releases**](https://github.com/CnLm3d/masa-ustu-tft-bilgi-ekrani/releases) sayfasından indirebilirsiniz:

- **`*_OTA.bin` dosyaları:** Halihazırda `v4.0+` (`ota_nofs_4MB.csv`) yüklü cihazlarda doğrudan `http://deskhub.local` (veya IP adresi) → **Wi-Fi OTA** alanından tarayıcıyla yüklenir.
- **`*_FULL_USB_0x0.bin` dosyaları:** Sıfır cihaza veya eski partisyon tablosundan geçişte **tek seferlik USB (`0x0` adresi)** üzerinden yüklenir (`esptool` veya web flasher ile).

| Ortam (`env`) | Ekran & İşlemci | Wi-Fi OTA | LED Pini | Partisyon |
|---|---|---|---|---|
| `cyd_2432s028r` | 2.8" CYD `320×240` (`ESP32-2432S028R`) | Açık (`Web + ArduinoOTA`) | `RGB / GPIO 27` | `ota_nofs_4MB.csv` |
| `esp32dev` | 2.4" `320×240` ILI9341 (`ESP32`) | Açık (`Web + ArduinoOTA`) | `GPIO 4` | `ota_nofs_4MB.csv` |
| `esp32dev_4inch` | Waveshare 4" `480×320` ILI9486 (`ESP32`) | Açık (`Web + ArduinoOTA`) | `GPIO 4` | `ota_nofs_4MB.csv` |
| `esp32c3` | 2.4" `320×240` ILI9341 (`ESP32-C3`) | Açık (`Web + ArduinoOTA`) | `GPIO 1` | `ota_nofs_4MB.csv` |

```powershell
# Derleme & USB ilk kurulum:
pio run -e esp32dev
pio run -e esp32dev -t upload

# Kablosuz Wi-Fi OTA güncelleme:
pio run -e esp32dev -t upload --upload-port deskhub.local
```
