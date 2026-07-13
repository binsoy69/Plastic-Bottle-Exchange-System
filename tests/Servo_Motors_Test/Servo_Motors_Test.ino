/**
 * Servo_Motors_Test.ino
 * 
 * Component: Servo Motors (Transfer, Accept, Reject)
 * Purpose: Test sequence sweep for each paddle servo motor.
 * Pin Configuration:
 *   - Transfer Servo Sig: Digital Pin 8 (Arduino Uno)
 *   - Accept Servo Sig: Digital Pin 9 (Arduino Uno)
 *   - Reject Servo Sig: Digital Pin 10 (Arduino Uno)
 *   - Power (VCC): 5V (from external power adapter for high current stability)
 *   - GND: GND (Common ground with Arduino)
 * 
 * Note: Servos draw high peak current. Connecting 3 servos to the Arduino's 
 * onboard 5V pin simultaneously can cause voltage drops and resets. 
 * Please use an external 5V/6V power source for the servos, and ensure the 
 * external power ground is connected to the Arduino GND.
 */

#include <Servo.h>

// Servo pin definitions
const int TRANSFER_SERVO_PIN = 8;
const int ACCEPT_SERVO_PIN = 9;
const int REJECT_SERVO_PIN = 10;

Servo transferServo;
Servo acceptServo;
Servo rejectServo;

void setup() {
  Serial.begin(9600);
  
  Serial.println("==========================================");
  Serial.println("Servo Motors Suite Test (Transfer, Accept, Reject)");
  Serial.println("Pin connection: Transfer=8, Accept=9, Reject=10");
  Serial.println("==========================================");
  
  // Attach servos
  transferServo.attach(TRANSFER_SERVO_PIN);
  acceptServo.attach(ACCEPT_SERVO_PIN);
  rejectServo.attach(REJECT_SERVO_PIN);

  // Initialize all servos to home positions (0 degrees)
  Serial.println("Resetting all servos to 0 degrees...");
  transferServo.write(0);
  acceptServo.write(0);
  rejectServo.write(0);
  delay(1500); // Wait for servos to reach position
  Serial.println("Setup complete.");
}

void sweepServo(Servo &servo, const char *servoName) {
  Serial.print("Sweeping ");
  Serial.print(servoName);
  Serial.println("...");

  // Sweep from 0 to 90 degrees
  Serial.println("  Moving to 90 degrees");
  servo.write(90);
  delay(1000);

  // Sweep from 90 to 180 degrees
  Serial.println("  Moving to 180 degrees");
  servo.write(180);
  delay(1000);

  // Return to 0 degrees
  Serial.println("  Returning to 0 degrees");
  servo.write(0);
  delay(1000);
}

void loop() {
  Serial.println("\n--- Starting Test Cycle ---");
  
  // Test Transfer Servo
  sweepServo(transferServo, "Transfer Servo (Pin 8)");
  delay(1000);

  // Test Accept Servo
  sweepServo(acceptServo, "Accept Servo (Pin 9)");
  delay(1000);

  // Test Reject Servo
  sweepServo(rejectServo, "Reject Servo (Pin 10)");
  delay(1000);

  Serial.println("Test cycle complete. Waiting 5 seconds before next cycle...");
  delay(5000);
}
