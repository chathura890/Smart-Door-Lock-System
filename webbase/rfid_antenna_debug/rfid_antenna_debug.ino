#include <SPI.h>
#include <MFRC522.h>

#define RST_PIN 9
#define SS_PIN 10

MFRC522 rfid(SS_PIN, RST_PIN);

unsigned long lastPrint = 0;

void setup() {
  Serial.begin(9600);
  delay(2000);
  
  Serial.println("\n\n=== RC522 ANTENNA & POWER DEBUG ===");
  Serial.println("Initializing...");
  
  SPI.begin();
  rfid.PCD_Init();
  
  Serial.print("Firmware: 0x");
  Serial.println(rfid.PCD_ReadRegister(MFRC522::VersionReg), HEX);
  
  // Check antenna gain
  byte txControl = rfid.PCD_ReadRegister(MFRC522::TxControlReg);
  Serial.print("TxControl (antenna): 0x");
  Serial.println(txControl, HEX);
  Serial.println((txControl & 0x03) ? "Antenna ON" : "Antenna OFF");
  
  // Try to enable antenna if off
  if (!(txControl & 0x03)) {
    Serial.println("Antenna was OFF, enabling...");
    rfid.PCD_SetRegisterBitMask(MFRC522::TxControlReg, 0x03);
    delay(100);
    txControl = rfid.PCD_ReadRegister(MFRC522::TxControlReg);
    Serial.print("TxControl after enable: 0x");
    Serial.println(txControl, HEX);
  }
  
  Serial.println("\nWaiting for card...");
  Serial.println("Move card close to antenna:");
}

void loop() {
  if (millis() - lastPrint > 1000) {
    Serial.print(".");
    lastPrint = millis();
  }
  
  if (rfid.PICC_IsNewCardPresent()) {
    Serial.println("\n>>> CARD DETECTED!");
    
    if (rfid.PICC_ReadCardSerial()) {
      Serial.print("UID: ");
      for (byte i = 0; i < rfid.uid.size; i++) {
        if (rfid.uid.uidByte[i] < 0x10) Serial.print("0");
        Serial.print(rfid.uid.uidByte[i], HEX);
        if (i < rfid.uid.size - 1) Serial.print(" ");
      }
      Serial.println();
      
      Serial.print("Card Type: ");
      Serial.println(rfid.PICC_GetTypeName(rfid.PICC_GetType(rfid.uid.sak)));
      
      rfid.PICC_HaltA();
      rfid.PCD_StopCrypto1();
      
      Serial.println("\nWaiting 2 seconds...");
      delay(2000);
    } else {
      Serial.println(">>> Card found but could not read");
    }
  }
  
  delay(100);
}
