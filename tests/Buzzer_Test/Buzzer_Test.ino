/**
 * Serial-Controlled Buzzer Test
 *
 * Target board: Arduino Uno
 *
 * Serial commands at 9600 baud:
 *   s - play the production success signal
 *   e - play the production error signal
 *
 * Change BUZZER_MODE to PASSIVE when testing a passive buzzer. The default
 * ACTIVE and active-LOW settings match the production firmware configuration.
 */

#include <Arduino.h>

enum class BuzzerMode : uint8_t {
  ACTIVE,
  PASSIVE
};

constexpr uint8_t BUZZER_PIN = 5;
constexpr BuzzerMode BUZZER_MODE = BuzzerMode::ACTIVE;
constexpr bool BUZZER_ACTIVE_LOW = true;

constexpr uint16_t SUCCESS_FREQUENCY_HZ = 2000;
constexpr uint16_t SUCCESS_DURATION_MS = 180;
constexpr uint16_t ERROR_FREQUENCY_HZ = 700;
constexpr uint16_t ERROR_DURATION_MS = 600;

bool buzzerRunning = false;
uint32_t buzzerOffAt = 0;

uint8_t buzzerActiveLevel() {
  return BUZZER_ACTIVE_LOW ? LOW : HIGH;
}

uint8_t buzzerInactiveLevel() {
  return BUZZER_ACTIVE_LOW ? HIGH : LOW;
}

void stopBuzzer() {
  noTone(BUZZER_PIN);
  digitalWrite(BUZZER_PIN, buzzerInactiveLevel());

  if (buzzerRunning) {
    buzzerRunning = false;
    Serial.println(F("[BUZZER] Stopped."));
  }
}

void startBuzzer(uint16_t frequencyHz, uint16_t durationMs) {
  if (buzzerRunning) {
    stopBuzzer();
  }

  if (BUZZER_MODE == BuzzerMode::PASSIVE) {
    tone(BUZZER_PIN, frequencyHz, durationMs);
  } else {
    digitalWrite(BUZZER_PIN, buzzerActiveLevel());
  }

  buzzerRunning = true;
  buzzerOffAt = millis() + durationMs;
}

void updateBuzzer() {
  if (buzzerRunning &&
      static_cast<int32_t>(millis() - buzzerOffAt) >= 0) {
    stopBuzzer();
  }
}

void playSuccessSignal() {
  startBuzzer(SUCCESS_FREQUENCY_HZ, SUCCESS_DURATION_MS);
  Serial.println(F("[BUZZER] Playing success signal (180 ms)."));
}

void playErrorSignal() {
  startBuzzer(ERROR_FREQUENCY_HZ, ERROR_DURATION_MS);
  Serial.println(F("[BUZZER] Playing error signal (600 ms)."));
}

void printCommands() {
  Serial.println(F("Commands:"));
  Serial.println(F("  s - play success signal"));
  Serial.println(F("  e - play error signal"));
}

void handleCommand(char command) {
  switch (command) {
    case 's':
    case 'S':
      playSuccessSignal();
      break;

    case 'e':
    case 'E':
      playErrorSignal();
      break;

    case '\r':
    case '\n':
      break;

    default:
      Serial.print(F("[ERROR] Unknown command: "));
      Serial.println(command);
      printCommands();
      break;
  }
}

void setup() {
  Serial.begin(9600);
  digitalWrite(BUZZER_PIN, buzzerInactiveLevel());
  pinMode(BUZZER_PIN, OUTPUT);

  Serial.println(F("========================================"));
  Serial.println(F("Serial-Controlled Buzzer Test"));
  Serial.println(F("Signal pin: Arduino Uno D5"));
  Serial.print(F("Configured mode: "));
  Serial.println(
      BUZZER_MODE == BuzzerMode::ACTIVE ? F("ACTIVE") : F("PASSIVE"));
  Serial.println(F("Trigger polarity: ACTIVE-LOW"));
  Serial.println(F("========================================"));
  printCommands();
}

void loop() {
  updateBuzzer();

  while (Serial.available() > 0) {
    handleCommand(static_cast<char>(Serial.read()));
  }
}
