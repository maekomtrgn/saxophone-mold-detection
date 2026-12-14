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
  WiFi.begin(ssid, password);

  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.println("Wi-Fi connected.");
}

void setup() {
  Serial.begin(115200);
  while (!Serial);
  Serial.println(F("BME688 Saxophone Mold Detection Logger"));

  Wire.begin(I2C_SDA, I2C_SCL);

  if (!bme.begin()) {
    Serial.println("Could not find a valid BME688 sensor, check wiring!");
    while (1);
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

  if (!bme.performReading()) {
    Serial.println("Failed to perform sensor reading.");
  } else {
    Serial.print("Temperature = ");
    Serial.print(bme.temperature);
    Serial.println(" *C");

    Serial.print("Humidity = ");
    Serial.print(bme.humidity);
    Serial.println(" %");

    Serial.print("Gas resistance = ");
    Serial.print(bme.gas_resistance);
    Serial.println(" Ohms");

    Serial.print("Pressure = ");
    Serial.print(bme.pressure / 100.0);
    Serial.println(" hPa");

    ThingSpeak.setField(1, bme.temperature);
    ThingSpeak.setField(2, bme.humidity);
    ThingSpeak.setField(3, bme.gas_resistance);
    ThingSpeak.setField(4, bme.pressure / 100.0);
    ThingSpeak.setField(5, experimentLabel);

    int responseCode = ThingSpeak.writeFields(myChannelNumber, myWriteAPIKey);
    if (responseCode == 200) {
      Serial.println("ThingSpeak update successful.");
    } else {
      Serial.print("ThingSpeak update failed with HTTP status ");
      Serial.println(responseCode);
    }
  }

  Serial.println("----------------------------------------");
  delay(30000);
}
