import tkinter as tk
from tkinter import ttk, messagebox
import serial
import serial.tools.list_ports
import time
import threading

class RobotControlApp:
    def __init__(self, root):
        self.root = root
        self.root.title("🤖 My Kolej - Robotik Kol Kontrol Ünitesi")
        self.root.geometry("600x950")
        self.root.configure(bg="#f0f0f0")
        
        self.serial_conn = None
        self.running = True

        # --- BAŞLIK ---
        header = tk.Frame(root, bg="#1e3d59", pady=10)
        header.pack(fill="x")
        tk.Label(header, text="MY KOLEJ ROBOTİK SİSTEMLER", font=("Helvetica", 16, "bold"), fg="white", bg="#1e3d59").pack()
        tk.Label(header, text="MEB ROBOT 2026 - ENDÜSTRİYEL KOL", font=("Helvetica", 10), fg="#ffc13b", bg="#1e3d59").pack()

        # --- BAĞLANTI PANELİ ---
        conn_frame = tk.LabelFrame(root, text=" Bağlantı Ayarları ", padx=10, pady=10)
        conn_frame.pack(fill="x", padx=20, pady=10)
        
        self.port_combo = ttk.Combobox(conn_frame, values=self.get_ports())
        self.port_combo.pack(side="left", padx=5)
        
        self.btn_connect = tk.Button(conn_frame, text="Bağlan", bg="#2ecc71", fg="white", 
                                     font=("bold"), width=15, command=self.connect_serial)
        self.btn_connect.pack(side="left", padx=5)

        # --- CANLI SENSÖR PANELİ ---
        sensor_frame = tk.LabelFrame(root, text=" Canlı Sensör Verileri (Gözlem) ", padx=10, pady=10, fg="#d9534f")
        sensor_frame.pack(fill="x", padx=20, pady=5)
        
        self.lbl_dist = tk.Label(sensor_frame, text="Mesafe: -- mm", font=("Courier", 14, "bold"), fg="#333")
        self.lbl_dist.pack(anchor="w")
        
        self.lbl_color_text = tk.Label(sensor_frame, text="Algılanan Nesne: --", font=("Courier", 12, "bold"), fg="blue")
        self.lbl_color_text.pack(anchor="w")
        
        self.lbl_rgb = tk.Label(sensor_frame, text="RGB Değerleri: (0, 0, 0)", font=("Courier", 10))
        self.lbl_rgb.pack(anchor="w")
        
        self.color_display = tk.Canvas(sensor_frame, width=100, height=30, bg="gray", highlightthickness=1)
        self.color_display.pack(anchor="w", pady=5)

        # --- MANUEL KONTROL (6 EKSEN) ---
        slider_frame = tk.LabelFrame(root, text=" Manuel Eksen Kontrolü & Kalibrasyon ", padx=10, pady=10)
        slider_frame.pack(fill="both", padx=20, pady=5, expand=True)
        
        self.sliders = {}
        # MEB Kılavuzu 2.4 maddesine göre eklemli tip (articulated) robot eksenleri 
        kanallar = [
            (0, "Taban Dönüş (Eksen 1)", 90),
            (1, "Omuz Eğimi (Eksen 2)", 120),
            (2, "Dirsek Eğimi (Eksen 3)", 70),
            (3, "Bilek Rotasyon (Eksen 4)", 90),
            (4, "Bilek Pitch (Eksen 5)", 90),
            (5, "Kıskaç (Gripper)", 124) # Kıskaç serbestlik derecesi sayılmaz [cite: 99]
        ]
        
        for ch, name, start in kanallar:
            lbl = tk.Label(slider_frame, text=name, font=("Helvetica", 9, "bold"))
            lbl.pack(anchor="w")
            
            s = tk.Scale(slider_frame, from_=0, to=180, orient="horizontal", 
                         length=520, troughcolor="#ddd", activebackground="#1e3d59")
            s.set(start)
            s.pack(pady=2)
            # Fare bırakıldığında veri gönderilir (Ağı trafiğini azaltmak için)
            s.bind("<ButtonRelease-1>", lambda e, c=ch, val=s: self.send_angle(c, val.get()))
            self.sliders[ch] = s

        # --- OTONOM BAŞLATMA ---
        self.btn_auto = tk.Button(root, text="🚀 OTOMASYONU BAŞLAT", font=("Helvetica", 14, "bold"),
                                  bg="#1e3d59", fg="white", height=2, command=self.start_automation)
        self.btn_auto.pack(fill="x", padx=20, pady=15)

    def get_ports(self):
        return [port.device for port in serial.tools.list_ports.comports()]

    def connect_serial(self):
        if self.serial_conn and self.serial_conn.is_open:
            self.serial_conn.close()
            self.btn_connect.config(text="Bağlan", bg="#2ecc71")
            return

        port = self.port_combo.get()
        if not port:
            messagebox.showwarning("Uyarı", "Lütfen bir COM port seçin!")
            return

        try:
            self.serial_conn = serial.Serial(port, 115200, timeout=0.1)
            self.btn_connect.config(text="Bağlantıyı Kes", bg="#d9534f")
            threading.Thread(target=self.read_serial, daemon=True).start()
        except Exception as e:
            messagebox.showerror("Hata", f"Bağlantı kurulamadı: {e}")

    def read_serial(self):
        while self.running:
            if self.serial_conn and self.serial_conn.is_open:
                try:
                    line = self.serial_conn.readline().decode('utf-8').strip()
                    if line.startswith("SENSORS:"):
                        parts = line.split(":")
                        dist = parts[1]
                        r, g, b = int(parts[2]), int(parts[3]), int(parts[4])
                        
                        self.lbl_dist.config(text=f"Mesafe: {dist} mm")
                        self.lbl_rgb.config(text=f"RGB: ({r}, {g}, {b})")
                        
                        # Görsel kutu güncelleme
                        nr, ng, nb = min(r // 4, 255), min(g // 4, 255), min(b // 4, 255)
                        self.color_display.config(bg=f'#{nr:02x}{ng:02x}{nb:02x}')

                        # --- RENK KARAR MANTIĞI (BU BLOK İÇERİDE OLMALI) ---
                        total = r + g + b
                        if total > 50:
                            # Mavi eşiği sarı küp üzerinde düşük kalır, %22 iyi bir orandır
                            if (b / total) * 100 > 22:
                                c_name = "MAVİ NESNE"
                            # Kırmızı, sarı zeminden (G) en az %25 daha baskın olmalı
                            elif r > g * 1.25:
                                c_name = "KIRMIZI NESNE"
                            else:
                                c_name = "NESNE YOK / BELİRSİZ"
                            
                            self.lbl_color_text.config(text=f"Algılanan: {c_name}")
                except Exception as e:
                    # Hata varsa konsola yazdır ki görebilelim
                    print(f"Hata: {e}") 
            time.sleep(0.05)
    def send_angle(self, ch, val):
        if self.serial_conn and self.serial_conn.is_open:
            komut = f"{ch}:{val}\n"
            self.serial_conn.write(komut.encode())

    def start_automation(self):
        if self.serial_conn and self.serial_conn.is_open:
            self.serial_conn.write(b"START\n")
            print("🚀 Otonom görev tetiklendi!")
        else:
            messagebox.showwarning("Bağlantı Yok", "Lütfen önce robota bağlanın!")

if __name__ == "__main__":
    root = tk.Tk()
    app = RobotControlApp(root)
    
    def on_closing():
        app.running = False
        if app.serial_conn:
            app.serial_conn.close()
        root.destroy()

    root.protocol("WM_DELETE_WINDOW", on_closing)
    root.mainloop()