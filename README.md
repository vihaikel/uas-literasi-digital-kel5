# Klasterisasi Kondisi dan Kenyamanan Udara Ruang Kuliah

Model *unsupervised learning* (K-Means) yang mengelompokkan kondisi udara di tiga ruang kuliah berdasarkan **CO2, kelembapan, dan suhu**, lalu menerjemahkan hasil klasterisasi menjadi **tingkat kenyamanan ruangan**. Model disimpan dalam format yang bisa dipakai di Python maupun di perangkat IoT (ESP32, Arduino, Raspberry Pi).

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
10. [Spesifikasi Model (Model Card)](#spesifikasi-model-model-card)
11. [Keterbatasan](#keterbatasan)
12. [Rencana Pengembangan](#rencana-pengembangan)
13. [Tim](#tim)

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
- [ ] Integrasi dengan simulasi perangkat IoT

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
├── models/                                   # Dihasilkan oleh notebook 02
│   ├── kmeans_kenyamanan.joblib              # Scaler + model + label (Python)
│   └── kmeans_kenyamanan.json                # Parameter model (perangkat IoT)
├── notebooks/
│   ├── 01_data_preprocessing.ipynb           # Pembersihan, eksplorasi, penggabungan data
│   └── 02_clustering.ipynb                   # Pelatihan, evaluasi, interpretasi, ekspor model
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
| CO2 tinggi | CO2 > 1000 ppm (Permenkes No. 1077/2011) | Tidak nyaman |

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
- **Ambang standar** (SNI 03-6572-2001, Permenkes 1077/2011) perlu diverifikasi ulang dengan dokumen aslinya sebelum dikutip.
- **Kalibrasi sensor.** Sensor di perangkat baru bisa memberi pembacaan yang sedikit berbeda dari sensor yang dipakai saat pengumpulan data.

---

## Rencana Pengembangan

- [ ] Integrasi model ke simulasi perangkat IoT (misalnya Wokwi atau skrip simulasi sensor)
- [ ] Uji coba di perangkat fisik (ESP32 + sensor CO2/suhu/kelembapan)
- [ ] Menambah fitur PM2.5 dan VOC
- [ ] Memisahkan analisis hari kuliah dan hari libur
- [ ] Membandingkan dengan algoritma lain (Gaussian Mixture, DBSCAN)

---

## Tim

**Kelompok 5**

| Nama | NIM | Peran |
|---|---|---|
| _(isi)_ | _(isi)_ | _(isi)_ |
