#ifndef PLASTIC_BOTTLE_EXCHANGE_CONFIG_H
#define PLASTIC_BOTTLE_EXCHANGE_CONFIG_H

#include <Arduino.h>

struct WeightProfile {
  uint16_t nominalMl;
  float minGrams;
  float maxGrams;
};

enum class BuzzerMode : uint8_t {
  ACTIVE,
  PASSIVE
};

namespace Config {

// Arduino Uno pin map.
constexpr uint8_t BOTTLE_IR_PIN = 2;
constexpr uint8_t HX711_DOUT_PIN = 3;
constexpr uint8_t HX711_SCK_PIN = 4;
constexpr uint8_t BUZZER_PIN = 5;
constexpr uint8_t PUMP_RELAY_PIN = 6;
constexpr uint8_t CUP_IR_PIN = 7;
constexpr uint8_t PUSHER_SERVO_PIN = 8;
constexpr uint8_t ACCEPT_SERVO_PIN = 9;
constexpr uint8_t REJECT_SERVO_PIN = 10;

// LCD configuration. SDA is A4 and SCL is A5 on the Arduino Uno.
constexpr uint8_t LCD_I2C_ADDRESS = 0x27;
constexpr uint8_t LCD_COLUMNS = 16;
constexpr uint8_t LCD_ROWS = 2;

// Sensor and output polarity.
constexpr bool BOTTLE_IR_ACTIVE_LOW = true;
constexpr bool CUP_IR_ACTIVE_LOW = true;
constexpr bool PUMP_RELAY_ACTIVE_HIGH = true;
constexpr bool BUZZER_ACTIVE_LOW = true;
constexpr BuzzerMode BUZZER_MODE = BuzzerMode::ACTIVE;

// Replace these placeholders with results from the calibration sketches.
constexpr float LOAD_CELL_CALIBRATION_FACTOR = 405.029998f;
constexpr WeightProfile WEIGHT_PROFILES[] = {
  {290, 0.10f, 32.91f},
  {500, 45.62f, 50.11f},
  {1000, 190.15f, 194.82f}
};
constexpr uint8_t WEIGHT_PROFILE_COUNT =
    sizeof(WEIGHT_PROFILES) / sizeof(WEIGHT_PROFILES[0]);

// Maximum load that the pusher mechanism can move safely. Replace this
// placeholder with the result from Weight_Profile_Calibration.ino.
constexpr float MAX_SAFE_BOTTLE_WEIGHT_G = 0.0f;

constexpr uint8_t PUSHER_HOME_DEGREES = 0;
constexpr uint8_t PUSHER_ACTION_DEGREES = 180;
constexpr uint8_t ACCEPT_HOME_DEGREES = 0;
constexpr uint8_t ACCEPT_ACTION_DEGREES = 150;
constexpr uint8_t REJECT_HOME_DEGREES = 150;
constexpr uint8_t REJECT_ACTION_DEGREES = 0;

// Pump calibration is time based. Use Pump_Volume_Calibration.ino to determine
// the duration that produces the selected reward volume.
constexpr uint32_t PUMP_ON_TIME_MS = 0;
constexpr uint32_t MAX_PUMP_ON_TIME_MS = 30000;

// Timing and measurement behavior.
constexpr uint32_t IR_DEBOUNCE_MS = 150;
constexpr uint32_t BOTTLE_SETTLE_TIME_MS = 750;
constexpr uint32_t HX711_READY_TIMEOUT_MS = 3000;
constexpr uint32_t WEIGHT_MEASUREMENT_TIMEOUT_MS = 5000;
constexpr uint32_t WEIGHT_SAMPLE_INTERVAL_MS = 80;
constexpr uint8_t WEIGHT_SAMPLE_COUNT = 10;
constexpr float WEIGHT_STABILITY_TOLERANCE_G = 2.0f;
constexpr uint8_t TARE_SAMPLE_COUNT = 10;
constexpr uint32_t SERVO_ACTION_HOLD_MS = 3000;
constexpr uint32_t SERVO_HOME_HOLD_MS = 800;
constexpr uint32_t CUP_WAIT_TIMEOUT_MS = 30000;
constexpr uint32_t RESULT_MESSAGE_TIME_MS = 2500;
constexpr uint32_t INTAKE_CLEAR_WARNING_MS = 10000;

// Calibration sketches must be completed before changing these flags to true.
// The main firmware remains locked if any required flag is false.
constexpr bool LOAD_CELL_CALIBRATED = false;
constexpr bool WEIGHT_PROFILES_CALIBRATED = false;
constexpr bool MAX_SAFE_WEIGHT_CALIBRATED = false;
constexpr bool SERVO_ANGLES_CALIBRATED = false;
constexpr bool IR_SENSORS_CALIBRATED = false;
constexpr bool PUMP_CALIBRATED = false;

}  // namespace Config

#endif
