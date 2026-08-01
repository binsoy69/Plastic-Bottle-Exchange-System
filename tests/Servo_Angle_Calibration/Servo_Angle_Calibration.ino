/**
 * Interactive Servo Angle Calibration
 *
 * No servo is attached or moved automatically. Select one servo and explicitly
 * provide its starting angle before issuing small movements.
 */

#include <Arduino.h>
#include <Servo.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

constexpr uint8_t SERVO_COUNT = 3;
constexpr uint8_t SERVO_PINS[SERVO_COUNT] = {8, 9, 10};
constexpr uint32_t TEST_HOLD_MS = 800;
constexpr uint8_t MAX_UNCONFIRMED_MOVE = 10;

Servo servos[SERVO_COUNT];
const char *SERVO_NAMES[SERVO_COUNT] = {"pusher", "accept", "reject"};
const char *HOME_CONSTANTS[SERVO_COUNT] = {
    "PUSHER_HOME_DEGREES",
    "ACCEPT_HOME_DEGREES",
    "REJECT_HOME_DEGREES"};
const char *ACTION_CONSTANTS[SERVO_COUNT] = {
    "PUSHER_ACTION_DEGREES",
    "ACCEPT_ACTION_DEGREES",
    "REJECT_ACTION_DEGREES"};

int16_t currentAngles[SERVO_COUNT] = {-1, -1, -1};
int16_t homeAngles[SERVO_COUNT] = {-1, -1, -1};
int16_t actionAngles[SERVO_COUNT] = {-1, -1, -1};
int8_t selectedServo = -1;
int16_t pendingAngle = -1;
bool pendingTest = false;

char commandBuffer[48];
uint8_t commandLength = 0;
bool commandOverflow = false;

void printHelp() {
  Serial.println(F("Commands:"));
  Serial.println(F("  select pusher|accept|reject"));
  Serial.println(F("  attach <0-180>       Attach at a deliberate start angle"));
  Serial.println(F("  +1  -1  +5  -5       Small angle adjustments"));
  Serial.println(F("  goto <0-180>         Large moves require confirm"));
  Serial.println(F("  confirm | cancel"));
  Serial.println(F("  sethome | setaction"));
  Serial.println(F("  test                 Confirmed action->home test"));
  Serial.println(F("  detach | print | status | help"));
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

bool selectedAndAttached() {
  if (selectedServo < 0) {
    Serial.println(F("[ERROR] Select a servo first."));
    return false;
  }
  if (!servos[selectedServo].attached()) {
    Serial.println(F("[ERROR] Use 'attach <angle>' first."));
    return false;
  }
  return true;
}

void detachAll() {
  for (uint8_t index = 0; index < SERVO_COUNT; ++index) {
    if (servos[index].attached()) {
      servos[index].detach();
    }
  }
}

void moveSelectedTo(int16_t angle) {
  if (!selectedAndAttached()) {
    return;
  }
  if (angle < 0 || angle > 180) {
    Serial.println(F("[ERROR] Angle must be from 0 to 180 degrees."));
    return;
  }

  servos[selectedServo].write(angle);
  currentAngles[selectedServo] = angle;
  Serial.print(F("[MOVE] "));
  Serial.print(SERVO_NAMES[selectedServo]);
  Serial.print(F(" -> "));
  Serial.print(angle);
  Serial.println(F(" degrees"));
}

void printStatus() {
  for (uint8_t index = 0; index < SERVO_COUNT; ++index) {
    Serial.print(SERVO_NAMES[index]);
    Serial.print(F(": attached="));
    Serial.print(servos[index].attached() ? F("yes") : F("no"));
    Serial.print(F(", current="));
    if (currentAngles[index] >= 0) {
      Serial.print(currentAngles[index]);
    } else {
      Serial.print(F("unset"));
    }
    Serial.print(F(", home="));
    if (homeAngles[index] >= 0) {
      Serial.print(homeAngles[index]);
    } else {
      Serial.print(F("unset"));
    }
    Serial.print(F(", action="));
    if (actionAngles[index] >= 0) {
      Serial.println(actionAngles[index]);
    } else {
      Serial.println(F("unset"));
    }
  }
}

void printConfigConstants() {
  Serial.println(F("Copy calibrated entries into Config.h:"));
  for (uint8_t index = 0; index < SERVO_COUNT; ++index) {
    Serial.print(F("constexpr uint8_t "));
    Serial.print(HOME_CONSTANTS[index]);
    Serial.print(F(" = "));
    if (homeAngles[index] >= 0) {
      Serial.print(homeAngles[index]);
    } else {
      Serial.print(F("/* unset */ 0"));
    }
    Serial.println(F(";"));

    Serial.print(F("constexpr uint8_t "));
    Serial.print(ACTION_CONSTANTS[index]);
    Serial.print(F(" = "));
    if (actionAngles[index] >= 0) {
      Serial.print(actionAngles[index]);
    } else {
      Serial.print(F("/* unset */ 90"));
    }
    Serial.println(F(";"));
  }
}

void executeCommand(char *command) {
  while (*command == ' ') {
    ++command;
  }
  if (*command == '\0') {
    return;
  }

  if (strncmp(command, "select ", 7) == 0) {
    const int8_t found = findServo(command + 7);
    if (found < 0) {
      Serial.println(F("[ERROR] Use pusher, accept, or reject."));
      return;
    }
    detachAll();
    selectedServo = found;
    pendingAngle = -1;
    pendingTest = false;
    Serial.print(F("[SELECTED] "));
    Serial.println(SERVO_NAMES[selectedServo]);
    Serial.println(F("Now use 'attach <starting angle>'."));
    return;
  }

  if (strncmp(command, "attach ", 7) == 0) {
    if (selectedServo < 0) {
      Serial.println(F("[ERROR] Select a servo first."));
      return;
    }
    int angle = 0;
    if (!parseAngle(command + 7, angle)) {
      Serial.println(F("[ERROR] Starting angle must be 0-180."));
      return;
    }
    detachAll();
    servos[selectedServo].write(angle);
    servos[selectedServo].attach(SERVO_PINS[selectedServo]);
    servos[selectedServo].write(angle);
    currentAngles[selectedServo] = angle;
    Serial.print(F("[ATTACHED] "));
    Serial.print(SERVO_NAMES[selectedServo]);
    Serial.print(F(" at "));
    Serial.print(angle);
    Serial.println(F(" degrees."));
    return;
  }

  if (strcmp(command, "+1") == 0 || strcmp(command, "-1") == 0 ||
      strcmp(command, "+5") == 0 || strcmp(command, "-5") == 0) {
    if (!selectedAndAttached()) {
      return;
    }
    moveSelectedTo(currentAngles[selectedServo] + atoi(command));
    return;
  }

  if (strncmp(command, "goto ", 5) == 0) {
    if (!selectedAndAttached()) {
      return;
    }
    int angle = 0;
    if (!parseAngle(command + 5, angle)) {
      Serial.println(F("[ERROR] Angle must be 0-180."));
      return;
    }
    if (abs(angle - currentAngles[selectedServo]) > MAX_UNCONFIRMED_MOVE) {
      pendingAngle = angle;
      pendingTest = false;
      Serial.print(F("[CONFIRM] Large move to "));
      Serial.print(angle);
      Serial.println(F(" degrees. Type 'confirm' or 'cancel'."));
    } else {
      moveSelectedTo(angle);
    }
    return;
  }

  if (strcmp(command, "confirm") == 0) {
    if (pendingTest) {
      pendingTest = false;
      Serial.println(F("[TEST] Moving to action angle."));
      moveSelectedTo(actionAngles[selectedServo]);
      delay(TEST_HOLD_MS);
      Serial.println(F("[TEST] Returning to home angle."));
      moveSelectedTo(homeAngles[selectedServo]);
      pendingAngle = -1;
    } else if (pendingAngle >= 0) {
      const int angle = pendingAngle;
      pendingAngle = -1;
      moveSelectedTo(angle);
    } else {
      Serial.println(F("[INFO] Nothing is awaiting confirmation."));
    }
    return;
  }

  if (strcmp(command, "cancel") == 0) {
    pendingAngle = -1;
    pendingTest = false;
    Serial.println(F("[CANCELLED] Pending movement cleared."));
    return;
  }

  if (strcmp(command, "sethome") == 0 ||
      strcmp(command, "setaction") == 0) {
    if (!selectedAndAttached()) {
      return;
    }
    if (strcmp(command, "sethome") == 0) {
      homeAngles[selectedServo] = currentAngles[selectedServo];
      Serial.println(F("[SAVED] Current angle recorded as home."));
    } else {
      actionAngles[selectedServo] = currentAngles[selectedServo];
      Serial.println(F("[SAVED] Current angle recorded as action."));
    }
    return;
  }

  if (strcmp(command, "test") == 0) {
    if (!selectedAndAttached()) {
      return;
    }
    if (homeAngles[selectedServo] < 0 || actionAngles[selectedServo] < 0) {
      Serial.println(F("[ERROR] Record both home and action first."));
      return;
    }
    pendingTest = true;
    pendingAngle = -1;
    Serial.println(F("[CONFIRM] Run action->home test? Type 'confirm'."));
    return;
  }

  if (strcmp(command, "detach") == 0) {
    detachAll();
    Serial.println(F("[SAFE] All servos detached."));
    return;
  }

  if (strcmp(command, "print") == 0) {
    printConfigConstants();
    return;
  }

  if (strcmp(command, "status") == 0) {
    printStatus();
    return;
  }

  if (strcmp(command, "help") == 0) {
    printHelp();
    return;
  }

  Serial.println(F("[ERROR] Unknown command. Type 'help'."));
}

void setup() {
  Serial.begin(115200);
  Serial.println(F("========================================"));
  Serial.println(F("Interactive Servo Angle Calibration"));
  Serial.println(F("No servo has been attached or moved."));
  Serial.println(F("Use an external servo supply and common ground."));
  Serial.println(F("========================================"));
  printHelp();
}

void loop() {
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
