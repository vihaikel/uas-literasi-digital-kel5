# Sistem Monitoring Kenyamanan Ruang Kuliah Berbasis Simulasi IoT, K-Means, dan Dashboard

Sistem yang mengintegrasikan simulasi perangkat IoT (ESP32), model AI, dan dashboard web untuk memantau kenyamanan udara ruang kuliah. Modelnya adalah *unsupervised learning* (K-Means) yang mengelompokkan kondisi udara di tiga ruang kuliah berdasarkan **CO2, kelembapan, dan suhu**, lalu menerjemahkan hasil klasterisasi menjadi **tingkat kenyamanan ruangan**. Model disimpan dalam format yang bisa dipakai di Python maupun di perangkat IoT (ESP32, Arduino, Raspberry Pi).

> Proyek UAS Literasi Digital, Kelompok 5.

---

## Daftar Isi

1. [Ringkasan](#ringkasan)
2. [Status Progres](#status-progres)
3. [Dataset](#dataset)
4. [Struktur Folder](#struktur-folder)
5. [Instalasi](#instalasi)
6. [Menjalankan Pipeline](#menjalankan-pipeline)
7. [Metodologi](#metodologi)
8. [Hasil](#hasil)
9. [Penggunaan Model](#penggunaan-model)
10. [Integrasi IoT dan Dashboard](#integrasi-iot-dan-dashboard)
11. [SDGs dan Indikator Keberhasilan](#sdgs-dan-indikator-keberhasilan)
12. [Pengujian](#pengujian)
13. [Spesifikasi Model (Model Card)](#spesifikasi-model-model-card)
14. [Keterbatasan](#keterbatasan)
15. [Rencana Pengembangan](#rencana-pengembangan)
16. [Penggunaan AI Generatif](#penggunaan-ai-generatif)
17. [Tim](#tim)

---

## Ringkasan

| | |
|---|---|
| **Masalah** | Kualitas udara ruang kuliah (CO2 tinggi, panas, lembap) memengaruhi konsentrasi mahasiswa, tetapi tidak ada label "nyaman/tidak nyaman" pada data sensor. |
| **Pendekatan** | Clustering K-Means pada data sensor, lalu setiap cluster dinilai terhadap standar kenyamanan (SNI dan Permenkes). |
| **Input** | CO2 (ppm), kelembapan relatif (%), suhu (°C) |
| **Output** | Kondisi (`Sejuk`, `Hangat-lembap`, `CO2 tinggi`) dan tingkat kenyamanan (`Nyaman`, `Kurang nyaman`, `Tidak nyaman`) |
| **Model** | K-Means, k = 3, silhouette 0,372 |
| **Artefak** | `models/kmeans_kenyamanan.joblib` (Python) dan `models/kmeans_kenyamanan.json` (perangkat IoT) |
| **Perangkat IoT** | ESP32 + sensor DHT22 (suhu, kelembapan) dan MQ-135 (gas setara CO2), disimulasikan di Cirkit Designer. Model berjalan langsung di ESP32 (`sketch.ino`) |
| **Output lokal** | LED RGB, buzzer, dan LCD I2C 16×2 |
| **Dashboard** | `dashboard.html`: menerima data lewat MQTT dan menampilkan status, grafik, rekap, serta ekspor CSV (lihat [tampilan dashboard](#tampilan-dashboard)) |
| **Tema dan SDGs** | Smart Education: SDG 4 dan SDG 9 (lihat [SDGs dan Indikator Keberhasilan](#sdgs-dan-indikator-keberhasilan)) |

---

## Status Progres

- [x] Pengumpulan data sensor dari 3 ruang kuliah
- [x] Pembersihan data (seleksi fitur, missing value, duplikasi, cek outlier)
- [x] Eksplorasi data (boxplot, korelasi, pairplot)
- [x] Transformasi dan scaling fitur
- [x] Pemilihan jumlah cluster dengan silhouette score
- [x] Pelatihan model K-Means
- [x] Visualisasi hasil cluster (PCA 2D)
- [x] Penamaan kondisi dan tingkat kenyamanan
- [x] Analisis sebaran kondisi per ruang dan per jam
- [x] Penyimpanan model dan artefak untuk integrasi IoT
- [x] Integrasi dengan simulasi perangkat IoT (ESP32 + DHT22 + MQ-135, Cirkit Designer)
- [x] Model K-Means berjalan di ESP32, dilengkapi aturan pengaman dan deteksi anomali
- [x] Pengiriman data ke dashboard lewat MQTT
- [x] Dashboard monitoring (status, grafik, rekap, ekspor CSV)
- [x] Pengujian skenario pada simulasi dan pencatatan hasil
- [x] Link simulasi yang dapat dibuka dan dijalankan penguji

---

## Dataset

**Sumber:** _<https://zenodo.org/records/18385830?preview_file=Lecture+Hall+B_raw_data.csv>_

Data berasal dari sensor kualitas udara di tiga ruang kuliah, direkam kurang lebih setiap 5 menit.

| | |
|---|---|
| Periode | 1 September 2023 – 31 Agustus 2024 |
| Ruang | Lecture Hall A, B, C |
| Kolom mentah | `recorded`, `PM2_5 μg/m3`, `CO2 ppm`, `HUMIDITY %`, `TEMP °C`, `VOC ppb`, `PRESSURE hPa`, `PM1 μg/m3`, `SOUND_LEVEL_A dBSPL`, `LIGHT %` |
| Kolom yang dipakai | `recorded`, `CO2 ppm`, `HUMIDITY %`, `TEMP °C` |

**Jumlah baris**

| Ruang | Data mentah | Setelah dibersihkan |
|---|---|---|
| A | 169.588 | 82.416 |
| B | 157.676 | 78.874 |
| C | 207.799 | 103.912 |
| **Total** | **535.063** | **265.202** |

Jumlah baris berkurang sekitar separuh karena sensor CO2/suhu/kelembapan dan sensor lain (PM, VOC, tekanan) mencatat di baris terpisah dengan selisih beberapa detik.

**Karakteristik ruang** (dari `data/raw/Lecture Halls Characteristics.csv`)

| Ruang | Tinggi | Luas | Volume | Ventilasi |
|---|---|---|---|---|
| A | 3,5 m | 9,35 × 11,10 m | 363 m³ | Chiller/FCU + Heat Recovery Unit, 2100 m³/jam, 100% udara segar, ≈6 ACH |
| B | 3,5 m | 7,35 × 11 m | 283 m³ | VRV + Heat Recovery Unit, 1700 m³/jam, 100% udara segar, ≈6 ACH |
| C | 4,4 m | 14,10 × 24,5 m | 1520 m³ | VRV + Heat Recovery Unit, 9000 m³/jam, 100% udara segar, ≈6 ACH |

---

## Struktur Folder

```
uas-literasi-digital-kel5/
├── data/
│   ├── raw/                                  # Data mentah, tidak diubah
│   │   ├── Lecture Hall A_raw_data.csv
│   │   ├── Lecture Hall B_raw_data.csv
│   │   ├── Lecture Hall C_raw_data.csv
│   │   └── Lecture Halls Characteristics.csv # Ukuran dan ventilasi ruang
│   └── processed/                            # Dihasilkan oleh notebook
│       ├── lecture_halls_clean.csv           # Output 01: data bersih gabungan 3 ruang
│       └── lecture_halls_clustered.csv       # Output 02: data + cluster + kondisi + kenyamanan
├── hasil/                                    # Hasil pengujian dashboard
│   ├── data_uji_dashboard (1).csv            # Data uji yang diunduh dari dashboard
│   └── dashboard.png                         # Tangkapan layar dashboard
├── models/                                   # Dihasilkan oleh notebook 02
│   ├── kmeans_kenyamanan.joblib              # Scaler + model + label (Python)
│   └── kmeans_kenyamanan.json                # Parameter model (perangkat IoT)
├── notebooks/
│   ├── 01_data_preprocessing.ipynb           # Pembersihan, eksplorasi, penggabungan data
│   └── 02_clustering.ipynb                   # Pelatihan, evaluasi, interpretasi, ekspor model
├── sketch.ino                                # Program ESP32: sensor, K-Means, output lokal, MQTT
├── dashboard.html                            # Dashboard monitoring (MQTT lewat WebSocket)
├── dashboard.css                             # Gaya dashboard
├── requirements.txt
└── README.md
```

**Kolom `lecture_halls_clustered.csv`**

| Kolom | Keterangan |
|---|---|
| `ruang` | A, B, atau C |
| `recorded` | Waktu pengukuran (ISO 8601) |
| `CO2 ppm`, `HUMIDITY %`, `TEMP °C` | Nilai asli sensor (belum ditransformasi) |
| `cluster` | Nomor cluster dari model (0, 1, 2) |
| `kondisi` | Nama kondisi cluster |
| `kenyamanan` | Tingkat kenyamanan |

---

## Instalasi

Membutuhkan **Python 3.11**.

```bash
git clone https://github.com/vihaikel/uas-literasi-digital-kel5.git
cd uas-literasi-digital-kel5
```

**Dengan conda (disarankan)**

```bash
conda create -n clustering python=3.11
conda activate clustering
pip install -r requirements.txt
python -m ipykernel install --user --name clustering
```

**Dengan venv**

```bash
python -m venv .venv
.venv\Scripts\activate        # Windows
source .venv/bin/activate     # Linux/macOS
pip install -r requirements.txt
```

> Versi `scikit-learn` harus tetap **1.7.0**. File `.joblib` hanya aman dimuat dengan versi scikit-learn yang sama dengan saat disimpan.

---

## Menjalankan Pipeline

Buka notebook dengan kernel `clustering` dan jalankan berurutan dari atas ke bawah:

| Urutan | Notebook | Input | Output |
|---|---|---|---|
| 1 | `notebooks/01_data_preprocessing.ipynb` | `data/raw/*.csv` | `data/processed/lecture_halls_clean.csv` |
| 2 | `notebooks/02_clustering.ipynb` | `data/processed/lecture_halls_clean.csv` | `data/processed/lecture_halls_clustered.csv`, `models/kmeans_kenyamanan.joblib`, `models/kmeans_kenyamanan.json` |

Notebook 02 diakhiri dengan pengecekan otomatis (`assert`): prediksi dari file JSON harus sama persis dengan prediksi model untuk seluruh 265.202 baris, dan file `.joblib` harus bisa dimuat ulang. Jika sel terakhir berjalan tanpa error, artefak siap dipakai.

---

## Metodologi

### 1. Pra-pemrosesan (`01_data_preprocessing.ipynb`)

1. **Seleksi fitur:** hanya `CO2 ppm`, `HUMIDITY %`, dan `TEMP °C` yang dipakai.
2. **Missing value:** baris kosong dihapus (`dropna`).
3. **Duplikasi:** baris duplikat dihapus (`drop_duplicates`).
4. **Outlier:** dicek dengan boxplot. Lonjakan CO2 (hingga 3171 ppm di A, 4957 ppm di B, 3819 ppm di C) **tidak dibuang** karena nilainya masih wajar dan kemungkinan menggambarkan ruangan yang penuh.
5. **Penggabungan:** data tiga ruang digabung dengan kolom tambahan `ruang`.
6. **Eksplorasi:** heatmap korelasi dan pairplot per ruang.

### 2. Clustering (`02_clustering.ipynb`)

1. **Transformasi:** CO2 diubah dengan logaritma natural (`ln`) karena distribusinya sangat miring ke kanan.
2. **Scaling:** `StandardScaler` agar CO2 (ratusan–ribuan) tidak mendominasi suhu dan kelembapan (puluhan).
3. **Pemilihan k:** silhouette score untuk k = 2–9 pada sampel 10.000 baris (`KElbowVisualizer` dari Yellowbrick). Nilai tertinggi ada di **k = 3 (0,375)**.
4. **Pelatihan:** `KMeans(n_clusters=3, n_init=10, random_state=42)` pada seluruh data.
5. **Visualisasi:** PCA 2 dimensi (menyimpan 77,7% variasi data).
6. **Penamaan kondisi:** berdasarkan median tiap cluster, bukan nomor cluster, sehingga nama tetap benar walaupun nomor cluster berubah saat pelatihan ulang.
   - CO2 median tertinggi → `CO2 tinggi`
   - Suhu median tertinggi dari sisanya → `Hangat-lembap`
   - Sisanya → `Sejuk`
7. **Tingkat kenyamanan:** median tiap kondisi dinilai terhadap standar.

| Kondisi | Acuan | Kenyamanan |
|---|---|---|
| Sejuk | Suhu dalam rentang nyaman optimal 22,8–25,8 °C (SNI 03-6572-2001), kelembapan 40–60%, CO2 < 1000 ppm | Nyaman |
| Hangat-lembap | Suhu di atas 27,1 °C (batas atas "hangat nyaman" SNI 03-6572-2001), kelembapan > 60% | Kurang nyaman |
| CO2 tinggi | CO2 > 1000 ppm (Permenkes No. 2/2023) | Tidak nyaman |

---

## Hasil

### Profil cluster

| Cluster | Kondisi | Kenyamanan | Median CO2 | Median kelembapan | Median suhu | Porsi data |
|---|---|---|---|---|---|---|
| 0 | Sejuk | Nyaman | 490 ppm | 50,3% | 23,1 °C | 58,0% |
| 1 | CO2 tinggi | Tidak nyaman | 1033 ppm | 53,6% | 23,8 °C | 8,9% |
| 2 | Hangat-lembap | Kurang nyaman | 468 ppm | 62,7% | 27,3 °C | 33,1% |

**Silhouette score:** 0,372 (sampel 10.000 baris). Struktur cluster ada, tetapi batasnya tidak tegas, terutama antara Sejuk dan Hangat-lembap.

### Kenyamanan per ruang (%)

| Ruang | Nyaman | Kurang nyaman | Tidak nyaman |
|---|---|---|---|
| A | 49,6 | **41,7** | 8,7 |
| B | 56,8 | 30,1 | **13,1** |
| C | **65,6** | 28,5 | 5,9 |

- **Ruang C** paling nyaman.
- **Ruang A** paling sering panas dan lembap.
- **Ruang B** paling sering ber-CO2 tinggi, sehingga ventilasinya paling perlu diperhatikan.

### Pola per jam

- **CO2 tinggi** naik mulai pukul 06.00, memuncak sekitar **21% pada pukul 08.00–09.00**, bertahan 14–19% hingga pukul 16.00, dan hampir hilang (< 2%) pada pukul 22.00–05.00. Pola ini mengikuti jam kuliah, jadi CO2 tinggi kemungkinan besar berasal dari ruangan yang terisi orang.
- **Hangat-lembap** memuncak pada sore–malam (37–39% pada pukul 17.00–20.00), setelah ruangan kosong.
- **Sejuk** paling banyak menjelang pagi (sekitar 71% pada pukul 04.00–05.00).

---

## Penggunaan Model

### Format input dan output

| Input | Satuan | Contoh |
|---|---|---|
| CO2 | ppm (nilai asli sensor, **bukan** log) | `1200` |
| Kelembapan relatif | % | `55` |
| Suhu | °C | `24` |

Output: `{'kondisi': 'CO2 tinggi', 'kenyamanan': 'Tidak nyaman'}`

Model menerima nilai asli sensor. Transformasi `ln(CO2)` dan scaling dilakukan di dalam langkah prediksi, jadi **jangan** mentransformasi data sebelum dikirim ke fungsi prediksi di bawah.

### Cara kerja prediksi

K-Means memprediksi dengan mencari centroid terdekat. Ini hanya butuh operasi aritmetika, sehingga bisa dijalankan di mikrokontroler:

1. `x = [ln(CO2), kelembapan, suhu]`
2. `z = (x − mean) / scale`
3. Hitung jarak Euclidean `z` ke setiap centroid.
4. Indeks centroid terdekat adalah nomor cluster, dan `label[nomor]` berisi kondisi dan tingkat kenyamanan.

### A. Python dengan scikit-learn (`.joblib`)

Untuk simulasi IoT di laptop atau Raspberry Pi yang menjalankan Python dan scikit-learn 1.7.0.

```python
import joblib
import numpy as np
import pandas as pd

paket = joblib.load('models/kmeans_kenyamanan.joblib')
# isi paket: 'scaler', 'model', 'fitur', 'label'

def prediksi(co2, humidity, temp):
    X = pd.DataFrame([[np.log(co2), humidity, temp]], columns=paket['fitur'])
    cluster = paket['model'].predict(paket['scaler'].transform(X))[0]
    return paket['label'][cluster]

print(prediksi(1200, 55, 24))
# {'kondisi': 'CO2 tinggi', 'kenyamanan': 'Tidak nyaman'}
```

### B. Python atau MicroPython tanpa library (`.json`)

Untuk simulasi ringan atau perangkat MicroPython (ESP32, Raspberry Pi Pico). Hanya butuh modul bawaan `json` dan `math`.

```python
import json
import math

with open('models/kmeans_kenyamanan.json') as f:
    a = json.load(f)

def prediksi(co2, humidity, temp):
    x = [math.log(co2), humidity, temp]
    z = [(v - m) / s for v, m, s in zip(x, a['mean'], a['scale'])]
    jarak = [sum((zi - ci) ** 2 for zi, ci in zip(z, c)) for c in a['centroid']]
    return a['label'][jarak.index(min(jarak))]

print(prediksi(1200, 55, 24))
# {'kondisi': 'CO2 tinggi', 'kenyamanan': 'Tidak nyaman'}
```

Di perangkat MicroPython, salin `kmeans_kenyamanan.json` ke filesystem perangkat lalu sesuaikan path-nya.

### C. Arduino / ESP32 (C++)

Untuk perangkat yang tidak bisa membaca JSON dengan mudah, salin nilainya langsung ke kode. Nilai di bawah diambil dari `models/kmeans_kenyamanan.json` dan **harus diperbarui setiap kali model dilatih ulang**.

```cpp
#include <math.h>

const float MEAN[3]  = {6.280669, 54.527231, 24.369495};
const float SCALE[3] = {0.283978, 10.046384, 2.930653};
const float CENTROID[3][3] = {
  {-0.207743, -0.492235, -0.541662},
  { 2.657300, -0.026259, -0.187939},
  {-0.355607,  0.871218,  1.001809},
};
const char* KONDISI[3]    = {"Sejuk", "CO2 tinggi", "Hangat-lembap"};
const char* KENYAMANAN[3] = {"Nyaman", "Tidak nyaman", "Kurang nyaman"};

int prediksi(float co2, float humidity, float temp) {
  float x[3] = {logf(co2), humidity, temp};
  int terbaik = 0;
  float jarakMin = INFINITY;
  for (int c = 0; c < 3; c++) {
    float jarak = 0;
    for (int i = 0; i < 3; i++) {
      float d = (x[i] - MEAN[i]) / SCALE[i] - CENTROID[c][i];
      jarak += d * d;
    }
    if (jarak < jarakMin) {
      jarakMin = jarak;
      terbaik = c;
    }
  }
  return terbaik;
}

// Contoh di loop():
// int c = prediksi(co2, humidity, temp);   // dari sensor, mis. SCD30/SCD40
// Serial.println(KENYAMANAN[c]);
```

### D. Contoh simulasi aliran data sensor

Memutar ulang data historis seolah-olah datang dari sensor secara langsung, memakai fungsi `prediksi` dari contoh B:

```python
import csv
import time

with open('data/processed/lecture_halls_clean.csv', encoding='utf-8') as f:
    for baris in csv.DictReader(f):
        if baris['ruang'] != 'B':
            continue
        hasil = prediksi(float(baris['CO2 ppm']), float(baris['HUMIDITY %']), float(baris['TEMP °C']))
        print(baris['recorded'], hasil['kenyamanan'])
        time.sleep(0.1)   # percepat; data asli tiap ~5 menit
```

---

## Integrasi IoT dan Dashboard

### Alur data

```
DHT22 + MQ-135 -> ESP32 -> K-Means (di perangkat) -> aturan pengaman + deteksi anomali
                              |                                  |
                              |                                  +-> LED RGB, buzzer, LCD
                              +-> JSON via WiFi/MQTT -> dashboard.html
```

Jika WiFi atau MQTT tidak tersedia, klasifikasi dan output lokal tetap berjalan. Urusan jaringan dijalankan di task terpisah (core 0), sehingga koneksi yang lambat atau putus tidak menahan sensor, AI, LCD, LED, dan buzzer.

### Komponen dan pin (ESP32 DevKitC)

| Komponen | Pin | Fungsi |
|---|---|---|
| DHT22 | GPIO 32 | Suhu dan kelembapan |
| MQ-135 (AOUT) | GPIO 34 (ADC1) | Gas, dikonversi menjadi perkiraan ppm setara CO2 |
| LED RGB | GPIO 25 (R), 26 (G), 27 (B) | Hijau = Nyaman, kuning = Kurang nyaman, merah = Tidak nyaman atau anomali |
| Buzzer | GPIO 14 | Bunyi singkat tiap 1,4 detik saat Tidak nyaman |
| LCD I2C 16×2 (alamat 0x27) | SDA 21, SCL 22 | Menampilkan suhu, kelembapan, CO2, dan status |

Library Arduino: `PubSubClient`, `DHT sensor library`, `LiquidCrystal_I2C`.

### Interval kerja

| Proses | Interval |
|---|---|
| Baca gas, prediksi, perbarui LCD dan LED | 0,5 detik |
| Baca DHT22 (batas minimum sensor) | 2 detik |
| Kirim data ke dashboard | 2 detik |
| Log Serial | 0,5 detik |

### Keputusan sistem

1. **K-Means (penentu utama).** Prediksi cluster memakai parameter dari `models/kmeans_kenyamanan.json` yang disalin ke `sketch.ino` (blok `MODEL K-MEANS`). Blok ini **wajib diperbarui** jika model dilatih ulang.
2. **Aturan pengaman.** Hanya bisa **menaikkan** level. Jika CO2 mencapai 1000 ppm, status dinaikkan menjadi Tidak nyaman, untuk kasus yang tidak terwakili data latih (misalnya CO2 tinggi bersamaan dengan suhu sangat panas).
3. **Deteksi anomali.** Jika jarak ke centroid terdekat melebihi **3,87** (persentil 99,9 jarak pada data latih), pembacaan dianggap di luar pola yang dikenal model, misalnya suhu 4 °C atau 74 °C. Label K-Means tidak dipercaya di kondisi ini, status dinaikkan menjadi Tidak nyaman dan ditandai **Anomali** agar ruang atau sensor diperiksa.
4. **Sensor gagal.** Jika DHT22 gagal dibaca 3 kali berturut-turut, LCD menampilkan "Sensor DHT error", LED merah menyala, dan buzzer dimatikan.

### Format pesan MQTT

```json
{"ruang":"A","ms":123456,"suhu":24.1,"kelembapan":52.0,"co2_ppm":480,"gas_raw":212,
 "cluster":0,"kondisi":"Sejuk","ai_kenyamanan":"Nyaman","kenyamanan":"Nyaman",
 "aturan_pengaman":false,"anomali":false,"jarak_centroid":0.84}
```

| Bagian | Nilai |
|---|---|
| Broker | `broker.hivemq.com`, port 1883 (ESP32), `wss://broker.hivemq.com:8884/mqtt` (dashboard) |
| Topik | `kel5/ruangkuliah/<ID ruang>/data`, contoh `kel5/ruangkuliah/A/data` |

> Topik di `sketch.ino` dan kotak topik di dashboard harus **sama persis** (huruf besar-kecil dibedakan). Jika `ROOM_ID` diganti, ubah juga `MQTT_TOPIC`.

### Tampilan dashboard

![Tampilan dashboard monitoring kenyamanan ruang kuliah](hasil/dashboard.png)

*Tangkapan layar `dashboard.html` yang memutar ulang lima pembacaan dari `hasil/data_uji_dashboard (1).csv` (data uji dari simulasi Cirkit Designer). Kartu status berwarna sesuai pembacaan terakhir.*

### Tutorial menjalankan dashboard

Dashboard adalah satu halaman web statis (`dashboard.html` dan `dashboard.css`). Tidak perlu instalasi, server, atau Python. Dashboard berlangganan (*subscribe*) ke topik MQTT di broker publik HiveMQ lewat WebSocket, lalu menampilkan pesan JSON yang dikirim ESP32.

**Prasyarat**

- Browser modern (Chrome, Edge, atau Firefox).
- Koneksi internet. Dashboard memuat library MQTT dan Chart.js dari CDN, dan terhubung ke `wss://broker.hivemq.com:8884/mqtt`.
- Kedua file dashboard (`dashboard.html` dan `dashboard.css`) berada di folder yang sama.

**Langkah**

1. **Jalankan simulasi** di Cirkit Designer. Pastikan `CALIBRATION_MODE = false` dan `ENABLE_NETWORK = true` di `sketch.ino`. Tunggu sampai Serial Monitor menampilkan `MQTT: terhubung`.
2. **Buka `dashboard.html`** dengan klik dua kali (terbuka di browser) atau seret filenya ke jendela browser.
3. **Cek kotak topik** di pojok kanan atas. Isinya harus sama persis dengan topik di ESP32, yaitu `kel5/ruangkuliah/A/data` untuk ruang A. Huruf besar-kecil dibedakan.
4. **Tekan Hubungkan.** Titik status berubah menjadi hijau dan teks menjadi "Terhubung ke kel5/ruangkuliah/A/data". Tombol berganti menjadi Putuskan.
5. **Tunggu pesan pertama** (maksimal sekitar 2 detik). Kartu status berwarna sesuai kenyamanan, dan angka suhu, kelembapan, serta CO2 muncul.
6. **Ubah suhu, kelembapan, atau gas** di simulator. Perubahan akan terlihat di dashboard dalam hitungan detik.
7. **Unduh data uji** dengan tombol **Unduh data (CSV)**. File `data_uji_dashboard.csv` berisi semua pesan sesi ini, termasuk kolom ruang.

> Topik hanya dibaca saat tombol Hubungkan ditekan. Jika kotak topik diubah saat sedang terhubung, tekan **Putuskan** lalu **Hubungkan** lagi agar berlaku.

**Cara membaca tampilan**

| Bagian | Arti |
|---|---|
| Kartu status (hijau, kuning, merah) | Tingkat kenyamanan akhir: Nyaman, Kurang nyaman, atau Tidak nyaman |
| Baris keterangan di bawah label | Alasan keputusan: dari K-Means, dinaikkan aturan CO2 ≥ 1000 ppm, atau Anomali |
| Grafik | CO2 dan suhu pada 100 pembacaan terakhir, dengan garis putus-putus batas 1000 ppm |
| Rekap sesi ini | Jumlah pesan per kategori, aturan pengaman aktif, anomali, dan total pesan (dihitung sejak halaman dibuka) |
| Tabel Pembacaan terbaru | 12 pesan terakhir, lengkap dengan ruang, cluster, label AI, label akhir, dan jarak ke centroid |

**Mencoba dashboard tanpa simulator**

Jika simulasi belum jalan, dashboard tetap bisa dicoba dengan mengirim pesan contoh ke topik yang sama lewat klien MQTT berbasis web (misalnya HiveMQ WebSocket Client). Hubungkan klien ke `broker.hivemq.com` port 8884 (WebSocket), lalu publikasikan JSON berikut ke topik `kel5/ruangkuliah/A/data`:

```json
{"ruang":"A","ms":1000,"suhu":24.1,"kelembapan":52.0,"co2_ppm":480,"gas_raw":212,"cluster":0,"kondisi":"Sejuk","ai_kenyamanan":"Nyaman","kenyamanan":"Nyaman","aturan_pengaman":false,"anomali":false,"jarak_centroid":0.84}
```

**Pemecahan masalah**

| Gejala | Kemungkinan penyebab | Perbaikan |
|---|---|---|
| Status "Gagal: ..." atau terus "Menyambung ulang..." | Tidak ada internet, atau jaringan memblokir WebSocket di port 8884 | Coba jaringan lain atau hotspot ponsel |
| Terhubung, tetapi data tidak muncul | Topik di dashboard berbeda dengan topik di ESP32 | Samakan topik, lalu Putuskan dan Hubungkan lagi |
| Terhubung, tetapi data tidak muncul (topik sudah sama) | ESP32 belum terhubung ke broker | Cek Serial Monitor: `wifi=1`, `mqtt=1`, dan `terkirim=` harus bertambah. Jika `mqtt=0`, masalahnya di koneksi ke broker |
| Halaman kosong atau grafik tidak muncul | Library CDN gagal dimuat (offline atau diblokir) | Pastikan internet aktif, lalu muat ulang halaman |
| Dashboard hanya menampilkan satu ruang | Dashboard hanya berlangganan satu topik | Ganti topik di ESP32 dan dashboard bersama-sama. Untuk beberapa ruang sekaligus, lihat rencana pengembangan |
| Angka CO2 berbeda dari yang diatur di simulator | Tabel kalibrasi MQ-135 masih perkiraan | Lihat [Kalibrasi MQ-135](#kalibrasi-mq-135) dan [Keterbatasan](#keterbatasan) |
| Rekap menjadi 0 setelah halaman dimuat ulang | Rekap dan grafik hanya disimpan di memori halaman | Unduh CSV sebelum menutup atau memuat ulang halaman |

### Kalibrasi MQ-135

Nilai ADC (`gas_raw`) diubah menjadi ppm setara CO2 dengan interpolasi linear antar titik pada tabel `CAL_RAW` dan `CAL_PPM` di `sketch.ino`. Tabel ini masih **perkiraan**, sehingga CO2 yang tampil bisa berbeda dari nilai yang diatur di simulator (lihat [Keterbatasan](#keterbatasan)). Untuk mengisi ulang: ubah `CALIBRATION_MODE = true`, atur CO2 di simulator ke beberapa nilai, catat `gas_raw_rata` yang stabil dari Serial Monitor, lalu isi tabel (nilai raw harus naik monoton) dan kembalikan `CALIBRATION_MODE = false`.

---

## SDGs dan Indikator Keberhasilan

**Tema:** Smart Education (pemantauan kenyamanan belajar di ruang kuliah).

| SDG | Kaitan dengan proyek | Target yang relevan |
|---|---|---|
| **SDG 4** Pendidikan Berkualitas | Lingkungan belajar yang nyaman mendukung konsentrasi dan proses belajar. Sistem memberi tahu kapan udara ruang kuliah tidak nyaman | 4.a (fasilitas pendidikan yang nyaman dan efektif) |
| **SDG 9** Industri, Inovasi, dan Infrastruktur | IoT dan AI dipakai untuk membuat fasilitas kampus lebih cerdas dengan komponen murah | 9.1 (infrastruktur yang andal dan berkelanjutan) |

> Nomor target perlu diverifikasi ke dokumen resmi SDGs sebelum dikutip di laporan.

**Dasar masalah dari data historis:** pada data latih, 33,1% pembacaan berada di kondisi Hangat-lembap (Kurang nyaman) dan 8,9% di kondisi CO2 tinggi (Tidak nyaman). Artinya sekitar 42% waktu ruang kuliah berada di luar kondisi Nyaman.

### Indikator keberhasilan

Karena model berupa clustering tanpa label benar, keberhasilan tidak diukur dengan akurasi, melainkan dengan tiga kelompok indikator berikut. Kolom hasil diisi dari pengujian.

**A. Kualitas model**

| Indikator | Target | Hasil |
|---|---|---|
| Silhouette score | ≥ 0,3 | 0,372 (tercapai) |
| Prediksi ESP32 sama dengan prediksi Python untuk input yang sama | 100% pada seluruh input uji | (isi) |
| Median cluster CO2 tinggi di atas batas 1000 ppm | Terpenuhi | 1033 ppm (tercapai) |

Notebook 02 sudah memeriksa bahwa prediksi dari file JSON sama dengan model untuk seluruh 265.202 baris. Indikator kedua melengkapi pemeriksaan itu pada kode C++ di ESP32.

**B. Kinerja sistem dan integrasi**

| Indikator | Target | Hasil |
|---|---|---|
| Skenario uji yang lulus | Semua skenario pada tabel [Pengujian](#pengujian) | (isi) |
| Pembaruan prediksi, LCD, dan LED | Tiap 0,5 detik | (isi) |
| Data sampai ke dashboard | Tiap 2 detik, pesan diterima mendekati 100% dari yang terkirim | (isi) |
| Pembacaan CO2 ≥ 1000 ppm | Selalu berstatus Tidak nyaman, LED merah, buzzer berbunyi | (isi) |
| Output lokal saat jaringan mati | LCD, LED, dan buzzer tetap bekerja | (isi) |

**C. Kontribusi terhadap SDGs**

| Indikator | Keterangan |
|---|---|
| Setiap kondisi di luar Nyaman terdeteksi dan diberi peringatan | Dibuktikan lewat skenario uji dan dashboard (SDG 4) |
| Sistem lengkap dari sensor sampai dashboard dengan komponen murah | Dibuktikan lewat simulasi (SDG 9) |
| Penurunan persentase waktu Tidak nyaman setelah ventilasi ditambah berdasarkan peringatan sistem | **Rencana pengembangan**, belum dapat dibuktikan di simulasi |

---

## Pengujian

Pengujian dilakukan pada simulasi Cirkit Designer. Isi kolom "Hasil aktual" dari pengamatan nyata, dan lampirkan CSV dari dashboard serta cuplikan Serial Monitor sebagai data uji.

| No | Skenario | Input simulator | Hasil yang diharapkan | Hasil aktual |
|---|---|---|---|---|
| 1 | Ruang sejuk | CO2 sekitar 450 ppm, 23 °C, RH 50% | Sejuk, Nyaman, LED hijau | (isi) |
| 2 | Hangat-lembap | 28 °C, RH 65%, CO2 rendah | Hangat-lembap, Kurang nyaman, LED kuning | (isi) |
| 3 | CO2 tinggi | CO2 jauh di atas 1000 ppm | Tidak nyaman, LED merah, buzzer berbunyi | (isi) |
| 4 | Anomali | Suhu ekstrem (4 °C atau 74 °C) | Status Anomali, LED merah | (isi) |
| 5 | DHT22 gagal | Pembacaan sensor gagal 3 kali | LCD "Sensor DHT error", LED merah, tanpa bunyi | (isi) |
| 6 | Jaringan mati | `ENABLE_NETWORK = false` atau broker tidak terjangkau | LCD, LED, dan buzzer tetap berjalan, dashboard tidak menerima data | (isi) |
| 7 | Kesesuaian ESP32 dan Python | Kombinasi input yang sama dimasukkan ke kedua sisi | Cluster sama | (isi) |

Catat juga `infer_us` (waktu inferensi) dan jumlah `terkirim` dari Serial Monitor. Waktu inferensi di simulator lebih lambat daripada ESP32 asli karena Cirkit membatasi CPU simulasi.

---

## Spesifikasi Model (Model Card)

| | |
|---|---|
| **Algoritma** | K-Means (`sklearn.cluster.KMeans`), `n_clusters=3`, `n_init=10`, `random_state=42` |
| **Pra-proses** | `ln(CO2)`, lalu `StandardScaler` |
| **Urutan fitur** | `[CO2 ppm, HUMIDITY %, TEMP °C]` |
| **Data latih** | 265.202 baris dari 3 ruang kuliah, September 2023 – Agustus 2024 |
| **Metrik** | Silhouette 0,372 |
| **Lingkungan** | Python 3.11, scikit-learn 1.7.0, joblib 1.6.0 |
| **Penggunaan yang dimaksud** | Memantau dan memberi peringatan kondisi udara ruang kuliah dengan ventilasi mekanis yang serupa |
| **Di luar cakupan** | Keputusan kesehatan, ruangan dengan iklim atau sistem ventilasi yang sangat berbeda, sensor dengan satuan berbeda |

**Isi `kmeans_kenyamanan.json`**

| Kunci | Isi |
|---|---|
| `fitur` | Urutan fitur input |
| `transformasi` | Keterangan transformasi CO2 |
| `mean`, `scale` | Parameter `StandardScaler` (setelah `ln(CO2)`) |
| `centroid` | Koordinat 3 centroid dalam ruang yang sudah di-scaling |
| `label` | Kondisi dan kenyamanan per nomor cluster (indeks list = nomor cluster) |

---

## Keterbatasan

- **Cluster tumpang tindih.** Silhouette 0,37 berarti batas antara Sejuk dan Hangat-lembap tidak tegas. Hasilnya lebih tepat dibaca sebagai pembagian kondisi daripada kelompok yang terpisah jelas.
- **Kenyamanan dinilai per cluster, bukan per baris.** Satu pembacaan bisa menyimpang dari labelnya. Misalnya, ada pembacaan "Sejuk" bersuhu 29 °C.
- **Tidak ada data jumlah orang**, sehingga hubungan CO2 tinggi dengan kepadatan ruangan masih berupa dugaan dari pola jam.
- **PM2.5, PM1, dan VOC tidak dipakai**, padahal juga memengaruhi kualitas udara.
- **Data gabungan semua hari.** Akhir pekan dan masa libur tidak dipisahkan dari hari kuliah.
- **Ambang standar** (SNI 03-6572-2001 dan Permenkes) perlu diverifikasi ulang dengan dokumen aslinya sebelum dikutip. Nomor Permenkes yang tertulis di README (No. 2/2023) dan di komentar `sketch.ino` (No. 1077/2011) berbeda dan harus diseragamkan.
- **Kalibrasi sensor.** Sensor di perangkat baru bisa memberi pembacaan yang sedikit berbeda dari sensor yang dipakai saat pengumpulan data.
- **Kalibrasi MQ-135 di simulator masih perkiraan.** Tabel `CAL_RAW` belum cocok dengan simulator, sehingga CO2 yang tampil bisa berbeda dari nilai yang diatur (contoh: diatur 840 ppm, tampil 579 ppm). MQ-135 juga bukan sensor CO2 sejati, nilainya hanya setara CO2.
- **Tidak ada akurasi klasifikasi.** Data tidak berlabel, sehingga kinerja diukur dengan silhouette dan skenario uji, bukan akurasi.
- **Dashboard menampilkan satu ruang per topik.** Grafik, kartu status, dan rekap belum dipisah per ruang.
- **Keamanan komunikasi.** Broker MQTT publik tanpa TLS dan autentikasi, dan WiFi virtual terbuka. Data yang dikirim bukan data pribadi, tetapi pesan masih bisa disadap atau dipalsukan.
- **Simulasi, bukan perangkat fisik.** Hasil pengujian belum mencerminkan perilaku ESP32 dan sensor asli.

---

## Rencana Pengembangan

- [x] Integrasi model ke simulasi perangkat IoT (Cirkit Designer, ESP32 + DHT22 + MQ-135)
- [ ] Uji coba di perangkat fisik (ESP32 + sensor CO2/suhu/kelembapan)
- [ ] Menambah fitur PM2.5 dan VOC
- [ ] Memisahkan analisis hari kuliah dan hari libur
- [ ] Membandingkan dengan algoritma lain (Gaussian Mixture, DBSCAN)
- [ ] Dashboard multi-ruang (topik wildcard dan tampilan terpisah per ruang)
- [ ] Broker MQTT pribadi dengan TLS dan autentikasi
- [ ] Kalibrasi MQ-135 dengan data nyata, atau memakai sensor CO2 sejati (misalnya SCD40)
- [ ] Mengukur dampak peringatan terhadap persentase waktu Tidak nyaman setelah ventilasi ditambah

---
