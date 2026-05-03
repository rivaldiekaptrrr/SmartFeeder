# 🐔 SmartFeeder

> Sistem pemberi pakan ayam otomatis berbasis **ESP32** dengan kontrol IoT melalui **Blynk**, timbangan presisi **HX711**, dan jadwal pemberian pakan yang diatur oleh **RTC DS3231**.

---

## 📋 Deskripsi Proyek

Proyek **Tugas Akhir** ini adalah prototipe alat pemberi pakan ayam otomatis yang dapat:

- Mengatur **jumlah ayam** dan **kategori pakan** secara manual (potensiometer + tombol) maupun via **aplikasi Blynk** (smartphone).
- Mengeluarkan pakan **Maggot** dan **Pur** secara otomatis dengan takaran yang tepat menggunakan **servo motor** dan **load cell**.
- Mencampur pakan menggunakan **servo mixer** sebelum didistribusikan ke tempat makan.
- Menampilkan status dan informasi secara real-time di **LCD 16×2** dan **Serial Monitor**.
- Memantau **berat pakan** secara live di dashboard Blynk.
- Menjadwalkan pemberian pakan setiap **5 menit** menggunakan **RTC DS3231**.

---

## 🔧 Komponen Hardware

| No | Komponen               | Jumlah | Keterangan                          |
|----|------------------------|--------|-------------------------------------|
| 1  | ESP32 Dev Board        | 1      | Mikrokontroler utama                |
| 2  | Servo Motor            | 3      | Maggot, Pur, dan Mixer              |
| 3  | HX711 + Load Cell      | 1      | Sensor berat / timbangan            |
| 4  | RTC DS3231             | 1      | Real-Time Clock untuk penjadwalan   |
| 5  | LCD 16×2 I2C           | 1      | Alamat I2C: `0x27`                  |
| 6  | Potensiometer          | 1      | Input jumlah ayam (putar)           |
| 7  | Push Button            | 6      | 4 kategori + Confirm + Set          |
| 8  | Power Supply           | 1      | Sesuai kebutuhan servo & ESP32      |

---

## 📌 Konfigurasi Pin ESP32

### Servo Motor
| Servo   | Pin GPIO |
|---------|----------|
| Maggot  | 14       |
| Pur     | 12       |
| Mixer   | 13       |

### HX711 Load Cell
| Signal | Pin GPIO |
|--------|----------|
| DT     | 17       |
| SCK    | 16       |

### Tombol & Input
| Fungsi              | Pin GPIO |
|---------------------|----------|
| Potensiometer       | 32       |
| Tombol Kategori 1   | 23       |
| Tombol Kategori 2   | 19       |
| Tombol Kategori 3   | 18       |
| Tombol Kategori 4   | 5        |
| Tombol Konfirmasi   | 27       |
| Tombol Set/Mode     | 15       |

### LCD I2C
| Sinyal | Pin ESP32 |
|--------|-----------|
| SDA    | 21 *(default I2C ESP32)* |
| SCL    | 22 *(default I2C ESP32)* |

---

## 📱 Konfigurasi Blynk

| Virtual Pin | Fungsi                        | Widget         |
|-------------|-------------------------------|----------------|
| V1          | Set jumlah ayam               | Slider (1–10)  |
| V2          | Pilih kategori pakan          | Slider / Button|
| V3          | Monitor berat pakan (gram)    | Value Display  |
| V4          | Konfirmasi jumlah ayam        | Button         |

> **Template ID:** `TMPL6g1jjtina`  
> **Device Name:** `SmartFeeder`

---

## 🍽️ Tabel Takaran Pakan

Takaran pakan dihitung berdasarkan **kategori** × **jumlah ayam**.

| Kategori | Maggot (g/ekor) | Pur (g/ekor) | Total (g/ekor) |
|----------|-----------------|--------------|----------------|
| 1        | 2               | 18           | 20             |
| 2        | 8               | 32           | 40             |
| 3        | 12              | 48           | 60             |
| 4        | 27              | 63           | 90             |

**Contoh:** 5 ekor ayam dengan Kategori 2 → Maggot: 40 g, Pur: 160 g, Total: 200 g

---

## 🔄 Alur Program

```
┌─────────────────────────────────────────────────────┐
│                     SETUP                           │
│  Init WiFi, Blynk, LCD, Servo, HX711, RTC, Pins    │
└───────────────────────┬─────────────────────────────┘
                        │
                        ▼
┌─────────────────────────────────────────────────────┐
│                    MAIN LOOP                        │
│                                                     │
│  SET_BUTTON == LOW?                                 │
│  ┌─── YES ──► SETTING MODE                         │
│  │             1. Input jumlah ayam (POT/Blynk)    │
│  │             2. Tekan CONFIRM untuk lanjut        │
│  │             3. Pilih kategori (BUTTON 1–4/Blynk) │
│  │             4. isSettingComplete = true          │
│  │                                                  │
│  └─── NO  ──► RUNNING MODE                         │
│               - Tampilkan jam di LCD                │
│               - Setiap 5 menit → giveFeed()         │
│                 1. Timbang & keluarkan Maggot       │
│                 2. Timbang & keluarkan Pur          │
│                 3. Campur (Servo Mixer)             │
│                 4. Distribusikan ke tempat makan    │
└─────────────────────────────────────────────────────┘
```

---

## 🛠️ Library yang Dibutuhkan

Install semua library berikut melalui **Arduino IDE → Library Manager**:

| Library                | Source / Author           | Versi Rekomendasi |
|------------------------|---------------------------|-------------------|
| `WiFi`                 | Arduino (built-in ESP32)  | -                 |
| `Wire`                 | Arduino (built-in)        | -                 |
| `LiquidCrystal_I2C`    | Frank de Brabander        | ≥ 1.1.2           |
| `ESP32Servo`           | Kevin Harrington          | ≥ 0.13.0          |
| `HX711`                | Bogdan Necula / quentincoue| ≥ 0.7.5          |
| `RTClib`               | Adafruit                  | ≥ 2.1.1           |
| `BlynkSimpleEsp32`     | Blynk (Legacy)            | ≥ 1.3.2           |

---

## ⚙️ Cara Penggunaan

### 1. Konfigurasi Kredensial
Buka file `ta.ino` dan sesuaikan:

```cpp
// WiFi
char ssid[] = "NAMA_WIFI_ANDA";
char pass[] = "PASSWORD_WIFI_ANDA";

// Blynk
#define BLYNK_AUTH_TOKEN "TOKEN_BLYNK_ANDA"
```

### 2. Kalibrasi Timbangan
Ubah nilai kalibrasi HX711 sesuai hasil pengukuran aktual:

```cpp
scale.set_scale(851.70); // Ganti nilai ini sesuai kalibrasi
```

Cara kalibrasi:
1. Jalankan tanpa beban → catat nilai ADC mentah.
2. Letakkan benda dengan berat diketahui.
3. Hitung: `faktor = ADC_reading / berat_benda_gram`

### 3. Sinkronisasi RTC (Pertama Kali)
Aktifkan baris berikut hanya **sekali** saat pertama upload, lalu nonaktifkan kembali:

```cpp
rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
```

### 4. Upload & Jalankan
1. Hubungkan ESP32 ke komputer via USB.
2. Pilih board **ESP32 Dev Module** di Arduino IDE.
3. Pilih port COM yang sesuai.
4. Klik **Upload**.

---

## 📲 Cara Mengoperasikan

### Mode Setting (SET_BUTTON = LOW / Ditekan)
1. **Atur jumlah ayam** dengan memutar potensiometer **atau** menggeser slider di aplikasi Blynk (V1).
2. Tekan **CONFIRM BUTTON** (pin 27) **atau** tekan tombol konfirmasi di Blynk (V4).
3. **Pilih kategori pakan** dengan menekan salah satu dari **BUTTON 1–4** (atau via slider Blynk V2).
4. LCD akan menampilkan `"Ready to Run"` — pengaturan selesai.

### Mode Running (SET_BUTTON = HIGH / Dilepas)
- Sistem otomatis mengeluarkan pakan setiap **5 menit**.
- LCD menampilkan jam real-time (HH:MM:SS).
- Berat pakan terpantau live di Blynk (V3).

### Reset Sistem
Tekan **SET_BUTTON** kembali ke posisi ON untuk masuk ke Setting Mode — semua parameter akan direset dan dapat dikonfigurasi ulang.

---

## 📁 Struktur File

```
Tugas-akhir/
├── ta.ino       # Source code utama Arduino
└── README.md    # Dokumentasi proyek ini
```

---

## ⚠️ Catatan Penting

- Pastikan **power supply** cukup untuk menggerakkan semua servo secara bersamaan.
- **Blynk Legacy** digunakan dalam proyek ini. Pastikan menggunakan versi library yang sesuai.
- Interval pemberian pakan saat ini disetel **5 menit** untuk keperluan pengujian. Ubah nilai `300` (detik) pada fungsi `runningMode()` sesuai kebutuhan nyata.
- Kalibrasi ulang load cell jika wadah/tempat pakan diganti.

---

## 👨‍💻 Informasi Proyek

| Item          | Detail                          |
|---------------|---------------------------------|
| **Nama**      | Rivaldi                         |
| **Program**   | Tugas Akhir                     |
| **Platform**  | ESP32 + Arduino IDE             |
| **IoT**       | Blynk Legacy                   |
| **Tahun**     | 2023                            |

---

## 📄 Lisensi

Proyek ini dibuat untuk keperluan akademik. Silakan gunakan dan modifikasi sesuai kebutuhan dengan menyertakan atribusi.
