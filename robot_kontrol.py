import tkinter as tk
from tkinter import ttk, messagebox
import json
import serial
import serial.tools.list_ports
import threading
import time
import os
import sys

def get_resource_path(relative_path):
    """ PyInstaller exe'si içindeki veya normal dizindeki dosyaları doğru yoldan alır """
    try:
        base_path = sys._MEIPASS
    except Exception:
        base_path = os.path.dirname(os.path.abspath(__file__))
    return os.path.join(base_path, relative_path)

class RobotControlApp:
    def __init__(self, root):
        self.root = root
        self.root.title("🤖 My Kolej - Profesyonel Robot Kontrol Ünitesi")
        
        # Ekran boyutunu alıp ona göre maksimum yükseklik belirleyelim
        screen_width = root.winfo_screenwidth()
        screen_height = root.winfo_screenheight()
        
        # Eğer ekran çok küçükse yüksekliği 650'ye kadar düşür, değilse en fazla 850 yap
        app_height = min(850, screen_height - 100) 
        self.root.geometry(f"1150x{app_height}")
        
        self.root.configure(bg="#f4f4f4")
        
        self.serial_conn = None
        self.running = True
        if not hasattr(self, 'entries'): self.entries = {}
        
        self.coord_names = [
            "0: Başlangıç Pozisyonu",
            "1: Küp Alanı 1", "2: Küp Alanı 2", "3: Küp Alanı 3", 
            "4: Küp Alanı 4", "5: Küp Alanı 5", "6: Küp Alanı 6", 
            "7: Küp Alanı 7", "8: Küp Alanı 8", "9: Küp Alanı 9",
            "10: Sağ Kutu 1", "11: Sağ Kutu 2", "12: Sağ Kutu 3", "13: Sağ Kutu 4",
            "14: Sol Kutu 1", "15: Sol Kutu 2", "16: Sol Kutu 3", "17: Sol Kutu 4",
            "18: Dönüş Pozisyonu"
        ]

        # --- ÜST BAŞLIK ---
        # Üst bandı beyaz yaparak logoyla (beyaz arka planlı) kusursuz birleşmesini sağlıyoruz
        header = tk.Frame(root, bg="white", pady=2)
        header.pack(fill="x")

        # Sol, Orta, Sağ diye 3 bölüme ayırıyoruz
        left_frame = tk.Frame(header, bg="white")
        left_frame.pack(side="left", padx=20)

        right_frame = tk.Frame(header, bg="white")
        right_frame.pack(side="right", padx=20)

        title_frame = tk.Frame(header, bg="white")
        title_frame.pack(expand=True)

        # Sol Tarafa -> Kurum Logosu (logo.png)
        try:
            from PIL import Image, ImageTk
            pil_img1 = Image.open(get_resource_path("logo.png"))
            pil_img1.thumbnail((110, 110), Image.Resampling.LANCZOS)
            self.logo_img = ImageTk.PhotoImage(pil_img1)
            tk.Label(left_frame, image=self.logo_img, bg="white").pack()
        except Exception as e: 
            print(f"1. Resim (logo.png) yüklenirken hata: {e}")

        # Sağ Tarafa -> Takım Logosu (takim_logo.png veya jpg vs.)
        try:
            from PIL import Image, ImageTk
            pil_img2 = Image.open(get_resource_path("takim_logo.png"))
            pil_img2.thumbnail((110, 110), Image.Resampling.LANCZOS)
            self.team_logo_img = ImageTk.PhotoImage(pil_img2)
            tk.Label(right_frame, image=self.team_logo_img, bg="white").pack()
        except Exception as e:
            print(f"2. Resim (takim_logo.png) yüklenirken hata: {e}")

        # Logoda "My Kolej" yazdığı için isim tekrarından kaçınıp daha temiz bir başlık yazıyoruz
        tk.Label(title_frame, text="ROBOTİK SİSTEMLER KONTROL PANELİ", font=("Helvetica", 16, "bold"), fg="#1e3d59", bg="white").pack()
        tk.Label(title_frame, text="MEB ROBOT 2026 - ENDÜSTRİYEL KOL", font=("Helvetica", 10, "bold"), fg="#d9534f", bg="white").pack(pady=(2, 0))

        # Başlığın altını ayıran kurumsal kırmızı bir çizgi
        tk.Frame(root, bg="#d9534f", height=3).pack(fill="x")

        # --- BAĞLANTI PANELİ ---
        conn_frame = tk.LabelFrame(root, text=" Bağlantı Ayarları ", padx=10, pady=10)
        conn_frame.pack(fill="x", padx=20, pady=10)
        self.port_combo = ttk.Combobox(conn_frame, values=[p.device for p in serial.tools.list_ports.comports()])
        self.port_combo.pack(side="left", padx=5)
        self.btn_connect = tk.Button(conn_frame, text="Bağlan", bg="#2ecc71", fg="white", font=("bold"), command=self.connect_serial)
        self.btn_connect.pack(side="left", padx=5)

        # --- TAB SİSTEMİ ---
        self.notebook = ttk.Notebook(root)
        self.tab1 = ttk.Frame(self.notebook) # Manuel Kontrol
        self.tab2 = ttk.Frame(self.notebook) # Otomasyon Ayarları
        self.notebook.add(self.tab1, text=' 🕹️ Manuel Kontrol ')
        self.notebook.add(self.tab2, text=' ⚙️ Otomasyon Ayarları ')
        self.notebook.pack(expand=1, fill="both", padx=10, pady=5)

        # --- TAB 1: MANUEL KONTROL VE SENSÖRLER ---
        self.setup_manual_tab()

        # --- TAB 2: OTOMASYON AYARLARI ---
        self.setup_auto_tab()

    def setup_manual_tab(self):
        # Canlı Sensör Paneli
        sensor_frame = tk.LabelFrame(self.tab1, text=" Canlı Sensör Verileri ", padx=10, pady=10, fg="#d9534f")
        sensor_frame.pack(fill="x", padx=10, pady=5)
        
        # Sensör verilerini yan yana koyalım (Dikey alanı daraltır)
        sensor_left = tk.Frame(sensor_frame)
        sensor_left.pack(side="left", fill="x", expand=True)
        
        sensor_right = tk.Frame(sensor_frame)
        sensor_right.pack(side="right", fill="x", expand=True)
        
        self.lbl_dist = tk.Label(sensor_left, text="Mesafe: -- mm", font=("Courier", 14, "bold"))
        self.lbl_dist.pack(anchor="w")

        # Tarama Modu Butonları (Küp / Kutu)
        mode_frame = tk.Frame(sensor_right)
        mode_frame.pack(side="right", padx=10)
        tk.Label(mode_frame, text="Aktif Tarama Modu:", font=("Helvetica", 9, "bold")).pack()
        self.scan_mode_var = tk.StringVar(value="cube")
        tk.Radiobutton(mode_frame, text="Küp", variable=self.scan_mode_var, value="cube").pack(side="left")
        tk.Radiobutton(mode_frame, text="Kutu", variable=self.scan_mode_var, value="box").pack(side="left")
        
        self.lbl_color_text = tk.Label(sensor_right, text="Algılanan Nesne: --", font=("Courier", 12, "bold"), fg="blue")
        self.lbl_color_text.pack(side="left", anchor="w")
        self.color_display = tk.Canvas(sensor_right, width=50, height=25, bg="gray", highlightthickness=1)
        self.color_display.pack(side="left", anchor="w", padx=10)
        
        self.lbl_ratios = tk.Label(sensor_frame, text="Işık: -- | Mavi: -- | Kırm R/G: --", font=("Courier", 10, "bold"), fg="#555")
        self.lbl_ratios.pack(fill="x", pady=5)

        # 6 Eksen Sliderlar - İKİ SÜTUN VE DAHA KOMPAKT YAPI (Çözünürlük Sorunu İçin)
        slider_frame = tk.LabelFrame(self.tab1, text=" Manuel Eksen Kalibrasyonu ", padx=10, pady=10)
        slider_frame.pack(fill="both", padx=10, pady=5, expand=True)
        
        slider_frame.columnconfigure(0, weight=1)
        slider_frame.columnconfigure(1, weight=1)
        
        self.sliders = {}
        # (kanal, isim, başlangıç_açı, max_açı)
        # Taban servosu 190°'ye genişletildi (soldaki kutuya ulaşmak için)
        # DİKKAT: Taban 360° dijital servo - 190'ın üzerine ÇIKMAYIN!
        kanallar = [
            (0, "Taban Dönüş", 90, 190), (1, "Omuz Eğimi", 120, 180), (2, "Dirsek Eğimi", 70, 180),
            (3, "Bilek Rotasyon", 93, 180), (4, "Bilek Pitch", 122, 180), (5, "Kıskaç (Gripper)", 150, 180)
        ]
        
        # Formülü 2 Sütun, 3 Satır Olarak Güncelliyoruz
        for i, (ch, name, start, max_angle) in enumerate(kanallar):
            row = i // 2
            col = i % 2
            
            f = tk.Frame(slider_frame)
            f.grid(row=row, column=col, padx=10, pady=5, sticky="ew")
            
            tk.Label(f, text=name, font=("Helvetica", 9, "bold")).pack(anchor="w")
            s = tk.Scale(f, from_=0, to=max_angle, orient="horizontal", length=300, troughcolor="#eee")
            s.set(start)
            s.pack(fill="x", pady=2)
            s.bind("<ButtonRelease-1>", lambda e, c=ch, val=s: self.send_angle(c, val.get()))
            self.sliders[ch] = s

        # --- YENİ EKLENEN OTOMASYONA AKTAR PANELİ ---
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
        
        # 5 Eksenin değerini al (Gripper hariç 0-4 indeksli sliderlar)
        val_str = f"{self.sliders[0].get()},{self.sliders[1].get()},{self.sliders[2].get()},{self.sliders[3].get()},{self.sliders[4].get()}"
        
        if idx in self.entries:
            self.entries[idx].delete(0, tk.END)
            self.entries[idx].insert(0, val_str)
            messagebox.showinfo("Başarılı", f"Koordinatlar '{self.coord_names[idx]}' alanına aktarıldı!\n\nKalıcı olması için 'Otomasyon Ayarları' sekmesine gidip 'DEĞERLERİ ARDUINO'YA GÖNDER' butonuna basmayı unutmayın.")

    def go_to_selected(self):
        idx = self.transfer_combo.current()
        if idx == -1 or idx not in self.entries: return
        val_str = self.entries[idx].get()
        parts = val_str.split(',')
        if len(parts) == 5:
            try:
                targets = [int(parts[i]) for i in range(5)]
                currents = [self.sliders[i].get() for i in range(5)]
                
                # Hareketin yumuşak olması için en büyük açı farkını bulalım
                max_diff = max([abs(targets[i] - currents[i]) for i in range(5)])
                steps = max(10, max_diff) # Her 1 derece için 1 adım gibi
                
                self._animate_step(currents, targets, 1, steps)
            except Exception as e:
                print("Pozisyona gitme hatası:", e)

    def _animate_step(self, currents, targets, step, max_steps):
        for ch in range(5):
            val = int(currents[ch] + (targets[ch] - currents[ch]) * (step / max_steps))
            self.sliders[ch].set(val)
            self.send_angle(ch, val)
            
        if step < max_steps:
            # Her adım arası 15ms bekle (1 saniyede ~66 derece hızla döner)
            self.root.after(15, self._animate_step, currents, targets, step + 1, max_steps)


    def load_settings(self):
        self.settings_file = get_resource_path("ayarlar.json")
        # Defaultlar (T, O, D, BR, BP) -> 5 parametre
        default_coords = [
            "90,95,100,93,122", # 0: Başlangıç
            "95,3,173,93,108",  # 1: Küp 1
            "83,32,107,93,131", # 2: Küp 2
            "74,3,173,93,114",  # 3: Küp 3
            "74,3,173,93,114",  # 4: Küp 4
            "74,3,173,93,114",  # 5: Küp 5
            "74,3,173,93,114",  # 6: Küp 6
            "74,3,173,93,114",  # 7: Küp 7
            "74,3,173,93,114",  # 8: Küp 8
            "74,3,173,93,114",  # 9: Küp 9
            "162,61,81,93,127", # 10: Sağ Kutu 1
            "14,56,85,93,131",  # 11: Sağ Kutu 2
            "180,55,89,93,114", # 12: Sağ Kutu 3
            "180,55,89,93,114", # 13: Sağ Kutu 4
            "162,61,81,93,127", # 14: Sol Kutu 1
            "14,56,85,93,131",  # 15: Sol Kutu 2
            "180,55,89,93,114", # 16: Sol Kutu 3
            "180,55,89,93,114", # 17: Sol Kutu 4
            "90,95,100,93,122"  # 18: Dönüş
        ]
        self.app_settings = {
            "speed": 5, "gripper_close": 10, "gripper_open": 150,
            "thresh_bb": 30.0, "thresh_sb": 22.0, "thresh_br": 2.0, "thresh_sr": 1.25,
            "box_thresh_bb": 28.0, "box_thresh_sb": 20.0, "box_thresh_br": 1.8, "box_thresh_sr": 1.1
        }
        self.coords_data = default_coords[:]

        if os.path.exists(self.settings_file):
            try:
                with open(self.settings_file, "r") as f:
                    data = json.load(f)
                    if "coords" in data and len(data["coords"]) == 19:
                        self.coords_data = data["coords"]
                    if "settings" in data:
                        self.app_settings.update(data["settings"])
            except Exception as e:
                print(f"Ayar yükleme hatası: {e}")

    def save_settings(self):
        for i in range(19):
            self.coords_data[i] = self.entries[i].get()
        self.app_settings["speed"] = self.speed_var.get()
        try:
            self.app_settings["gripper_close"] = int(self.grip_c_var.get())
            self.app_settings["gripper_open"] = int(self.grip_o_var.get())
            self.app_settings["thresh_bb"] = float(self.t_bb_var.get())
            self.app_settings["thresh_sb"] = float(self.t_sb_var.get())
            self.app_settings["thresh_br"] = float(self.t_br_var.get())
            self.app_settings["thresh_sr"] = float(self.t_sr_var.get())
            self.app_settings["box_thresh_bb"] = float(self.b_bb_var.get())
            self.app_settings["box_thresh_sb"] = float(self.b_sb_var.get())
            self.app_settings["box_thresh_br"] = float(self.b_br_var.get())
            self.app_settings["box_thresh_sr"] = float(self.b_sr_var.get())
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
        f.pack(fill="x", pady=2)
        tk.Label(f, text=text, width=20, anchor="w").pack(side="left")
        ent = tk.Entry(f, width=20, font=("Courier", 10))
        ent.insert(0, default_val)
        ent.pack(side="left", padx=5)
        self.entries[index] = ent

    def setup_auto_tab(self):
        self.load_settings()

        main_frame = tk.Frame(self.tab2)
        main_frame.pack(fill="both", expand=True, padx=10, pady=5)

        col0_frame = tk.LabelFrame(main_frame, text=" Genel Ayarlar ", padx=10, pady=10)
        col0_frame.grid(row=0, column=0, sticky="nsew", padx=5)

        col1_frame = tk.LabelFrame(main_frame, text=" Küp Konumları (1-9) ", padx=10, pady=10)
        col1_frame.grid(row=0, column=1, sticky="nsew", padx=5)

        col2_frame = tk.LabelFrame(main_frame, text=" Kutu Konumları ", padx=10, pady=10)
        col2_frame.grid(row=0, column=2, sticky="nsew", padx=5)

        main_frame.columnconfigure(0, weight=1)
        main_frame.columnconfigure(1, weight=1)
        main_frame.columnconfigure(2, weight=1)

        self.entries = {}

        # Sütun 0: Genel Ayarlar
        tk.Label(col0_frame, text="Robot Hızı (1-10):").pack(anchor="w", pady=(0,2))
        self.speed_var = tk.IntVar(value=self.app_settings.get("speed", 5))
        tk.Scale(col0_frame, from_=1, to=10, orient="horizontal", variable=self.speed_var).pack(fill="x", pady=(0,10))

        tk.Label(col0_frame, text="Gripper Kapalı Açı:").pack(anchor="w")
        self.grip_c_var = tk.StringVar(value=str(self.app_settings.get("gripper_close", 10)))
        tk.Entry(col0_frame, textvariable=self.grip_c_var).pack(fill="x", pady=(0,10))

        tk.Label(col0_frame, text="Gripper Açık Açı:").pack(anchor="w")
        self.grip_o_var = tk.StringVar(value=str(self.app_settings.get("gripper_open", 150)))
        tk.Entry(col0_frame, textvariable=self.grip_o_var).pack(fill="x", pady=(0,20))

        self.create_coord_entry(col0_frame, "Başlangıç (0)", 0, self.coords_data[0])
        self.create_coord_entry(col0_frame, "Dönüş (18)", 18, self.coords_data[18])

        thresh_frame = tk.LabelFrame(col0_frame, text="Renk Eşikleri (Küp / Kutu)", padx=5, pady=5)
        thresh_frame.pack(fill="x", pady=10)
        
        tk.Label(thresh_frame, text="Parametre", font=("Helvetica", 8, "bold")).grid(row=0, column=0, sticky="w")
        tk.Label(thresh_frame, text="Küp", font=("Helvetica", 8, "bold")).grid(row=0, column=1)
        tk.Label(thresh_frame, text="Kutu", font=("Helvetica", 8, "bold")).grid(row=0, column=2)
        
        tk.Label(thresh_frame, text="Büyük Mavi (%):").grid(row=1, column=0, sticky="w")
        self.t_bb_var = tk.StringVar(value=str(self.app_settings.get("thresh_bb", 30.0)))
        self.b_bb_var = tk.StringVar(value=str(self.app_settings.get("box_thresh_bb", 28.0)))
        tk.Entry(thresh_frame, textvariable=self.t_bb_var, width=6).grid(row=1, column=1)
        tk.Entry(thresh_frame, textvariable=self.b_bb_var, width=6).grid(row=1, column=2)
        
        tk.Label(thresh_frame, text="Küçük Mavi (%):").grid(row=2, column=0, sticky="w")
        self.t_sb_var = tk.StringVar(value=str(self.app_settings.get("thresh_sb", 22.0)))
        self.b_sb_var = tk.StringVar(value=str(self.app_settings.get("box_thresh_sb", 20.0)))
        tk.Entry(thresh_frame, textvariable=self.t_sb_var, width=6).grid(row=2, column=1)
        tk.Entry(thresh_frame, textvariable=self.b_sb_var, width=6).grid(row=2, column=2)

        tk.Label(thresh_frame, text="Büyük Kırm. R/G:").grid(row=3, column=0, sticky="w")
        self.t_br_var = tk.StringVar(value=str(self.app_settings.get("thresh_br", 2.0)))
        self.b_br_var = tk.StringVar(value=str(self.app_settings.get("box_thresh_br", 1.8)))
        tk.Entry(thresh_frame, textvariable=self.t_br_var, width=6).grid(row=3, column=1)
        tk.Entry(thresh_frame, textvariable=self.b_br_var, width=6).grid(row=3, column=2)

        tk.Label(thresh_frame, text="Küçük Kırm. R/G:").grid(row=4, column=0, sticky="w")
        self.t_sr_var = tk.StringVar(value=str(self.app_settings.get("thresh_sr", 1.25)))
        self.b_sr_var = tk.StringVar(value=str(self.app_settings.get("box_thresh_sr", 1.1)))
        tk.Entry(thresh_frame, textvariable=self.t_sr_var, width=6).grid(row=4, column=1)
        tk.Entry(thresh_frame, textvariable=self.b_sr_var, width=6).grid(row=4, column=2)

        self.btn_save = tk.Button(col0_frame, text="💾 DEĞERLERİ ARDUINO'YA GÖNDER", bg="#f0ad4e", fg="white", 
                                  font=("bold"), command=self.update_coords)
        self.btn_save.pack(pady=5, fill="x")

        # Sütun 1: Küpler
        for i in range(1, 10):
            self.create_coord_entry(col1_frame, f"Küp Alanı {i}", i, self.coords_data[i])

        # Sütun 2: Kutular
        for i in range(10, 14):
            self.create_coord_entry(col2_frame, f"Sağ Kutu {i-9}", i, self.coords_data[i])
        tk.Frame(col2_frame, height=10).pack() # Boşluk
        for i in range(14, 18):
            self.create_coord_entry(col2_frame, f"Sol Kutu {i-13}", i, self.coords_data[i])

        # Kontrol Butonları En Altta
        btn_box = tk.Frame(self.tab2); btn_box.pack(pady=10)
        self.btn_start = tk.Button(btn_box, text="🚀 OTOMASYONU BAŞLAT", bg="#1e3d59", fg="white", 
                                   font=("Helvetica", 14, "bold"), width=25, height=2, command=self.start_automation)
        self.btn_start.pack(side="left", padx=10)
        
        self.btn_stop = tk.Button(btn_box, text="🛑 DURDUR", bg="#d9534f", fg="white", 
                                  font=("Helvetica", 14, "bold"), width=15, height=2, command=self.stop_automation)
        self.btn_stop.pack(side="left", padx=10)



    def connect_serial(self):
        try:
            self.serial_conn = serial.Serial(self.port_combo.get(), 115200, timeout=0.1)
            self.btn_connect.config(text="Bağlantıyı Kes", bg="#d9534f")
            threading.Thread(target=self.read_serial, daemon=True).start()
        except Exception as e: messagebox.showerror("Hata", str(e))

    def read_serial(self):
        while self.running:
            if self.serial_conn and self.serial_conn.is_open:
                try:
                    raw_data = self.serial_conn.readline()
                    if raw_data:
                        line = raw_data.decode('utf-8').strip()
                        print(f"Gelen Veri: {line}") # DEBUG İÇİN
                        
                        if line.startswith("SENS_ERR:COLOR"):
                            self.lbl_color_text.config(text="HATA: RENK SENSÖRÜ", fg="red")
                        elif line.startswith("SENS_ERR:DIST"):
                            self.lbl_dist.config(text="HATA: MESAFE SENSÖRÜ", fg="red")
                        elif line.startswith("SENSORS:"):
                            p = line.split(":")
                            if len(p) >= 5:
                                dist, r, g, b = p[1], int(p[2]), int(p[3]), int(p[4])
                                self.lbl_dist.config(text=f"Mesafe: {dist} mm", fg="black")
                                
                                total = r + g + b
                                c_name = "NESNE YOK"
                                if total > 10:
                                    b_ratio = (b / total) * 100
                                    r_g_ratio = r / g if g > 0 else 0
                                    self.lbl_ratios.config(text=f"Işık: {total} | Mavi: %{b_ratio:.1f} | Kırm R/G: {r_g_ratio:.2f}")
                                    
                                    is_box = (self.scan_mode_var.get() == "box")
                                    
                                    if is_box:
                                        t_bb = self.app_settings.get("box_thresh_bb", 28.0)
                                        t_sb = self.app_settings.get("box_thresh_sb", 20.0)
                                        t_br = self.app_settings.get("box_thresh_br", 1.8)
                                        t_sr = self.app_settings.get("box_thresh_sr", 1.1)
                                    else:
                                        t_bb = self.app_settings.get("thresh_bb", 30.0)
                                        t_sb = self.app_settings.get("thresh_sb", 22.0)
                                        t_br = self.app_settings.get("thresh_br", 2.0)
                                        t_sr = self.app_settings.get("thresh_sr", 1.25)
                                    
                                    if r_g_ratio > t_br: c_name = "BÜYÜK KIRMIZI"
                                    elif r_g_ratio > t_sr: c_name = "KÜÇÜK KIRMIZI"
                                    elif b_ratio > t_bb: c_name = "BÜYÜK MAVİ"
                                    elif b_ratio > t_sb: c_name = "KÜÇÜK MAVİ"

                                    self.lbl_color_text.config(text=f"Algılanan: {c_name}", fg="blue", font=("Courier", 12, "bold"))
                                self.color_display.config(bg=f'#{min(r//4,255):02x}{min(g//4,255):02x}{min(b//4,255):02x}')
                except Exception as e:
                    print(f"Seri port okuma hatası: {e}")
            time.sleep(0.05)

    def send_angle(self, ch, val):
        if self.serial_conn: self.serial_conn.write(f"{ch}:{val}\n".encode())

    def update_coords(self):
        self.save_settings()
        if self.serial_conn:
            self.serial_conn.write(f"SET_SPEED:{self.app_settings['speed']}\n".encode())
            time.sleep(0.05)
            self.serial_conn.write(f"SET_GRIPO:{self.app_settings['gripper_open']}\n".encode())
            time.sleep(0.05)
            self.serial_conn.write(f"SET_GRIPC:{self.app_settings['gripper_close']}\n".encode())
            time.sleep(0.05)
            
            self.serial_conn.write(f"SET_THRESH:{self.app_settings['thresh_bb']}:{self.app_settings['thresh_sb']}:{self.app_settings['thresh_br']}:{self.app_settings['thresh_sr']}\n".encode())
            time.sleep(0.05)
            self.serial_conn.write(f"SET_BTHRESH:{self.app_settings['box_thresh_bb']}:{self.app_settings['box_thresh_sb']}:{self.app_settings['box_thresh_br']}:{self.app_settings['box_thresh_sr']}\n".encode())
            time.sleep(0.05)
            
            for i in range(19):
                self.serial_conn.write(f"SET_POS:{i}:{self.entries[i].get()}\n".encode())
                time.sleep(0.05)
            messagebox.showinfo("Bilgi", "Koordinatlar başarıyla güncellendi!")

    def start_automation(self):
        if self.serial_conn: self.serial_conn.write(b"START\n")

    def stop_automation(self):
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