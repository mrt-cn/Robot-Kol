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
// 180° yetmiyor, 190°'ye genişletildi (soldaki kutuya ulaşmak için).
// DİKKAT: 190'ın üzerine ÇIKMAYIN! Servo tam tur dönmeye başlayabilir!
const int TABAN_MAX = 190;  // Güvenli üst sınır (varsayılan 180'di)

// --- KOORDİNAT HAFIZASI ---
// 7 adet durak (Küp1,2,3 - Kutu1,2,3 - Dönüş) x 6 servo
// NOT: BR ve BP değerleri offset uygulanmış (fiziksel açı) olarak girilmiştir.
int poses[7][6] = {
  {95, 3, 173, 93, 108, 10},   // 0: Küp 1  (BR:67+26=93, BP:58+50=108)
  {83, 32, 107, 93, 131, 10},  // 1: Küp 2  (BR:67+26=93, BP:81+50=131)
  {74, 3, 173, 93, 114, 10},   // 2: Küp 3  (BR:67+26=93, BP:64+50=114)
  {162, 61, 81, 93, 127, 150}, // 3: Kutu 1 (BR:67+26=93, BP:77+50=127)
  {14, 56, 85, 93, 131, 150},  // 4: Kutu 2 (BR:67+26=93, BP:81+50=131)
  {180, 55, 89, 93, 114, 150}, // 5: Kutu 3 (BR:67+26=93, BP:64+50=114)
  {90, 95, 100, 93, 122, 150}  // 6: Dönüş  (BR:67+26=93, BP:72+50=122)
};

int curA[6] = {90, 95, 100, 93, 122, 150}; // Başlangıç pozisyonu (kalibre edilmiş)
bool stopFlag = false;

// Sensör zamanlayıcısı
unsigned long lastSensorTime = 0;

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
  t  = constrain(t  - OFFSET[0], 0, TABAN_MAX); // Taban: 0-190° genişletilmiş aralık
  o  = constrain(o  - OFFSET[1], 0, 180);
  d  = constrain(d  - OFFSET[2], 0, 180);
  br = constrain(br - OFFSET[3], 0, 180);
  bp = constrain(bp - OFFSET[4], 0, 180);
  k  = constrain(k  - OFFSET[5], 0, 180);

  // Taban servosu: 0-190° aralığına genişletildi (PWM 115-711)
  // 360° dijital servo olduğu için 711 üzerine ÇIKILMAMALI!
  pwm.setPWM(0, 0, map(t, 0, TABAN_MAX, 115, 711)); 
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
      int gOmuz = poses[6][1];   // Güvenli Omuz
      int gDirsek = poses[6][2]; // Güvenli Dirsek

      for(int k=0; k<3; k++) { 
        if(stopFlag) break;

        // A. KÜPÜN ÜZERİNE GİT
        araNoktaGit(poses[k][0], gOmuz, gDirsek, poses[k][3], poses[k][4], 150, 15);
        delay(200);

        // B. KÜPE DİKİNE İN VE TUT
        yavasSur(k, 150, 15); delay(300); 
        yavasSur(k, 10, 15);  delay(500); 

        // C. DİKİNE KALK
        araNoktaGit(curA[0], gOmuz, gDirsek, curA[3], curA[4], 10, 15);
        delay(200);

        // D. KUTUNUN ÜZERİNE HAVADAN DÖN
        araNoktaGit(poses[k+3][0], gOmuz, gDirsek, poses[k+3][3], poses[k+3][4], 10, 15);
        delay(200);

        // E. KUTUYA DİKİNE İN VE BIRAK
        yavasSur(k+3, 10, 15);  delay(300); 
        yavasSur(k+3, 150, 15); delay(500); 

        // F. DİKİNE GERİ KALK
        araNoktaGit(curA[0], gOmuz, gDirsek, curA[3], curA[4], 150, 15);
        delay(200);
      }
      
      // Görev bitince güvenli merkeze dön
      if(!stopFlag) {
        yavasSur(6, 150, 15);
      }
    } 

    // --- KOORDİNATLARI GÜNCELLE ---
    else if (input.startsWith("SET_POS:")) {
      int firstSep = input.indexOf(':', 8);
      int idx = input.substring(8, firstSep).toInt();
      String vals = input.substring(firstSep + 1);
      
      int vIdx = 0;
      int startPos = 0;
      int commaPos = vals.indexOf(',');
      while (commaPos != -1 && vIdx < 5) {
        poses[idx][vIdx++] = vals.substring(startPos, commaPos).toInt();
        startPos = commaPos + 1;
        commaPos = vals.indexOf(',', startPos);
      }
      poses[idx][5] = vals.substring(startPos).toInt(); 
      Serial.print("UPDATED_POS:"); Serial.println(idx);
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
