# Deneyap Bomba İmha Konsolu

Deneyap Kart, I2C kumanda kolu, potansiyometre, OLED ekran ve hareket sensörü kullanılarak geliştirilen üç aşamalı bir gömülü sistem oyunudur.

Oyuncunun amacı, verilen görevleri 90 saniyelik geri sayım bitmeden tamamlayarak sistemi etkisiz hâle getirmektir. Oyun sonunda kalan süreye göre skor hesaplanır.

## Oyun Görevleri

### 1. Şifre Görevi

Ekranda rastgele oluşturulan dört haneli kod kısa süreliğine gösterilir. Oyuncu kodu ezberledikten sonra I2C üzerinden bağlanan kumanda koluyla yeniden girer:

- Sağ ve sol: Seçili rakamı değiştirir.
- Yukarı ve aşağı: Rakamın değerini değiştirir.
- Kumanda kolu butonu: Girilen kodu onaylar.

Yanlış kod girildiğinde oyun süresinden 5 saniye düşülür.

### 2. Frekans Ayarlama Görevi

Ekranda rastgele bir hedef değer gösterilir. Oyuncu potansiyometreyi çevirerek ayar değerini hedefe yaklaştırır. Değer hedef aralığına ulaştığında potansiyometrenin 2 saniye boyunca sabit tutulması gerekir.

Analog ölçümlerde oluşabilecek küçük değişimleri azaltmak için yazılımda basit bir alçak geçiren filtre uygulanmıştır.

### 3. Hareket Görevi

Bu görevde 6 eksen veya 9 eksen ataletsel ölçüm sensörü kullanılabilir. Görev başlamadan önce kart düz bir yüzey üzerinde kalibre edilir. Daha sonra ekranda rastgele hareket komutları gösterilir:

- Sağa eğ
- Sola eğ
- Öne eğ
- Geri eğ

Oyuncu kartı doğru yöne eğdikten sonra tekrar merkez konuma getirir. Üç hareket komutu tamamlandığında oyun başarıyla sona erer.

9 eksen sensörde bulunan manyetometre bu projede kullanılmadığı için 6 eksen sensör de yeterlidir.

## Kullanılan Malzemeler

- Deneyap Kart 1A
- 128x64 I2C OLED ekran
- Deneyap Kumanda Kolu
- Potansiyometre
- Deneyap 6 Eksen veya 9 Eksen Ataletsel Ölçüm Birimi
- 3 adet I2C bağlantı kablosu
- Breadboard ve jumper kablolar

## Bağlantılar

### Ortak I2C Hattı

OLED ekran, kumanda kolu ve IMU aynı SDA-SCL hattını paylaşır. Her modül farklı bir I2C adresine sahip olduğu için birlikte kullanılabilir:

| Modül | I2C adresi |
|---|---|
| Deneyap Kumanda Kolu | `0x1A` |
| OLED ekran | `0x3D` |
| IMU | `0x6B` |

### OLED Ekran

| OLED | Deneyap Kart |
|---|---|
| 3V3 | 3V3 |
| GND | GND |
| SDA | SDA / D10 |
| SCL | SCL / D11 |

Projede kullanılan OLED ekranın I2C adresi `0x3D` olarak ayarlanmıştır. Farklı bir ekran kullanılıyorsa adres I2C tarama koduyla kontrol edilmelidir.

### I2C Kumanda Kolu

| Kumanda kolu | Deneyap Kart |
|---|---|
| 3V3 | 3V3 |
| GND | GND |
| SDA | SDA / D10 |
| SCL | SCL / D11 |
| X | Bağlanmaz |
| Y | Bağlanmaz |
| SW | Bağlanmaz |

Bu sürümde kumanda kolunun X, Y ve SW uçları doğrudan kart pinlerine bağlanmaz. Eksenler ve buton bilgisi `Deneyap Kumanda Kolu` kütüphanesiyle I2C üzerinden okunur.

### Potansiyometre

| Potansiyometre | Deneyap Kart |
|---|---|
| Bir dış bacak | 3V3 |
| Orta bacak | A2 |
| Diğer dış bacak | GND |

### Hareket Sensörü

| IMU | Deneyap Kart |
|---|---|
| 3V3 | 3V3 |
| GND | GND |
| SDA | SDA / D10 |
| SCL | SCL / D11 |
| INT1 / INT2 | Bağlanmaz |

## Kullanılan Kütüphaneler

- Adafruit GFX Library
- Adafruit SSD1306
- Deneyap Kumanda Kolu
- Deneyap 6 Eksen Ataletsel Ölçüm Birimi
- Wire

## Süre ve Skor Sistemi

Üç görev ortak bir geri sayım süresi içinde tamamlanır. Bir görevden diğerine geçildiğinde sayaç sıfırlanmaz. Yanlış şifre girildiğinde 5 saniye ceza uygulanır.

Oyun başarıyla tamamlandığında ekranda kalan süre ve skor gösterilir. Kalan her 0,1 saniye 1 puan değerindedir; bu nedenle görevleri daha hızlı tamamlayan oyuncunun skoru daha yüksek olur.

## Öğrenilen Konular

- I2C üzerinden birden fazla modül kullanma
- I2C kumanda kolundan X, Y ve buton verisi okuma
- Analog ve dijital giriş mantığı
- ADC ile potansiyometre okuma
- OLED ekran kontrolü
- IMU kalibrasyonu
- Tamamlayıcı filtre ve hareketli ortalama
- Debounce
- Zaman yönetimi
- Durum makinesi
- Geri sayım, ceza ve skor sistemi

## Kaynak Kod

[`Bomba_Imha_Konsolu.ino`](Bomba_Imha_Konsolu.ino)
