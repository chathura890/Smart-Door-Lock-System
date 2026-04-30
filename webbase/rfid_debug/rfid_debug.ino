#include <SPI.h>
#include <MFRC522.h>

#define RST_PIN 9
#define SS_PIN 10

MFRC522 rfid(SS_PIN, RST_PIN);

unsigned long lastPrint = 0;

void setup() {
  Serial.begin(9600);
  delay(1000);
  
  Serial.println("\n\n=== RFID DETAILED DEBUG ===");
  Serial.println("Initializing SPI...");
  SPI.begin();
  Serial.println("SPI initialized");
  
  Serial.println("Initializing MFRC522...");
  rfid.PCD_Init();
  Serial.println("MFRC522 initialized");
  
  Serial.print("Firmware version: 0x");
  Serial.println(rfid.PCD_ReadRegister(MFRC522::VersionReg), HEX);
  
  Serial.println("\nWaiting for card...");
  Serial.println("Hold card near reader:");
}

void loop() {
  // Print status every 2 seconds
  if (millis() - lastPrint > 2000) {
    Serial.println("- Checking for card...");
    lastPrint = millis();
  }
  
  // Check if card is present
  if (rfid.PICC_IsNewCardPresent()) {
    Serial.println(">>> CARD DETECTED!");
    
    // Try to read the UID
    if (rfid.PICC_ReadCardSerial()) {
      Serial.print("UID: ");
      for (byte i = 0; i < rfid.uid.size; i++) {
        if (rfid.uid.uidByte[i] < 0x10) Serial.print("0");
        Serial.print(rfid.uid.uidByte[i], HEX);
        if (i < rfid.uid.size - 1) Serial.print(" ");
      }
      Serial.println();
      
      Serial.print("PICC Type: ");
      MFRC522::PICC_Type type = rfid.PICC_GetType(rfid.uid.sak);
      Serial.println(rfid.PICC_GetTypeName(type));
      
      rfid.PICC_HaltA();
      rfid.PCD_StopCrypto1();
      
      delay(2000); // Debounce
    } else {
      Serial.println(">>> Card detected but failed to read serial");
    }
  }
  
  delay(100);
}
