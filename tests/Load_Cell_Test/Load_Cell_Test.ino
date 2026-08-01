/**
 * Load_Cell_Test.ino
 * 
 * Component: Load Cell & HX711 Amplifier Module (5kg capacity)
 * Purpose: Test calibration and weight reading of plastic bottles.
 * Pin Configuration:
 *   - DT (Data): Digital Pin 3 (Arduino Uno)
 *   - SCK (Clock): Digital Pin 4 (Arduino Uno)
 *   - VCC: 5V or 3.3V
 *   - GND: GND
 * 
 * Library Dependency: 
 *   - "HX711 Arduino Library" by bogde (install via Arduino Library Manager)
 * 
 * Instructions:
 *   1. Upload this sketch.
 *   2. Open the Serial Monitor at 9600 baud.
 *   3. Follow the onscreen prompt to calibrate (place a known weight to compute the factor).
 */

#include "HX711.h"

// Pin definitions
const int HX711_DOUT_PIN = 3;
const int HX711_SCK_PIN = 4;

HX711 scale;

// Calibration factor placeholder. This will be computed during the calibration steps.
float calibration_factor = 1.0; 

void setup() {
  Serial.begin(9600);
  delay(1000);
  
  Serial.println("==========================================");
  Serial.println("Load Cell & HX711 Calibration & Test");
  Serial.println("Pin connection: DT -> Pin 3, SCK -> Pin 4");
  Serial.println("==========================================");
  
  scale.begin(HX711_DOUT_PIN, HX711_SCK_PIN);
  
  Serial.println("Initializing the scale...");
  
  // Reset/zero the scale (tare)
  scale.set_scale();
  scale.tare(); // Reset the scale to 0
  
  Serial.println("Tare complete. Platform is now zeroed.");
  Serial.println("Please do NOT place any object on the platform yet.");
  Serial.println("Send any character via Serial Monitor to start calibration.");
  
  while (!Serial.available()) {
    // Wait for user input to proceed
  }
  while (Serial.available()) {
    Serial.read(); // Clear input buffer
  }
  
  Serial.println("\n--- Step 1: Tare Verification ---");
  Serial.print("Raw reading with platform empty: ");
  Serial.println(scale.read_average(10));
  
  Serial.println("\n--- Step 2: Calibration Factor Setup ---");
  Serial.println("Please place a KNOWN weight (in grams, e.g. a 500g object) on the platform.");
  Serial.println("Type the weight of the object in grams and press Enter:");
  
  // Clear any leftover characters (like newlines) from Step 1
  while (Serial.available() > 0) {
    Serial.read();
  }
  
  while (!Serial.available()) {
    // Wait for user to input weight
  }
  
  float known_weight = Serial.parseFloat();
  while (Serial.available()) {
    Serial.read(); // Clear any trailing newlines or characters
  }
  
  if (known_weight <= 0.0) {
    known_weight = 500.0; // Default fallback weight if input error
    Serial.println("Invalid input. Using default 500g as reference weight.");
  } else {
    Serial.print("Reference weight set to: ");
    Serial.print(known_weight);
    Serial.println(" grams.");
  }
  
  // Get raw reading of reference weight
  long raw_reading = scale.get_value(10);
  Serial.print("Raw value with reference weight: ");
  Serial.println(raw_reading);
  
  // Compute calibration factor
  calibration_factor = (float)raw_reading / known_weight;
  scale.set_scale(calibration_factor);
  
  Serial.print("Computed Calibration Factor: ");
  Serial.println(calibration_factor);
  Serial.println("Calibration complete. You can now start measuring.");
  Serial.println("==========================================");
}

void loop() {
  // Read weight (average of 5 readings)
  float weight = scale.get_units(5);
  
  Serial.print("[MEASUREMENT] Weight: ");
  Serial.print(weight, 1); // Print with 1 decimal place
  Serial.println(" g");
  
  delay(1000); // Read every second
}
