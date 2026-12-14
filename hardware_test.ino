#include <Wire.h>
#include "MAX30105.h"
#include "heartRate.h"

MAX30105 sensor;

#define TMP119_ADDR 0x48

unsigned long lastBeat = 0;
unsigned long windowStart = 0;

float bpm = 0;
float avgBPM = 0;
float baseline = 0;
float acMin = 0;
float acMax = 0;
float perfusionIndex = 0;

bool initialized = false;

// Read TMP119 temperature
float readTemperature() {
  Wire.beginTransmission(TMP119_ADDR);
  Wire.write(0x00);

  if (Wire.endTransmission(false) != 0) {
    return NAN;
  }

  Wire.requestFrom(TMP119_ADDR, 2);

  if (Wire.available() == 2) {
    uint8_t msb = Wire.read();
    uint8_t lsb = Wire.read();

    int16_t raw = (msb << 8) | lsb;

    return raw * 0.0078125;
  }

  return NAN;
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Wire.begin(21, 22);

  // Initialize PPG sensor
  if (!sensor.begin(Wire, I2C_SPEED_STANDARD)) {
    while (1) {
      Serial.println("PPG sensor not found!");
      delay(1000);
    }
  }

  sensor.setup(0x1F, 4, 2, 400, 411, 4096);
  sensor.setPulseAmplitudeRed(0x0A);

  // Check temperature sensor
  Wire.beginTransmission(TMP119_ADDR);

  if (Wire.endTransmission() != 0) {
    Serial.println("Temperature sensor not found!");
  } else {
    Serial.println("Temperature sensor connected!");
  }

  Serial.println("PPG sensor connected!");
  Serial.println("Place finger on PPG sensor.");

  windowStart = millis();
}

void loop() {
  long irValue = sensor.getIR();
  unsigned long now = millis();

  // Finger detection
  if (irValue < 50000) {
    initialized = false;
    lastBeat = 0;
    avgBPM = 0;
    perfusionIndex = 0;
    windowStart = now;
    return;
  }

  // Initialize baseline
  if (!initialized) {
    baseline = irValue;
    acMin = 0;
    acMax = 0;
    windowStart = now;
    initialized = true;
  }

  // Heart rate calculation
  if (checkForBeat(irValue)) {
    if (lastBeat > 0) {
      unsigned long delta = now - lastBeat;

      if (delta > 0) {
        bpm = 60000.0 / delta;

        if (bpm > 40 && bpm < 200) {
          if (avgBPM == 0) {
            avgBPM = bpm;
          } else {
            avgBPM = 0.8 * avgBPM + 0.2 * bpm;
          }
        }
      }
    }

    lastBeat = now;
  }

  // Exponential moving average baseline
  baseline = 0.99 * baseline + 0.01 * irValue;

  // Extract pulsatile AC component
  float ac = irValue - baseline;

  if (ac < acMin) {
    acMin = ac;
  }

  if (ac > acMax) {
    acMax = ac;
  }

  // Display readings every 5 seconds
  if (now - windowStart >= 5000) {

    // Relative perfusion index calculation
    if (baseline > 0) {
      perfusionIndex =
        ((acMax - acMin) / baseline) * 100.0;
    }

    // Read temperature
    float temperature = readTemperature();

    // Display heart rate
    Serial.print("Heart Rate: ");

    if (avgBPM > 0) {
      Serial.print(avgBPM, 2);
      Serial.print(" BPM");
    } else {
      Serial.print("Calculating...");
    }

    // Display skin perfusion index
    Serial.print(" | Skin Perfusion Index: ");
    Serial.print(perfusionIndex, 3);
    Serial.print(" %");

    // Display temperature
    Serial.print(" | Skin Temperature: ");

    if (isnan(temperature)) {
      Serial.println("Sensor error");
    } else {
      Serial.print(temperature, 3);
      Serial.println(" C");
    }

    // Reset measurement window
    acMin = ac;
    acMax = ac;
    windowStart = now;
  }
}
