# 💣 Bomba İmha Konsolu

Deneyap Kart 1A kullanılarak geliştirilen **Bomba İmha Konsolu**, oyuncunun sınırlı süre içerisinde üç farklı donanım görevini tamamlamasını gerektiren etkileşimli bir gömülü sistem oyunudur.

Projede OLED ekran, I²C joystick, potansiyometre ve 6 eksen IMU birlikte kullanılır. Oyun boyunca kullanıcıdan bir kodu ezberleyip girmesi, hedef frekansı potansiyometre ile ayarlaması ve kartı ekranda verilen yönlere doğru hareket ettirmesi istenir.

Oyunun tamamı **90 saniye** içinde bitirilmelidir. Kalan süre oyun sonunda skora dönüştürülür.

---

## 🎯 Projenin Amacı

Bu proje ile tek bir oyun içerisinde farklı gömülü sistem konularının birlikte kullanılması amaçlanmıştır:

* I²C haberleşme
* Analog veri okuma
* Joystick ile kullanıcı girişi
* OLED ekran kontrolü
* İvmeölçer ve jiroskop verilerinin kullanılması
* Sensör kalibrasyonu
* Tamamlayıcı filtre (Complementary Filter)
* Hareketli ortalama ve düşük geçiren filtreleme
* Buton debounce işlemi
* Zaman yönetimi
* Durum makinesi (State Machine)
* Rastgele görev üretimi
* Hata kontrolü ve kullanıcı bilgilendirme ekranları

---

## 🧩 Kullanılan Donanımlar

* **Deneyap Kart 1A**
* **128x64 OLED ekran – SSD1306**
* **Deneyap Kumanda Kolu – I²C joystick**
* **Deneyap 6 Eksen Ataletsel Ölçüm Birimi – LSM6DSM**
* **Potansiyometre**
* Jumper kablolar

---

## 🔌 Bağlantılar

### I²C Hattı

OLED, joystick ve IMU aynı I²C hattını kullanır.

| Sinyal | Deneyap Kart 1A |
| ------ | --------------- |
| SDA    | GPIO 4          |
| SCL    | GPIO 15         |

### I²C Adresleri

| Modül                | Adres  |
| -------------------- | ------ |
| OLED SSD1306         | `0x3D` |
| Deneyap Kumanda Kolu | `0x1B` |
| LSM6DSM IMU          | `0x6B` |

> Deneyap Kumanda Kolu'nun varsayılan adresi `0x1A`'dır. Bu projede kullanılan modülde **ADR1 pedi kısa devre olduğu için joystick adresi `0x1B` olarak kullanılmaktadır.**

### Potansiyometre

| Potansiyometre | Deneyap Kart 1A |
| -------------- | --------------- |
| Analog çıkış   | `A2`            |
| VCC            | 3.3 V           |
| GND            | GND             |

---

## 📚 Kullanılan Kütüphaneler

```cpp
#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Deneyap_6EksenAtaletselOlcumBirimi.h>
#include <Deneyap_KumandaKolu.h>
```

---

# 🎮 Oyun Akışı

Oyun üç ana görevden oluşmaktadır.

Başlangıç ekranında joystick'in orta tuşuna basıldığında oyun başlar.

Toplam oyun süresi:

```text
90 saniye
```

---

## 1. Görev – Şifreyi Ezberle ve Gir

Oyun başladığında sistem rastgele **4 haneli bir şifre** üretir.

Şifre OLED ekranda **3 saniye** boyunca gösterilir ve daha sonra kaybolur.

Oyuncunun görevi gördüğü şifreyi joystick kullanarak tekrar girmektir.

### Joystick kontrolleri

* **Sağ / Sol:** Seçili basamağı değiştirir.
* **Yukarı / Aşağı:** Seçili rakamın değerini değiştirir.
* **Orta tuş:** Girilen şifreyi onaylar.

Doğru şifre girildiğinde birinci görev tamamlanır.

Yanlış şifre girilirse:

```text
-5 saniye ceza
```

uygulanır ve girilen kod sıfırlanır.

---

## 2. Görev – Frekansı Ayarla

İkinci görev başladığında sistem rastgele bir hedef frekans belirler.

Hedef değer yaklaşık olarak:

```text
250 Hz – 850 Hz
```

arasında üretilir.

Potansiyometreden okunan analog değer yazılım içerisinde:

```text
100 Hz – 999 Hz
```

aralığına dönüştürülür.

OLED ekranda hem hedef frekans hem de kullanıcının mevcut ayarı gösterilir.

Oyuncunun potansiyometreyi çevirerek hedef değere yaklaşması gerekir.

Hedef frekans için kabul edilen tolerans:

```text
±15 Hz
```

Oyuncu hedef aralıkta **2 saniye boyunca sabit kalırsa** görev tamamlanır.

Ekrandaki ilerleme çubuğu bu 2 saniyelik bekleme süresini gösterir.

Potansiyometre okumalarındaki küçük dalgalanmaları azaltmak amacıyla yazılım içerisinde basit bir **düşük geçiren filtre** uygulanmaktadır.

---

## 3. Görev – Kartı Doğru Yöne Eğ

Son görevde LSM6DSM 6 eksen IMU kullanılır.

Görev başlamadan önce kullanıcıdan kartı düz bir yüzeye bırakması istenir.

Sistem daha sonra ivmeölçer ve jiroskop için otomatik **bias kalibrasyonu** gerçekleştirir.

Kalibrasyon sırasında yaklaşık **1000 sensör örneği** alınır.

Kalibrasyon tamamlandıktan sonra sistem üç adet rastgele yön komutu üretir.

Olası komutlar:

* **SAĞA EĞ**
* **SOLA EĞ**
* **ÖNE EĞ**
* **GERİ EĞ**

Arka arkaya aynı yönün gelmemesi için yeni komut oluşturulurken bir önceki komut kontrol edilir.

### Hareketin algılanması

Bir yön hareketinin geçerli kabul edilmesi için kartın yaklaşık:

```text
11°
```

veya daha fazla eğilmesi gerekir.

Hareketin sensör gürültüsü nedeniyle yanlış algılanmasını önlemek için doğru konum yaklaşık **250 ms** boyunca korunmalıdır.

Yön algılandıktan sonra ekranda:

```text
ALGILANDI!
MERKEZE DON
```

mesajı gösterilir.

Kart yeniden merkeze getirildiğinde bir sonraki yön komutuna geçilir.

Merkez konumu için yaklaşık:

```text
±7°
```

tolerans kullanılmaktadır.

Üç yön komutu da başarıyla tamamlandığında oyun kazanılır.

---

# 🧠 IMU Veri İşleme

Ham IMU verisinin doğrudan kullanılması yerine daha kararlı bir hareket algılama sistemi oluşturmak amacıyla birkaç farklı filtreleme yöntemi birlikte kullanılmıştır.

## Bias Kalibrasyonu

Kart düz ve hareketsiz durumdayken ivmeölçer ve jiroskop ölçümleri alınarak sensör ofsetleri hesaplanır.

Bu değerler daha sonraki ham sensör okumalarından çıkarılır.

## İvmeölçer Düşük Geçiren Filtre

İvmeölçerden hesaplanan açılardaki ani değişimleri azaltmak için düşük geçiren filtre uygulanır.

## Tamamlayıcı Filtre

Pitch ve roll açılarının daha kararlı hesaplanabilmesi için jiroskop ve ivmeölçer verileri birleştirilir.

Projede kullanılan oran:

```text
Jiroskop : %98
İvmeölçer: %2
```

Bu sayede jiroskobun hızlı tepki avantajı ile ivmeölçerin uzun süreli kararlılığı birlikte kullanılır.

## Hareketli Ortalama

Tamamlayıcı filtreden çıkan pitch ve roll değerleri ayrıca **25 örneklik hareketli ortalama filtresinden** geçirilir.

Bu işlem yön algılamasının küçük titreşimlerden daha az etkilenmesini sağlar.

---

# 🕹️ Joystick İşleme

Joystick oyun başlamadan önce otomatik olarak merkez konumuna göre kalibre edilir.

Kalibrasyon sırasında **100 örnek** alınarak X ve Y eksenlerinin merkez değerleri hesaplanır.

Joystick verisine ayrıca hafif bir düşük geçiren filtre uygulanır.

Bir hareket algılandıktan sonra yeni bir hareketin kabul edilmesi için joystick'in tekrar merkez konumuna dönmesi gerekir. Böylece tek bir hareketin birden fazla kez algılanması önlenir.

Joystick butonunda mekanik titreşimlerden kaynaklanan yanlış basmaları engellemek için **50 ms debounce** uygulanmaktadır.

---

# ⏱️ Süre ve Skor Sistemi

Oyuncunun bütün görevleri tamamlamak için toplam **90 saniyesi** vardır.

Yanlış girilen her şifre toplam süreye **5 saniyelik ceza** ekler.

IMU kalibrasyonu sırasında geçen süre oyuncunun oyun süresinden düşülmez.

Oyun başarıyla tamamlandığında skor kalan süreye göre hesaplanır:

```text
Skor = Kalan süre (ms) / 100
```

Bu nedenle alınabilecek maksimum skor:

```text
900 puan
```

olur.

Oyuncu görevleri ne kadar hızlı tamamlarsa skoru o kadar yüksek olur.

---

# 🖥️ Ekranlar

Projede OLED üzerinde farklı oyun durumları için ayrı ekranlar bulunmaktadır:

* Başlangıç ekranı
* Şifre ezberleme ekranı
* Şifre giriş ekranı
* Yanlış şifre ekranı
* 1. görev başarı ekranı
* Frekans ayarlama ekranı
* 2. görev başarı ekranı
* IMU kalibrasyon ekranı
* IMU kalibrasyon ilerleme ekranı
* Yön komutu ekranı
* Final başarı ekranı
* Süre doldu ekranı
* IMU bağlantı hatası ekranı
* Joystick bağlantı hatası ekranı

---

# 🔍 Başlangıç Kontrolleri ve Hata Ayıklama

Kart açıldığında yazılım I²C hattını otomatik olarak tarar.

Bulunan cihaz adresleri **115200 baud Seri Monitör** üzerinden yazdırılır.

Örnek çıktı:

```text
I2C hatti taraniyor...
Cihaz bulundu: 0x1B
Cihaz bulundu: 0x3D
Cihaz bulundu: 0x6B
```

Joystick'in I²C hattında bulunmaması durumunda oyun başlatılmaz ve OLED üzerinde bağlantı hatası gösterilir.

IMU bulunamazsa ilk iki görev oynanabilir ancak üçüncü göreve geçildiğinde IMU hata ekranı gösterilir.

Seri Monitör üzerinden ayrıca:

* Oluşturulan gizli şifre
* Oluşturulan IMU yön sırası
* IMU kalibrasyon ofsetleri
* Oyun sonu skor bilgisi

izlenebilir.

---

# ⚙️ Program Yapısı

Oyun akışı bir **durum makinesi (state machine)** kullanılarak yönetilmektedir.

Temel durumlar:

```cpp
START_SCREEN
PASSWORD_ENTRY
PASSWORD_SUCCESS
POT_STAGE
POT_SUCCESS
IMU_STAGE
FINAL_SUCCESS
TIME_OVER
IMU_ERROR
```

Her oyun aşamasının kendi güncelleme ve ekran fonksiyonları bulunmaktadır. Bu yapı kodun görevler arasında daha düzenli geçiş yapmasını ve yeni görevlerin daha kolay eklenebilmesini sağlar.

---

# 🚀 Kurulum ve Çalıştırma

1. Deneyap Kart IDE veya uyumlu Arduino geliştirme ortamını kurun.
2. Gerekli kütüphaneleri yükleyin.
3. OLED, joystick ve IMU'yu ortak I²C hattına bağlayın.
4. Potansiyometre çıkışını `A2` pinine bağlayın.
5. Kodu Deneyap Kart 1A'ya yükleyin.
6. İsteğe bağlı olarak Seri Monitörü `115200 baud` hızında açın.
7. Kart açıldığında joystick'i ortada ve hareketsiz tutun.
8. Başlangıç ekranı geldiğinde joystick'in orta tuşuna basarak oyunu başlatın.
9. IMU görevi başladığında kalibrasyon tamamlanana kadar kartı düz ve hareketsiz bırakın.

---

# 🏁 Oyun Özeti

```text
BAŞLA
  ↓
4 haneli kodu ezberle
  ↓
Joystick ile kodu gir
  ↓
Potansiyometre ile hedef frekansı ayarla
  ↓
IMU kalibrasyonu
  ↓
3 rastgele yön komutunu tamamla
  ↓
BOMBA İMHA EDİLDİ
  ↓
Skoru görüntüle
```

---

## 📌 Not

Bu proje gerçek bir bomba veya patlayıcı sistemle ilgili değildir. “Bomba imha” teması yalnızca oyunun senaryosudur. Proje; sensör kullanımı, kullanıcı etkileşimi, zaman yönetimi ve gömülü sistem programlama konularını eğlenceli bir uygulama içerisinde birleştirmek amacıyla geliştirilmiştir.
