/**
 * IR_Sensor_Test.ino
 * 
 * Component: Infrared Sensor (TCRT5000 / FC-51)
 * Purpose: Test bottle detection at the machine intake point.
 * Pin Configuration:
 *   - OUT: Digital Pin 2 (Arduino Uno)
 *   - VCC: 5V
 *   - GND: GND
 * 
 * Note: Many TCRT5000 / FC-51 sensor modules output LOW (0) when an object 
 * is detected (sensor's onboard LED lights up) and HIGH (1) when no object 
 * is detected. Adjust logic in the loop if your module operates differently.
 */

const int IR_SENSOR_PIN = 2; // Pin connected to the sensor OUT

void setup() {
  Serial.begin(9600);
  pinMode(IR_SENSOR_PIN, INPUT);
  
  Serial.println("==========================================");
  Serial.println("Infrared Sensor (TCRT5000/FC-51) Test");
  Serial.println("Pin connection: OUT -> Arduino Uno Pin 2");
  Serial.println("==========================================");
}

void loop() {
  int sensorState = digitalRead(IR_SENSOR_PIN);
  
  // If active-low (common for FC-51 module):
  if (sensorState == LOW) {
    Serial.println("[DETECTION] Bottle detected at intake!");
  } else {
    Serial.println("[STATUS] Intake empty (No bottle)");
  }
  
  delay(500); // Poll every 500ms
}
