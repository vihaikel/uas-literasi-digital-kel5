// Klasterisasi Kenyamanan Udara Ruang Kuliah: ESP32 + K-Means (edge AI) + MQTT
// UAS Literasi Digital, Kelompok 5
//
// Alur: DHT22 + MQ-135 -> ESP32 -> K-Means (di perangkat) -> aturan pengaman
//       -> LED/buzzer/LCD -> kirim JSON via WiFi/MQTT -> dashboard
// Jika WiFi/MQTT tidak tersedia, klasifikasi dan output lokal tetap berjalan.

#include <math.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ---------------- Pin (ESP32 DevKitC) ----------------
constexpr uint8_t DHT_PIN = 32;
constexpr uint8_t DHT_TYPE = DHT22;
constexpr uint8_t GAS_PIN = 34;  // ADC1, input-only
constexpr uint8_t LED_R = 25;
constexpr uint8_t LED_G = 26;
constexpr uint8_t LED_B = 27;
constexpr uint8_t BUZZER_PIN = 14;
constexpr uint8_t I2C_SDA = 21;
constexpr uint8_t I2C_SCL = 22;
constexpr uint8_t LCD_ADDRESS = 0x27;

// ---------------- Jaringan ----------------
// Cirkit Designer: access point virtual "CirkitWifi", terbuka tanpa password.
// Broker publik hanya untuk demo (tanpa TLS/autentikasi); lihat bagian risiko
// keamanan di laporan.
const char* WIFI_SSID = "CirkitWifi";
const char* WIFI_PASS = "";
const char* MQTT_HOST = "broker.hivemq.com";
constexpr uint16_t MQTT_PORT = 1883;
const char* MQTT_TOPIC = "kel5/ruangkuliah/A/data";
const char* ROOM_ID = "A";
constexpr uint32_t MQTT_RETRY_MS = 2000;

// ---------------- Waktu dan sampling ----------------
// Sensor gas dibaca cepat agar LCD/LED segera bereaksi; DHT22 tidak boleh dibaca
// lebih cepat dari 2 s, jadi nilainya disimpan dan dipakai ulang di antaranya.
constexpr uint32_t UPDATE_INTERVAL_MS = 500;   // gas + prediksi + LCD/LED
constexpr uint32_t DHT_INTERVAL_MS = 2000;     // batas DHT22
constexpr uint32_t SERIAL_INTERVAL_MS = 500;   // log Serial
constexpr uint32_t PUBLISH_INTERVAL_MS = 2000; // kirim MQTT ke dashboard
// false = matikan WiFi/MQTT (uji apakah jaringan memperlambat simulasi)
constexpr bool ENABLE_NETWORK = true;
// true = mode kalibrasi MQ-135: hanya mencetak gas_raw (rata-rata, min, maks)
// tiap 1 s untuk mengisi tabel CAL_RAW. Kembalikan ke false setelah selesai.
constexpr bool CALIBRATION_MODE = false;
constexpr uint32_t BUZZER_ON_MS = 80;
constexpr uint32_t BUZZER_PERIOD_MS = 1400;
constexpr uint8_t GAS_SAMPLE_COUNT = 8;
constexpr uint8_t DHT_FAIL_LIMIT = 3;

// ---------------- Aturan pengaman (standar) ----------------
// K-Means tetap penentu utama. Aturan ini hanya bisa MENAIKKAN level,
// untuk kasus yang tidak terwakili data latih (mis. CO2 tinggi + sangat panas).
// Acuan: Permenkes No. 1077/2011, CO2 < 1000 ppm. Verifikasi dengan dokumen asli.
constexpr float SAFETY_CO2_PPM = 1000.0f;

// Deteksi anomali: jika jarak ke centroid terdekat melebihi persentil 99,9
// jarak pada data latih (3,87), kondisi dianggap di luar pola yang dikenal
// model (mis. suhu 4 °C atau 74 °C). Label K-Means tidak bisa dipercaya di
// sini, jadi status dinaikkan ke Tidak nyaman dan ditandai "Anomali" agar
// ruang/sensor diperiksa.
constexpr float ANOMALY_DIST = 3.87f;

// Tingkat kenyamanan: 0 = Nyaman, 1 = Kurang nyaman, 2 = Tidak nyaman
enum Level : uint8_t { NYAMAN = 0, KURANG = 1, TIDAK = 2 };

// === MODEL K-MEANS BEGIN ===
// Parameter dari models/kmeans_kenyamanan.json (k = 3, ln(CO2) + StandardScaler).
// WAJIB diperbarui jika model dilatih ulang.
const float KM_MEAN[3]  = {6.280669f, 54.527231f, 24.369495f};
const float KM_SCALE[3] = {0.283978f, 10.046384f, 2.930653f};
const float KM_CENTROID[3][3] = {
  {-0.207743f, -0.492235f, -0.541662f},
  { 2.657300f, -0.026259f, -0.187939f},
  {-0.355607f,  0.871218f,  1.001809f},
};
const char* KM_KONDISI[3] = {"Sejuk", "CO2 tinggi", "Hangat-lembap"};
// Indeks cluster -> tingkat kenyamanan (sesuai "label" di JSON)
const uint8_t KM_LEVEL[3] = {0 /*Nyaman*/, 2 /*Tidak nyaman*/, 1 /*Kurang nyaman*/};

// Input: nilai asli sensor (ppm, %, °C). Output: nomor cluster 0..2.
// Jarak ke centroid terdekat ditulis ke *jarakOut (berguna untuk analisis).
int prediksi(float co2, float humidity, float temp, float* jarakOut) {
  if (co2 < 1.0f) co2 = 1.0f;  // cegah ln(0)
  const float x[3] = {logf(co2), humidity, temp};
  int terbaik = 0;
  float jarakMin = INFINITY;
  for (int c = 0; c < 3; c++) {
    float jarak = 0.0f;
    for (int i = 0; i < 3; i++) {
      const float d = (x[i] - KM_MEAN[i]) / KM_SCALE[i] - KM_CENTROID[c][i];
      jarak += d * d;
    }
    if (jarak < jarakMin) {
      jarakMin = jarak;
      terbaik = c;
    }
  }
  if (jarakOut) *jarakOut = sqrtf(jarakMin);
  return terbaik;
}
// === MODEL K-MEANS END ===

// ---------------- Kalibrasi MQ-135 ----------------
// gas_raw (rata-rata ADC) -> ppm setara CO2, untuk MQ-135 di Cirkit Designer.
// Nilai raw masih PERKIRAAN; ganti dengan gas_raw dari Serial Monitor pada
// tiap ppm yang diatur di simulator.
constexpr uint8_t CAL_N = 5;
const uint16_t CAL_RAW[CAL_N] = {205, 246, 328, 369, 532};
const uint16_t CAL_PPM[CAL_N] = {400, 1010, 2000, 2360, 5000};

float estimatePpm(float raw) {
  if (raw <= CAL_RAW[0]) return CAL_PPM[0];
  for (uint8_t i = 1; i < CAL_N; ++i) {
    if (raw <= CAL_RAW[i]) {
      const float frac = (raw - CAL_RAW[i - 1]) / float(CAL_RAW[i] - CAL_RAW[i - 1]);
      return CAL_PPM[i - 1] + frac * (CAL_PPM[i] - CAL_PPM[i - 1]);
    }
  }
  return CAL_PPM[CAL_N - 1];
}

// ---------------- Objek dan state ----------------
DHT dht(DHT_PIN, DHT_TYPE);
LiquidCrystal_I2C lcd(LCD_ADDRESS, 16, 2);
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

uint32_t lastUpdateMs = 0;
uint32_t lastDhtMs = 0;
uint32_t lastSerialMs = 0;
uint32_t lastPublishMs = 0;
float lastTemp = NAN, lastHum = NAN;
bool dhtValid = false;
uint32_t lastBuzzerToggleMs = 0;
// Data bersama antara loop() (core 1) dan networkTask (core 0)
portMUX_TYPE netMux = portMUX_INITIALIZER_UNLOCKED;
char pendingPayload[256];
volatile bool payloadReady = false;
volatile bool mqttUp = false;
volatile uint32_t pubCount = 0;
bool buzzerOn = false;
bool alarmActive = false;
uint8_t dhtFailCount = 0;

const char* levelName(uint8_t level) {
  if (level == NYAMAN) return "Nyaman";
  if (level == KURANG) return "Kurang nyaman";
  return "Tidak nyaman";
}

// Maks 9 karakter agar baris LCD "C:5000 TdkNyaman" muat 16 kolom.
const char* lcdLevelName(uint8_t level, bool anomali) {
  if (anomali) return "Anomali";
  if (level == NYAMAN) return "Nyaman";
  if (level == KURANG) return "Kurang";
  return "TdkNyaman";
}

void setRgb(bool red, bool green, bool blue) {
  digitalWrite(LED_R, red ? HIGH : LOW);
  digitalWrite(LED_G, green ? HIGH : LOW);
  digitalWrite(LED_B, blue ? HIGH : LOW);
}

void stopBuzzer() {
  noTone(BUZZER_PIN);
  digitalWrite(BUZZER_PIN, LOW);
  buzzerOn = false;
}

// Satu kali baca, tanpa delay(); kegagalan ditangani lewat dhtFailCount.
bool readDht(float &t, float &h) {
  h = dht.readHumidity(true);  // true = paksa baca baru
  t = dht.readTemperature();
  return !isnan(h) && !isnan(t);
}

// Tulis satu baris LCD tanpa lcd.clear() (lebih cepat dan tidak berkedip).
void lcdLine(uint8_t row, const char* text) {
  char buf[17];
  snprintf(buf, sizeof(buf), "%-16s", text);
  lcd.setCursor(0, row);
  lcd.print(buf);
}

// Semua urusan jaringan berjalan di task terpisah (core 0), sehingga koneksi
// MQTT yang lambat atau putus TIDAK menahan sensor, AI, LCD, LED, dan buzzer.
void networkTask(void*) {
  uint32_t lastAttempt = 0;
  bool firstAttempt = true;
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      mqttUp = false;
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }
    if (!mqtt.connected()) {
      if (mqttUp) {  // baru saja putus: catat penyebabnya
        Serial.print("MQTT: putus, state="); Serial.println(mqtt.state());
      }
      mqttUp = false;
      const uint32_t now = millis();
      if (firstAttempt || now - lastAttempt >= MQTT_RETRY_MS) {
        firstAttempt = false;
        lastAttempt = now;
        char clientId[32];
        snprintf(clientId, sizeof(clientId), "kel5-esp32-%04X", (unsigned)(esp_random() & 0xFFFF));
        if (mqtt.connect(clientId)) {
          Serial.println("MQTT: terhubung");
        } else {
          Serial.print("MQTT: gagal, state="); Serial.println(mqtt.state());
        }
      }
    } else {
      mqttUp = true;
      mqtt.loop();
      if (payloadReady) {
        char buf[sizeof(pendingPayload)];
        portENTER_CRITICAL(&netMux);
        memcpy(buf, pendingPayload, sizeof(buf));
        payloadReady = false;
        portEXIT_CRITICAL(&netMux);
        if (mqtt.publish(MQTT_TOPIC, buf)) pubCount++;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// Dipanggil dari loop(): hanya menyiapkan JSON, pengiriman dilakukan networkTask.
void queuePayload(float t, float h, float ppm, uint16_t raw, int cluster,
                  uint8_t aiLevel, uint8_t finalLevel, bool override, bool anomali, float jarak) {
  char payload[sizeof(pendingPayload)];
  snprintf(payload, sizeof(payload),
           "{\"ruang\":\"%s\",\"ms\":%lu,\"suhu\":%.1f,\"kelembapan\":%.1f,"
           "\"co2_ppm\":%.0f,\"gas_raw\":%u,\"cluster\":%d,\"kondisi\":\"%s\","
           "\"ai_kenyamanan\":\"%s\",\"kenyamanan\":\"%s\",\"aturan_pengaman\":%s,"
           "\"anomali\":%s,\"jarak_centroid\":%.2f}",
           ROOM_ID, (unsigned long)millis(), t, h, ppm, raw, cluster, KM_KONDISI[cluster],
           levelName(aiLevel), levelName(finalLevel), override ? "true" : "false",
           anomali ? "true" : "false", jarak);
  portENTER_CRITICAL(&netMux);
  memcpy(pendingPayload, payload, sizeof(payload));
  payloadReady = true;
  portEXIT_CRITICAL(&netMux);
}

void setup() {
  Serial.begin(115200);
  pinMode(GAS_PIN, INPUT);
  pinMode(LED_R, OUTPUT);
  pinMode(LED_G, OUTPUT);
  pinMode(LED_B, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  setRgb(false, true, false);
  digitalWrite(BUZZER_PIN, LOW);
  analogReadResolution(12);

  dht.begin();
  Wire.begin(I2C_SDA, I2C_SCL);
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.print("Menyiapkan...");

  if (ENABLE_NETWORK) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);  // tidak ditunggu; sistem tetap jalan offline
  }
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setSocketTimeout(1);          // batasi waktu blokir saat broker tak terjangkau
  mqtt.setBufferSize(512);
  mqtt.setKeepAlive(30);
  if (ENABLE_NETWORK) {
    xTaskCreatePinnedToCore(networkTask, "net", 8192, nullptr, 1, nullptr, 0);
  }

  const uint32_t t0 = millis();
  lastDhtMs = t0 - DHT_INTERVAL_MS;  // langsung baca saat start
  lastUpdateMs = t0 - UPDATE_INTERVAL_MS;
  lastSerialMs = t0 - SERIAL_INTERVAL_MS;
  lastPublishMs = t0;
}

void runCalibration(uint32_t now) {
  static uint32_t lastCalMs = 0;
  if (now - lastCalMs < 1000) return;
  lastCalMs = now;
  uint32_t sum = 0;
  uint16_t mn = 4095, mx = 0;
  for (uint8_t i = 0; i < 64; ++i) {
    const uint16_t v = analogRead(GAS_PIN);
    sum += v;
    if (v < mn) mn = v;
    if (v > mx) mx = v;
    delay(2);
  }
  const float avg = sum / 64.0f;
  Serial.print("KALIBRASI gas_raw_rata="); Serial.print(avg, 1);
  Serial.print(" min="); Serial.print(mn);
  Serial.print(" maks="); Serial.print(mx);
  Serial.print(" ppm_tabel_sekarang="); Serial.println(estimatePpm(avg), 0);
  char line[17];
  snprintf(line, sizeof(line), "KAL raw:%.0f", avg);
  lcdLine(0, line);
  lcdLine(1, "Catat tiap ppm");
}

void loop() {
  const uint32_t now = millis();
  if (CALIBRATION_MODE) {
    runCalibration(now);
    return;
  }

  // A) DHT22 tiap 2 s
  if (now - lastDhtMs >= DHT_INTERVAL_MS) {
    lastDhtMs = now;
    float t, h;
    if (readDht(t, h)) {
      lastTemp = t;
      lastHum = h;
      dhtValid = true;
      dhtFailCount = 0;
    } else if (++dhtFailCount >= DHT_FAIL_LIMIT) {
      dhtValid = false;
      lcdLine(0, "Sensor DHT error");
      lcdLine(1, "");
      Serial.println("ERROR: pembacaan DHT22 gagal");
      setRgb(true, false, false);  // gagal terlihat, tapi tanpa bunyi
      alarmActive = false;
      stopBuzzer();
    }
    // gagal < batas: pakai nilai suhu/kelembapan terakhir
  }

  // B) Gas + prediksi + output lokal tiap 0,5 s
  if (dhtValid && now - lastUpdateMs >= UPDATE_INTERVAL_MS) {
    lastUpdateMs = now;
    const float temperature = lastTemp, humidity = lastHum;

    uint32_t gasSum = 0;
    for (uint8_t i = 0; i < GAS_SAMPLE_COUNT; ++i) gasSum += analogRead(GAS_PIN);
    const uint16_t gasRaw = gasSum / GAS_SAMPLE_COUNT;
    const float co2Ppm = estimatePpm(gasRaw);

    // 1) AI: K-Means di perangkat. Catatan: Cirkit membatasi CPU simulasi
    //    (default 8 MHz), jadi infer_us di simulasi lebih lambat dari ESP32 asli.
    const uint32_t tInfer = micros();
    float jarak = 0.0f;
    const int cluster = prediksi(co2Ppm, humidity, temperature, &jarak);
    const uint32_t inferUs = micros() - tInfer;
    const uint8_t aiLevel = KM_LEVEL[cluster];

    // 2) Aturan pengaman: hanya menaikkan level
    //    dan deteksi anomali (jarak ke centroid terlalu jauh)
    const bool anomali = (jarak > ANOMALY_DIST);
    uint8_t finalLevel = aiLevel;
    if ((co2Ppm >= SAFETY_CO2_PPM || anomali) && finalLevel < TIDAK) finalLevel = TIDAK;
    const bool override = (finalLevel != aiLevel);

    // 3) Output lokal
    if (finalLevel == NYAMAN) setRgb(false, true, false);       // hijau
    else if (finalLevel == KURANG) setRgb(true, true, false);   // kuning
    else setRgb(true, false, false);                            // merah

    char line[24];
    snprintf(line, sizeof(line), "T:%.1f H:%d%%", temperature, (int)humidity);
    lcdLine(0, line);
    snprintf(line, sizeof(line), "C:%d %s", (int)(co2Ppm + 0.5f), lcdLevelName(finalLevel, anomali));
    lcdLine(1, line);

    alarmActive = (finalLevel == TIDAK);
    if (!alarmActive) stopBuzzer();

    // 4) Kirim ke dashboard tiap 2 s (antre; dikirim oleh networkTask)
    if (ENABLE_NETWORK && now - lastPublishMs >= PUBLISH_INTERVAL_MS) {
      lastPublishMs = now;
      queuePayload(temperature, humidity, co2Ppm, gasRaw, cluster,
                   aiLevel, finalLevel, override, anomali, jarak);
    }

    // 5) Log Serial tiap 0,5 s
    if (now - lastSerialMs >= SERIAL_INTERVAL_MS) {
      lastSerialMs = now;
      Serial.print("suhu="); Serial.print(temperature, 1);
      Serial.print(" rh="); Serial.print(humidity, 1);
      Serial.print(" gas_raw="); Serial.print(gasRaw);
      Serial.print(" co2="); Serial.print(co2Ppm, 0);
      Serial.print(" cluster="); Serial.print(cluster);
      Serial.print(" kondisi="); Serial.print(KM_KONDISI[cluster]);
      Serial.print(" ai="); Serial.print(levelName(aiLevel));
      Serial.print(" final="); Serial.print(levelName(finalLevel));
      Serial.print(" override="); Serial.print(override ? 1 : 0);
      Serial.print(" anomali="); Serial.print(anomali ? 1 : 0);
      Serial.print(" jarak="); Serial.print(jarak, 2);
      Serial.print(" infer_us="); Serial.print(inferUs);
      Serial.print(" ms="); Serial.print(now);
      Serial.print(" wifi="); Serial.print(WiFi.status() == WL_CONNECTED ? 1 : 0);
      Serial.print(" mqtt="); Serial.print(mqttUp ? 1 : 0);
      Serial.print(" terkirim="); Serial.println(pubCount);
    }
  }

  // Bunyi singkat tiap 1,4 s saat Tidak nyaman, tanpa delay()
  if (alarmActive) {
    if (buzzerOn && now - lastBuzzerToggleMs >= BUZZER_ON_MS) {
      noTone(BUZZER_PIN);
      buzzerOn = false;
      lastBuzzerToggleMs = now;
    } else if (!buzzerOn && now - lastBuzzerToggleMs >= BUZZER_PERIOD_MS) {
      tone(BUZZER_PIN, 2000);
      buzzerOn = true;
      lastBuzzerToggleMs = now;
    }
  } else if (buzzerOn) {
    stopBuzzer();
  }
}