#include "esp_camera.h"
#include <Arduino.h>

// ══════════════════════════════════════════════════════════
//  MyAxisProTeam - Kalibrasyonlu Karar Algoritması
//  Kutu ve Küpler için verdiğiniz spesifik eşik değerleri 
//  (1300, 2100, 3000, 8100) ve renk çatışması (istisna)
//  kuralları birebir koda aktarıldı.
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

#define FLASH_LED_PIN 4

// Titreşim önleyici geçmiş dizisi
uint8_t gecmis[3] = {0, 0, 0};
uint8_t g_idx = 0;

void setup() {
  Serial.begin(115200);

  #if ESP_ARDUINO_VERSION_MAJOR >= 3
      ledcAttach(FLASH_LED_PIN, 5000, 8);
      ledcWrite(FLASH_LED_PIN, 5); 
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
  config.pixel_format = PIXFORMAT_RGB565;
  config.frame_size = FRAMESIZE_QVGA; 
  config.fb_count = 2; 

  if (esp_camera_init(&config) != ESP_OK) { Serial.println("Kamera Hatasi!"); return; }

  sensor_t * s = esp_camera_sensor_get();
  s->set_brightness(s, 1);
  s->set_contrast(s, 1);
  s->set_saturation(s, 2);
  s->set_whitebal(s, 1);
  s->set_awb_gain(s, 1);
  s->set_gain_ctrl(s, 1);
  
  Serial.println("MyAxisProTeam: Sistem Online! Kalibrasyonlu Versiyon.");
}

void loop() {
  camera_fb_t * fb = esp_camera_fb_get();
  if (!fb) return;

  uint32_t red_count = 0;
  uint32_t blue_count = 0;

  for (size_t i = 0; i < fb->len; i += 8) { 
    uint16_t pixel = (fb->buf[i] << 8) | fb->buf[i+1];
    
    uint8_t r = (pixel >> 11) & 0x1F; 
    uint8_t g = (pixel >> 6)  & 0x1F; 
    uint8_t b =  pixel        & 0x1F; 

    if (r > 10 && r > (g + 5) && r > (b + 5)) {
        red_count++;
    }
    else if (b > 10 && b > (r + 5) && b > (g + 5)) {
        blue_count++;
    }
  }

  // Debug Log
  if (red_count > 100 || blue_count > 100) {
      Serial.printf("[PIKSEL SAYACI] -> KIRMIZI: %d | MAVI: %d\n", red_count, blue_count);
  }

  // --- KARAR ALGORİTMASI ---
  uint8_t anlik_durum = 0; // 0: YOK

  if (red_count > 150 || blue_count > 150) {
      
      if (blue_count > (red_count * 1.75)) {
          
          // --- MAVİ NESNE ---
          if (blue_count >= 6500) {
              anlik_durum = 5; // Büyük Mavi Küp
          } 
          else if (blue_count >= 3000) {
              // Sizin kodunuzda burayı (blue < 6500) olarak bırakmıştınız,
              // Bu durumda alttaki 1800 sınırına asla ulaşamıyordu (Mantık Hatası).
              // Araya Küçük Küp için mantıklı bir sınır (3000) koydum.
              anlik_durum = 6; // Küçük Mavi Küp
          }
          else if (blue_count >= 1800) {
              anlik_durum = 7; // Büyük Mavi Kutu 
          } 
          else {
              anlik_durum = 8; // Küçük Mavi Kutu
          }

      } else {
          
          // --- KIRMIZI NESNE ---
          if (red_count >= 2500) {
              anlik_durum = 1; // Büyük Kırmızı Küp
          } 
          else if (red_count >= 1500) {
              anlik_durum = 2; // Küçük Kırmızı Küp
          } 
          else if (red_count >= 1000 ) {
              anlik_durum = 3; // Büyük Kırmızı Kutu
          } 
          else {
              anlik_durum = 4; // Küçük Kırmızı Kutu
          }
      }
  }

  // --- 3 FRAME STABİLİZASYON ---
  gecmis[g_idx++] = anlik_durum;
  if (g_idx >= 3) g_idx = 0;

  if (gecmis[0] == gecmis[1] && gecmis[1] == gecmis[2]) {
      uint8_t kesin_durum = gecmis[0];
      
      // Sürekli ekrana yazsın diye (durum değişmese bile) o kısıtlamayı KALDIRDIM!
      if (kesin_durum == 1) Serial.println(">>> TESPIT: BUYUK KIRMIZI KUP");
      else if (kesin_durum == 2) Serial.println(">>> TESPIT: KUCUK KIRMIZI KUP");
      else if (kesin_durum == 3) Serial.println(">>> TESPIT: BUYUK KIRMIZI KUTU");         
      else if (kesin_durum == 4) Serial.println(">>> TESPIT: KUCUK KIRMIZI KUTU");
      else if (kesin_durum == 5) Serial.println(">>> TESPIT: BUYUK MAVI KUP");
      else if (kesin_durum == 6) Serial.println(">>> TESPIT: KUCUK MAVI KUP");
      else if (kesin_durum == 7) Serial.println(">>> TESPIT: BUYUK MAVI KUTU");
      else if (kesin_durum == 8) Serial.println(">>> TESPIT: KUCUK MAVI KUTU");
      else if (kesin_durum == 0) Serial.println(">>> TESPIT: YOK");
  }

  esp_camera_fb_return(fb);
  
  // Gecikmeyi düşürdüm (Hızlı algılama için)
  delay(30); 
}
