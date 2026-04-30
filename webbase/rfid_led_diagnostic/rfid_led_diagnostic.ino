#include <SPI.h>
#include <MFRC522.h>

#define RST_PIN 9
#define SS_PIN 10
#define LED_PIN A1  // LED to indicate power/status

MFRC522 rfid(SS_PIN, RST_PIN);

void setup() {
  Serial.begin(9600);
  pinMode(LED_PIN, OUTPUT);
  
  delay(2000);
  Serial.println("\n=== RFID LED DIAGNOSTIC ===");
  
  // Test 1: LED blink test
  Serial.println("Test 1: LED blink...");
  for (int i = 0; i < 5; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(200);
    digitalWrite(LED_PIN, LOW);
    delay(200);
  }
  Serial.println("LED working!");
  
  // Test 2: SPI setup
  Serial.println("Test 2: SPI init...");
  SPI.begin();
  SPI.setClockDivider(SPI_CLOCK_DIV8);
  delay(100);
  
  // Test 3: RC522 init
  Serial.println("Test 3: RC522 init...");
  rfid.PCD_Init();
  delay(100);
  
  // Test 4: Check RC522 version register
  byte version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  Serial.print("Version Register: 0x");
  Serial.println(version, HEX);
  
  if (version == 0x92) {
    Serial.println("✓ RC522 RESPONDING CORRECTLY!");
    digitalWrite(LED_PIN, HIGH);  // LED ON = Good
  } else if (version == 0x00 || version == 0xFF) {
    Serial.println("✗ RC522 NOT RESPONDING (0x00/0xFF)");
    digitalWrite(LED_PIN, LOW);   // LED OFF = Bad
  } else {
    Serial.print("? Unexpected version: 0x");
    Serial.println(version, HEX);
    // Blink LED = Unknown state
    for (int i = 0; i < 10; i++) {
      digitalWrite(LED_PIN, HIGH);
      delay(100);
      digitalWrite(LED_PIN, LOW);
      delay(100);
    }
  }
  
  Serial.println("\nResults:");
  Serial.println("- LED always ON = RC522 working");
  Serial.println("- LED always OFF = RC522 not responding");
  Serial.println("- LED blinking = Unexpected state");
}

void loop() {
  // Check for card
  if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
    digitalWrite(LED_PIN, HIGH);  // LED bright on card detect
    Serial.print("Card UID: ");
    for (byte i = 0; i < rfid.uid.size; i++) {
      if (rfid.uid.uidByte[i] < 0x10) Serial.print("0");
      Serial.print(rfid.uid.uidByte[i], HEX);
      Serial.print(" ");
    }
    Serial.println();
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    delay(2000);
    digitalWrite(LED_PIN, LOW);
  }
}
