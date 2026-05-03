# 🤖 MyAxisProTeam: Tek Sensörlü (ESP32-CAM) Otonom Sistem Spesifikasyonu

Bu doküman, 2026 MEB Robot Yarışması için sadece ESP32-CAM kullanarak geliştirilen "Endüstriyel Robot Kol" projesinin teknik temelidir[cite: 1].

## 1. Donanım ve Elektriksel Kurulum
*   **Merkezi Sensör:** Sadece ESP32-CAM kullanılır. Başka hiçbir fiziksel sensör (Mesafe/Renk) yoktur[cite: 1].
*   **Kablolama:** 4 damarlı blendajlı kablo (5V, GND, TX, RX) kullanılır.
*   **Güç Filtresi:** ESP32'nin 5V-GND girişine 100uF-1000uF kondansatör lehimlenmelidir.
*   **Sinyal Koruma:** Mega TX -> ESP32 RX hattında 1k ve 2.2k dirençlerle gerilim bölücü yapılmalıdır.

## 2. Yazılım ve Karar Mekanizması
*   **Görüntü İşleme (On-Board):** ESP32, yakaladığı karede 15mm ve 30mm'lik kırmızı/mavi noktaları piksel alanına göre ayırır[cite: 1].
*   **Haberleşme:** ESP32, kararlarını Seri Port (115200) üzerinden Mega'ya basit komutlar olarak gönderir.
*   **Hız ve Stabilite:** Robot kol, 'araNoktaGit' fonksiyonu ile servoları sarsmadan, belirlenen hız seviyesinde (1-10) hareket ettirir.

## 3. Python Arayüzü Rolü
*   **Kalibrasyon:** Python arayüzü, başlangıçta 19 farklı koordinatın (Küp alanları ve Kutular) elle ayarlanması ve Mega EEPROM'una kaydedilmesi için kullanılır[cite: 2].
*   **Hata Ayıklama:** Test sırasında kameranın gördüğü nesneleri (Küp/Kutu) ve koordinat sapmalarını görselleştirmek için kullanılır[cite: 2].