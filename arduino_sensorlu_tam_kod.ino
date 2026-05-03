#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <Adafruit_VL53L0X.h>
#include "Adafruit_TCS34725.h"

// Mesafe sensörünün reset pini (önceden kullandığınız 10 nolu pin)
#define XSHUT_PIN 10

Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver();
// Sensör Nesneleri
Adafruit_VL53L0X lox = Adafruit_VL53L0X();
Adafruit_TCS34725 tcs = Adafruit_TCS34725(TCS34725_INTEGRATIONTIME_50MS, TCS34725_GAIN_4X);

// --- SERVO KALİBRASYON OFFSETLERİ ---
// Servo horn takılma açısı farkını yazılımda telafi eder.
// Slider'daki açı = fiziksel açı olsun diye offset eklenir.
// Formül: gercek_servo_acisi = kullanici_acisi - offset
// Dirsek (ch2) = 0 (Fiziksel sök-tak gerekli, offset 70° çok büyük)
// Bilek Rot (ch3) = 26 (Slider 64 iken fiziksel 90°)
// Bilek Pitch (ch4) = 50 (Slider 40 iken fiziksel 90°)
const int OFFSET[6] = {0, 0, 0, 26, 50, 0}; // T, O, D, BR, BP, K

// --- TABAN SERVO GENİŞLETİLMİŞ ARALIK ---
// Taban servosu 360° dönebilen dijital servo.
// 180° yetmiyor, 200°'ye genişletildi (mekanik ayarlama sonrası).
// Servo -3 derecede tam tur dönmeye başladığı için alt sınır 0'da tutulmalıdır.
const int TABAN_MIN = 0;
const int TABAN_MAX = 200;  // Yeni genişletilmiş üst sınır

// --- KOORDİNAT HAFIZASI ---
// 19 Adet Konum x 5 Servo (T, O, D, BR, BP)
// 0: Başlangıç
// 1-9: Küpler
// 10-13: Sağ Kutular (Kutu 1-4)
// 14-17: Sol Kutular (Kutu 5-8)
// 18: Dönüş
int poses[19][5] = {
  {90, 95, 100, 93, 122}, // 0
  {95, 3, 173, 93, 108},  // 1
  {83, 32, 107, 93, 131}, // 2
  {74, 3, 173, 93, 114},  // 3
  {74, 3, 173, 93, 114},  // 4
  {74, 3, 173, 93, 114},  // 5
  {74, 3, 173, 93, 114},  // 6
  {74, 3, 173, 93, 114},  // 7
  {74, 3, 173, 93, 114},  // 8
  {74, 3, 173, 93, 114},  // 9
  {162, 61, 81, 93, 127}, // 10
  {14, 56, 85, 93, 131},  // 11
  {180, 55, 89, 93, 114}, // 12
  {180, 55, 89, 93, 114}, // 13
  {162, 61, 81, 93, 127}, // 14
  {14, 56, 85, 93, 131},  // 15
  {180, 55, 89, 93, 114}, // 16
  {180, 55, 89, 93, 114}, // 17
  {90, 95, 100, 93, 122}  // 18
};

int speedLevel = 5;
int gripperOpenA = 150;
int gripperCloseA = 10;

int boxColors[8] = {0}; // 0=Empty, 1=SmBlue, 2=BgBlue, 3=SmRed, 4=BgRed
bool boxFull[8] = {false};

int curA[6] = {90, 95, 100, 93, 122, 150}; // Başlangıç pozisyonu (kalibre edilmiş)
bool stopFlag = false;

// Sensör zamanlayıcısı
unsigned long lastSensorTime = 0;

float thresh_bb = 30.0;
float thresh_sb = 22.0;
float thresh_br = 2.0;
float thresh_sr = 1.25;

float b_thresh_bb = 28.0;
float b_thresh_sb = 20.0;
float b_thresh_br = 1.8;
float b_thresh_sr = 1.1;

int detectColor(uint16_t r, uint16_t g, uint16_t b, bool isBox) {
    int total = r + g + b;
    int minLight = 10; // En karanlık yerlerde bile okuma yapmak için çok düşük bir sınır
    
    if (total > minLight) {
        float b_ratio = ((float)b / total) * 100.0;
        float r_g_ratio = (g > 0) ? ((float)r / g) : 0.0;
        
        float t_bb = isBox ? b_thresh_bb : thresh_bb;
        float t_sb = isBox ? b_thresh_sb : thresh_sb;
        float t_br = isBox ? b_thresh_br : thresh_br;
        float t_sr = isBox ? b_thresh_sr : thresh_sr;
        
        if (r_g_ratio > t_br) return 4; // Büyük Kırmızı
        if (r_g_ratio > t_sr) return 3; // Küçük Kırmızı
        if (b_ratio > t_bb) return 2; // Büyük Mavi
        if (b_ratio > t_sb) return 1; // Küçük Mavi
    }
    return 0; // Bulunamadı veya boş
}

void setup() {
  Serial.begin(115200);

  // --- I2C GÜVENLİK VE RİTİM AYARLARI ---
  Wire.begin();
  Wire.setClock(100000); // Ritim hızını standart 100kHz'e sabitle (Uzun kablo için şart!)
  Wire.setWireTimeout(3000, true); // I2C hattı kilitlenirse otomatik resetle

  // --- 1. SENSÖR KURULUMLARI ---
  // A. Önce mesafe sensörünü (VL53L0X) kapatıp açıyoruz
  pinMode(XSHUT_PIN, OUTPUT);
  digitalWrite(XSHUT_PIN, LOW); 
  delay(10);
  digitalWrite(XSHUT_PIN, HIGH);
  delay(20);

  // B. Mesafe sensörünün adresini 0x30 olarak değiştiriyoruz
  if (!lox.begin(0x30)) { 
    Serial.println("SENS_ERR:DIST");
  } else {
    // Daha uzun bir bütçe vererek hassasiyeti artıralım (sabit 8191 hatasını kırmak için)
    lox.setMeasurementTimingBudgetMicroSeconds(200000); 
  }
  delay(10);

  // C. Şimdi renk sensörünü başlatıyoruz (0x29 adresinde kalacak)
  if (!tcs.begin()) {
    Serial.println("SENS_ERR:COLOR");
  }

  // --- 2. MOTOR KURULUMLARI ---
  pwm.begin();
  pwm.setPWMFreq(60);
  // İlk açılışta robotu güvenli yüksekliğe al
  motorlariSur(curA[0], curA[1], curA[2], curA[3], curA[4], curA[5]);
}

// Serbest Ara Nokta Sürüşü
void araNoktaGit(int t, int o, int d, int br, int bp, int k, int hiz) {
  int targets[6] = {t, o, d, br, bp, k};
  bool moving = true;
  while (moving && !stopFlag) {
    moving = false;
    for (int i = 0; i < 6; i++) {
      if (curA[i] < targets[i]) { curA[i]++; moving = true; }
      else if (curA[i] > targets[i]) { curA[i]--; moving = true; }
    }
    motorlariSur(curA[0], curA[1], curA[2], curA[3], curA[4], curA[5]);
    delay(hiz);
    checkStop();
  }
}

// 6 Eksenli Senkronize Yumuşak Hareket
void yavasSur(int targetIdx, int gripperA, int hiz) {
  araNoktaGit(poses[targetIdx][0], poses[targetIdx][1], poses[targetIdx][2], 
              poses[targetIdx][3], poses[targetIdx][4], gripperA, hiz);
}

// Düşük Seviye Servo Sürücü (Mapping + Kalibrasyon Offseti)
void motorlariSur(int t, int o, int d, int br, int bp, int k) {
  // Kalibrasyon offsetlerini uygula: gerçek servo açısı = kullanıcı açısı - offset
  t  = constrain(t  - OFFSET[0], TABAN_MIN, TABAN_MAX); // Taban: 0° ile 200° genişletilmiş aralık
  o  = constrain(o  - OFFSET[1], 0, 180);
  d  = constrain(d  - OFFSET[2], 0, 180);
  br = constrain(br - OFFSET[3], 0, 180);
  bp = constrain(bp - OFFSET[4], 0, 180);
  k  = constrain(k  - OFFSET[5], 0, 180);

  // Taban servosu: 0° ile 200° aralığına genişletildi (PWM 115-742)
  // Dikkat: 742 PWM civarında servo tekrar sürekli dönüşe geçebilir.
  pwm.setPWM(0, 0, map(t, TABAN_MIN, TABAN_MAX, 115, 742)); 
  pwm.setPWM(1, 0, map(o, 0, 180, 150, 600));
  pwm.setPWM(2, 0, map(d, 0, 180, 600, 150)); // Dirsek (Ters)
  pwm.setPWM(3, 0, map(br, 0, 180, 150, 600));
  pwm.setPWM(4, 0, map(bp, 0, 180, 150, 600));
  pwm.setPWM(5, 0, map(k, 0, 180, 150, 600));
}

// Acil durdurma kontrolü
void checkStop() {
  if (Serial.available() > 0) {
    String check = Serial.readStringUntil('\n');
    check.trim(); // Temizle
    if (check == "STOP") stopFlag = true;
  }
}

void loop() {
  // === A. CANLI SENSÖR VERİSİ GÖNDERİMİ ===
  if (millis() - lastSensorTime > 200) {
    VL53L0X_RangingMeasurementData_t measure;
    lox.rangingTest(&measure, false);
    
    uint16_t r, g, b, c;
    tcs.getRawData(&r, &g, &b, &c);

    Serial.print("SENSORS:");
    if (measure.RangeStatus != 4) Serial.print(measure.RangeMilliMeter);
    else Serial.print("8191"); // Menzil dışı
    Serial.print(":"); Serial.print(r);
    Serial.print(":"); Serial.print(g);
    Serial.print(":"); Serial.println(b);
    
    lastSensorTime = millis();
  }

  // === B. SERİ PORT KOMUT ALIMI (Arayüzden Gelenler) ===
  if (Serial.available() > 0) {
    String input = Serial.readStringUntil('\n');
    input.trim();

    // --- OTOMASYON BAŞLAT ---
    if (input == "START") {
      stopFlag = false;
      int gOmuz = poses[18][1];   // Güvenli Omuz (Dönüş)
      int gDirsek = poses[18][2]; // Güvenli Dirsek
      int dly = map(speedLevel, 1, 10, 35, 5); // 1 yavaş, 10 hızlı

      // AŞAMA 1: KUTU TARAMA
      for(int i=0; i<8; i++) {
        if(stopFlag) break;
        int kIdx = 10 + i;
        araNoktaGit(poses[kIdx][0], gOmuz, gDirsek, poses[kIdx][3], poses[kIdx][4], gripperOpenA, dly);
        delay(200);
        yavasSur(kIdx, gripperOpenA, dly);
        delay(500); 
        
        uint16_t r, g, b, c;
        tcs.getRawData(&r, &g, &b, &c);
        boxColors[i] = detectColor(r, g, b, true);
        boxFull[i] = false;
        
        araNoktaGit(curA[0], gOmuz, gDirsek, curA[3], curA[4], gripperOpenA, dly);
        delay(200);
      }

      // AŞAMA 2: KÜP TAŞIMA
      for(int i=0; i<9; i++) {
        if(stopFlag) break;
        int cIdx = 1 + i;
        
        araNoktaGit(poses[cIdx][0], gOmuz, gDirsek, poses[cIdx][3], poses[cIdx][4], gripperOpenA, dly);
        delay(200);
        
        yavasSur(cIdx, gripperOpenA, dly);
        delay(500); 
        
        uint16_t r, g, b, c;
        tcs.getRawData(&r, &g, &b, &c);
        int cubeColor = detectColor(r, g, b, false);
        
        if (cubeColor == 0) {
            araNoktaGit(curA[0], gOmuz, gDirsek, curA[3], curA[4], gripperOpenA, dly);
            delay(200);
            continue;
        }
        
        motorlariSur(curA[0], curA[1], curA[2], curA[3], curA[4], gripperCloseA);
        delay(500); 
        curA[5] = gripperCloseA; 
        
        araNoktaGit(curA[0], gOmuz, gDirsek, curA[3], curA[4], gripperCloseA, dly);
        delay(200);

        int targetBoxIdx = -1;
        for(int j=0; j<4; j++) {
            if(boxColors[j] == cubeColor && !boxFull[j]) { targetBoxIdx = j; break; }
        }
        if (targetBoxIdx == -1) {
            for(int j=4; j<8; j++) {
                if(boxColors[j] == cubeColor && !boxFull[j]) { targetBoxIdx = j; break; }
            }
        }
        
        if (targetBoxIdx != -1) {
            int targetCoordIdx = 10 + targetBoxIdx;
            boxFull[targetBoxIdx] = true; 
            
            araNoktaGit(poses[targetCoordIdx][0], gOmuz, gDirsek, poses[targetCoordIdx][3], poses[targetCoordIdx][4], gripperCloseA, dly);
            delay(200);
            
            yavasSur(targetCoordIdx, gripperCloseA, dly);
            delay(300);
            motorlariSur(curA[0], curA[1], curA[2], curA[3], curA[4], gripperOpenA); 
            delay(500);
            curA[5] = gripperOpenA;
            
            araNoktaGit(curA[0], gOmuz, gDirsek, curA[3], curA[4], gripperOpenA, dly);
            delay(200);
        } else {
            // Eşleşen kutu yoksa başlangıca at
            araNoktaGit(poses[0][0], gOmuz, gDirsek, poses[0][3], poses[0][4], gripperCloseA, dly);
            delay(200);
            yavasSur(0, gripperOpenA, dly);
            delay(500);
            araNoktaGit(curA[0], gOmuz, gDirsek, curA[3], curA[4], gripperOpenA, dly);
        }
      }
      
      if(!stopFlag) {
        yavasSur(0, gripperOpenA, dly); 
      }
    } 
    else if (input.startsWith("SET_SPEED:")) {
      speedLevel = input.substring(10).toInt();
    }
    else if (input.startsWith("SET_GRIPO:")) {
      gripperOpenA = input.substring(10).toInt();
    }
    else if (input.startsWith("SET_GRIPC:")) {
      gripperCloseA = input.substring(10).toInt();
    }
    else if (input.startsWith("SET_POS:")) {
      int firstSep = input.indexOf(':', 8);
      int idx = input.substring(8, firstSep).toInt();
      String vals = input.substring(firstSep + 1);
      
      int vIdx = 0;
      int startPos = 0;
      int commaPos = vals.indexOf(',');
      while (commaPos != -1 && vIdx < 4) {
        poses[idx][vIdx++] = vals.substring(startPos, commaPos).toInt();
        startPos = commaPos + 1;
        commaPos = vals.indexOf(',', startPos);
      }
      poses[idx][4] = vals.substring(startPos).toInt(); 
      Serial.print("UPDATED_POS:"); Serial.println(idx);
    }
    else if (input.startsWith("SET_THRESH:")) {
      int s1 = input.indexOf(':', 11);
      int s2 = input.indexOf(':', s1 + 1);
      int s3 = input.indexOf(':', s2 + 1);
      
      thresh_bb = input.substring(11, s1).toFloat();
      thresh_sb = input.substring(s1 + 1, s2).toFloat();
      thresh_br = input.substring(s2 + 1, s3).toFloat();
      thresh_sr = input.substring(s3 + 1).toFloat();
    }
    else if (input.startsWith("SET_BTHRESH:")) {
      int s1 = input.indexOf(':', 12);
      int s2 = input.indexOf(':', s1 + 1);
      int s3 = input.indexOf(':', s2 + 1);
      
      b_thresh_bb = input.substring(12, s1).toFloat();
      b_thresh_sb = input.substring(s1 + 1, s2).toFloat();
      b_thresh_br = input.substring(s2 + 1, s3).toFloat();
      b_thresh_sr = input.substring(s3 + 1).toFloat();
    }
    // --- YENİ EKLENEN: PÜRÜZSÜZ HEDEF KOMUTU ---
    else if (input.startsWith("GOTO:")) {
      stopFlag = false;
      int s1 = input.indexOf(',', 5);
      int s2 = input.indexOf(',', s1 + 1);
      int s3 = input.indexOf(',', s2 + 1);
      int s4 = input.indexOf(',', s3 + 1);
      
      int hT = input.substring(5, s1).toInt();
      int hO = input.substring(s1 + 1, s2).toInt();
      int hD = input.substring(s2 + 1, s3).toInt();
      int hBR = input.substring(s3 + 1, s4).toInt();
      int hBP = input.substring(s4 + 1).toInt();
      
      int dly = map(speedLevel, 1, 10, 35, 5); // Arayüzdeki hızı kullanır
      araNoktaGit(hT, hO, hD, hBR, hBP, curA[5], dly);
    }
    // --- MANUEL SLIDER KONTROLÜ ---
    else if (input.indexOf(':') != -1) {
      int sep = input.indexOf(':');
      int ch = input.substring(0, sep).toInt();
      int ang = input.substring(sep + 1).toInt();
      curA[ch] = ang;
      motorlariSur(curA[0], curA[1], curA[2], curA[3], curA[4], curA[5]);
    }
  }
}
