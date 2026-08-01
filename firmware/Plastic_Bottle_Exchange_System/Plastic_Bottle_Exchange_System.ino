/**
 * Plastic Bottle Exchange System
 *
 * Target board: Arduino Uno
 *
 * The first implementation intentionally uses weight-only profile matching.
 * It cannot independently prove that a bottle is 290 mL, 500 mL, or 1 L.
 * Add an independent size sensor in a future revision for full methodology-v9
 * size and fill-state discrimination.
 */

#include <Arduino.h>
#include <HX711.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>
#include <Wire.h>
#include <math.h>

#include "Config.h"

enum class MachineState : uint8_t {
  CALIBRATION_LOCKOUT,
  SYSTEM_FAULT,
  WAIT_FOR_EMPTY_STARTUP,
  TARING,
  READY,
  BOTTLE_DEBOUNCE,
  SETTLING,
  WEIGHING,
  WAIT_FOR_UNSAFE_REMOVAL,
  PUSHER_ACTION,
  PUSHER_HOME,
  ROUTE_ACTION,
  ROUTE_HOME,
  WAIT_FOR_CUP,
  CUP_DEBOUNCE,
  DISPENSING,
  SHOW_RESULT,
  WAIT_FOR_INTAKE_CLEAR
};

enum class ErrorCode : uint8_t {
  NONE,
  CONFIGURATION_INVALID,
  SCALE_TIMEOUT,
  BOTTLE_REMOVED,
  UNSTABLE_WEIGHT,
  NO_WEIGHT_PROFILE,
  AMBIGUOUS_WEIGHT,
  OVERWEIGHT_BOTTLE,
  CUP_TIMEOUT,
  CUP_REMOVED
};

HX711 scale;
LiquidCrystal_I2C lcd(
    Config::LCD_I2C_ADDRESS, Config::LCD_COLUMNS, Config::LCD_ROWS);
Servo pusherServo;
Servo acceptServo;
Servo rejectServo;

MachineState state = MachineState::CALIBRATION_LOCKOUT;
ErrorCode lastError = ErrorCode::NONE;

uint32_t stateStartedAt = 0;
uint32_t transactionStartedAt = 0;
uint32_t nextSampleAt = 0;
uint32_t intakeClearStartedAt = 0;
uint32_t cupWaitStartedAt = 0;
uint32_t buzzerOffAt = 0;
bool intakeClearTiming = false;
bool intakeWarningPrinted = false;
bool routeAccepted = false;
bool buzzerRunning = false;
int8_t matchedProfileIndex = -1;
float measuredWeightGrams = 0.0f;

uint8_t weightSampleCount = 0;
float weightSampleSum = 0.0f;
float weightSampleMin = 0.0f;
float weightSampleMax = 0.0f;

uint8_t tareSampleCount = 0;
long tareSampleSum = 0;

bool elapsedSince(uint32_t startedAt, uint32_t durationMs) {
  return static_cast<uint32_t>(millis() - startedAt) >= durationMs;
}

bool inputIsActive(uint8_t pin, bool activeLow) {
  const int rawValue = digitalRead(pin);
  return activeLow ? rawValue == LOW : rawValue == HIGH;
}

bool bottleDetected() {
  return inputIsActive(Config::BOTTLE_IR_PIN, Config::BOTTLE_IR_ACTIVE_LOW);
}

bool cupDetected() {
  return inputIsActive(Config::CUP_IR_PIN, Config::CUP_IR_ACTIVE_LOW);
}

uint8_t relayActiveLevel() {
  return Config::PUMP_RELAY_ACTIVE_HIGH ? HIGH : LOW;
}

uint8_t relayInactiveLevel() {
  return Config::PUMP_RELAY_ACTIVE_HIGH ? LOW : HIGH;
}

void setPump(bool enabled) {
  digitalWrite(
      Config::PUMP_RELAY_PIN, enabled ? relayActiveLevel() : relayInactiveLevel());
}

void showMessage(
    const __FlashStringHelper *firstLine,
    const __FlashStringHelper *secondLine) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(firstLine);
  lcd.setCursor(0, 1);
  lcd.print(secondLine);
}

uint8_t buzzerActiveLevel() {
  return Config::BUZZER_ACTIVE_LOW ? LOW : HIGH;
}

uint8_t buzzerInactiveLevel() {
  return Config::BUZZER_ACTIVE_LOW ? HIGH : LOW;
}

void startBuzzer(uint16_t frequencyHz, uint16_t durationMs) {
  if (buzzerRunning) {
    noTone(Config::BUZZER_PIN);
    digitalWrite(Config::BUZZER_PIN, buzzerInactiveLevel());
  }

  if (Config::BUZZER_MODE == BuzzerMode::PASSIVE) {
    tone(Config::BUZZER_PIN, frequencyHz, durationMs);
  } else {
    digitalWrite(Config::BUZZER_PIN, buzzerActiveLevel());
  }

  buzzerRunning = true;
  buzzerOffAt = millis() + durationMs;
}

void updateBuzzer() {
  if (buzzerRunning &&
      static_cast<int32_t>(millis() - buzzerOffAt) >= 0) {
    noTone(Config::BUZZER_PIN);
    digitalWrite(Config::BUZZER_PIN, buzzerInactiveLevel());
    buzzerRunning = false;
  }
}

void playSuccessSignal() {
  startBuzzer(2000, 180);
}

void playErrorSignal() {
  startBuzzer(700, 600);
}

void enterState(MachineState nextState) {
  state = nextState;
  stateStartedAt = millis();
}

const __FlashStringHelper *errorLabel(ErrorCode error) {
  switch (error) {
    case ErrorCode::NONE:
      return F("none");
    case ErrorCode::CONFIGURATION_INVALID:
      return F("invalid configuration");
    case ErrorCode::SCALE_TIMEOUT:
      return F("HX711 timeout");
    case ErrorCode::BOTTLE_REMOVED:
      return F("bottle removed");
    case ErrorCode::UNSTABLE_WEIGHT:
      return F("unstable weight");
    case ErrorCode::NO_WEIGHT_PROFILE:
      return F("no matching weight profile");
    case ErrorCode::AMBIGUOUS_WEIGHT:
      return F("multiple weight profiles matched");
    case ErrorCode::OVERWEIGHT_BOTTLE:
      return F("maximum safe weight exceeded");
    case ErrorCode::CUP_TIMEOUT:
      return F("cup wait timeout");
    case ErrorCode::CUP_REMOVED:
      return F("cup removed during dispensing");
  }
  return F("unknown");
}

void printConfigurationProblem(
    const __FlashStringHelper *message, bool &valid) {
  Serial.print(F("[CONFIG] "));
  Serial.println(message);
  valid = false;
}

bool rangesOverlap(const WeightProfile &left, const WeightProfile &right) {
  return !(left.maxGrams < right.minGrams ||
           right.maxGrams < left.minGrams);
}

bool validateConfiguration() {
  bool valid = true;

  if (!Config::LOAD_CELL_CALIBRATED) {
    printConfigurationProblem(F("Load cell is not calibrated."), valid);
  }
  if (!Config::WEIGHT_PROFILES_CALIBRATED) {
    printConfigurationProblem(F("Weight profiles are not calibrated."), valid);
  }
  if (!Config::MAX_SAFE_WEIGHT_CALIBRATED) {
    printConfigurationProblem(F("Maximum safe weight is not calibrated."), valid);
  }
  if (!Config::SERVO_ANGLES_CALIBRATED) {
    printConfigurationProblem(F("Servo angles are not calibrated."), valid);
  }
  if (!Config::IR_SENSORS_CALIBRATED) {
    printConfigurationProblem(F("IR sensor polarity is not confirmed."), valid);
  }
  if (!Config::PUMP_CALIBRATED) {
    printConfigurationProblem(F("Pump duration is not calibrated."), valid);
  }

  if (!isfinite(Config::LOAD_CELL_CALIBRATION_FACTOR) ||
      fabs(Config::LOAD_CELL_CALIBRATION_FACTOR) < 0.0001f) {
    printConfigurationProblem(F("Invalid load-cell factor."), valid);
  }

  if (Config::WEIGHT_PROFILE_COUNT != 3) {
    printConfigurationProblem(F("Exactly three weight profiles are required."), valid);
  }

  if (!isfinite(Config::MAX_SAFE_BOTTLE_WEIGHT_G) ||
      Config::MAX_SAFE_BOTTLE_WEIGHT_G <= 0.0f) {
    printConfigurationProblem(F("Invalid maximum safe weight."), valid);
  }

  for (uint8_t index = 0; index < Config::WEIGHT_PROFILE_COUNT; ++index) {
    const WeightProfile &profile = Config::WEIGHT_PROFILES[index];
    if (!isfinite(profile.minGrams) || !isfinite(profile.maxGrams) ||
        profile.minGrams <= 0.0f || profile.maxGrams < profile.minGrams) {
      printConfigurationProblem(F("A weight profile has invalid limits."), valid);
    }
    if (isfinite(Config::MAX_SAFE_BOTTLE_WEIGHT_G) &&
        Config::MAX_SAFE_BOTTLE_WEIGHT_G > 0.0f &&
        profile.maxGrams > Config::MAX_SAFE_BOTTLE_WEIGHT_G) {
      printConfigurationProblem(
          F("A weight profile exceeds the maximum safe weight."), valid);
    }
    for (uint8_t other = index + 1;
         other < Config::WEIGHT_PROFILE_COUNT;
         ++other) {
      if (rangesOverlap(profile, Config::WEIGHT_PROFILES[other])) {
        printConfigurationProblem(F("Weight profiles overlap."), valid);
      }
    }
  }

  if (Config::PUSHER_HOME_DEGREES > 180 ||
      Config::PUSHER_ACTION_DEGREES > 180 ||
      Config::ACCEPT_HOME_DEGREES > 180 ||
      Config::ACCEPT_ACTION_DEGREES > 180 ||
      Config::REJECT_HOME_DEGREES > 180 ||
      Config::REJECT_ACTION_DEGREES > 180) {
    printConfigurationProblem(F("A servo angle is outside 0-180 degrees."), valid);
  }

  if (Config::PUMP_ON_TIME_MS == 0 ||
      Config::PUMP_ON_TIME_MS > Config::MAX_PUMP_ON_TIME_MS) {
    printConfigurationProblem(F("Pump duration is zero or above the safety limit."), valid);
  }

  if (Config::WEIGHT_SAMPLE_COUNT < 3 ||
      Config::WEIGHT_STABILITY_TOLERANCE_G <= 0.0f) {
    printConfigurationProblem(F("Invalid weight stability settings."), valid);
  }

  return valid;
}

void attachAndHomeServos() {
  pusherServo.write(Config::PUSHER_HOME_DEGREES);
  acceptServo.write(Config::ACCEPT_HOME_DEGREES);
  rejectServo.write(Config::REJECT_HOME_DEGREES);

  pusherServo.attach(Config::PUSHER_SERVO_PIN);
  acceptServo.attach(Config::ACCEPT_SERVO_PIN);
  rejectServo.attach(Config::REJECT_SERVO_PIN);

  pusherServo.write(Config::PUSHER_HOME_DEGREES);
  acceptServo.write(Config::ACCEPT_HOME_DEGREES);
  rejectServo.write(Config::REJECT_HOME_DEGREES);
}

void resetWeightSamples() {
  weightSampleCount = 0;
  weightSampleSum = 0.0f;
  weightSampleMin = 0.0f;
  weightSampleMax = 0.0f;
  nextSampleAt = millis();
}

void beginTare() {
  tareSampleCount = 0;
  tareSampleSum = 0;
  showMessage(F("Preparing system"), F("Please wait"));
  Serial.println(F("[SCALE] Starting non-blocking tare."));
  enterState(MachineState::TARING);
}

void enterSystemFault(ErrorCode error) {
  setPump(false);
  lastError = error;
  showMessage(F("System error"), F("Reset required"));
  Serial.print(F("[FAULT] "));
  Serial.println(errorLabel(error));
  playErrorSignal();
  enterState(MachineState::SYSTEM_FAULT);
}

void beginRouting(bool accepted, ErrorCode error) {
  routeAccepted = accepted;
  lastError = error;

  Serial.print(F("[DECISION] "));
  Serial.println(accepted ? F("ACCEPT") : F("REJECT"));
  if (error != ErrorCode::NONE) {
    Serial.print(F("[REASON] "));
    Serial.println(errorLabel(error));
  }

  showMessage(
      accepted ? F("Bottle accepted") : F("Bottle rejected"),
      F("Moving bottle"));

  pusherServo.write(Config::PUSHER_ACTION_DEGREES);
  enterState(MachineState::PUSHER_ACTION);
}

void requireManualBottleRemoval(ErrorCode error) {
  setPump(false);
  routeAccepted = false;
  matchedProfileIndex = -1;
  lastError = error;
  intakeClearTiming = false;

  Serial.println(F("[DECISION] REJECT"));
  Serial.print(F("[REASON] "));
  Serial.println(errorLabel(error));
  if (error == ErrorCode::OVERWEIGHT_BOTTLE) {
    Serial.print(F("[SAFETY] Measured weight: "));
    Serial.print(measuredWeightGrams, 1);
    Serial.println(F(" g"));
    Serial.print(F("[SAFETY] Maximum safe weight: "));
    Serial.print(Config::MAX_SAFE_BOTTLE_WEIGHT_G, 1);
    Serial.println(F(" g"));
  }
  Serial.println(F("[SAFETY] Servo motion inhibited; remove bottle manually."));

  showMessage(F("Cannot process"), F("Remove bottle"));
  playErrorSignal();
  enterState(MachineState::WAIT_FOR_UNSAFE_REMOVAL);
}

void classifyMeasuredWeight() {
  uint8_t matchCount = 0;
  matchedProfileIndex = -1;

  Serial.print(F("[WEIGHT] Stable measurement: "));
  Serial.print(measuredWeightGrams, 1);
  Serial.println(F(" g"));

  if (measuredWeightGrams > Config::MAX_SAFE_BOTTLE_WEIGHT_G) {
    requireManualBottleRemoval(ErrorCode::OVERWEIGHT_BOTTLE);
    return;
  }

  for (uint8_t index = 0; index < Config::WEIGHT_PROFILE_COUNT; ++index) {
    const WeightProfile &profile = Config::WEIGHT_PROFILES[index];
    if (measuredWeightGrams >= profile.minGrams &&
        measuredWeightGrams <= profile.maxGrams) {
      ++matchCount;
      matchedProfileIndex = static_cast<int8_t>(index);
    }
  }

  if (matchCount == 1) {
    Serial.print(F("[PROFILE] Weight-only match: "));
    Serial.print(
        Config::WEIGHT_PROFILES[matchedProfileIndex].nominalMl);
    Serial.println(F(" mL"));
    beginRouting(true, ErrorCode::NONE);
  } else if (matchCount == 0) {
    beginRouting(false, ErrorCode::NO_WEIGHT_PROFILE);
  } else {
    beginRouting(false, ErrorCode::AMBIGUOUS_WEIGHT);
  }
}

void finishTransaction(
    const __FlashStringHelper *firstLine,
    const __FlashStringHelper *secondLine,
    ErrorCode error,
    bool success) {
  setPump(false);
  lastError = error;
  showMessage(firstLine, secondLine);

  if (success) {
    playSuccessSignal();
  } else {
    playErrorSignal();
  }

  Serial.print(F("[TRANSACTION] Completed in "));
  Serial.print(millis() - transactionStartedAt);
  Serial.println(F(" ms"));
  Serial.print(F("[TRANSACTION] Result: "));
  Serial.println(success ? F("success") : errorLabel(error));
  enterState(MachineState::SHOW_RESULT);
}

void setup() {
  // Force the pump off before initializing any slower peripheral.
  digitalWrite(Config::PUMP_RELAY_PIN, relayInactiveLevel());
  pinMode(Config::PUMP_RELAY_PIN, OUTPUT);
  setPump(false);

  digitalWrite(Config::BUZZER_PIN, buzzerInactiveLevel());
  pinMode(Config::BUZZER_PIN, OUTPUT);
  pinMode(Config::BOTTLE_IR_PIN, INPUT);
  pinMode(Config::CUP_IR_PIN, INPUT);

  Serial.begin(9600);
  Wire.begin();
  lcd.init();
  lcd.backlight();
  showMessage(F("Bottle Exchange"), F("Starting..."));

  scale.begin(Config::HX711_DOUT_PIN, Config::HX711_SCK_PIN);
  scale.set_scale(Config::LOAD_CELL_CALIBRATION_FACTOR);

  Serial.println(F("========================================"));
  Serial.println(F("Plastic Bottle Exchange System"));
  Serial.println(F("Weight-only prototype controller"));
  Serial.println(F("========================================"));

  if (!validateConfiguration()) {
    lastError = ErrorCode::CONFIGURATION_INVALID;
    showMessage(F("Calibration"), F("Required"));
    Serial.println(F("[LOCKOUT] Complete calibration and update Config.h."));
    enterState(MachineState::CALIBRATION_LOCKOUT);
    return;
  }

  attachAndHomeServos();
  showMessage(F("Remove bottle"), F("Preparing system"));
  enterState(MachineState::WAIT_FOR_EMPTY_STARTUP);
}

void loop() {
  updateBuzzer();

  switch (state) {
    case MachineState::CALIBRATION_LOCKOUT:
    case MachineState::SYSTEM_FAULT:
      setPump(false);
      break;

    case MachineState::WAIT_FOR_EMPTY_STARTUP:
      if (!bottleDetected()) {
        beginTare();
      }
      break;

    case MachineState::TARING:
      if (bottleDetected()) {
        Serial.println(F("[SCALE] Bottle detected during tare; restarting."));
        showMessage(F("Remove bottle"), F("Platform not clear"));
        enterState(MachineState::WAIT_FOR_EMPTY_STARTUP);
        break;
      }

      if (scale.is_ready()) {
        tareSampleSum += scale.read();
        ++tareSampleCount;
        if (tareSampleCount >= Config::TARE_SAMPLE_COUNT) {
          scale.set_offset(tareSampleSum / tareSampleCount);
          Serial.println(F("[SCALE] Tare complete."));
          showMessage(F("Insert bottle"), F("System ready"));
          enterState(MachineState::READY);
        }
      } else if (elapsedSince(stateStartedAt, Config::HX711_READY_TIMEOUT_MS)) {
        enterSystemFault(ErrorCode::SCALE_TIMEOUT);
      }
      break;

    case MachineState::READY:
      if (bottleDetected()) {
        transactionStartedAt = millis();
        Serial.println(F("[SENSOR] Bottle detection candidate."));
        enterState(MachineState::BOTTLE_DEBOUNCE);
      }
      break;

    case MachineState::BOTTLE_DEBOUNCE:
      if (!bottleDetected()) {
        Serial.println(F("[SENSOR] Bottle detection was noise."));
        enterState(MachineState::READY);
      } else if (elapsedSince(stateStartedAt, Config::IR_DEBOUNCE_MS)) {
        showMessage(F("Bottle detected"), F("Letting it settle"));
        Serial.println(F("[SENSOR] Bottle presence confirmed."));
        enterState(MachineState::SETTLING);
      }
      break;

    case MachineState::SETTLING:
      if (!bottleDetected()) {
        finishTransaction(
            F("Bottle removed"), F("Try again"),
            ErrorCode::BOTTLE_REMOVED, false);
      } else if (elapsedSince(stateStartedAt, Config::BOTTLE_SETTLE_TIME_MS)) {
        resetWeightSamples();
        showMessage(F("Checking bottle"), F("Please wait"));
        Serial.println(F("[SCALE] Collecting stable samples."));
        enterState(MachineState::WEIGHING);
      }
      break;

    case MachineState::WEIGHING:
      if (!bottleDetected()) {
        finishTransaction(
            F("Bottle removed"), F("Try again"),
            ErrorCode::BOTTLE_REMOVED, false);
        break;
      }

      if (elapsedSince(stateStartedAt, Config::WEIGHT_MEASUREMENT_TIMEOUT_MS)) {
        requireManualBottleRemoval(ErrorCode::UNSTABLE_WEIGHT);
        break;
      }

      if (weightSampleCount == 0 &&
          elapsedSince(stateStartedAt, Config::HX711_READY_TIMEOUT_MS) &&
          !scale.is_ready()) {
        requireManualBottleRemoval(ErrorCode::SCALE_TIMEOUT);
        break;
      }

      if (static_cast<int32_t>(millis() - nextSampleAt) >= 0 &&
          scale.is_ready()) {
        const float sample = scale.get_units(1);
        nextSampleAt = millis() + Config::WEIGHT_SAMPLE_INTERVAL_MS;

        if (!isfinite(sample)) {
          requireManualBottleRemoval(ErrorCode::SCALE_TIMEOUT);
          break;
        }

        if (weightSampleCount == 0) {
          weightSampleMin = sample;
          weightSampleMax = sample;
        } else {
          if (sample < weightSampleMin) {
            weightSampleMin = sample;
          }
          if (sample > weightSampleMax) {
            weightSampleMax = sample;
          }
        }

        weightSampleSum += sample;
        ++weightSampleCount;

        if (weightSampleCount >= Config::WEIGHT_SAMPLE_COUNT) {
          const float spread = weightSampleMax - weightSampleMin;
          if (spread <= Config::WEIGHT_STABILITY_TOLERANCE_G) {
            measuredWeightGrams =
                weightSampleSum / static_cast<float>(weightSampleCount);
            classifyMeasuredWeight();
          } else {
            Serial.print(F("[SCALE] Unstable sample spread: "));
            Serial.print(spread, 1);
            Serial.println(F(" g; retrying."));
            resetWeightSamples();
          }
        }
      }
      break;

    case MachineState::WAIT_FOR_UNSAFE_REMOVAL:
      if (!bottleDetected()) {
        if (!intakeClearTiming) {
          intakeClearTiming = true;
          intakeClearStartedAt = millis();
        } else if (elapsedSince(
                       intakeClearStartedAt, Config::IR_DEBOUNCE_MS)) {
          Serial.print(F("[SAFETY] Bottle removed after "));
          Serial.print(millis() - transactionStartedAt);
          Serial.println(F(" ms; rearming."));
          beginTare();
        }
      } else {
        intakeClearTiming = false;
      }
      break;

    case MachineState::PUSHER_ACTION:
      if (elapsedSince(stateStartedAt, Config::SERVO_ACTION_HOLD_MS)) {
        pusherServo.write(Config::PUSHER_HOME_DEGREES);
        enterState(MachineState::PUSHER_HOME);
      }
      break;

    case MachineState::PUSHER_HOME:
      if (elapsedSince(stateStartedAt, Config::SERVO_HOME_HOLD_MS)) {
        if (routeAccepted) {
          acceptServo.write(Config::ACCEPT_ACTION_DEGREES);
        } else {
          rejectServo.write(Config::REJECT_ACTION_DEGREES);
        }
        enterState(MachineState::ROUTE_ACTION);
      }
      break;

    case MachineState::ROUTE_ACTION:
      if (elapsedSince(stateStartedAt, Config::SERVO_ACTION_HOLD_MS)) {
        if (routeAccepted) {
          acceptServo.write(Config::ACCEPT_HOME_DEGREES);
        } else {
          rejectServo.write(Config::REJECT_HOME_DEGREES);
        }
        enterState(MachineState::ROUTE_HOME);
      }
      break;

    case MachineState::ROUTE_HOME:
      if (elapsedSince(stateStartedAt, Config::SERVO_HOME_HOLD_MS)) {
        if (routeAccepted) {
          showMessage(F("Bottle accepted"), F("Place cup"));
          Serial.println(F("[CUP] Waiting for a water container."));
          cupWaitStartedAt = millis();
          enterState(MachineState::WAIT_FOR_CUP);
        } else {
          finishTransaction(
              F("Bottle rejected"), F("No water"),
              lastError, false);
        }
      }
      break;

    case MachineState::WAIT_FOR_CUP:
      if (cupDetected()) {
        enterState(MachineState::CUP_DEBOUNCE);
      } else if (elapsedSince(cupWaitStartedAt, Config::CUP_WAIT_TIMEOUT_MS)) {
        finishTransaction(
            F("Cup timed out"), F("Reward cancelled"),
            ErrorCode::CUP_TIMEOUT, false);
      }
      break;

    case MachineState::CUP_DEBOUNCE:
      if (!cupDetected()) {
        enterState(MachineState::WAIT_FOR_CUP);
      } else if (elapsedSince(cupWaitStartedAt, Config::CUP_WAIT_TIMEOUT_MS)) {
        finishTransaction(
            F("Cup timed out"), F("Reward cancelled"),
            ErrorCode::CUP_TIMEOUT, false);
      } else if (elapsedSince(stateStartedAt, Config::IR_DEBOUNCE_MS)) {
        setPump(true);
        showMessage(F("Dispensing water"), F("Keep cup still"));
        Serial.print(F("[PUMP] Started for "));
        Serial.print(Config::PUMP_ON_TIME_MS);
        Serial.println(F(" ms."));
        enterState(MachineState::DISPENSING);
      }
      break;

    case MachineState::DISPENSING:
      if (!cupDetected()) {
        finishTransaction(
            F("Cup removed"), F("Pump stopped"),
            ErrorCode::CUP_REMOVED, false);
      } else if (elapsedSince(stateStartedAt, Config::PUMP_ON_TIME_MS)) {
        finishTransaction(
            F("Water dispensed"), F("Thank you"),
            ErrorCode::NONE, true);
      }
      break;

    case MachineState::SHOW_RESULT:
      if (elapsedSince(stateStartedAt, Config::RESULT_MESSAGE_TIME_MS)) {
        intakeClearTiming = false;
        intakeWarningPrinted = false;
        showMessage(F("Clear intake"), F("Preparing next"));
        enterState(MachineState::WAIT_FOR_INTAKE_CLEAR);
      }
      break;

    case MachineState::WAIT_FOR_INTAKE_CLEAR:
      if (!bottleDetected()) {
        if (!intakeClearTiming) {
          intakeClearTiming = true;
          intakeClearStartedAt = millis();
        } else if (elapsedSince(
                       intakeClearStartedAt, Config::IR_DEBOUNCE_MS)) {
          beginTare();
        }
      } else {
        intakeClearTiming = false;
        if (!intakeWarningPrinted &&
            elapsedSince(stateStartedAt, Config::INTAKE_CLEAR_WARNING_MS)) {
          Serial.println(F("[WARNING] Intake remains blocked; not rearming."));
          showMessage(F("Intake blocked"), F("Remove obstruction"));
          playErrorSignal();
          intakeWarningPrinted = true;
        }
      }
      break;
  }
}
