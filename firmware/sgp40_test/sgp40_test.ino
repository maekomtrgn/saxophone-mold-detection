#include <Wire.h>
#include <Adafruit_SGP40.h>

Adafruit_SGP40 sgp;

// Independent I2C bus pins
#define SGP_SDA 4
#define SGP_SCL 5

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println(F("SGP40 Independent Test"));

  pinMode(SGP_SDA, INPUT_PULLUP);
  pinMode(SGP_SCL, INPUT_PULLUP);
  Wire1.begin(SGP_SDA, SGP_SCL);

  // begin() includes a default ~10 s warm-up
  if (!sgp.begin(&Wire1)) {
    Serial.println("SGP40 not found. Check wiring / pull-ups / 3V3.");
    while (1) delay(1000);
  }
  Serial.println("SGP40 found. Warm-up complete. Waiting for stable readings...");
}

void loop() {
  // Fixed room compensation values for standalone test.
  // Later, in fusion, pass real BME688 T/RH here.
  float tempC = 24.0;
  float rh = 65.0;

  int32_t vocIndex = sgp.measureVocIndex(tempC, rh);
  uint16_t raw = sgp.measureRaw(tempC, rh);

  Serial.print("VOC Index: ");
  Serial.print(vocIndex);
  Serial.print(" | Raw: ");
  Serial.println(raw);

  delay(5000);
}void setup() {
  // put your setup code here, to run once:

}

void loop() {
  // put your main code here, to run repeatedly:

}
