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

void connectToWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // disable modem sleep for stable TCP connections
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
    Serial.println("Wi-Fi connection failed. Will retry later.");
  }
}

int uploadToThingSpeak(float temperature, float humidity, float gasOhms,
                       float pressureHpa, int label) {
  ThingSpeak.setField(1, temperature);
  ThingSpeak.setField(2, humidity);
  ThingSpeak.setField(3, gasOhms);
  ThingSpeak.setField(4, pressureHpa);
  ThingSpeak.setField(5, label);

  int responseCode = ThingSpeak.writeFields(myChannelNumber, myWriteAPIKey);

  // ThingSpeak library returns -401 when TCP connect fails; retry once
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

  return responseCode;
}

void setup() {
  Serial.begin(115200);
  // while (!Serial);  // removed for standalone wall-adapter logging
  delay(1000);
  Serial.println(F("BME688 Saxophone Mold Detection Logger"));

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

  Serial.println("Sensor initialized successfully. Waiting for readings...");
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectToWiFi();
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("No Wi-Fi connection. Skipping this cycle.");
    delay(30000);
    return;
  }

  if (!bme.performReading()) {
    Serial.println("Failed to perform sensor reading.");
    delay(5000);
    return;
  }

  float temperature = (float)bme.temperature;
  float humidity    = (float)bme.humidity;
  float gasOhms     = (float)bme.gas_resistance;
  float pressureHpa = (float)(bme.pressure / 100.0);
  int   label       = (int)experimentLabel;

  Serial.print("Temperature = ");
  Serial.print(temperature);
  Serial.println(" *C");

  Serial.print("Humidity = ");
  Serial.print(humidity);
  Serial.println(" %");

  Serial.print("Gas resistance = ");
  Serial.print(gasOhms);
  Serial.println(" Ohms");

  Serial.print("Pressure = ");
  Serial.print(pressureHpa);
  Serial.println(" hPa");

  Serial.print("Label = ");
  Serial.println(label);

  int responseCode = uploadToThingSpeak(
      temperature, humidity, gasOhms, pressureHpa, label);

  if (responseCode == 200) {
    Serial.println("ThingSpeak update successful.");
  } else {
    Serial.print("ThingSpeak update failed after retry with code ");
    Serial.println(responseCode);
  }

  Serial.println("----------------------------------------");
  delay(30000);
}