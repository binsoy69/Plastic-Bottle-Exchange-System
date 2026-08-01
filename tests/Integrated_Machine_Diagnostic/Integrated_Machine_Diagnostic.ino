/**
 * Integrated Machine Diagnostic
 *
 * Reads both IR sensors and the HX711 and provides manual commands for the
 * LCD, buzzer, individual servos, and pump relay. Servos are not attached and
 * the pump cannot run until explicitly commanded and confirmed.
 */

#include <Arduino.h>
#include <HX711.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>
#include <Wire.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

constexpr uint8_t BOTTLE_IR_PIN = 2;
constexpr uint8_t HX711_DOUT_PIN = 3;
constexpr uint8_t HX711_SCK_PIN = 4;
constexpr uint8_t BUZZER_PIN = 5;
constexpr uint8_t PUMP_RELAY_PIN = 6;
constexpr uint8_t CUP_IR_PIN = 7;
constexpr uint8_t SERVO_PINS[] = {8, 9, 10};
constexpr uint8_t SERVO_COUNT = sizeof(SERVO_PINS) / sizeof(SERVO_PINS[0]);
constexpr bool IR_ACTIVE_LOW = true;
constexpr bool PUMP_RELAY_ACTIVE_HIGH = true;
constexpr bool BUZZER_ACTIVE_LOW = true;
constexpr uint32_t MAX_DIAGNOSTIC_PUMP_MS = 5000;

// Set this only after load-cell calibration.
constexpr float LOAD_CELL_CALIBRATION_FACTOR = 1.0f;
constexpr bool LOAD_CELL_FACTOR_CONFIGURED = false;

const char *SERVO_NAMES[SERVO_COUNT] = {"pusher", "accept", "reject"};
Servo servos[SERVO_COUNT];
HX711 scale;
LiquidCrystal_I2C lcd(0x27, 16, 2);

char commandBuffer[56];
uint8_t commandLength = 0;
bool commandOverflow = false;
uint32_t pendingPumpTimeMs = 0;
uint32_t activePumpTimeMs = 0;
uint32_t pumpStartedAt = 0;
bool pumpRunning = false;

bool parsePumpDuration(const char *text, uint32_t &durationMs) {
  char *end = nullptr;
  const unsigned long parsed = strtoul(text, &end, 10);
  while (end != nullptr && *end == ' ') {
    ++end;
  }
  if (text == end || end == nullptr || *end != '\0' ||
      parsed < 100 || parsed > MAX_DIAGNOSTIC_PUMP_MS) {
    return false;
  }
  durationMs = static_cast<uint32_t>(parsed);
  return true;
}

uint8_t relayActiveLevel() {
  return PUMP_RELAY_ACTIVE_HIGH ? HIGH : LOW;
}

uint8_t relayInactiveLevel() {
  return PUMP_RELAY_ACTIVE_HIGH ? LOW : HIGH;
}

uint8_t buzzerActiveLevel() {
  return BUZZER_ACTIVE_LOW ? LOW : HIGH;
}

uint8_t buzzerInactiveLevel() {
  return BUZZER_ACTIVE_LOW ? HIGH : LOW;
}

bool inputActive(uint8_t pin) {
  const int raw = digitalRead(pin);
  return IR_ACTIVE_LOW ? raw == LOW : raw == HIGH;
}

void setPump(bool enabled) {
  digitalWrite(
      PUMP_RELAY_PIN, enabled ? relayActiveLevel() : relayInactiveLevel());
  pumpRunning = enabled;
}

int8_t findServo(const char *name) {
  for (uint8_t index = 0; index < SERVO_COUNT; ++index) {
    if (strcmp(name, SERVO_NAMES[index]) == 0) {
      return static_cast<int8_t>(index);
    }
  }
  return -1;
}

bool parseAngle(const char *text, int &angle) {
  char *end = nullptr;
  const long parsed = strtol(text, &end, 10);
  while (end != nullptr && *end == ' ') {
    ++end;
  }
  if (text == end || end == nullptr || *end != '\0' ||
      parsed < 0 || parsed > 180) {
    return false;
  }
  angle = static_cast<int>(parsed);
  return true;
}

void detachAllServos() {
  for (uint8_t index = 0; index < SERVO_COUNT; ++index) {
    if (servos[index].attached()) {
      servos[index].detach();
    }
  }
}

void printHelp() {
  Serial.println(F("Commands:"));
  Serial.println(F("  status | tare | weight | lcd | beep"));
  Serial.println(F("  servo pusher|accept|reject <0-180>"));
  Serial.println(F("  detach"));
  Serial.println(F("  pump <100-5000> | confirm | cancel"));
  Serial.println(F("  help"));
}

void printStatus() {
  Serial.print(F("Bottle IR: "));
  Serial.println(inputActive(BOTTLE_IR_PIN) ? F("DETECTED") : F("clear"));
  Serial.print(F("Cup IR: "));
  Serial.println(inputActive(CUP_IR_PIN) ? F("DETECTED") : F("clear"));
  Serial.print(F("HX711 ready: "));
  Serial.println(scale.is_ready() ? F("yes") : F("no"));
  Serial.print(F("Load-cell factor configured: "));
  Serial.println(LOAD_CELL_FACTOR_CONFIGURED ? F("yes") : F("no"));
  Serial.print(F("Pump running: "));
  Serial.println(pumpRunning ? F("yes") : F("no"));
}

void executeCommand(char *command) {
  while (*command == ' ') {
    ++command;
  }
  if (*command == '\0') {
    return;
  }

  if (strcmp(command, "status") == 0) {
    printStatus();
    return;
  }

  if (strcmp(command, "tare") == 0) {
    if (inputActive(BOTTLE_IR_PIN)) {
      Serial.println(F("[BLOCKED] Remove the bottle before taring."));
    } else if (!scale.wait_ready_timeout(3000)) {
      Serial.println(F("[ERROR] HX711 not ready."));
    } else {
      scale.tare(10);
      Serial.println(F("[OK] Scale tared."));
    }
    return;
  }

  if (strcmp(command, "weight") == 0) {
    if (!scale.wait_ready_timeout(3000)) {
      Serial.println(F("[ERROR] HX711 not ready."));
    } else if (LOAD_CELL_FACTOR_CONFIGURED) {
      Serial.print(F("[WEIGHT] "));
      Serial.print(scale.get_units(5), 1);
      Serial.println(F(" g"));
    } else {
      Serial.print(F("[RAW] Adjusted HX711 value: "));
      Serial.println(scale.get_value(5));
      Serial.println(F("Set the calibration factor for gram readings."));
    }
    return;
  }

  if (strcmp(command, "lcd") == 0) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(F("Diagnostic OK"));
    lcd.setCursor(0, 1);
    lcd.print(F("LCD 0x27 16x2"));
    Serial.println(F("[LCD] Test message displayed."));
    return;
  }

  if (strcmp(command, "beep") == 0) {
    digitalWrite(BUZZER_PIN, buzzerActiveLevel());
    delay(150);
    digitalWrite(BUZZER_PIN, buzzerInactiveLevel());
    Serial.println(F("[BUZZER] Active-LOW buzzer pulse complete."));
    return;
  }

  if (strncmp(command, "servo ", 6) == 0) {
    char *name = command + 6;
    char *angleText = strchr(name, ' ');
    if (angleText == nullptr) {
      Serial.println(F("[ERROR] Use: servo <name> <angle>"));
      return;
    }
    *angleText = '\0';
    ++angleText;
    const int8_t selected = findServo(name);
    int angle = 0;
    if (selected < 0 || !parseAngle(angleText, angle)) {
      Serial.println(F("[ERROR] Invalid servo name or angle."));
      return;
    }

    detachAllServos();
    servos[selected].write(angle);
    servos[selected].attach(SERVO_PINS[selected]);
    servos[selected].write(angle);
    Serial.print(F("[SERVO] "));
    Serial.print(SERVO_NAMES[selected]);
    Serial.print(F(" commanded to "));
    Serial.print(angle);
    Serial.println(F(" degrees."));
    return;
  }

  if (strcmp(command, "detach") == 0) {
    detachAllServos();
    Serial.println(F("[SAFE] All servos detached."));
    return;
  }

  if (strncmp(command, "pump ", 5) == 0) {
    uint32_t duration = 0;
    if (!parsePumpDuration(command + 5, duration)) {
      Serial.println(F("[ERROR] Pump duration must be 100-5000 ms."));
      return;
    }
    pendingPumpTimeMs = duration;
    Serial.println(F("[PENDING] Confirm pump test with 'confirm'."));
    return;
  }

  if (strcmp(command, "confirm") == 0) {
    if (pendingPumpTimeMs == 0) {
      Serial.println(F("[INFO] No pump test is pending."));
    } else if (!inputActive(CUP_IR_PIN)) {
      Serial.println(F("[BLOCKED] Cup/container not detected."));
    } else {
      activePumpTimeMs = pendingPumpTimeMs;
      pendingPumpTimeMs = 0;
      pumpStartedAt = millis();
      setPump(true);
      Serial.println(F("[PUMP] Manual diagnostic started."));
    }
    return;
  }

  if (strcmp(command, "cancel") == 0) {
    pendingPumpTimeMs = 0;
    activePumpTimeMs = 0;
    setPump(false);
    Serial.println(F("[SAFE] Pump operation cancelled."));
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
  digitalWrite(BUZZER_PIN, buzzerInactiveLevel());
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BOTTLE_IR_PIN, INPUT);
  pinMode(CUP_IR_PIN, INPUT);

  Serial.begin(9600);
  Wire.begin();
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.print(F("Diagnostic mode"));

  scale.begin(HX711_DOUT_PIN, HX711_SCK_PIN);
  scale.set_scale(LOAD_CELL_CALIBRATION_FACTOR);

  Serial.println(F("========================================"));
  Serial.println(F("Integrated Machine Diagnostic"));
  Serial.println(F("Pump OFF; servos detached."));
  Serial.println(F("Every actuator action requires a command."));
  Serial.println(F("========================================"));
  printHelp();
}

void loop() {
  if (pumpRunning) {
    if (!inputActive(CUP_IR_PIN)) {
      setPump(false);
      activePumpTimeMs = 0;
      Serial.println(F("[STOPPED] Cup removed during pump test."));
    } else if (millis() - pumpStartedAt >= activePumpTimeMs) {
      setPump(false);
      activePumpTimeMs = 0;
      Serial.println(F("[COMPLETE] Pump test finished."));
    }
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
