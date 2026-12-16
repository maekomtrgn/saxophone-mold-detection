#include "config.h"
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME680.h>
#include <WiFi.h>
#include <ThingSpeak.h>

#define I2C_SDA 8
#define I2C_SCL 9

Adafruit_BME680 bme;
WiFiClient client;

// ================= BASELINE / DETECTION SETTINGS =================
// 5-minute calibration average after boot (with EMPTY dish sealed)
const unsigned long BASELINE_WINDOW_MS = 5UL * 60UL * 1000UL;

float baselineGas = 0.0f;
float baselineHum = 0.0f;
float gasSum = 0.0f;
float humSum = 0.0f;
unsigned long sampleCount = 0;

bool baselineSet = false;
unsigned long bootMillis = 0;

// Thresholds based on pilot: Penicillium dropped gas ~56% and raised RH ~22%
const float GAS_DROP_PCT_THRESHOLD = 30.0f;
const float RH_RISE_THRESHOLD = 8.0f;
const float STRONG_GAS_DROP_PCT = 40.0f;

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
    Serial.println("Wi-Fi connection failed. Will retry in loop.");
  }
}

// ================= THINGSPEAK UPLOAD =================
int uploadToThingSpeak(float temperature, float humidity, float gasOhms,
                       float pressureHpa, int marker, int detected) {
  ThingSpeak.setField(1, temperature);
  ThingSpeak.setField(2, humidity);
  ThingSpeak.setField(3, gasOhms);
  ThingSpeak.setField(4, pressureHpa);
  ThingSpeak.setField(5, marker);     // constant 0 marker
  ThingSpeak.setField(6, detected);   // 1 = FUNGI DETECTED, 0 = NO FUNGI

  int responseCode = ThingSpeak.writeFields(myChannelNumber, myWriteAPIKey);

  if (responseCode != 200) {
    Serial.print("First ThingSpeak attempt failed with code ");
    Serial.print(responseCode);
    Serial.println(". Retrying once...");
    delay(5000);

    if (WiFi.status() != WL_CONNECTED) {
      connectToWiFi();
    }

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
  Serial.println(F("BME688 Relative Fungi Detector"));

  Wire.begin(I2C_SDA, I2C_SCL);

  if (!bme.begin()) {
    Serial.println("Could not find a valid BME688 sensor, check wiring!");
    while (1) {
      delay(1000);
    }
  }

  bme.setTemperatureOversampling(BME680_OS_8X);
  bme.setHumidityOversampling(BME680_OS_2X);
  bme.setPressureOversampling(BME680_OS_4X);
  bme.setIIRFilterSize(BME680_FILTER_SIZE_3);
  bme.setGasHeater(320, 150);

  connectToWiFi();
  ThingSpeak.begin(client);

  bootMillis = millis();
  Serial.println("Calibrating baseline for 5 minutes.");
  Serial.println("Keep EMPTY dish inside and container sealed during calibration...");
}

// ================= LOOP =================
void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectToWiFi();
  }

  if (!bme.performReading()) {
    Serial.println("Failed to perform sensor reading.");
    delay(5000);
    return;
  }

  float temperature = (float)bme.temperature;
  float humidity    = (float)bme.humidity;
  float gasOhms     = (float)bme.gas_resistance;
  float pressureHpa = (float)(bme.pressure / 100.0f);

  int detected = 0;
  float gasDropPct = 0.0f;
  float rhRise = 0.0f;

  // ----- Phase 1: Collect baseline -----
  if (!baselineSet) {
    gasSum += gasOhms;
    humSum += humidity;
    sampleCount++;

    unsigned long elapsed = millis() - bootMillis;
    unsigned long remainingSec = (BASELINE_WINDOW_MS > elapsed)
                                     ? ((BASELINE_WINDOW_MS - elapsed) / 1000UL)
                                     : 0UL;

    Serial.print("Calibrating... Gas=");
    Serial.print(gasOhms);
    Serial.print(" Ohms | RH=");
    Serial.print(humidity);
    Serial.print("% | Remaining ~");
    Serial.print(remainingSec);
    Serial.println("s");

    if (elapsed >= BASELINE_WINDOW_MS && sampleCount > 0) {
      baselineGas = gasSum / (float)sampleCount;
      baselineHum = humSum / (float)sampleCount;
      baselineSet = true;

      Serial.println("=== Baseline set ===");
      Serial.print("Baseline Gas: ");
      Serial.print(baselineGas);
      Serial.print(" Ohms | Baseline RH: ");
      Serial.print(baselineHum);
      Serial.println("%");
      Serial.println("You may now swap in the test dish and reseal.");
    }
  }
  // ----- Phase 2: Relative detection -----
  else {
    gasDropPct = ((baselineGas - gasOhms) / baselineGas) * 100.0f;
    rhRise = humidity - baselineHum;

    if ((gasDropPct >= GAS_DROP_PCT_THRESHOLD && rhRise >= RH_RISE_THRESHOLD) ||
        (gasDropPct >= STRONG_GAS_DROP_PCT)) {
      detected = 1;
    }

    Serial.print("Gas drop: ");
    Serial.print(gasDropPct);
    Serial.print("% | RH rise: ");
    Serial.print(rhRise);
    Serial.print(" pts | ");
    Serial.println(detected ? "FUNGI DETECTED" : "NO FUNGI");
  }

  Serial.print("Temp=");
  Serial.print(temperature);
  Serial.print("C | RH=");
  Serial.print(humidity);
  Serial.print("% | Gas=");
  Serial.print(gasOhms);
  Serial.print(" Ohms | Press=");
  Serial.print(pressureHpa);
  Serial.print(" hPa | Detected=");
  Serial.println(detected);

  int responseCode = uploadToThingSpeak(
      temperature, humidity, gasOhms, pressureHpa, 0, detected);

  if (responseCode == 200) {
    Serial.println("ThingSpeak update successful (Fields 1-6).");
  } else {
    Serial.print("ThingSpeak update failed after retry with code ");
    Serial.println(responseCode);
  }

  Serial.println("----------------------------------------");
  delay(30000);
}