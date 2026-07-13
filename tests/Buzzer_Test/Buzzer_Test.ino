/**
 * Buzzer_Test.ino
 * 
 * Component: Buzzer Module (5V Active or Passive)
 * Purpose: Test audible alert signaling for transactions.
 * Pin Configuration:
 *   - I/O / Signal: Digital Pin 5 (Arduino Uno)
 *   - VCC: 5V
 *   - GND: GND
 * 
 * Note:
 *   - Active Buzzer: Sounds a fixed pitch when Pin 5 is written HIGH.
 *   - Passive Buzzer: Requires a PWM or tone generator signal to make sound.
 *   This sketch is written to support both active and passive buzzers.
 */

const int BUZZER_PIN = 5; // Pin connected to the buzzer I/O

void setup() {
  Serial.begin(9600);
  pinMode(BUZZER_PIN, OUTPUT);
  
  Serial.println("==========================================");
  Serial.println("Buzzer Module Test");
  Serial.println("Pin connection: Signal -> Arduino Uno Pin 5");
  Serial.println("==========================================");
  
  // Single startup beep
  playSuccessTone();
  delay(1000);
}

// Success chime/beep (short crisp tone)
void playSuccessTone() {
  Serial.println("[BUZZER] Playing success beep...");
  
  // Try tone() (for passive buzzers)
  tone(BUZZER_PIN, 2000, 150); 
  
  // In case of active buzzer, turn it HIGH/LOW as well
  digitalWrite(BUZZER_PIN, HIGH);
  delay(150);
  digitalWrite(BUZZER_PIN, LOW);
  noTone(BUZZER_PIN);
}

// Error tone (double longer beep)
void playErrorTone() {
  Serial.println("[BUZZER] Playing error double beep...");

  // Beep 1
  tone(BUZZER_PIN, 800, 300);
  digitalWrite(BUZZER_PIN, HIGH);
  delay(300);
  digitalWrite(BUZZER_PIN, LOW);
  noTone(BUZZER_PIN);
  
  delay(150); // Pause
  
  // Beep 2
  tone(BUZZER_PIN, 800, 300);
  digitalWrite(BUZZER_PIN, HIGH);
  delay(300);
  digitalWrite(BUZZER_PIN, LOW);
  noTone(BUZZER_PIN);
}

void loop() {
  // Cycle between success tone and error tone
  delay(3000);
  playSuccessTone();
  
  delay(3000);
  playErrorTone();
}
