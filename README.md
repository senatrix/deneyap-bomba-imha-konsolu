# Deneyap Bomba İmha Konsolu

Deneyap Kart, joystick, potansiyometre, OLED ekran ve hareket sensörü kullanılarak geliştirilen üç aşamalı bir gömülü sistem oyunudur.

Oyuncunun amacı, verilen görevleri geri sayım bitmeden tamamlayarak sistemi etkisiz hâle getirmektir. Oyun sonunda kalan süreye göre skor hesaplanır.

## Oyun Görevleri

### 1. Şifre Görevi

Ekranda rastgele oluşturulan dört haneli bir kod kısa süreliğine gösterilir.

Oyuncu kodu ezberledikten sonra joystick kullanarak yeniden girer:

- Sağ ve sol: Seçili rakamı değiştirir.
- Yukarı ve aşağı: Rakamın değerini değiştirir.
- Joystick butonu: Girilen kodu onaylar.

Yanlış kod girildiğinde oyun süresinden 5 saniye düşülür.

### 2. Frekans Ayarlama Görevi

Ekranda rastgele bir hedef değer gösterilir.

Oyuncu potansiyometreyi çevirerek ölçülen değeri hedefe yaklaştırır. Değer hedef aralığına ulaştığında potansiyometrenin 2 saniye sabit tutulması gerekir.

Analog ölçümlerde oluşabilecek küçük değişimleri azaltmak için yazılımda basit bir filtre uygulanmıştır.

### 3. Hareket Görevi

Bu görevde 6 eksen veya 9 eksen ataletsel ölçüm sensörü kullanılabilir.

Görev başlamadan önce kart düz bir yüzey üzerinde kalibre edilir. Daha sonra ekranda aşağıdaki gibi rastgele hareket komutları gösterilir:

- Sağa eğ
- Sola eğ
- Öne eğ
- Geri eğ

Oyuncu kartı doğru yöne eğdikten sonra tekrar merkez konuma getirir. Üç hareket komutu tamamlandığında oyun başarıyla sona erer.

9 eksen sensörde bulunan manyetometre bu projede kullanılmadığı için 6 eksen sensör de yeterlidir.

## Kullanılan Malzemeler

- Deneyap Kart 1A
- 128x64 I2C OLED ekran
- Deneyap joystick modülü
- Potansiyometre
- Deneyap 6 Eksen veya 9 Eksen Ataletsel Ölçüm Birimi
- Jumper kablolar
- Breadboard

## Bağlantılar

### OLED Ekran

| OLED | Deneyap Kart |
|---|---|
| 3V3 | 3V3 |
| GND | GND |
| SDA | SDA / D10 |
| SCL | SCL / D11 |

Projede kullanılan OLED ekranın I2C adresi `0x3D` olarak ayarlanmıştır. Farklı bir OLED kullanılıyorsa I2C adresi kontrol edilmelidir.

### Joystick

| Joystick | Deneyap Kart |
|---|---|
| X | A0 |
| Y | A1 |
| SW | D0 |
| 3V3 | 3V3 |
| GND | GND |

### Potansiyometre

| Potansiyometre | Deneyap Kart |
|---|---|
| Sinyal | A2 |
| 3V3 | 3V3 |
| GND | GND |

### Hareket Sensörü

| IMU | Deneyap Kart |
|---|---|
| 3V3 | 3V3 |
| GND | GND |
| SDA | SDA / D10 |
| SCL | SCL / D11 |

OLED ekran ve hareket sensörü farklı I2C adreslerine sahip oldukları için aynı SDA ve SCL hatlarını birlikte kullanabilir.

## Kullanılan Kütüphaneler

- Adafruit GFX Library
- Adafruit SSD1306
- Deneyap 6 Eksen Ataletsel Ölçüm Birimi
- Wire

## Süre ve Skor Sistemi

Oyundaki üç görev ortak bir geri sayım süresi içinde tamamlanır.

Yanlış şifre girildiğinde süre cezası uygulanır. Oyun başarıyla tamamlandığında ekranda kalan süre ve skor gösterilir.

Skor, oyun sonunda kalan süreye göre hesaplanır. Görevleri daha hızlı tamamlayan oyuncunun skoru daha yüksek olur.

## Öğrenilen Konular

Bu proje ile aşağıdaki gömülü sistem konuları uygulanmıştır:

- Analog ve dijital giriş okuma
- ADC kullanımı
- I2C haberleşmesi
- OLED ekran kontrolü
- Joystick kullanımı
- Potansiyometre ölçümü
- Sensör kalibrasyonu
- IMU ile yön algılama
- Debounce
- Veri filtreleme
- Zaman yönetimi
- Durum makinesi
- Geri sayım ve skor sistemi
