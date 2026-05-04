import tkinter as tk
from tkinter import ttk, messagebox, scrolledtext
import json
import serial
import serial.tools.list_ports
import threading
import time
import os
import sys

def get_resource_path(relative_path):
    try:
        base_path = sys._MEIPASS
    except Exception:
        base_path = os.path.dirname(os.path.abspath(__file__))
    return os.path.join(base_path, relative_path)

class RobotControlApp:
    def __init__(self, root):
        self.root = root
        self.root.title("🤖 My Kolej - Profesyonel Robot Kontrol Ünitesi V3.5")
        
        screen_width = root.winfo_screenwidth()
        screen_height = root.winfo_screenheight()
        app_height = min(900, screen_height - 50) 
        self.root.geometry(f"1250x{app_height}")
        self.root.configure(bg="#f4f4f4")
        
        self.serial_conn = None
        self.running = True
        self.waiting_for_ack = False
        self.coords_sent = False
        
        if not hasattr(self, 'entries'): self.entries = {}
        
        self.coord_names = [
            "0: Başlangıç Pozisyonu",
            "1: Küp Okuma 1", "2: Küp Okuma 2", "3: Küp Okuma 3", 
            "4: Küp Okuma 4", "5: Küp Okuma 5", "6: Küp Okuma 6", 
            "7: Küp Okuma 7", "8: Küp Okuma 8", "9: Küp Okuma 9",
            "10: Küp Alma 1", "11: Küp Alma 2", "12: Küp Alma 3",
            "13: Küp Alma 4", "14: Küp Alma 5", "15: Küp Alma 6",
            "16: Küp Alma 7", "17: Küp Alma 8", "18: Küp Alma 9",
            "19: Kutu Okuma 1", "20: Kutu Okuma 2", "21: Kutu Okuma 3", "22: Kutu Okuma 4",
            "23: Kutu Okuma 5", "24: Kutu Okuma 6", "25: Kutu Okuma 7", "26: Kutu Okuma 8",
            "27: Kutu Bırakma 1", "28: Kutu Bırakma 2", "29: Kutu Bırakma 3", "30: Kutu Bırakma 4",
            "31: Kutu Bırakma 5", "32: Kutu Bırakma 6", "33: Kutu Bırakma 7", "34: Kutu Bırakma 8",
            "35: Dönüş / Güvenli Pozisyon"
        ]

        # --- ÜST BAŞLIK ---
        header = tk.Frame(root, bg="white", pady=2)
        header.pack(fill="x")

        left_frame = tk.Frame(header, bg="white")
        left_frame.pack(side="left", padx=20)
        right_frame = tk.Frame(header, bg="white")
        right_frame.pack(side="right", padx=20)
        title_frame = tk.Frame(header, bg="white")
        title_frame.pack(expand=True)

        try:
            from PIL import Image, ImageTk
            pil_img1 = Image.open(get_resource_path("logo.png"))
            pil_img1.thumbnail((110, 110), Image.Resampling.LANCZOS)
            self.logo_img = ImageTk.PhotoImage(pil_img1)
            tk.Label(left_frame, image=self.logo_img, bg="white").pack()
        except: pass

        try:
            from PIL import Image, ImageTk
            pil_img2 = Image.open(get_resource_path("takim_logo.png"))
            pil_img2.thumbnail((110, 110), Image.Resampling.LANCZOS)
            self.team_logo_img = ImageTk.PhotoImage(pil_img2)
            tk.Label(right_frame, image=self.team_logo_img, bg="white").pack()
        except: pass

        tk.Label(title_frame, text="ROBOTİK SİSTEMLER KONTROL PANELİ", font=("Helvetica", 16, "bold"), fg="#1e3d59", bg="white").pack()
        tk.Label(title_frame, text="MEB ROBOT 2026 - ENDÜSTRİYEL KOL", font=("Helvetica", 10, "bold"), fg="#d9534f", bg="white").pack(pady=(2, 0))

        tk.Frame(root, bg="#d9534f", height=3).pack(fill="x")

        conn_frame = tk.LabelFrame(root, text=" Bağlantı Ayarları ", padx=10, pady=10)
        conn_frame.pack(fill="x", padx=20, pady=10)
        self.port_combo = ttk.Combobox(conn_frame, values=[p.device for p in serial.tools.list_ports.comports()])
        self.port_combo.pack(side="left", padx=5)
        self.btn_connect = tk.Button(conn_frame, text="Bağlan", bg="#2ecc71", fg="white", font=("bold"), command=self.connect_serial)
        self.btn_connect.pack(side="left", padx=5)

        self.notebook = ttk.Notebook(root)
        self.tab1 = ttk.Frame(self.notebook) 
        self.tab2 = ttk.Frame(self.notebook) 
        self.tab3 = ttk.Frame(self.notebook) 
        self.notebook.add(self.tab1, text=' 🕹️ Manuel Kontrol ')
        self.notebook.add(self.tab2, text=' ⚙️ Otomasyon Ayarları (36 Nokta) ')
        self.notebook.add(self.tab3, text=' 🚀 OTOMASYON ')
        self.notebook.pack(expand=1, fill="both", padx=10, pady=5)

        self.load_settings()
        self.setup_manual_tab()
        self.setup_auto_settings_tab()
        self.setup_automation_tab()

    def update_log(self, message):
        self.log_text.config(state=tk.NORMAL)
        self.log_text.insert(tk.END, message + "\n")
        self.log_text.see(tk.END)
        self.log_text.config(state=tk.DISABLED)

    def setup_manual_tab(self):
        slider_frame = tk.LabelFrame(self.tab1, text=" Manuel Eksen Kalibrasyonu ", padx=10, pady=10)
        slider_frame.pack(fill="both", padx=10, pady=5, expand=True)
        
        slider_frame.columnconfigure(0, weight=1)
        slider_frame.columnconfigure(1, weight=1)
        
        self.sliders = {}
        kanallar = [
            (0, "Taban Dönüş", 0, 200, 90), (1, "Omuz Eğimi", 0, 180, 90), (2, "Dirsek Eğimi", 0, 180, 90),
            (3, "Bilek Rotasyon", 0, 180, 90), (4, "Bilek Pitch", 0, 180, 90), (5, "Kıskaç (Gripper)", 0, 180, 90)
        ]
        
        for i, (ch, name, min_angle, max_angle, start) in enumerate(kanallar):
            row = i // 2
            col = i % 2
            
            f = tk.Frame(slider_frame)
            f.grid(row=row, column=col, padx=10, pady=5, sticky="ew")
            
            tk.Label(f, text=name, font=("Helvetica", 9, "bold")).pack(anchor="w")
            s = tk.Scale(f, from_=min_angle, to=max_angle, orient="horizontal", length=300, troughcolor="#eee")
            s.set(start)
            s.pack(fill="x", pady=2)
            s.bind("<ButtonRelease-1>", lambda e, c=ch, val=s: self.send_angle(c, val.get()))
            self.sliders[ch] = s

        transfer_frame = tk.LabelFrame(self.tab1, text=" Hedef Konuma Aktar (Kısayol) ", padx=10, pady=10)
        transfer_frame.pack(fill="x", padx=10, pady=10)
        
        tk.Label(transfer_frame, text="Kaydedilecek Hedef:").pack(side="left", padx=5)
        self.transfer_combo = ttk.Combobox(transfer_frame, values=self.coord_names, state="readonly", width=30)
        self.transfer_combo.current(0)
        self.transfer_combo.pack(side="left", padx=5)
        
        tk.Button(transfer_frame, text="📌 Değerleri Aktar", command=self.transfer_to_auto, bg="#5cb85c", fg="white", font=("Helvetica", 10, "bold")).pack(side="left", padx=10)
        tk.Button(transfer_frame, text="🚀 Pozisyona Git", command=self.go_to_selected, bg="#5bc0de", fg="white", font=("Helvetica", 10, "bold")).pack(side="left", padx=10)
        
    def transfer_to_auto(self):
        idx = self.transfer_combo.current()
        if idx == -1: return
        
        val_str = f"{self.sliders[0].get()},{self.sliders[1].get()},{self.sliders[2].get()},{self.sliders[3].get()},{self.sliders[4].get()}"
        
        if idx in self.entries:
            self.entries[idx].delete(0, tk.END)
            self.entries[idx].insert(0, val_str)
            self.save_settings() 
            messagebox.showinfo("Başarılı", f"Koordinatlar '{self.coord_names[idx]}' alanına aktarıldı ve kaydedildi!\n\nRobot'a göndermek için Ayarlar sekmesindeki Gönder butonunu kullanın.")

    def go_to_selected(self):
        idx = self.transfer_combo.current()
        if idx == -1 or idx not in self.entries: return
        val_str = self.entries[idx].get()
        parts = val_str.split(',')
        if len(parts) == 5:
            try:
                for ch in range(5):
                    self.sliders[ch].set(int(parts[ch]))
                if self.serial_conn:
                    self.serial_conn.write(f"GOTO:{val_str}\n".encode())
            except Exception as e:
                print("Pozisyona gitme hatası:", e)

    def load_settings(self):
        self.settings_file = get_resource_path("ayarlar.json")
        default_coords = [
            "90,90,90,90,90",         # 0: Başlangıç
            "72,55,38,84,130",        # 1: Küp 1 Okuma
            "94,63,50,105,80",        # 2: Küp 2 Okuma
            "109,58,57,130,80",       # 3: Küp 3 Okuma
            "79,38,91,112,75",        # 4: Küp 4 Okuma
            "95,45,82,112,80",        # 5: Küp 5 Okuma
            "104,43,87,112,80",       # 6: Küp 6 Okuma
            "84,21,127,108,65",       # 7: Küp 7 Okuma
            "95,26,123,108,65",       # 8: Küp 8 Okuma
            "105,26,124,108,75",      # 9: Küp 9 Okuma
            
            "74,46,51,84,130",        # 10: Küp 1 Alma
            "94,49,63,105,80",        # 11: Küp 2 Alma
            "105,47,67,130,80",       # 12: Küp 3 Alma
            "79,32,100,112,75",       # 13: Küp 4 Alma
            "95,35,93,112,80",        # 14: Küp 5 Alma
            "104,31,100,112,80",      # 15: Küp 6 Alma
            "81,9,145,108,25",        # 16: Küp 7 Alma
            "95,12,140,108,65",       # 17: Küp 8 Alma
            "102,7,147,119,75",       # 18: Küp 9 Alma
            
            "190,21,125,110,55",      # 19: Kutu 1 Okuma
            "190,47,70,110,68",       # 20: Kutu 2 Okuma
            "172,23,108,110,90",      # 21: Kutu 3 Okuma
            "170,46,64,110,91",       # 22: Kutu 4 Okuma
            "3,24,123,105,46",        # 23: Kutu 5 Okuma
            "2,46,77,110,58",         # 24: Kutu 6 Okuma
            "19,22,122,110,61",       # 25: Kutu 7 Okuma
            "22,45,78,110,56",        # 26: Kutu 8 Okuma
            
            "186,14,150,105,48",      # 27: Kutu 1 Bırakma
            "190,44,95,105,46",       # 28: Kutu 2 Bırakma
            "172,14,150,105,54",      # 29: Kutu 3 Bırakma
            "169,44,95,105,46",       # 30: Kutu 4 Bırakma
            "3,19,143,105,46",        # 31: Kutu 5 Bırakma
            "0,45,93,105,61",         # 32: Kutu 6 Bırakma
            "19,17,147,105,60",       # 33: Kutu 7 Bırakma
            "32,45,93,105,60",        # 34: Kutu 8 Bırakma
            
            "90,90,90,90,90"          # 35: Dönüş
        ]
        self.app_settings = {"speed": 5, "gripper_close": 10, "gripper_open": 150}
        self.coords_data = default_coords[:]

        if os.path.exists(self.settings_file):
            try:
                with open(self.settings_file, "r") as f:
                    data = json.load(f)
                    # Sadece 36 noktalı array ise (eski 27 ise yoksay, bizim verdiğimiz varsayılanları kullansın)
                    if "coords" in data and len(data["coords"]) == 36:
                        self.coords_data = data["coords"]
                    if "settings" in data:
                        self.app_settings.update(data["settings"])
            except Exception as e:
                print(f"Ayar yükleme hatası: {e}")

    def save_settings(self):
        for i in range(36):
            if i in self.entries:
                self.coords_data[i] = self.entries[i].get()
        
        if hasattr(self, 'speed_var'):
            self.app_settings["speed"] = self.speed_var.get()
            try:
                self.app_settings["gripper_close"] = int(self.grip_c_var.get())
                self.app_settings["gripper_open"] = int(self.grip_o_var.get())
            except:
                pass
                
        data = {"coords": self.coords_data, "settings": self.app_settings}
        try:
            with open(self.settings_file, "w") as f:
                json.dump(data, f, indent=4)
        except Exception as e:
            print(f"Ayar kaydetme hatası: {e}")

    def create_coord_entry(self, parent, text, index, default_val):
        f = tk.Frame(parent)
        f.pack(fill="x", pady=1)
        tk.Label(f, text=text, width=16, anchor="w", font=("Helvetica", 8)).pack(side="left")
        ent = tk.Entry(f, width=14, font=("Courier", 9))
        ent.insert(0, default_val)
        ent.pack(side="left", padx=2)
        self.entries[index] = ent

    def setup_auto_settings_tab(self):
        # Kaydırma çubuğu ekleyerek arayüzü taşmaktan kurtaralım
        canvas = tk.Canvas(self.tab2)
        scrollbar = ttk.Scrollbar(self.tab2, orient="vertical", command=canvas.yview)
        scrollable_frame = tk.Frame(canvas)

        scrollable_frame.bind(
            "<Configure>",
            lambda e: canvas.configure(scrollregion=canvas.bbox("all"))
        )
        canvas.create_window((0, 0), window=scrollable_frame, anchor="nw")
        canvas.configure(yscrollcommand=scrollbar.set)

        canvas.pack(side="left", fill="both", expand=True)
        scrollbar.pack(side="right", fill="y")

        col0_frame = tk.LabelFrame(scrollable_frame, text=" Genel / Küp Okuma ", padx=10, pady=5)
        col0_frame.grid(row=0, column=0, sticky="n", padx=5)

        col1_frame = tk.LabelFrame(scrollable_frame, text=" Küp Alma ", padx=10, pady=5)
        col1_frame.grid(row=0, column=1, sticky="n", padx=5)

        col2_frame = tk.LabelFrame(scrollable_frame, text=" Kutu Okuma ", padx=10, pady=5)
        col2_frame.grid(row=0, column=2, sticky="n", padx=5)

        col3_frame = tk.LabelFrame(scrollable_frame, text=" Kutu Bırakma ", padx=10, pady=5)
        col3_frame.grid(row=0, column=3, sticky="n", padx=5)

        # Col 0
        top_settings = tk.Frame(col0_frame)
        top_settings.pack(fill="x", pady=(0, 5))
        
        tk.Label(top_settings, text="Robot Hızı (1-10):").pack(anchor="w")
        self.speed_var = tk.IntVar(value=self.app_settings.get("speed", 5))
        tk.Scale(top_settings, from_=1, to=10, orient="horizontal", variable=self.speed_var).pack(fill="x")

        tk.Label(top_settings, text="Gripper Kapalı/Açık:").pack(anchor="w", pady=(2,0))
        gf = tk.Frame(top_settings)
        gf.pack(fill="x")
        self.grip_c_var = tk.StringVar(value=str(self.app_settings.get("gripper_close", 10)))
        tk.Entry(gf, textvariable=self.grip_c_var, width=5).pack(side="left", padx=2)
        self.grip_o_var = tk.StringVar(value=str(self.app_settings.get("gripper_open", 150)))
        tk.Entry(gf, textvariable=self.grip_o_var, width=5).pack(side="left", padx=2)

        self.btn_save = tk.Button(col0_frame, text="💾 GÖNDER", bg="#f0ad4e", fg="white", 
                                  font=("bold"), command=self.update_coords_threaded)
        self.btn_save.pack(pady=5, fill="x")

        self.create_coord_entry(col0_frame, "Başlangıç (0)", 0, self.coords_data[0])
        self.create_coord_entry(col0_frame, "Dönüş (35)", 35, self.coords_data[35])
        tk.Frame(col0_frame, height=5).pack()
        for i in range(1, 10):
            self.create_coord_entry(col0_frame, f"Küp Okuma {i}", i, self.coords_data[i])

        # Col 1
        for i in range(10, 19):
            self.create_coord_entry(col1_frame, f"Küp Alma {i-9}", i, self.coords_data[i])

        # Col 2
        for i in range(19, 27):
            self.create_coord_entry(col2_frame, f"Kutu Okuma {i-18}", i, self.coords_data[i])

        # Col 3
        for i in range(27, 35):
            self.create_coord_entry(col3_frame, f"Kutu Bırakma {i-26}", i, self.coords_data[i])

    def update_coords_threaded(self):
        self.save_settings()
        if not self.serial_conn:
            messagebox.showerror("Hata", "Önce bağlantıyı kurun.")
            return
        threading.Thread(target=self._send_coords_logic, daemon=True).start()

    def _send_coords_logic(self):
        self.btn_save.config(state=tk.DISABLED, text="GÖNDERİLİYOR...")
        try:
            self.serial_conn.write(f"SET_SPEED:{self.app_settings['speed']}\n".encode())
            time.sleep(0.05)
            self.serial_conn.write(f"SET_GRIPO:{self.app_settings['gripper_open']}\n".encode())
            time.sleep(0.05)
            self.serial_conn.write(f"SET_GRIPC:{self.app_settings['gripper_close']}\n".encode())
            time.sleep(0.05)
            
            for i in range(36):
                self.waiting_for_ack = True
                cmd = f"SET_POS:{i}:{self.entries[i].get()}\n"
                self.serial_conn.write(cmd.encode())
                
                wait_start = time.time()
                while self.waiting_for_ack and time.time() - wait_start < 2.0:
                    time.sleep(0.05)
                
                if self.waiting_for_ack:
                    print(f"Uyarı: {i} nolu koordinat için HAZIR yanıtı alınamadı.")
            
            self.coords_sent = True
            self.root.after(0, lambda: messagebox.showinfo("Bilgi", "Koordinatlar başarıyla güncellendi!"))
        except Exception as e:
            self.root.after(0, lambda e=e: messagebox.showerror("Hata", f"Gönderim hatası: {e}"))
        finally:
            self.root.after(0, lambda: self.btn_save.config(state=tk.NORMAL, text="💾 GÖNDER"))

    def setup_automation_tab(self):
        btn_box = tk.Frame(self.tab3)
        btn_box.pack(pady=10)
        self.btn_start = tk.Button(btn_box, text="🚀 OTOMASYONU BAŞLAT", bg="#1e3d59", fg="white", 
                                   font=("Helvetica", 14, "bold"), width=25, height=2, command=self.start_automation)
        self.btn_start.pack(side="left", padx=10)
        
        self.btn_stop = tk.Button(btn_box, text="🛑 DURDUR", bg="#d9534f", fg="white", 
                                  font=("Helvetica", 14, "bold"), width=15, height=2, command=self.stop_automation)
        self.btn_stop.pack(side="left", padx=10)

        log_frame = tk.LabelFrame(self.tab3, text=" Canlı Durum ve Sensör Logları ", padx=10, pady=10)
        log_frame.pack(fill="both", expand=True, padx=10, pady=10)

        self.log_text = scrolledtext.ScrolledText(log_frame, state=tk.DISABLED, bg="#000", fg="#0f0", font=("Courier", 10))
        self.log_text.pack(fill="both", expand=True)

    def connect_serial(self):
        try:
            self.serial_conn = serial.Serial(self.port_combo.get(), 115200, timeout=0.1)
            self.btn_connect.config(text="Bağlantıyı Kes", bg="#d9534f")
            self.update_log(">>> Seri Port Bağlandı: " + self.port_combo.get())
            threading.Thread(target=self.read_serial, daemon=True).start()
        except Exception as e: messagebox.showerror("Hata", str(e))

    def read_serial(self):
        while self.running:
            if self.serial_conn and self.serial_conn.is_open:
                try:
                    raw_data = self.serial_conn.readline()
                    if raw_data:
                        line = raw_data.decode('utf-8').strip()
                        
                        if not line: continue
                        
                        if line == "HAZIR":
                            self.waiting_for_ack = False
                        else:
                            self.root.after(0, self.update_log, line)
                except Exception as e:
                    pass
            time.sleep(0.01)

    def send_angle(self, ch, val):
        if self.serial_conn: self.serial_conn.write(f"{ch}:{val}\n".encode())

    def start_automation(self):
        if not self.coords_sent:
            response = messagebox.askyesno("Uyarı", "Ayarları henüz Arduino'ya göndermediniz!\nArduino bağlantısı koptuğunda veya yeni bağlandığında hafızası sıfırlanır (Tüm açılar 90 olur).\n\nYine de başlatmak istiyor musunuz?")
            if not response:
                return
                
        self.update_log(">>> Otomasyon BAŞLAT komutu gönderildi.")
        if self.serial_conn: self.serial_conn.write(b"START\n")

    def stop_automation(self):
        self.update_log(">>> Otomasyon DURDUR komutu gönderildi.")
        if self.serial_conn: self.serial_conn.write(b"STOP\n")

if __name__ == "__main__":
    root = tk.Tk()
    app = RobotControlApp(root)
    def close():
        app.running = False
        if app.serial_conn: app.serial_conn.close()
        root.destroy()
    root.protocol("WM_DELETE_WINDOW", close)
    root.mainloop()