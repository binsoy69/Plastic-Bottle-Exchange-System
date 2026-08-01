/**
 * Bottle and Cup IR Sensor Test
 *
 * Reports raw and debounced states for the bottle sensor on D2 and cup sensor
 * on D7. No actuator or pump output is used.
 */

#include <Arduino.h>

constexpr uint8_t BOTTLE_IR_PIN = 2;
constexpr uint8_t CUP_IR_PIN = 7;
constexpr bool BOTTLE_IR_ACTIVE_LOW = true;
constexpr bool CUP_IR_ACTIVE_LOW = true;
constexpr uint32_t DEBOUNCE_MS = 150;
constexpr uint32_t STATUS_INTERVAL_MS = 1000;

struct SensorState {
  uint8_t pin;
  bool activeLow;
  bool rawActive;
  bool stableActive;
  uint32_t rawChangedAt;
  const char *name;
};

SensorState bottleSensor = {
    BOTTLE_IR_PIN, BOTTLE_IR_ACTIVE_LOW, false, false, 0, "Bottle"};
SensorState cupSensor = {
    CUP_IR_PIN, CUP_IR_ACTIVE_LOW, false, false, 0, "Cup"};
uint32_t nextStatusAt = 0;

bool readActive(const SensorState &sensor) {
  const int raw = digitalRead(sensor.pin);
  return sensor.activeLow ? raw == LOW : raw == HIGH;
}

void printSensor(const SensorState &sensor) {
  Serial.print(sensor.name);
  Serial.print(F(": pin="));
  Serial.print(digitalRead(sensor.pin));
  Serial.print(F(", interpreted="));
  Serial.print(sensor.rawActive ? F("DETECTED") : F("clear"));
  Serial.print(F(", debounced="));
  Serial.println(sensor.stableActive ? F("DETECTED") : F("clear"));
}

void updateSensor(SensorState &sensor) {
  const bool active = readActive(sensor);
  if (active != sensor.rawActive) {
    sensor.rawActive = active;
    sensor.rawChangedAt = millis();
    Serial.print(F("[RAW CHANGE] "));
    printSensor(sensor);
  }

  if (sensor.stableActive != sensor.rawActive &&
      millis() - sensor.rawChangedAt >= DEBOUNCE_MS) {
    sensor.stableActive = sensor.rawActive;
    Serial.print(F("[STABLE] "));
    printSensor(sensor);
  }
}

void setup() {
  pinMode(BOTTLE_IR_PIN, INPUT);
  pinMode(CUP_IR_PIN, INPUT);
  Serial.begin(115200);

  bottleSensor.rawActive = readActive(bottleSensor);
  bottleSensor.stableActive = bottleSensor.rawActive;
  bottleSensor.rawChangedAt = millis();
  cupSensor.rawActive = readActive(cupSensor);
  cupSensor.stableActive = cupSensor.rawActive;
  cupSensor.rawChangedAt = millis();

  Serial.println(F("========================================"));
  Serial.println(F("Dual IR Sensor Test"));
  Serial.println(F("Bottle=D2 active-LOW, Cup=D7 active-LOW"));
  Serial.println(F("Adjust each module's potentiometer if unstable."));
  Serial.println(F("========================================"));
  printSensor(bottleSensor);
  printSensor(cupSensor);
}

void loop() {
  updateSensor(bottleSensor);
  updateSensor(cupSensor);

  if (static_cast<int32_t>(millis() - nextStatusAt) >= 0) {
    nextStatusAt = millis() + STATUS_INTERVAL_MS;
    Serial.println(F("[STATUS]"));
    printSensor(bottleSensor);
    printSensor(cupSensor);
  }
}
