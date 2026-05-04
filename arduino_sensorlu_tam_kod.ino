#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver();

// --- SERVO KALİBRASYON OFFSETLERİ ---
const int OFFSET[6] = {0, 0, 0, 26, 50, 0}; // T, O, D, BR, BP, K

const int TABAN_MIN = 0;
const int TABAN_MAX = 200;

// --- KOORDİNAT HAFIZASI (36 NOKTA) ---
int poses[36][5];

int speedLevel = 5;
int gripperOpenA = 150;
int gripperCloseA = 10;

int kutuHafizasi[8] = {0}; 
bool kutuDolu[8] = {false};

int curA[6] = {90, 90, 90, 90, 90, 90}; 
bool stopFlag = false;

int lastDetection = 0; 
unsigned long lastDetectionTime = 0;

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200); 

  Wire.begin();
  Wire.setClock(100000); 

  for (int i = 0; i < 36; i++) {
    for (int j = 0; j < 5; j++) {
      poses[i][j] = 90;
    }
  }

  pwm.begin();
  pwm.setPWMFreq(60);
  motorlariSur(curA[0], curA[1], curA[2], curA[3], curA[4], curA[5]);
}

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
    processSerial1(); 
  }
}

void yavasSur(int targetIdx, int gripperA, int hiz) {
  araNoktaGit(poses[targetIdx][0], poses[targetIdx][1], poses[targetIdx][2], 
              poses[targetIdx][3], poses[targetIdx][4], gripperA, hiz);
}

// ---------------------------------------------------------
// YENİ: Çarpışmaları Önleyen Güvenli Geçiş Fonksiyonu
// Önce yukarı kalkar, havada döner, sonra hedef noktaya iner
// ---------------------------------------------------------
void guvenliGecis(int targetIdx, int gripperA, int hiz) {
  // GÜVENLİ TRANSİT POZİSYONU: Arayüzdeki 35 Numaralı "Dönüş" noktasının açıları kullanılır.
  int gOmuz = poses[35][1];
  int gDirsek = poses[35][2];
  int gBR = poses[35][3];
  int gBP = poses[35][4];
  
  // 1. ADIM: İLK OLARAK SADECE OMUZU KALDIR (Yeri süpürmeyi ve öne atılmayı engeller)
  araNoktaGit(curA[0], gOmuz, curA[2], curA[3], curA[4], curA[5], hiz);
  delay(100);

  // 2. ADIM: OMUZ HAVADAYKEN DİRSEK VE BİLEĞİ TOPLA
  araNoktaGit(curA[0], gOmuz, gDirsek, gBR, gBP, curA[5], hiz);
  delay(100);

  // 3. ADIM: EN TEPEDE, HAVADA İKEN HEDEF NOKTAYA DÖN
  araNoktaGit(poses[targetIdx][0], gOmuz, gDirsek, gBR, gBP, gripperA, hiz);
  delay(100);

  // 4. ADIM: HEDEFİN TAM HİZASINA GELDİKTEN SONRA AŞAĞI İN
  yavasSur(targetIdx, gripperA, hiz);
  delay(300);
}

void motorlariSur(int t, int o, int d, int br, int bp, int k) {
  t  = constrain(t  - OFFSET[0], TABAN_MIN, TABAN_MAX); 
  o  = constrain(o  - OFFSET[1], 0, 180);
  d  = constrain(d  - OFFSET[2], 0, 180);
  br = constrain(br - OFFSET[3], 0, 180);
  bp = constrain(bp - OFFSET[4], 0, 180);
  k  = constrain(k  - OFFSET[5], 0, 180);

  pwm.setPWM(0, 0, map(t, TABAN_MIN, TABAN_MAX, 115, 742)); 
  pwm.setPWM(1, 0, map(o, 0, 180, 150, 600));
  pwm.setPWM(2, 0, map(d, 0, 180, 600, 150)); 
  pwm.setPWM(3, 0, map(br, 0, 180, 150, 600));
  pwm.setPWM(4, 0, map(bp, 0, 180, 150, 600));
  pwm.setPWM(5, 0, map(k, 0, 180, 150, 600));
}

void checkStop() {
  if (Serial.available() > 0) {
    char c = Serial.peek();
    if (c == 'S') { 
      String check = Serial.readStringUntil('\n');
      check.trim(); 
      if (check == "STOP") stopFlag = true;
    }
  }
}

void processSerial1() {
  if (Serial1.available() > 0) {
    String data = Serial1.readStringUntil('\n');
    data.trim();
    if (data.length() > 0) {
      Serial.println(data); // ESP32'den gelen veriyi anında PC'ye (Python arayüzüne) gönder
      if (data.indexOf(">>> TESPIT:") != -1) {
        lastDetectionTime = millis();
        if (data.indexOf("BUYUK KIRMIZI KUP") != -1) lastDetection = 1;
        else if (data.indexOf("KUCUK KIRMIZI KUP") != -1) lastDetection = 2;
        else if (data.indexOf("BUYUK KIRMIZI KUTU") != -1) lastDetection = 3;
        else if (data.indexOf("KUCUK KIRMIZI KUTU") != -1) lastDetection = 4;
        else if (data.indexOf("BUYUK MAVI KUP") != -1) lastDetection = 5;
        else if (data.indexOf("KUCUK MAVI KUP") != -1) lastDetection = 6;
        else if (data.indexOf("BUYUK MAVI KUTU") != -1) lastDetection = 7;
        else if (data.indexOf("KUCUK MAVI KUTU") != -1) lastDetection = 8;
        else if (data.indexOf("YOK") != -1) lastDetection = 0;
      }
    }
  }
}

String typeToStr(int type) {
  if (type == 1) return "BUYUK KIRMIZI KUP";
  if (type == 2) return "KUCUK KIRMIZI KUP";
  if (type == 3) return "BUYUK KIRMIZI KUTU";
  if (type == 4) return "KUCUK KIRMIZI KUTU";
  if (type == 5) return "BUYUK MAVI KUP";
  if (type == 6) return "KUCUK MAVI KUP";
  if (type == 7) return "BUYUK MAVI KUTU";
  if (type == 8) return "KUCUK MAVI KUTU";
  return "YOK";
}

int waitForDetection() {
  // 1. Kameranın netleşmesi ve robot kolun titremesinin durması için 2 saniye bekle
  unsigned long waitStart = millis();
  while(millis() - waitStart < 2000 && !stopFlag) {
    processSerial1(); // Bu esnada gelen eski/hatalı verileri çöpe at
    checkStop();
    delay(50);
  }
  
  // 2. Şimdi okumaya başla (Toplam 5 saniyeye tamamlamak için 3 saniye boyunca dinle)
  lastDetection = 0;
  int detected = 0;
  unsigned long readStart = millis();
  while (millis() - readStart < 3000 && !stopFlag) {
    processSerial1();
    checkStop();
    // YOK harici bir şey yakalarsan hafızada tut
    if (lastDetection > 0) {
      detected = lastDetection;
    }
    delay(50);
  }
  
  return detected;
}

void loop() {
  processSerial1();

  if (Serial.available() > 0) {
    String input = Serial.readStringUntil('\n');
    input.trim();

    if (input == "START") {
      stopFlag = false;
      int dly = map(speedLevel, 1, 10, 35, 5); 

      Serial.println("SYS: Otonom Basladi - Kutu Taramasi");

      // AŞAMA 1: KUTU TARAMA (19-26)
      for(int i=0; i<8; i++) {
        if(stopFlag) break;
        int kIdx = 19 + i;
        
        // Yukarı kalkarak kutu okuma noktasına in
        guvenliGecis(kIdx, gripperOpenA, dly);
        
        // 5 saniye stabilizasyon ve okuma beklemesi
        int algilanan = waitForDetection();
        
        // Kutu okurken yanlışlıkla Küp okursa (Küp renklerini Kutu'ya çevir)
        if (algilanan == 1) algilanan = 3; 
        else if (algilanan == 2) algilanan = 4; 
        else if (algilanan == 5) algilanan = 7; 
        else if (algilanan == 6) algilanan = 8; 

        kutuHafizasi[i] = algilanan;
        kutuDolu[i] = false;
        
        Serial.print("SYS: Kutu "); Serial.print(i+1); Serial.print(" - ");
        Serial.print(typeToStr(algilanan)); Serial.println(" -- kaydedildi");
      }

      Serial.println("SYS: Kutu Taramasi Bitti. Kup Tasima Basliyor.");

      // AŞAMA 2: KÜP TAŞIMA (1-9) -> Okuma: 1-9, Alma: 10-18
      for(int i=0; i<9; i++) {
        if(stopFlag) break;
        int cOkumaIdx = 1 + i;
        int cAlmaIdx = 10 + i;
        
        // Küp okuma noktasına havadan güvenli geçiş yap
        guvenliGecis(cOkumaIdx, gripperOpenA, dly);
        
        // 5 saniye bekle ve tespit et
        int cubeColor = waitForDetection();
        
        // --- ESNEME/KURTARMA MANTIĞI ---
        // Küp yerine Kutu tespit edildiyse, onu Küp olarak kabul et
        if (cubeColor == 3) cubeColor = 1; 
        else if (cubeColor == 4) cubeColor = 2; 
        else if (cubeColor == 7) cubeColor = 5; 
        else if (cubeColor == 8) cubeColor = 6; 

        int targetBoxIdx = -1;
        int expectedBoxType = 0;
        
        // Eğer rengi biliyorsak, uygun kutuyu hafızada ara
        if (cubeColor != 0) {
            if (cubeColor == 1) expectedBoxType = 3;
            else if (cubeColor == 2) expectedBoxType = 4;
            else if (cubeColor == 5) expectedBoxType = 7;
            else if (cubeColor == 6) expectedBoxType = 8;
            
            for(int j=0; j<8; j++) {
                if(kutuHafizasi[j] == expectedBoxType && !kutuDolu[j]) { targetBoxIdx = j; break; }
            }
        }
        
        // Eğer renk okunamadıysa (0) VEYA doğru kutu bulunamadıysa -> BOŞ OLAN İLK KUTUYA BIRAK
        if (targetBoxIdx == -1) {
            for(int j=0; j<8; j++) {
                if(!kutuDolu[j]) { targetBoxIdx = j; break; }
            }
        }

        // EĞER HİÇ BOŞ KUTU KALMADIYSA (Tüm 8 kutu dolduysa, 9. küpü hiç alma!)
        if (targetBoxIdx == -1) {
            Serial.print("SYS: Kup Alani "); Serial.print(i+1); Serial.println(" - BOS KUTU KALMADI! Bu kup atlanacak.");
            continue; 
        }

        if (cubeColor == 0) {
            Serial.print("SYS: Kup Alani "); Serial.print(i+1); Serial.println(" - YOK (OKUNAMADI) -- Rastgele bos kutuya goturulecek!");
        } else {
            Serial.print("SYS: Kup Alani "); Serial.print(i+1); Serial.print(" - ");
            Serial.print(typeToStr(cubeColor)); Serial.println(" -- alinmaya gidiliyor");
        }

        // Renk bulunsa da bulunmasa da ALMA pozisyonuna in
        yavasSur(cAlmaIdx, gripperOpenA, dly);
        delay(300);

        motorlariSur(curA[0], curA[1], curA[2], curA[3], curA[4], gripperCloseA);
        delay(500); 
        curA[5] = gripperCloseA; 
        
        int targetCoordIdx = 27 + targetBoxIdx; // Bırakma: 27-34
        kutuDolu[targetBoxIdx] = true; 
        
        Serial.print("SYS: Kup Hedef Kutuya Goturuluyor: Kutu "); Serial.println(targetBoxIdx+1);

        // Bırakma noktasına güvenli (havadan) geçiş
        guvenliGecis(targetCoordIdx, gripperCloseA, dly);
        
        motorlariSur(curA[0], curA[1], curA[2], curA[3], curA[4], gripperOpenA); 
        delay(500);
        curA[5] = gripperOpenA;
      }
      
      if(!stopFlag) {
        Serial.println("SYS: Otonom Gorev Tamamlandi.");
        guvenliGecis(0, gripperOpenA, dly); 
      } else {
        Serial.println("SYS: Otonom DURDURULDU.");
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
      
      if (idx >= 0 && idx < 36) {
        int vIdx = 0;
        int startPos = 0;
        int commaPos = vals.indexOf(',');
        while (commaPos != -1 && vIdx < 4) {
          poses[idx][vIdx++] = vals.substring(startPos, commaPos).toInt();
          startPos = commaPos + 1;
          commaPos = vals.indexOf(',', startPos);
        }
        poses[idx][4] = vals.substring(startPos).toInt(); 
      }
      Serial.println("HAZIR"); 
    }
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
      
      int dly = map(speedLevel, 1, 10, 35, 5);
      araNoktaGit(hT, hO, hD, hBR, hBP, curA[5], dly);
    }
    else if (input.indexOf(':') != -1 && input.indexOf(',') == -1) {
      int sep = input.indexOf(':');
      int ch = input.substring(0, sep).toInt();
      int ang = input.substring(sep + 1).toInt();
      if (ch >= 0 && ch <= 5) {
        curA[ch] = ang;
        motorlariSur(curA[0], curA[1], curA[2], curA[3], curA[4], curA[5]);
      }
    }
  }
}
