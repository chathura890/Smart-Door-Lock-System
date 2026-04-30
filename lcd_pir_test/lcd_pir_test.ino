#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// LCD I2C setup (default address 0x27)
LiquidCrystal_I2C lcd(0x27, 16, 2);

// PIR sensor on D6
#define PIR_PIN 6

unsigned long lastPirTime = 0;
bool lastPirState = LOW;

void setup() {
  Serial.begin(9600);
  
  // PIR setup
  pinMode(PIR_PIN, INPUT);
  
  // LCD setup
  lcd.init();
  lcd.backlight();
  
  // Initial display
  lcd.setCursor(0, 0);
  lcd.print("Smart Door Lock");
  lcd.setCursor(0, 1);
  lcd.print("LCD+PIR Test");
  
  Serial.println("LCD + PIR test started");
  delay(2000);
  
  lcd.clear();
}

void loop() {
  // Read PIR sensor
  bool pirState = digitalRead(PIR_PIN);
  
  // Check if motion detected (state change)
  if (pirState != lastPirState) {
    lastPirState = pirState;
    lastPirTime = millis();
    
    if (pirState == HIGH) {
      Serial.println("MOTION DETECTED!");
      lcd.setCursor(0, 0);
      lcd.print("MOTION:     ");
      lcd.setCursor(7, 0);
      lcd.print("YES");
    } else {
      Serial.println("No motion");
      lcd.setCursor(0, 0);
      lcd.print("MOTION:     ");
      lcd.setCursor(7, 0);
      lcd.print("NO ");
    }
  }
  
  // Update timer display
  unsigned long elapsed = (millis() - lastPirTime) / 1000;
  lcd.setCursor(0, 1);
  lcd.print("Time: ");
  if (elapsed < 100) {
    lcd.print(elapsed);
    lcd.print("s  ");
  } else {
    lcd.print("---");
  }
  
  delay(100);
}
