# My Kolej - Profesyonel Robot Kontrol Ünitesi

Bu proje, bir robotik kodlama ve otomasyon uygulaması olan "My Kolej Endüstriyel Robot Kol" sisteminin bilgisayar arayüzüdür. Arayüz Python dilinde yazılmış olup, Arduino gibi bir mikrodenetleyici ile seri port üzerinden haberleşerek robot kolun manuel kontrolünü sensör verileriyle destekler ve otomasyon işlemlerini gerçekleştirir.

## 🛠️ Gereksinimler

Projenin çalışabilmesi için bilgisayarınızda **Python 3.x** sürümünün yüklü olması gerekmektedir. Eğer bilgisayarınızda Python yüklü değilse, [python.org](https://www.python.org/downloads/) adresinden indirip kurabilirsiniz (Kurulum esnasında "Add Python to PATH" seçeneğini işaretlemeyi unutmayınız).

## 📦 Kütüphane Kurulumları

Proje genel olarak Python'un standart kütüphanelerini (`tkinter`, `threading`, `time`) kullanmaktadır, dolayısıyla bu standart kütüphaneler için bir kurulum yapmanıza gerek yoktur.

Ancak donanımla seri haberleşmenin sağlanabilmesi için dışarıdan **Pyserial** kütüphanesinin kurulması gerekir. 

Komut satırını (CMD, PowerShell veya Terminal) açın ve aşağıdaki kodu çalıştırın:

```bash
pip install pyserial
```

## 🚀 Nasıl Çalıştırılır?

1. Gerekli kütüphane kurulumlarını (`pyserial`) tamamlayın.
2. Robotunuzun (veya Arduino kartınızın) USB kablo ile bilgisayara bağlı olduğundan emin olun.
3. Proje dizininde (bu dosyanın bulunduğu klasörde) terminal veya komut satırını açın.
4. Uygulamayı başlatmak için aşağıdaki kodu çalıştırın:

```bash
python robot_kontrol.py
```

**(Alternatif)** Eğer kurulumlarınızı yaptıysanız, `robot_kontrol.py` dosyasına çift tıklayarak da uygulamayı başlatabilirsiniz.

---
### 💡 Notlar
- Arayüz açıldığında **Bağlantı Ayarları** kısmından robotun bağlı olduğu "COM" portunu seçip **Bağlan** butonuna basınız.
- Aksi takdirde bağlantı sağlanamazsa port ismini doğru seçtiğinize ve uygulamanın başka bir program (örneğin Arduino IDE Serial Monitor) tarafından meşgul edilmediğine dikkat ediniz.
