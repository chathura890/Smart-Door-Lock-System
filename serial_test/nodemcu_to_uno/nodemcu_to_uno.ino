#include <SoftwareSerial.h>

// NodeMCU side serial bridge test
// D6 = RX (from UNO TX D3 through divider)
// D5 = TX (to UNO RX D2 direct)
SoftwareSerial unoSerial(D6, D5);

unsigned long lastSend = 0;
String lineBuffer = "";

void setup() {
  Serial.begin(115200);
  unoSerial.begin(9600);
  Serial.println("NodeMCU test started");
}

void loop() {
  if (millis() - lastSend >= 1000) {
    lastSend = millis();
    unoSerial.println("HELLO_FROM_NODE");
    Serial.println("NodeMCU -> UNO: HELLO_FROM_NODE");
  }

  while (unoSerial.available()) {
    char c = (char)unoSerial.read();
    if (c == '\n') {
      lineBuffer.trim();
      if (lineBuffer.length() > 0) {
        Serial.print("UNO says: ");
        Serial.println(lineBuffer);
      }
      lineBuffer = "";
    } else if (c != '\r') {
      lineBuffer += c;
    }
  }
}
