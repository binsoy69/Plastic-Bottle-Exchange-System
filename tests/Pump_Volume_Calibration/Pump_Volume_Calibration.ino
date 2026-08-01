/**
 * Pump Volume Calibration
 *
 * The pump never starts automatically. A run requires:
 *   1. "run <milliseconds>"
 *   2. a detected cup/container
 *   3. the explicit "confirm" command
 *
 * After the run starts, the pump runs for the full requested duration even if
 * the cup sensor changes state. Use "cancel" to stop a run early.
 *
 * After collecting water in a graduated cylinder, enter "volume <mL>".
 */

#include <Arduino.h>
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

constexpr uint8_t PUMP_RELAY_PIN = 6;
constexpr uint8_t CUP_IR_PIN = 7;
constexpr bool PUMP_RELAY_ACTIVE_HIGH = true;
constexpr bool CUP_IR_ACTIVE_LOW = true;
constexpr uint32_t MIN_RUN_TIME_MS = 100;
constexpr uint32_t MAX_RUN_TIME_MS = 30000;

char commandBuffer[48];
uint8_t commandLength = 0;
bool commandOverflow = false;
uint32_t pendingRunTimeMs = 0;
uint32_t activeRunTimeMs = 0;
uint32_t pumpStartedAt = 0;
uint32_t completedRunTimeMs = 0;
float accumulatedFlowMlPerMs = 0.0f;
uint16_t completedTrials = 0;
bool pumpRunning = false;
bool awaitingMeasuredVolume = false;

bool parseDuration(
    const char *text,
    uint32_t minimum,
    uint32_t maximum,
    uint32_t &result) {
  char *end = nullptr;
  const unsigned long parsed = strtoul(text, &end, 10);
  while (end != nullptr && *end == ' ') {
    ++end;
  }
  if (text == end || end == nullptr || *end != '\0' ||
      parsed < minimum || parsed > maximum) {
    return false;
  }
  result = static_cast<uint32_t>(parsed);
  return true;
}

bool parsePositiveFloat(const char *text, float &result) {
  char *end = nullptr;
  const float parsed = strtod(text, &end);
  while (end != nullptr && *end == ' ') {
    ++end;
  }
  if (text == end || end == nullptr || *end != '\0' ||
      !isfinite(parsed) || parsed <= 0.0f) {
    return false;
  }
  result = parsed;
  return true;
}

uint8_t relayActiveLevel() {
  return PUMP_RELAY_ACTIVE_HIGH ? HIGH : LOW;
}

uint8_t relayInactiveLevel() {
  return PUMP_RELAY_ACTIVE_HIGH ? LOW : HIGH;
}

bool cupDetected() {
  const int raw = digitalRead(CUP_IR_PIN);
  return CUP_IR_ACTIVE_LOW ? raw == LOW : raw == HIGH;
}

void setPump(bool enabled) {
  digitalWrite(
      PUMP_RELAY_PIN, enabled ? relayActiveLevel() : relayInactiveLevel());
  pumpRunning = enabled;
}

void printHelp() {
  Serial.println(F("Commands:"));
  Serial.println(F("  run <ms>       Prepare a timed collection run"));
  Serial.println(F("  confirm        Start the prepared run"));
  Serial.println(F("  cancel         Cancel pending/run operation"));
  Serial.println(F("  volume <mL>    Record graduated-cylinder result"));
  Serial.println(F("  target <mL>    Calculate Config.h pump duration"));
  Serial.println(F("  status | reset | help"));
}

void stopPumpForSafety(const __FlashStringHelper *reason) {
  setPump(false);
  awaitingMeasuredVolume = false;
  activeRunTimeMs = 0;
  Serial.print(F("[STOPPED] "));
  Serial.println(reason);
}

void executeCommand(char *command) {
  while (*command == ' ') {
    ++command;
  }
  if (*command == '\0') {
    return;
  }

  if (strncmp(command, "run ", 4) == 0) {
    uint32_t requested = 0;
    if (!parseDuration(
            command + 4, MIN_RUN_TIME_MS, MAX_RUN_TIME_MS, requested)) {
      Serial.print(F("[ERROR] Duration must be "));
      Serial.print(MIN_RUN_TIME_MS);
      Serial.print(F("-"));
      Serial.print(MAX_RUN_TIME_MS);
      Serial.println(F(" ms."));
      return;
    }
    pendingRunTimeMs = requested;
    Serial.print(F("[PENDING] Run pump for "));
    Serial.print(pendingRunTimeMs);
    Serial.println(F(" ms."));
    Serial.println(F("Place a graduated cylinder under the outlet."));
    Serial.println(F("The cup sensor must be active, then type 'confirm'."));
    return;
  }

  if (strcmp(command, "confirm") == 0) {
    if (pendingRunTimeMs == 0) {
      Serial.println(F("[INFO] No run is pending."));
      return;
    }
    if (!cupDetected()) {
      Serial.println(F("[BLOCKED] Cup/container not detected."));
      return;
    }

    activeRunTimeMs = pendingRunTimeMs;
    pendingRunTimeMs = 0;
    awaitingMeasuredVolume = false;
    pumpStartedAt = millis();
    setPump(true);
    Serial.println(F("[PUMP] Calibration run started."));
    return;
  }

  if (strcmp(command, "cancel") == 0) {
    pendingRunTimeMs = 0;
    if (pumpRunning) {
      stopPumpForSafety(F("Operator cancelled the run."));
    } else {
      Serial.println(F("[CANCELLED] Pending run cleared."));
    }
    return;
  }

  if (strncmp(command, "volume ", 7) == 0) {
    if (!awaitingMeasuredVolume || completedRunTimeMs == 0) {
      Serial.println(F("[ERROR] Complete a pump run first."));
      return;
    }
    float measuredMl = 0.0f;
    if (!parsePositiveFloat(command + 7, measuredMl)) {
      Serial.println(F("[ERROR] Measured volume must be greater than zero."));
      return;
    }

    const float trialRate = measuredMl / completedRunTimeMs;
    accumulatedFlowMlPerMs += trialRate;
    ++completedTrials;
    awaitingMeasuredVolume = false;

    Serial.print(F("[TRIAL "));
    Serial.print(completedTrials);
    Serial.print(F("] Flow rate: "));
    Serial.print(trialRate * 1000.0f, 2);
    Serial.println(F(" mL/s"));
    Serial.println(F("Run at least three trials before selecting a target."));
    return;
  }

  if (strncmp(command, "target ", 7) == 0) {
    if (completedTrials == 0) {
      Serial.println(F("[ERROR] Record at least one measured volume first."));
      return;
    }
    float targetMl = 0.0f;
    if (!parsePositiveFloat(command + 7, targetMl)) {
      Serial.println(F("[ERROR] Target volume must be greater than zero."));
      return;
    }

    const float averageRate =
        accumulatedFlowMlPerMs / static_cast<float>(completedTrials);
    const uint32_t recommendedMs =
        static_cast<uint32_t>(round(targetMl / averageRate));

    Serial.print(F("Average flow from "));
    Serial.print(completedTrials);
    Serial.print(F(" trial(s): "));
    Serial.print(averageRate * 1000.0f, 2);
    Serial.println(F(" mL/s"));

    if (recommendedMs == 0 || recommendedMs > MAX_RUN_TIME_MS) {
      Serial.println(F("[FAIL] Calculated duration exceeds the safety range."));
      return;
    }

    Serial.println(F("Copy this line into Config.h:"));
    Serial.print(F("constexpr uint32_t PUMP_ON_TIME_MS = "));
    Serial.print(recommendedMs);
    Serial.println(F(";"));
    return;
  }

  if (strcmp(command, "status") == 0) {
    Serial.print(F("Cup detected: "));
    Serial.println(cupDetected() ? F("yes") : F("no"));
    Serial.print(F("Pump running: "));
    Serial.println(pumpRunning ? F("yes") : F("no"));
    Serial.print(F("Recorded trials: "));
    Serial.println(completedTrials);
    return;
  }

  if (strcmp(command, "reset") == 0) {
    if (pumpRunning) {
      stopPumpForSafety(F("Calibration data reset."));
    }
    pendingRunTimeMs = 0;
    completedRunTimeMs = 0;
    accumulatedFlowMlPerMs = 0.0f;
    completedTrials = 0;
    awaitingMeasuredVolume = false;
    Serial.println(F("[RESET] Recorded flow trials cleared."));
    return;
  }

  if (strcmp(command, "help") == 0) {
    printHelp();
    return;
  }

  Serial.println(F("[ERROR] Unknown command. Type 'help'."));
}

void setup() {
  digitalWrite(PUMP_RELAY_PIN, relayInactiveLevel());
  pinMode(PUMP_RELAY_PIN, OUTPUT);
  setPump(false);
  pinMode(CUP_IR_PIN, INPUT);
  Serial.begin(9600);

  Serial.println(F("========================================"));
  Serial.println(F("Pump Volume Calibration"));
  Serial.println(F("Pump is OFF. No run starts automatically."));
  Serial.println(F("Relay=D6 active-HIGH, Cup IR=D7 active-LOW"));
  Serial.println(F("========================================"));
  printHelp();
}

void loop() {
  if (pumpRunning && millis() - pumpStartedAt >= activeRunTimeMs) {
    completedRunTimeMs = activeRunTimeMs;
    setPump(false);
    activeRunTimeMs = 0;
    awaitingMeasuredVolume = true;
    Serial.println(F("[COMPLETE] Pump stopped."));
    Serial.println(F("Measure the collected water and enter: volume <mL>"));
  }

  while (Serial.available() > 0) {
    const char incoming = static_cast<char>(Serial.read());
    if (incoming == '\r') {
      continue;
    }
    if (incoming == '\n') {
      if (commandOverflow) {
        Serial.println(F("[ERROR] Command was too long and was ignored."));
      } else {
        commandBuffer[commandLength] = '\0';
        executeCommand(commandBuffer);
      }
      commandLength = 0;
      commandOverflow = false;
    } else if (
        commandLength < static_cast<uint8_t>(sizeof(commandBuffer) - 1)) {
      commandBuffer[commandLength++] =
          static_cast<char>(tolower(static_cast<unsigned char>(incoming)));
    } else {
      commandOverflow = true;
    }
  }
}
