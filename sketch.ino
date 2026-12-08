#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Pin assignments: ESP32 DevKitC
constexpr uint8_t DHT_PIN = 32;
constexpr uint8_t DHT_TYPE = DHT22;
constexpr uint8_t GAS_PIN = 34; // ADC1 input-only pin
constexpr uint8_t LED_R = 25;
constexpr uint8_t LED_G = 26;
constexpr uint8_t LED_B = 27;
constexpr uint8_t BUZZER_PIN = 14;
constexpr uint8_t I2C_SDA = 21;
constexpr uint8_t I2C_SCL = 22;
constexpr uint8_t LCD_ADDRESS = 0x27;

// Easily adjustable classification thresholds.
// Ambang gas dalam ppm (setara CO2, perkiraan dari tabel kalibrasi di bawah).
// Acuan umum kualitas udara dalam ruang; sesuaikan dan cantumkan sumbernya.
constexpr float GAS_MODERATE_PPM = 1000.0f;   // di atas ini -> Sedang
constexpr float GAS_UNHEALTHY_PPM = 2000.0f;  // di atas ini -> Tidak Sehat
constexpr float TEMP_MODERATE_C = 30.0f;
constexpr float TEMP_UNHEALTHY_C = 35.0f;
constexpr float HUM_MODERATE_PCT = 70.0f;
constexpr float HUM_UNHEALTHY_PCT = 85.0f;
constexpr uint32_t SAMPLE_INTERVAL_MS = 2000;
// Short, widely spaced alert chirps reduce perceived loudness.
constexpr uint32_t BUZZER_ON_MS = 80;
constexpr uint32_t BUZZER_PERIOD_MS = 1400;
constexpr uint8_t GAS_SAMPLE_COUNT = 8;
// DHT22 retry: coba beberapa kali per putaran, tampilkan error hanya jika
// gagal beberapa putaran berturut-turut.
constexpr uint8_t DHT_RETRIES = 3;
constexpr uint8_t DHT_FAIL_LIMIT = 3;

DHT dht(DHT_PIN, DHT_TYPE);
LiquidCrystal_I2C lcd(LCD_ADDRESS, 16, 2);
uint32_t lastSampleMs = 0;
uint32_t lastBuzzerToggleMs = 0;
bool buzzerOn = false;
bool alarmActive = false;
uint8_t dhtFailCount = 0;

// Tabel kalibrasi MQ-135 di Cirkit: gas_raw (rata-rata ADC) -> ppm.
// Nilai raw di bawah ini PERKIRAAN dari gas_pct di LCD (raw = pct * 40.95).
// Ganti dengan gas_raw sebenarnya dari Serial Monitor pada setiap ppm.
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

const char* statusName(uint8_t level) {
  if (level == 0) return "Baik";
  if (level == 1) return "Sedang";
  return "Tdk Sehat";
}

// Nama status untuk LCD 16 karakter ("Tidak Sehat" disingkat "Bahaya").
const char* lcdStatusName(uint8_t level) {
  if (level == 0) return "Baik";
  if (level == 1) return "Sedang";
  return "Bahaya";
}

uint8_t classify(float value, float moderateAt, float unhealthyAt) {
  if (value >= unhealthyAt) return 2;
  if (value >= moderateAt) return 1;
  return 0;
}

void setRgb(bool red, bool green, bool blue) {
  digitalWrite(LED_R, red ? HIGH : LOW);
  digitalWrite(LED_G, green ? HIGH : LOW);
  digitalWrite(LED_B, blue ? HIGH : LOW);
}

void showDhtError() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Sensor DHT error");
  Serial.println("ERROR: pembacaan DHT22 gagal");
}

bool readDht(float &t, float &h) {
  for (uint8_t i = 0; i < DHT_RETRIES; ++i) {
    h = dht.readHumidity(true);   // true = paksa baca ulang
    t = dht.readTemperature();
    if (!isnan(h) && !isnan(t)) return true;
    delay(300);
  }
  return false;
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
  lastSampleMs = millis() - SAMPLE_INTERVAL_MS; // sample immediately
}

void loop() {
  const uint32_t now = millis();

  if (now - lastSampleMs >= SAMPLE_INTERVAL_MS) {
    lastSampleMs = now;
    float humidity = NAN;
    float temperature = NAN;
    const bool dhtOk = readDht(temperature, humidity);

    if (!dhtOk) {
      dhtFailCount++;
      if (dhtFailCount >= DHT_FAIL_LIMIT) {
        showDhtError();
        // Fail visibly and quietly until a valid sensor reading returns.
        setRgb(true, false, false);
        alarmActive = false;
        noTone(BUZZER_PIN);
        digitalWrite(BUZZER_PIN, LOW);
        buzzerOn = false;
      }
      // Gagal < batas: pertahankan tampilan dan output sebelumnya.
    } else {
      dhtFailCount = 0;

      uint32_t gasSum = 0;
      for (uint8_t i = 0; i < GAS_SAMPLE_COUNT; ++i) {
        gasSum += analogRead(GAS_PIN);
      }
      const uint16_t gasRaw = gasSum / GAS_SAMPLE_COUNT;
      const float gasPct = (gasRaw * 100.0f) / 4095.0f;
      const float gasPpm = estimatePpm(gasRaw);

      const uint8_t gasLevel = classify(gasPpm, GAS_MODERATE_PPM, GAS_UNHEALTHY_PPM);
      const uint8_t tempLevel = classify(temperature, TEMP_MODERATE_C, TEMP_UNHEALTHY_C);
      const uint8_t humidityLevel = classify(humidity, HUM_MODERATE_PCT, HUM_UNHEALTHY_PCT);
      const uint8_t overall = max(gasLevel, max(tempLevel, humidityLevel));

      if (overall == 0) setRgb(false, true, false);       // green
      else if (overall == 1) setRgb(true, true, false);  // yellow
      else setRgb(true, false, false);                   // red

      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("T:"); lcd.print(temperature, 1);
      lcd.print(" H:"); lcd.print((int)humidity); lcd.print('%');
      lcd.setCursor(0, 1);
      lcd.print((int)(gasPpm + 0.5f)); lcd.print("ppm ");
      lcd.print(lcdStatusName(overall));

      Serial.print("Suhu_C="); Serial.print(temperature, 1);
      Serial.print(" Kelembapan_pct="); Serial.print(humidity, 1);
      Serial.print(" gas_raw="); Serial.print(gasRaw);
      Serial.print(" gas_pct="); Serial.print(gasPct, 1);
      Serial.print(" ppm_est="); Serial.print(gasPpm, 0);
      Serial.print(" status="); Serial.println(statusName(overall));

      // Healthy/moderate: buzzer off. Unhealthy: non-blocking intermittent tone.
      alarmActive = (overall == 2);
      if (!alarmActive) {
        noTone(BUZZER_PIN); // explicitly stop any previous tone on safe status
        buzzerOn = false;
        digitalWrite(BUZZER_PIN, LOW);
      }
    }
  }

  // Short chirp every 1.4 s while unhealthy; no delay() blocks sensor reads.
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
    noTone(BUZZER_PIN);
    buzzerOn = false;
  }
}
