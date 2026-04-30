#include <SPI.h>
#include <MFRC522.h>

#define RST_PIN 9
#define SS_PIN 10

MFRC522 rfid(SS_PIN, RST_PIN);

void setup() {
  Serial.begin(9600);
  delay(2000);
  
  Serial.println("\n=== RC522 HARD RESET TEST ===");
  
  // Setup SPI BEFORE initializing RFID
  Serial.println("Setting up SPI...");
  SPI.begin();
  SPI.setClockDivider(SPI_CLOCK_DIV8);  // 2MHz for stability
  SPI.setDataMode(SPI_MODE0);
  SPI.setBitOrder(MSBFIRST);
  delay(100);
  
  Serial.println("Performing RC522 hard reset...");
  pinMode(RST_PIN, OUTPUT);
  digitalWrite(RST_PIN, LOW);
  delay(100);
  digitalWrite(RST_PIN, HIGH);
  delay(100);
  
  Serial.println("Initializing MFRC522...");
  rfid.PCD_Init();
  delay(100);
  
  // Try reading version register
  byte version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  Serial.print("Version Register: 0x");
  Serial.println(version, HEX);
  Serial.print("Expected: 0x92, Got: ");
  Serial.println(version == 0x92 ? "CORRECT" : "WRONG!");
  
  if (version != 0x92) {
    Serial.println("\n*** RC522 NOT RESPONDING ***");
    Serial.println("Check:");
    Serial.println("- Power supply to RC522 (should be 3.3V)");
    Serial.println("- SPI wiring (MOSI=11, MISO=12, SCK=13, CS=10)");
    Serial.println("- RST wiring (pin 9)");
    Serial.println("- No damage or cold solder joints");
  } else {
    Serial.println("RC522 responding correctly!");
    Serial.println("Ready to detect cards...");
  }
}

void loop() {
  if (Serial.available()) {
    int cmd = Serial.read();
    if (cmd == 'r') {
      byte v = rfid.PCD_ReadRegister(MFRC522::VersionReg);
      Serial.print("Version: 0x");
      Serial.println(v, HEX);
    }
  }
  
  if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
    Serial.print("CARD UID: ");
    for (byte i = 0; i < rfid.uid.size; i++) {
      if (rfid.uid.uidByte[i] < 0x10) Serial.print("0");
      Serial.print(rfid.uid.uidByte[i], HEX);
      Serial.print(" ");
    }
    Serial.println();
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    delay(2000);
  }
}
