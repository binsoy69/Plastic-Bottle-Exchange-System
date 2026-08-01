/**
 * Empty-Bottle Weight Profile Calibration
 *
 * Measures multiple empty bottles for each nominal class, calibrates a
 * conservative maximum safe pusher load, and prints Config.h-ready values.
 * This is a weight-only prototype: a partially filled smaller bottle can
 * still resemble an empty larger bottle by weight.
 */

#include <Arduino.h>
#include <HX711.h>
#include <math.h>

constexpr uint8_t HX711_DOUT_PIN = 3;
constexpr uint8_t HX711_SCK_PIN = 4;

// Copy the verified value from Load_Cell_Calibration.ino, then set true.
constexpr float LOAD_CELL_CALIBRATION_FACTOR = 405.029998f;
constexpr bool LOAD_CELL_FACTOR_CONFIGURED = true;

constexpr uint16_t NOMINAL_ML[] = {290, 500, 1000};
constexpr uint8_t PROFILE_COUNT = sizeof(NOMINAL_ML) / sizeof(NOMINAL_ML[0]);
constexpr uint8_t BOTTLES_PER_PROFILE = 5;
constexpr uint8_t READINGS_PER_BOTTLE = 10;
constexpr float STABILITY_TOLERANCE_G = 2.0f;
constexpr float PROFILE_MARGIN_G = 2.0f;
constexpr uint8_t SAFE_LIMIT_SAMPLE_COUNT = 5;
constexpr float SAFE_LIMIT_MARGIN_G = 5.0f;
constexpr uint32_t MEASUREMENT_TIMEOUT_MS = 7000;

HX711 scale;
float observedMinimum[PROFILE_COUNT];
float observedMaximum[PROFILE_COUNT];
float observedMean[PROFILE_COUNT];
float recommendedMinimum[PROFILE_COUNT];
float recommendedMaximum[PROFILE_COUNT];
float safeLimitObservedMinimum = 0.0f;
float safeLimitObservedMaximum = 0.0f;
float safeLimitObservedMean = 0.0f;
float recommendedMaximumSafeWeight = 0.0f;
bool configurationReady = false;

void clearSerialInput() {
  while (Serial.available() > 0) {
    Serial.read();
  }
}

void waitForOperator() {
  clearSerialInput();
  while (Serial.available() == 0) {
    // Wait for the operator to confirm bottle placement/removal.
  }
  while (Serial.available() > 0) {
    Serial.read();
  }
}

bool readStableWeight(float &resultGrams) {
  const uint32_t startedAt = millis();
  uint8_t readingCount = 0;
  float total = 0.0f;
  float minimum = 0.0f;
  float maximum = 0.0f;

  while (millis() - startedAt < MEASUREMENT_TIMEOUT_MS) {
    if (!scale.is_ready()) {
      continue;
    }

    const float reading = scale.get_units(1);
    if (!isfinite(reading)) {
      continue;
    }

    if (readingCount == 0) {
      minimum = reading;
      maximum = reading;
    } else {
      if (reading < minimum) {
        minimum = reading;
      }
      if (reading > maximum) {
        maximum = reading;
      }
    }

    total += reading;
    ++readingCount;

    if (readingCount >= READINGS_PER_BOTTLE) {
      const float spread = maximum - minimum;
      if (spread <= STABILITY_TOLERANCE_G) {
        resultGrams = total / readingCount;
        return true;
      }

      Serial.print(F("[RETRY] Reading spread was "));
      Serial.print(spread, 2);
      Serial.println(F(" g. Keep the bottle still."));
      readingCount = 0;
      total = 0.0f;
    }
  }

  return false;
}

bool rangesOverlap(uint8_t left, uint8_t right) {
  return !(recommendedMaximum[left] < recommendedMinimum[right] ||
           recommendedMaximum[right] < recommendedMinimum[left]);
}

void calibrateMaximumSafeWeight() {
  float sum = 0.0f;
  safeLimitObservedMinimum = 100000.0f;
  safeLimitObservedMaximum = -100000.0f;

  Serial.println();
  Serial.println(F("Maximum Safe Pusher Load Calibration"));
  Serial.println(F("----------------------------------------"));
  Serial.println(F("Use a reference load representing the heaviest load"));
  Serial.println(F("that the mechanism can safely push. No servo is moved."));

  for (uint8_t sample = 0; sample < SAFE_LIMIT_SAMPLE_COUNT; ++sample) {
    bool measured = false;
    while (!measured) {
      Serial.print(F("Place safe-limit reference sample "));
      Serial.print(sample + 1);
      Serial.print(F(" of "));
      Serial.print(SAFE_LIMIT_SAMPLE_COUNT);
      Serial.println(F(", then send any character."));
      waitForOperator();

      float weight = 0.0f;
      measured = readStableWeight(weight);
      if (!measured) {
        Serial.println(F("[ERROR] Stable weight not obtained. Try again."));
        continue;
      }

      Serial.print(F("[SAFE-LIMIT SAMPLE] "));
      Serial.print(weight, 2);
      Serial.println(F(" g"));
      sum += weight;
      if (weight < safeLimitObservedMinimum) {
        safeLimitObservedMinimum = weight;
      }
      if (weight > safeLimitObservedMaximum) {
        safeLimitObservedMaximum = weight;
      }

      Serial.println(F("Remove the reference load, then send any character."));
      waitForOperator();
    }
  }

  safeLimitObservedMean = sum / SAFE_LIMIT_SAMPLE_COUNT;
  recommendedMaximumSafeWeight =
      safeLimitObservedMinimum - SAFE_LIMIT_MARGIN_G;
}

void printProfiles() {
  bool overlapFound = false;
  bool profileExceedsSafeLimit = false;
  const bool safeLimitValid =
      isfinite(recommendedMaximumSafeWeight) &&
      recommendedMaximumSafeWeight > 0.0f;

  Serial.println();
  Serial.println(F("Calibration summary"));
  Serial.println(F("----------------------------------------"));

  for (uint8_t profile = 0; profile < PROFILE_COUNT; ++profile) {
    Serial.print(NOMINAL_ML[profile]);
    Serial.println(F(" mL profile"));
    Serial.print(F("  Observed minimum: "));
    Serial.print(observedMinimum[profile], 2);
    Serial.println(F(" g"));
    Serial.print(F("  Observed maximum: "));
    Serial.print(observedMaximum[profile], 2);
    Serial.println(F(" g"));
    Serial.print(F("  Mean:             "));
    Serial.print(observedMean[profile], 2);
    Serial.println(F(" g"));
    Serial.print(F("  Observed spread:  "));
    Serial.print(observedMaximum[profile] - observedMinimum[profile], 2);
    Serial.println(F(" g"));
    Serial.print(F("  Applied margin:   +/-"));
    Serial.print(PROFILE_MARGIN_G, 2);
    Serial.println(F(" g"));
  }

  for (uint8_t left = 0; left < PROFILE_COUNT; ++left) {
    for (uint8_t right = left + 1; right < PROFILE_COUNT; ++right) {
      if (rangesOverlap(left, right)) {
        overlapFound = true;
        Serial.print(F("[WARNING] Recommended ranges overlap: "));
        Serial.print(NOMINAL_ML[left]);
        Serial.print(F(" mL and "));
        Serial.print(NOMINAL_ML[right]);
        Serial.println(F(" mL."));
      }
    }
  }

  Serial.println();
  Serial.println(F("Maximum safe pusher weight"));
  Serial.print(F("  Observed minimum: "));
  Serial.print(safeLimitObservedMinimum, 2);
  Serial.println(F(" g"));
  Serial.print(F("  Observed maximum: "));
  Serial.print(safeLimitObservedMaximum, 2);
  Serial.println(F(" g"));
  Serial.print(F("  Mean:             "));
  Serial.print(safeLimitObservedMean, 2);
  Serial.println(F(" g"));
  Serial.print(F("  Safety margin:    -"));
  Serial.print(SAFE_LIMIT_MARGIN_G, 2);
  Serial.println(F(" g"));
  Serial.print(F("  Recommended max:  "));
  Serial.print(recommendedMaximumSafeWeight, 2);
  Serial.println(F(" g"));

  if (safeLimitValid) {
    for (uint8_t profile = 0; profile < PROFILE_COUNT; ++profile) {
      if (recommendedMaximum[profile] > recommendedMaximumSafeWeight) {
        profileExceedsSafeLimit = true;
        Serial.print(F("[WARNING] "));
        Serial.print(NOMINAL_ML[profile]);
        Serial.println(F(" mL profile exceeds the safe pusher limit."));
      }
    }
  }

  Serial.println();
  if (overlapFound) {
    Serial.println(F("[FAIL] Do not enable WEIGHT_PROFILES_CALIBRATED."));
    Serial.println(F("Collect more samples or add independent size sensing."));
  } else {
    Serial.println(F("[PASS] Recommended weight ranges do not overlap."));
  }

  if (!safeLimitValid) {
    Serial.println(F("[FAIL] Maximum safe weight is not positive and finite."));
    Serial.println(F("Do not enable MAX_SAFE_WEIGHT_CALIBRATED."));
  } else if (profileExceedsSafeLimit) {
    Serial.println(F("[FAIL] An accepted profile exceeds the safe pusher limit."));
    Serial.println(F("Do not enable MAX_SAFE_WEIGHT_CALIBRATED."));
  } else {
    Serial.println(F("[PASS] All profiles are within the safe pusher limit."));
  }

  Serial.println(F("Copy these entries into Config.h:"));
  Serial.println(F("constexpr WeightProfile WEIGHT_PROFILES[] = {"));
  for (uint8_t profile = 0; profile < PROFILE_COUNT; ++profile) {
    Serial.print(F("  {"));
    Serial.print(NOMINAL_ML[profile]);
    Serial.print(F(", "));
    Serial.print(recommendedMinimum[profile], 2);
    Serial.print(F("f, "));
    Serial.print(recommendedMaximum[profile], 2);
    Serial.print(F("f}"));
    Serial.println(profile + 1 == PROFILE_COUNT ? F("") : F(","));
  }
  Serial.println(F("};"));
  Serial.print(F("constexpr float MAX_SAFE_BOTTLE_WEIGHT_G = "));
  Serial.print(recommendedMaximumSafeWeight, 2);
  Serial.println(F("f;"));

  if (!overlapFound && safeLimitValid && !profileExceedsSafeLimit) {
    Serial.println(F("Review the results, then enable both calibration flags."));
  }
}

void setup() {
  Serial.begin(115200);
  scale.begin(HX711_DOUT_PIN, HX711_SCK_PIN);

  Serial.println(F("========================================"));
  Serial.println(F("Empty-Bottle Weight Profile Calibration"));
  Serial.println(F("========================================"));
  Serial.println(F("Use at least five representative EMPTY bottles per class."));

  if (!LOAD_CELL_FACTOR_CONFIGURED ||
      !isfinite(LOAD_CELL_CALIBRATION_FACTOR) ||
      fabs(LOAD_CELL_CALIBRATION_FACTOR) < 0.0001f) {
    Serial.println(F("[LOCKOUT] Set the verified load-cell factor first."));
    Serial.println(F("Edit LOAD_CELL_CALIBRATION_FACTOR and set"));
    Serial.println(F("LOAD_CELL_FACTOR_CONFIGURED to true."));
    return;
  }

  Serial.println(F("Clear the platform, then send any character to tare."));
  waitForOperator();

  if (!scale.wait_ready_timeout(3000)) {
    Serial.println(F("[ERROR] HX711 not ready. Check wiring and restart."));
    return;
  }

  scale.set_scale(LOAD_CELL_CALIBRATION_FACTOR);
  scale.tare(20);
  Serial.println(F("[OK] Scale tared."));

  for (uint8_t profile = 0; profile < PROFILE_COUNT; ++profile) {
    float sum = 0.0f;
    observedMinimum[profile] = 100000.0f;
    observedMaximum[profile] = -100000.0f;

    Serial.println();
    Serial.print(F("Starting "));
    Serial.print(NOMINAL_ML[profile]);
    Serial.println(F(" mL empty-bottle samples."));

    for (uint8_t sample = 0; sample < BOTTLES_PER_PROFILE; ++sample) {
      bool measured = false;
      while (!measured) {
        Serial.print(F("Place empty sample "));
        Serial.print(sample + 1);
        Serial.print(F(" of "));
        Serial.print(BOTTLES_PER_PROFILE);
        Serial.println(F(", then send any character."));
        waitForOperator();

        float weight = 0.0f;
        measured = readStableWeight(weight);
        if (!measured) {
          Serial.println(F("[ERROR] Stable weight not obtained. Try again."));
          continue;
        }

        Serial.print(F("[SAMPLE] "));
        Serial.print(weight, 2);
        Serial.println(F(" g"));
        sum += weight;
        if (weight < observedMinimum[profile]) {
          observedMinimum[profile] = weight;
        }
        if (weight > observedMaximum[profile]) {
          observedMaximum[profile] = weight;
        }

        Serial.println(F("Remove the bottle, then send any character."));
        waitForOperator();
      }
    }

    observedMean[profile] = sum / BOTTLES_PER_PROFILE;
    recommendedMinimum[profile] =
        max(0.1f, observedMinimum[profile] - PROFILE_MARGIN_G);
    recommendedMaximum[profile] =
        observedMaximum[profile] + PROFILE_MARGIN_G;
  }

  calibrateMaximumSafeWeight();
  printProfiles();
  configurationReady = true;
}

void loop() {
  if (!configurationReady) {
    return;
  }
  // Results remain visible in the Serial Monitor. Reset to run again.
}
