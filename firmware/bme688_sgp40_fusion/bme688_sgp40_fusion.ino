#include "config.h"
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME680.h>
#include <Adafruit_SGP40.h>
#include <WiFi.h>
#include <ThingSpeak.h>

#define BME_SDA 8
#define BME_SCL 9
#define SGP_SDA 4
#define SGP_SCL 5

Adafruit_BME680 bme;
Adafruit_SGP40 sgp;
WiFiClient client;

// ================= TIMING SETTINGS =================
const unsigned long BASELINE_WINDOW_MS   = 5UL * 60UL * 1000UL; // 5 min baseline
const unsigned long BME_READ_INTERVAL_MS = 5000UL;              // BME every 5 s
const unsigned long UPLOAD_INTERVAL_MS   = 30000UL;             // ThingSpeak every 30 s
const unsigned long PRINT_INTERVAL_MS    = 5000UL;              // Serial print every 5 s

// ================= BASELINE VARIABLES =================
float baselineGas = 0.0f;
float baselineHum = 0.0f;
float gasSum = 0.0f;
float humSum = 0.0f;
unsigned long sampleCount = 0;

int32_t baselineVoc = 0;
int32_t vocSum = 0;
unsigned long vocCount = 0;

bool baselineSet = false;
unsigned long bootMillis = 0;
unsigned long lastBmeReadMillis = 0;
unsigned long lastUploadMillis = 0;
unsigned long lastPrintMillis = 0;

// Last valid BME688 readings
float lastTemp  = 24.0f;
float lastHum   = 65.0f;
float lastGas   = 90000.0f;
float lastPress = 1013.0f;

// Pilot-based detection thresholds
const float GAS_DROP_PCT_THRESHOLD = 30.0f;
const float RH_RISE_THRESHOLD      = 8.0f;
const float STRONG_GAS_DROP_PCT    = 40.0f;

// ================= WI-FI =================
void connectToWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(ssid, password);

  Serial.print("Connecting to Wi-Fi");
  int retries = 0;
  while (WiFi.status() != WL_CONNECTED && retries < 40) {
    delay(500);
    Serial.print(".");
    retries++;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Wi-Fi connected. IP: ");
    Serial.print(WiFi.localIP());
    Serial.print(" RSSI: ");
    Serial.println(WiFi.RSSI());
  } else {
    Serial.println("Wi-Fi failed. Will retry in loop.");
  }
}

// ================= THINGSPEAK =================
int uploadToThingSpeak(float temperature, float humidity, float gasOhms,
                       float pressureHpa, int marker, int32_t vocIndex,
                       uint16_t sgpRaw, int detected) {
  ThingSpeak.setField(1, (float)temperature);
  ThingSpeak.setField(2, (float)humidity);
  ThingSpeak.setField(3, (float)gasOhms);
  ThingSpeak.setField(4, (float)pressureHpa);
  ThingSpeak.setField(5, (int)marker);
  ThingSpeak.setField(6, (int)vocIndex);
  ThingSpeak.setField(7, (int)sgpRaw);
  ThingSpeak.setField(8, (int)detected);

  int responseCode = ThingSpeak.writeFields(myChannelNumber, myWriteAPIKey);

  if (responseCode != 200) {
    Serial.print("First ThingSpeak attempt failed with code ");
    Serial.print(responseCode);
    Serial.println(". Retrying once...");
    delay(5000);

    if (WiFi.status() != WL_CONNECTED) connectToWiFi();

    client.stop();
    ThingSpeak.begin(client);
    responseCode = ThingSpeak.writeFields(myChannelNumber, myWriteAPIKey);
  }

  // Release TCP socket after every attempt
  client.stop();
  ThingSpeak.begin(client);
  return responseCode;
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println(F("BME688 + SGP40 Fusion Detector"));

  // BME688 on Wire (GPIO 8/9)
  Wire.begin(BME_SDA, BME_SCL);
  if (!bme.begin()) {
    Serial.println("BME688 not found!");
    while (1) delay(1000);
  }
  bme.setTemperatureOversampling(BME680_OS_8X);
  bme.setHumidityOversampling(BME680_OS_2X);
  bme.setPressureOversampling(BME680_OS_4X);
  bme.setIIRFilterSize(BME680_FILTER_SIZE_3);
  bme.setGasHeater(320, 150);

  // SGP40 on Wire1 (GPIO 4/5)
  pinMode(SGP_SDA, INPUT_PULLUP);
  pinMode(SGP_SCL, INPUT_PULLUP);
  Wire1.begin(SGP_SDA, SGP_SCL);
  if (!sgp.begin(&Wire1)) { // if compile error, use sgp.begin(Wire1)
    Serial.println("SGP40 not found!");
    while (1) delay(1000);
  }

  // Pre-initialize SGP40 VOC algorithm at 1 Hz for 45 s
  Serial.print("Pre-initializing SGP40 at 1 Hz for 45 s");
  for (int i = 0; i < 45; i++) {
    sgp.measureVocIndex(24.0f, 65.0f);
    delay(1000);
    if (i % 5 == 0) Serial.print(".");
  }
  Serial.println("\nSGP40 pre-init complete.");

  connectToWiFi();
  ThingSpeak.begin(client);

  bootMillis = millis();
  lastBmeReadMillis = 0;
  lastUploadMillis = 0;
  lastPrintMillis = 0;

  Serial.println("Calibrating baseline for 5 minutes.");
  Serial.println("Keep EMPTY dish inside and container sealed during calibration...");
}

// ================= LOOP =================
void loop() {
  if (WiFi.status() != WL_CONNECTED) connectToWiFi();

  // Read BME688 every 5 s
  if (lastBmeReadMillis == 0 || (millis() - lastBmeReadMillis >= BME_READ_INTERVAL_MS)) {
    if (bme.performReading()) {
      lastTemp  = (float)bme.temperature;
      lastHum   = (float)bme.humidity;
      lastGas   = (float)bme.gas_resistance;
      lastPress = (float)(bme.pressure / 100.0f);
    } else {
      Serial.println("BME688 read failed");
    }
    lastBmeReadMillis = millis();
  }

  // SGP40 sampled at 1 Hz using live BME688 T/RH compensation
  int32_t vocIndex = sgp.measureVocIndex(lastTemp, lastHum);
  uint16_t sgpRaw  = sgp.measureRaw(lastTemp, lastHum);

  int detected = 0;
  float gasDropPct = 0.0f;
  float rhRise = 0.0f;
  int32_t vocDelta = 0;

  // ----- Phase 1: Baseline calibration -----
  if (!baselineSet) {
    gasSum += lastGas;
    humSum += lastHum;
    sampleCount++;

    if (vocIndex > 0) {
      vocSum += vocIndex;
      vocCount++;
    }

    unsigned long elapsed = millis() - bootMillis;
    unsigned long remainingSec = (BASELINE_WINDOW_MS > elapsed)
                                     ? ((BASELINE_WINDOW_MS - elapsed) / 1000UL)
                                     : 0UL;

    if (millis() - lastPrintMillis >= PRINT_INTERVAL_MS) {
      Serial.print("Calibrating... Gas=");
      Serial.print(lastGas);
      Serial.print(" Ohms | RH=");
      Serial.print(lastHum);
      Serial.print("% | VOC=");
      Serial.print(vocIndex);
      Serial.print(" | Raw=");
      Serial.print(sgpRaw);
      Serial.print(" | Remaining ~");
      Serial.print(remainingSec);
      Serial.println("s");
      lastPrintMillis = millis();
    }

    if (elapsed >= BASELINE_WINDOW_MS && sampleCount > 0 && vocCount > 0) {
      baselineGas = gasSum / (float)sampleCount;
      baselineHum = humSum / (float)sampleCount;
      baselineVoc = (int32_t)(vocSum / (int32_t)vocCount);
      baselineSet = true;

      Serial.println("=== Baseline set ===");
      Serial.print("Baseline Gas: ");
      Serial.print(baselineGas);
      Serial.print(" Ohms | Baseline RH: ");
      Serial.print(baselineHum);
      Serial.print("% | Baseline VOC: ");
      Serial.println(baselineVoc);
      Serial.println("You may now swap in the test dish and reseal.");
    } else if (elapsed >= BASELINE_WINDOW_MS && vocCount == 0) {
      if (millis() - lastPrintMillis >= PRINT_INTERVAL_MS) {
        Serial.print("Waiting for SGP40 VOC Index to initialize... current VOC=");
        Serial.println(vocIndex);
        lastPrintMillis = millis();
      }
    }
  }
  // ----- Phase 2: Detection -----
  else {
    gasDropPct = ((baselineGas - lastGas) / baselineGas) * 100.0f;
    rhRise = lastHum - baselineHum;
    vocDelta = vocIndex - baselineVoc;

    if ((gasDropPct >= GAS_DROP_PCT_THRESHOLD && rhRise >= RH_RISE_THRESHOLD) ||
        (gasDropPct >= STRONG_GAS_DROP_PCT)) {
      detected = 1;
    }

    if (millis() - lastPrintMillis >= PRINT_INTERVAL_MS) {
      Serial.print("Gas drop: ");
      Serial.print(gasDropPct);
      Serial.print("% | RH rise: ");
      Serial.print(rhRise);
      Serial.print(" pts | VOC=");
      Serial.print(vocIndex);
      Serial.print(" (delta=");
      Serial.print(vocDelta);
      Serial.print(") | ");
      Serial.println(detected ? "FUNGI DETECTED" : "NO FUNGI");
      lastPrintMillis = millis();
    }
  }

  // Periodic raw reading print
  if (millis() - lastPrintMillis < 1000UL) {
    Serial.print("Temp=");
    Serial.print(lastTemp);
    Serial.print("C | RH=");
    Serial.print(lastHum);
    Serial.print("% | BME_Gas=");
    Serial.print(lastGas);
    Serial.print(" Ohms | Press=");
    Serial.print(lastPress);
    Serial.print(" hPa | SGP40_VOC=");
    Serial.print(vocIndex);
    Serial.print(" | SGP40_Raw=");
    Serial.print(sgpRaw);
    Serial.print(" | Detected=");
    Serial.println(detected);
  }

  // Upload to ThingSpeak every 30 s
  if (lastUploadMillis == 0 || (millis() - lastUploadMillis >= UPLOAD_INTERVAL_MS)) {
    lastUploadMillis = millis();
    int responseCode = uploadToThingSpeak(
        lastTemp, lastHum, lastGas, lastPress, 0, vocIndex, sgpRaw, detected);

    if (responseCode == 200) {
      Serial.println("ThingSpeak update successful (Fields 1-8).");
    } else {
      Serial.print("ThingSpeak update failed with code ");
      Serial.println(responseCode);
    }
    Serial.println("----------------------------------------");
  }

  delay(1000); // 1 Hz SGP40 sampling loop
}