/**
 * Load Cell Calibration
 *
 * Calculates the bogde HX711 library calibration factor and verifies the
 * result against a known reference mass. Nothing is accepted automatically:
 * the operator must respond to every Serial prompt.
 */

#include <Arduino.h>
#include <HX711.h>
#include <math.h>

constexpr uint8_t HX711_DOUT_PIN = 3;
constexpr uint8_t HX711_SCK_PIN = 4;
constexpr uint8_t CALIBRATION_READINGS = 20;
constexpr uint8_t VERIFICATION_READINGS = 10;
constexpr float MAX_ALLOWED_ERROR_G = 2.0f;

HX711 scale;
float calibrationFactor = 1.0f;
uint32_t nextReadingAt = 0;
bool calibrationComplete = false;

void clearSerialInput() {
  // Preserve the input-buffer correction used in the original load-cell test:
  // old newlines must not satisfy the next prompt.
  while (Serial.available() > 0) {
    Serial.read();
  }
}

void waitForOperator() {
  clearSerialInput();
  while (Serial.available() == 0) {
    // Dedicated calibration sketch: wait for deliberate operator input.
  }
  while (Serial.available() > 0) {
    Serial.read();
  }
}

float readPositiveFloat() {
  clearSerialInput();
  while (Serial.available() == 0) {
    // Wait for the known mass.
  }

  const float value = Serial.parseFloat();
  clearSerialInput();
  return value;
}

bool requireScaleReady() {
  if (scale.wait_ready_timeout(3000)) {
    return true;
  }

  Serial.println(F("[ERROR] HX711 did not become ready within 3 seconds."));
  Serial.println(F("Check DT/SCK wiring and restart the Arduino."));
  return false;
}

void setup() {
  Serial.begin(115200);
  scale.begin(HX711_DOUT_PIN, HX711_SCK_PIN);

  Serial.println(F("========================================"));
  Serial.println(F("HX711 Load Cell Calibration"));
  Serial.println(F("DT=D3, SCK=D4"));
  Serial.println(F("========================================"));
  Serial.println(F("Remove everything from the weighing platform."));
  Serial.println(F("Send any character when the platform is empty."));
  waitForOperator();

  if (!requireScaleReady()) {
    return;
  }

  scale.set_scale();
  scale.tare(CALIBRATION_READINGS);
  Serial.println(F("[OK] Platform tared."));
  Serial.println(F("Place a known reference mass on the platform."));
  Serial.println(F("Enter its mass in grams and press Enter:"));

  const float knownMassGrams = readPositiveFloat();
  if (!isfinite(knownMassGrams) || knownMassGrams <= 0.0f) {
    Serial.println(F("[ERROR] Reference mass must be greater than zero."));
    Serial.println(F("Restart the Arduino and repeat calibration."));
    return;
  }

  if (!requireScaleReady()) {
    return;
  }

  const long adjustedRawValue = scale.get_value(CALIBRATION_READINGS);
  calibrationFactor =
      static_cast<float>(adjustedRawValue) / knownMassGrams;

  if (!isfinite(calibrationFactor) || fabs(calibrationFactor) < 0.0001f) {
    Serial.println(F("[ERROR] Computed factor is invalid."));
    Serial.println(F("Check the load-cell wiring and reference mass."));
    return;
  }

  scale.set_scale(calibrationFactor);
  const float measuredMass = scale.get_units(VERIFICATION_READINGS);
  const float absoluteError = fabs(measuredMass - knownMassGrams);

  Serial.println();
  Serial.print(F("Reference mass: "));
  Serial.print(knownMassGrams, 2);
  Serial.println(F(" g"));
  Serial.print(F("Measured mass:  "));
  Serial.print(measuredMass, 2);
  Serial.println(F(" g"));
  Serial.print(F("Absolute error: "));
  Serial.print(absoluteError, 2);
  Serial.println(F(" g"));

  if (absoluteError <= MAX_ALLOWED_ERROR_G) {
    Serial.println(F("[PASS] Verification is within +/-2 g."));
  } else {
    Serial.println(F("[FAIL] Verification exceeds +/-2 g."));
    Serial.println(F("Repeat calibration before using this factor."));
    return;
  }

  Serial.println();
  Serial.println(F("Copy this line into Config.h:"));
  Serial.print(F("constexpr float LOAD_CELL_CALIBRATION_FACTOR = "));
  Serial.print(calibrationFactor, 6);
  Serial.println(F("f;"));
  Serial.println();
  Serial.println(F("Live readings will now be printed once per second."));
  calibrationComplete = true;
}

void loop() {
  if (!calibrationComplete) {
    return;
  }

  if (static_cast<int32_t>(millis() - nextReadingAt) < 0) {
    return;
  }
  nextReadingAt = millis() + 1000;

  if (!scale.is_ready()) {
    Serial.println(F("[ERROR] HX711 not ready."));
    return;
  }

  Serial.print(F("[WEIGHT] "));
  Serial.print(scale.get_units(5), 1);
  Serial.println(F(" g"));
}
