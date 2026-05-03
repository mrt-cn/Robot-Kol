#include "esp_camera.h"
#include <Arduino.h>

// ══════════════════════════════════════════════════════════
//  MyAxisProTeam - Piksel Sayacı Optimize Edilmiş Sürüm
//  1. G (Yeşil) renk kanalı 6-bit'ten 5-bit'e indirgenerek R ve B 
//     ile eşit ölçeğe getirildi. Matematiksel olarak kusursuzlaştı.
//  2. Titreşimi (flickering) önlemek için 3 Kare (Frame) Sabitleme eklendi.
//  3. Canlı Kalibrasyon Logu açıldı.
// ══════════════════════════════════════════════════════════

// AI-Thinker Pin Tanımları
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

// Kutu içi karanlığı kırmak için Flaş LED pini
#define FLASH_LED_PIN 4

// --- KALİBRASYON EŞİKLERİ ---
#define BUYUK_ESIK 800
#define KUCUK_ESIK 150

// Titreşim önleyici geçmiş dizisi
uint8_t gecmis[3] = {0, 0, 0};
uint8_t g_idx = 0;
uint8_t son_yazdirilan = 0;

void setup() {
  Serial.begin(115200);

  // FLAŞ LED'İ AÇ (Kutu içindeki gölge hatalarını tamamen yok eder)
  #if ESP_ARDUINO_VERSION_MAJOR >= 3
      ledcAttach(FLASH_LED_PIN, 5000, 8);
      ledcWrite(FLASH_LED_PIN, 5); // Göz almayan çok hafif bir aydınlatma
  #else
      ledcSetup(7, 5000, 8);
      ledcAttachPin(FLASH_LED_PIN, 7);
      ledcWrite(7, 5);
  #endif
  
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM; config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM; config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM; config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM; config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM; config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM; config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM; config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM; config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_RGB565; // İşleme için RGB
  config.frame_size = FRAMESIZE_QVGA;    // 320x240
  config.fb_count = 2; // Daha hızlı kare yakalama

  if (esp_camera_init(&config) != ESP_OK) { Serial.println("Kamera Hatasi!"); return; }

  sensor_t * s = esp_camera_sensor_get();
  s->set_brightness(s, 1);     // Parlaklığı artır (-2 ile 2 arası)
  s->set_contrast(s, 1);       // Kontrastı artır
  s->set_saturation(s, 2);     // Renkleri canlandır (En önemli ayar!)
  s->set_whitebal(s, 1);       // Otomatik beyaz dengesi açık
  s->set_awb_gain(s, 1);       // AWB kazancı açık
  s->set_gain_ctrl(s, 1);      // Otomatik kazanç kontrolü
  
  Serial.println("MyAxisProTeam: Sistem Online! En Stabil Versiyon.");
}

void loop() {
  camera_fb_t * fb = esp_camera_fb_get();
  if (!fb) return;

  uint32_t red_count = 0;
  uint32_t blue_count = 0;

  // HIZ OPTİMİZASYONU: Her 4 pikselde bir tarama yap
  for (size_t i = 0; i < fb->len; i += 8) { 
    uint16_t pixel = (fb->buf[i] << 8) | fb->buf[i+1];
    
    // YENİLİK 1: G(Yeşil) değeri 6 bittir (0-63), R ve B ise 5 bittir (0-31).
    // G'yi 1 bit sağa kaydırarak onu da 0-31 aralığına sıkıştırdık.
    // Artık elma ile elmayı kıyaslıyoruz. Sapsarı bir kutuyu kırmızı görmesi imkansız!
    uint8_t r = (pixel >> 11) & 0x1F; // max 31
    uint8_t g = (pixel >> 6)  & 0x1F; // max 31 (5 bit'e uyarlandı)
    uint8_t b =  pixel        & 0x1F; // max 31

    // Gölge ve Karanlık filtresi
    if (r > 10 && r > (g + 5) && r > (b + 5)) {
        red_count++;
    }
    else if (b > 10 && b > (r + 5) && b > (g + 5)) {
        blue_count++;
    }
  }

  // --- CANLI KALİBRASYON EKRANI ---
  // Hangi rengin kaç piksel geldiğini görüp BUYUK_ESIK ve KUCUK_ESIK ayarı yapabilmeniz için:
  if (red_count > 50 || blue_count > 50) {
      Serial.printf("[PIKSEL SAYACI] -> KIRMIZI: %d | MAVI: %d\n", red_count, blue_count);
  }

  // YENİLİK 2: O anki karede ne gördüğünü hesapla
  uint8_t anlik_durum = 0;
  if (red_count >= BUYUK_ESIK) anlik_durum = 1;
  else if (red_count >= KUCUK_ESIK) anlik_durum = 2;
  else if (blue_count >= BUYUK_ESIK) anlik_durum = 3;
  else if (blue_count >= KUCUK_ESIK) anlik_durum = 4;

  // YENİLİK 3: STABİLİZASYON (Filtre)
  // Kameranın bir anlık yansıması yüzünden Büyük ile Küçük arasında gidip gelmesini önler.
  // 3 kare (Frame) üst üste aynı sonucu verirse kabul eder.
  gecmis[g_idx++] = anlik_durum;
  if (g_idx >= 3) g_idx = 0;

  if (gecmis[0] == gecmis[1] && gecmis[1] == gecmis[2]) {
      uint8_t kesin_durum = gecmis[0];
      
      // Sadece durum değiştiğinde ">>> TESPIT" yaz ki terminal çöplüğe dönmesin!
      if (kesin_durum != son_yazdirilan) {
          if (kesin_durum == 1) Serial.println(">>> TESPIT: KIRMIZI BUYUK");
          else if (kesin_durum == 2) Serial.println(">>> TESPIT: KIRMIZI KUCUK");
          else if (kesin_durum == 3) Serial.println(">>> TESPIT: MAVI BUYUK");
          else if (kesin_durum == 4) Serial.println(">>> TESPIT: MAVI KUCUK");
          else if (kesin_durum == 0) Serial.println(">>> TESPIT: YOK");
          
          son_yazdirilan = kesin_durum;
      }
  }

  esp_camera_fb_return(fb);
  
  // Şimşek hızında çalışması için gecikme çok düşük tutuldu
  delay(10); 
}
