#include <SoftwareSerial.h>

// UNO side serial bridge test
// D2 = RX (from NodeMCU TX D5)
// D3 = TX (to NodeMCU RX D6 via divider)
SoftwareSerial espSerial(2, 3);

unsigned long lastSend = 0;

void setup() {
  Serial.begin(9600);
  espSerial.begin(9600);
  Serial.println("UNO test started");
}

void loop() {
  if (millis() - lastSend >= 1000) {
    lastSend = millis();
    espSerial.println("HELLO_FROM_UNO");
    Serial.println("UNO -> NodeMCU: HELLO_FROM_UNO");
  }

  while (espSerial.available()) {
    char c = (char)espSerial.read();
    Serial.write(c);
  }
}
