/**
 * Pump_Relay_Test.ino
 * 
 * Component: 5V Single-Channel Relay Module & DC Water Pump
 * Purpose: Test relay control and water pump switching logic.
 * Pin Configuration:
 *   - IN / Signal: Digital Pin 6 (Arduino Uno)
 *   - VCC: 5V (from Arduino)
 *   - GND: GND
 * 
 * Relay Wiring:
 *   - COM (Common): Power source positive line (+5V/12V adapter or battery)
 *   - NO (Normally Open): Pump positive input wire
 *   - NC (Normally Closed): Unconnected
 *   - Pump negative input wire connects directly to power source ground.
 * 
 * Note: Relay modules are often active-LOW (switching COM to NO when signal pin 
 * goes LOW) or active-HIGH. This sketch tests both states.
 */

const int RELAY_PIN = 6; // Pin connected to the Relay IN

void setup() {
  Serial.begin(9600);
  pinMode(RELAY_PIN, OUTPUT);
  
  Serial.println("==========================================");
  Serial.println("Pump Relay Module Test");
  Serial.println("Pin connection: IN -> Arduino Uno Pin 6");
  Serial.println("==========================================");

  // Initialize relay to OFF.
  // For active-high relay: LOW = Off. For active-low relay: HIGH = Off.
  digitalWrite(RELAY_PIN, LOW); 
  Serial.println("Relay initialized to LOW");
  delay(1000);
}

void loop() {
  // Turn relay ON (For active-high, set HIGH. For active-low, set LOW)
  Serial.println("\n[RELAY ON] Setting pin HIGH (Pump should run)...");
  digitalWrite(RELAY_PIN, HIGH);
  delay(20000); // Run pump for 5 seconds

  // Turn relay OFF
  Serial.println("[RELAY OFF] Setting pin LOW (Pump should stop)...");
  digitalWrite(RELAY_PIN, LOW);
  delay(5000); // Stop pump for 5 seconds
}
