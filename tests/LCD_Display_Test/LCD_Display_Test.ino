/**
 * LCD_Display_Test.ino
 * 
 * Component: I2C LCD Display (16x2 or 20x4)
 * Purpose: Test display initialization, backlight, and print messages.
 * Pin Configuration:
 *   - SDA: Analog Pin 4 (Arduino Uno SDA)
 *   - SCL: Analog Pin 5 (Arduino Uno SCL)
 *   - VCC: 5V
 *   - GND: GND
 * 
 * Library Dependency:
 *   - "LiquidCrystal I2C" by Frank de Brabander (install via Arduino Library Manager)
 * 
 * Note: If text does not appear on screen, check:
 *   1. The I2C address (0x27 is standard, some displays use 0x3F).
 *   2. The contrast potentiometer knob on the back of the I2C module (turn it with a screwdriver).
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Set the LCD address to 0x27 for a 16 chars and 2 line display
// If nothing displays, try 0x3F instead of 0x27.
LiquidCrystal_I2C lcd(0x27, 16, 2);

void setup() {
  Serial.begin(9600);
  
  Serial.println("==========================================");
  Serial.println("I2C LCD Display Test");
  Serial.println("Pin connection: SDA -> A4, SCL -> A5");
  Serial.println("Default Address: 0x27");
  Serial.println("==========================================");

  // Initialize the LCD
  lcd.init();
  
  // Turn on the blacklight
  lcd.backlight();
  
  // Print initial message
  lcd.setCursor(0, 0); // (Column, Row)
  lcd.print("Smart Vending");
  lcd.setCursor(0, 1);
  lcd.print("Machine Test");
  
  Serial.println("LCD Initialized with text: 'Smart Vending / Machine Test'");
  delay(3000);
}

void loop() {
  // Clear the screen
  lcd.clear();
  
  // Display Message 1
  lcd.setCursor(0, 0);
  lcd.print("Deposit Bottle");
  lcd.setCursor(0, 1);
  lcd.print("At Intake Point");
  Serial.println("[DISPLAY] Message: Deposit Bottle / At Intake Point");
  delay(3000);

  // Clear the screen
  lcd.clear();

  // Display Message 2
  lcd.setCursor(0, 0);
  lcd.print("Processing...");
  lcd.setCursor(0, 1);
  lcd.print("Please wait");
  Serial.println("[DISPLAY] Message: Processing... / Please wait");
  delay(3000);

  // Clear the screen
  lcd.clear();

  // Display Message 3
  lcd.setCursor(0, 0);
  lcd.print("Dispensing...");
  lcd.setCursor(0, 1);
  lcd.print("Thank You!");
  Serial.println("[DISPLAY] Message: Dispensing... / Thank You!");
  delay(3000);
}
