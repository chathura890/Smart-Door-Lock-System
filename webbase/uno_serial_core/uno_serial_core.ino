#include <Servo.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <SoftwareSerial.h>
#include <EEPROM.h>
#include <Adafruit_Fingerprint.h>

// ---------- Pin map ----------
#define NODE_RX_PIN 2
#define NODE_TX_PIN 3
#define FINGER_RX_PIN 4
#define FINGER_TX_PIN 5
#define PIR_PIN 6
#define LOCK_SERVO_PIN 7
#define DOOR_SERVO_PIN 8
#define RFID_RST_PIN 9
#define RFID_SS_PIN 10
#define BULB_PIN A0
#define BUZZER_PIN 11  // Piezo buzzer output

// ---------- Device objects ----------
SoftwareSerial nodeSerial(NODE_RX_PIN, NODE_TX_PIN);
SoftwareSerial fingerSerial(FINGER_RX_PIN, FINGER_TX_PIN);
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&fingerSerial);
MFRC522 rfid(RFID_SS_PIN, RFID_RST_PIN);
LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo lockServo;
Servo doorServo;

// ---------- Keypad via PCF8574 (manual scanner, no extra library needed) ----------
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};
const uint8_t PCF8574_ADDR = 0x20;
const uint8_t PCF_ROW_MASKS[ROWS] = {0x01, 0x02, 0x04, 0x08};
const uint8_t PCF_COL_MASKS[COLS] = {0x10, 0x20, 0x40, 0x80};
bool keypadConfigured = false;
char lastKey = '\0';
uint32_t lastKeyAt = 0;

// ---------- Config ----------
const bool ALLOW_ANY_RFID = false;
const bool RFID_LEARN_FIRST_CARD = true;
const bool ALLOW_ANY_FINGERPRINT = true;  // Accept any enrolled fingerprint ID
const uint8_t AUTHORIZED_FINGERPRINT_IDS[] = {1, 2, 3};  // IDs that can unlock
const uint8_t AUTHORIZED_FP_COUNT = sizeof(AUTHORIZED_FINGERPRINT_IDS) / sizeof(AUTHORIZED_FINGERPRINT_IDS[0]);
// EM-18 serial RFID support
// Disable for now (we'll use fingerprint/PIN). Set true only when EM-18 connected.
const bool USE_EM18 = false;
const char *AUTHORIZED_UIDS[] = {
  "53 0C 96 11"
};
const uint8_t AUTHORIZED_UID_COUNT = sizeof(AUTHORIZED_UIDS) / sizeof(AUTHORIZED_UIDS[0]);

const int LOCKED_ANGLE = 15;
const int UNLOCKED_ANGLE = 95;
const int DOOR_CLOSED_ANGLE = 5;
const int DOOR_OPEN_ANGLE = 90;

const uint32_t AUTO_CLOSE_MS = 5000;
const uint16_t STATUS_INTERVAL_MS = 2000;
const bool NODE_BRIDGE_ENABLED = false;
const uint8_t RFID_EEPROM_ADDR = 16;
const uint8_t RFID_UID_MAX_LEN = 32;

// Servo / debounce tuning
const uint16_t MOVE_COOLDOWN_MS = 1500; // ignore repeated servo moves within this window
const uint16_t RFID_DEBOUNCE_MS = 5000; // ignore repeated reads of same UID within this window
const uint16_t MOTION_DEBOUNCE_MS = 500; // debounce PIR sensor noise

// ---------- Runtime state ----------
bool doorOpen = false;
bool lockUnlocked = false;
bool motionDetected = false;
bool lastMotionRawState = false; // raw PIR reading, for debouncing
bool alarmActive = false;
uint32_t alarmUntil = 0;
String lastEvent = "BOOT";

uint32_t lastDoorMoveAt = 0;
uint32_t lastLockMoveAt = 0;
String lastRfidUidSeen = "";
uint32_t lastRfidSeenAt = 0;
uint32_t motionStateChangeAt = 0; // when raw PIR state last changed

String currentPin = "1234";
String keypadBuffer = "";
String enrolledRfidUid = "";

uint32_t autoCloseAt = 0;
uint32_t lastStatusSentAt = 0;
uint32_t lastMotionReadAt = 0;
uint32_t lastFingerprintPollAt = 0;
String serialBuffer = "";

// ---------- Buzzer sound functions ----------
void playTone(uint16_t frequency, uint32_t duration) {
  // Use tone() built-in function to generate frequency on BUZZER_PIN
  tone(BUZZER_PIN, frequency, duration);
}

void playSuccessTone() {
  // Two-tone success: 800Hz then 1200Hz
  playTone(800, 80);
  delay(100);
  playTone(1200, 80);
}

void playErrorTone() {
  // Error buzz: 400Hz for 250ms
  playTone(400, 250);
}

void playAuthorizationTone() {
  // Three quick beeps
  for (int i = 0; i < 3; i++) {
    playTone(600, 100);
    delay(80);
  }
}

void playDoorOpenTone() {
  // Custom door open tone: rising beep pattern
  // Low to high ascending tone (door unlocking effect)
  playTone(500, 100);  // Low beep
  delay(80);
  playTone(700, 100);  // Mid beep
  delay(80);
  playTone(1000, 150); // High beep (longer, door opening)
}

// ---------- Helpers ----------
bool isAllDigits(const String &value) {
  for (uint16_t i = 0; i < value.length(); i++) {
    if (!isDigit(value[i])) {
      return false;
    }
  }
  return true;
}

bool isValidPin(const String &value) {
  return value.length() >= 4 && value.length() <= 8 && isAllDigits(value);
}

void savePinToEEPROM(const String &pin) {
  EEPROM.update(0, (uint8_t)pin.length());
  for (uint8_t i = 0; i < 8; i++) {
    EEPROM.update(1 + i, i < pin.length() ? pin[i] : 0);
  }
}

void loadPinFromEEPROM() {
  uint8_t len = EEPROM.read(0);
  if (len < 4 || len > 8) {
    currentPin = "1234";
    savePinToEEPROM(currentPin);
    return;
  }

  String loaded = "";
  for (uint8_t i = 0; i < len; i++) {
    char c = (char)EEPROM.read(1 + i);
    if (!isDigit(c)) {
      currentPin = "1234";
      savePinToEEPROM(currentPin);
      return;
    }
    loaded += c;
  }

  currentPin = loaded;
}

void saveRfidUidToEEPROM(const String &uid) {
  uint8_t len = (uint8_t)min((int)uid.length(), (int)RFID_UID_MAX_LEN);
  EEPROM.update(RFID_EEPROM_ADDR, len);
  for (uint8_t i = 0; i < RFID_UID_MAX_LEN; i++) {
    EEPROM.update(RFID_EEPROM_ADDR + 1 + i, i < len ? uid[i] : 0);
  }
}

void clearRfidUidFromEEPROM() {
  EEPROM.update(RFID_EEPROM_ADDR, 0);
  for (uint8_t i = 0; i < RFID_UID_MAX_LEN; i++) {
    EEPROM.update(RFID_EEPROM_ADDR + 1 + i, 0);
  }
}

void loadRfidUidFromEEPROM() {
  uint8_t len = EEPROM.read(RFID_EEPROM_ADDR);
  if (len == 0 || len > RFID_UID_MAX_LEN) {
    enrolledRfidUid = "";
    return;
  }

  String loaded = "";
  for (uint8_t i = 0; i < len; i++) {
    char c = (char)EEPROM.read(RFID_EEPROM_ADDR + 1 + i);
    if (c == 0x00 || c == (char)0xFF) {
      enrolledRfidUid = "";
      return;
    }
    loaded += c;
  }

  loaded.trim();
  loaded.toUpperCase();
  enrolledRfidUid = loaded;
}

void showLcd(const String &line1, const String &line2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(line1.substring(0, 16));
  lcd.setCursor(0, 1);
  lcd.print(line2.substring(0, 16));
}

void pcfWrite(uint8_t value) {
  Wire.beginTransmission(PCF8574_ADDR);
  Wire.write(value);
  Wire.endTransmission();
}

uint8_t pcfRead() {
  Wire.requestFrom(PCF8574_ADDR, (uint8_t)1);
  if (Wire.available()) {
    return Wire.read();
  }
  return 0xFF;
}

void keypadInit() {
  pcfWrite(0xFF);
  keypadConfigured = true;
}

char keypadScan() {
  if (!keypadConfigured) {
    keypadInit();
  }

  for (byte row = 0; row < ROWS; row++) {
    uint8_t out = 0xFF;
    out &= ~PCF_ROW_MASKS[row];
    pcfWrite(out);
    delayMicroseconds(50);

    uint8_t input = pcfRead();
    for (byte col = 0; col < COLS; col++) {
      if ((input & PCF_COL_MASKS[col]) == 0) {
        return keys[row][col];
      }
    }
  }

  return '\0';
}

void setEvent(const String &eventText) {
  lastEvent = eventText;
  Serial.println(eventText);
}

void setAlarmForMs(uint32_t ms) {
  alarmActive = true;
  alarmUntil = millis() + ms;
}

String getStatusLine() {
  String status = "door=" + String(doorOpen ? "OPEN" : "CLOSED");
  status += ";lock=" + String(lockUnlocked ? "UNLOCKED" : "LOCKED");
  status += ";motion=" + String(motionDetected ? "YES" : "NO");
  status += ";pinlen=" + String(currentPin.length());
  status += ";rfid=" + String(enrolledRfidUid.length() > 0 ? enrolledRfidUid : "NONE");
  status += ";last=" + lastEvent;
  status += ";alarm=" + String(alarmActive ? "1" : "0");
  return status;
}

void sendStatusToNode() {
  String payload = getStatusLine();
  if (NODE_BRIDGE_ENABLED) {
    nodeSerial.println(payload);
  }
  Serial.println(payload);
}

void unlockDoor() {
  if (lockUnlocked && (millis() - lastLockMoveAt) < MOVE_COOLDOWN_MS) {
    return;
  }
  lastLockMoveAt = millis();
  lockServo.attach(LOCK_SERVO_PIN);
  lockServo.write(UNLOCKED_ANGLE);
  delay(600);
  lockServo.detach();
  lockUnlocked = true;
}

void lockDoor() {
  if (!lockUnlocked && (millis() - lastLockMoveAt) < MOVE_COOLDOWN_MS) {
    return;
  }
  lastLockMoveAt = millis();
  lockServo.attach(LOCK_SERVO_PIN);
  lockServo.write(LOCKED_ANGLE);
  delay(600);
  lockServo.detach();
  lockUnlocked = false;
}

void openDoor() {
  if (doorOpen && (millis() - lastDoorMoveAt) < MOVE_COOLDOWN_MS) {
    return;
  }
  lastDoorMoveAt = millis();
  doorServo.attach(DOOR_SERVO_PIN);
  doorServo.write(DOOR_OPEN_ANGLE);
  delay(700);
  doorServo.detach();
  doorOpen = true;
  showLcd("Welcome", "Door Open");
}

void closeDoor() {
  if (!doorOpen && (millis() - lastDoorMoveAt) < MOVE_COOLDOWN_MS) {
    return;
  }
  lastDoorMoveAt = millis();
  doorServo.attach(DOOR_SERVO_PIN);
  doorServo.write(DOOR_CLOSED_ANGLE);
  delay(700);
  doorServo.detach();
  doorOpen = false;
  showLcd("Door Closed", "System Ready");
}

void grantAccess(const String &reason, uint32_t durationMs = AUTO_CLOSE_MS) {
  // Only move servos if needed; always refresh autoClose timer.
  if (!lockUnlocked) {
    unlockDoor();
  }
  if (!doorOpen) {
    openDoor();
  }
  autoCloseAt = millis() + durationMs;
  playDoorOpenTone();
  setEvent(reason);
  sendStatusToNode();
}

void grantRfidAccess(const String &uid) {
  // Debounce repeated same-UID reads
  if (uid.equalsIgnoreCase(lastRfidUidSeen) && (millis() - lastRfidSeenAt) < RFID_DEBOUNCE_MS) {
    // refresh auto-close but don't re-trigger servos
    autoCloseAt = max(autoCloseAt, millis() + 15000);
    return;
  }
  lastRfidUidSeen = uid;
  lastRfidSeenAt = millis();

  if (!lockUnlocked) {
    unlockDoor();
  }
  if (!doorOpen) {
    openDoor();
  }
  autoCloseAt = millis() + 15000;
  playAuthorizationTone();
  showLcd("RFID Accepted", "Door Open");
  setEvent("RFID_CARD_OK:" + uid);
  sendStatusToNode();
}

void rejectAccess(const String &reason, const String &lcdText) {
  playErrorTone();
  setEvent(reason);
  showLcd(lcdText, "Try Again");
  sendStatusToNode();
}

bool isAuthorizedUID(const String &uid) {
  if (ALLOW_ANY_RFID) {
    return true;
  }

  if (enrolledRfidUid.length() > 0 && uid.equalsIgnoreCase(enrolledRfidUid)) {
    return true;
  }

  for (uint8_t i = 0; i < AUTHORIZED_UID_COUNT; i++) {
    if (uid.equalsIgnoreCase(AUTHORIZED_UIDS[i])) {
      return true;
    }
  }
  return false;
}

String readRfidUid() {
  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) {
      uid += "0";
    }
    uid += String(rfid.uid.uidByte[i], HEX);
    if (i < rfid.uid.size - 1) {
      uid += " ";
    }
  }
  uid.toUpperCase();
  return uid;
}

void handleRfid() {
  // First, support EM-18 serial reader if enabled
  if (USE_EM18) {
    // EM-18 outputs a line like "1234567890" then CR/LF
    if (Serial.available()) {
      String s = Serial.readStringUntil('\n');
      s.trim();
      if (s.length() > 0) {
        String uid = s;
        setEvent("RFID_SERIAL_READ:" + uid);
        if (RFID_LEARN_FIRST_CARD && enrolledRfidUid.length() == 0) {
          enrolledRfidUid = uid;
          saveRfidUidToEEPROM(enrolledRfidUid);
          setEvent("RFID_ENROLLED:" + enrolledRfidUid);
          grantRfidAccess(uid);
          return;
        }
        if (isAuthorizedUID(uid)) {
          grantRfidAccess(uid);
        } else {
          rejectAccess("RFID_DENIED:" + uid, "RFID Denied");
        }
      }
    }
    // continue to check SPI RC522 as fallback
  }

  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
    return;
  }

  String uid = readRfidUid();
  if (RFID_LEARN_FIRST_CARD && enrolledRfidUid.length() == 0) {
    enrolledRfidUid = uid;
    saveRfidUidToEEPROM(enrolledRfidUid);
    setEvent("RFID_ENROLLED:" + enrolledRfidUid);
    grantRfidAccess(uid);
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    return;
  }

  if (isAuthorizedUID(uid)) {
    grantRfidAccess(uid);
  } else {
    rejectAccess("RFID_DENIED:" + uid, "RFID Denied");
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}

void handleFingerprint() {
  if (millis() - lastFingerprintPollAt < 150) {
    return;
  }
  lastFingerprintPollAt = millis();

  fingerSerial.listen();

  uint8_t p = finger.getImage();
  if (p == FINGERPRINT_NOFINGER) {
    nodeSerial.listen();
    return;
  }

  if (p != FINGERPRINT_OK) {
    nodeSerial.listen();
    return;
  }

  // Finger detected! Convert image
  p = finger.image2Tz();
  if (p != FINGERPRINT_OK) {
    rejectAccess("FINGERPRINT_IMAGE_FAIL", "Finger Error");
    nodeSerial.listen();
    return;
  }

  // Any finger = unlock (prototype mode)
  Serial.println("FINGERPRINT_DETECTED");
  grantAccess("FINGER_DETECTED");

  nodeSerial.listen();
}

void handleKeypad() {
  char key = keypadScan();
  if (!key) {
    return;
  }

  if (key == lastKey && millis() - lastKeyAt < 250) {
    return;
  }
  lastKey = key;
  lastKeyAt = millis();

  if (key == '*') {
    keypadBuffer = "";
    showLcd("PIN Cleared", "Enter PIN");
    return;
  }

  if (key == '#') {
    if (keypadBuffer == currentPin) {
      keypadBuffer = "";
      grantAccess("KEYPAD_PIN_OK");
    } else {
      keypadBuffer = "";
      rejectAccess("KEYPAD_PIN_FAIL", "Wrong Password");
    }
    return;
  }

  if (isDigit(key) && keypadBuffer.length() < 8) {
    keypadBuffer += key;
    showLcd("Enter PIN", String("Len: ") + keypadBuffer.length());
  }
}

void handleMotionAndBulb() {
  if (millis() - lastMotionReadAt < 100) {
    return;
  }
  lastMotionReadAt = millis();

  // Read raw PIR state
  bool rawMotion = digitalRead(PIR_PIN) == HIGH;
  
  // If raw state changed, start debounce timer
  if (rawMotion != lastMotionRawState) {
    lastMotionRawState = rawMotion;
    motionStateChangeAt = millis();
    return;
  }
  
  // If raw state has been stable for MOTION_DEBOUNCE_MS, confirm the change
  if (rawMotion != motionDetected && (millis() - motionStateChangeAt >= MOTION_DEBOUNCE_MS)) {
    motionDetected = rawMotion;
    digitalWrite(BULB_PIN, motionDetected ? HIGH : LOW);
    setEvent(motionDetected ? "MOTION_DETECTED" : "MOTION_CLEAR");
    sendStatusToNode();
  }
}

void handleAutoClose() {
  if (autoCloseAt == 0 || millis() < autoCloseAt) {
    return;
  }

  autoCloseAt = 0;
  closeDoor();
  lockDoor();
  setEvent("AUTO_CLOSED");
  sendStatusToNode();
}

void handleAlarmTimeout() {
  if (!alarmActive) {
    return;
  }

  if ((int32_t)(millis() - alarmUntil) >= 0) {
    alarmActive = false;
    sendStatusToNode();
  }
}

void applyCommand(String cmd) {
  cmd.trim();
  cmd.toUpperCase();

  if (cmd == "OPEN") {
    grantAccess("WEB_OPEN", 15000);
  } else if (cmd == "CLOSE") {
    closeDoor();
    setEvent("WEB_CLOSE");
  } else if (cmd == "LOCK") {
    lockDoor();
    setEvent("WEB_LOCK");
  } else if (cmd == "UNLOCK") {
    unlockDoor();
    setEvent("WEB_UNLOCK");
  } else if (cmd == "LIGHTON") {
    digitalWrite(BULB_PIN, HIGH);
    setEvent("LIGHT_ON");
  } else if (cmd == "LIGHTOFF") {
    digitalWrite(BULB_PIN, LOW);
    setEvent("LIGHT_OFF");
  } else if (cmd == "RFIDRESET") {
    enrolledRfidUid = "";
    clearRfidUidFromEEPROM();
    setEvent("RFID_RESET");
    showLcd("RFID Reset", "Scan new card");
  } else if (cmd.startsWith("RFIDSET:")) {
    String uid = cmd.substring(8);
    uid.trim();
    uid.toUpperCase();
    if (uid.length() > 0) {
      enrolledRfidUid = uid;
      saveRfidUidToEEPROM(enrolledRfidUid);
      setEvent("RFID_UPDATED:" + enrolledRfidUid);
      showLcd("RFID Updated", "Saved OK");
    } else {
      rejectAccess("RFID_INVALID", "RFID Invalid");
      return;
    }
  } else if (cmd.startsWith("PIN:")) {
    String value = cmd.substring(4);
    if (value == currentPin) {
      grantAccess("WEB_PIN_OK");
      return;
    } else {
      rejectAccess("WEB_PIN_FAIL", "Wrong Password");
      return;
    }
  } else if (cmd.startsWith("SETPIN:")) {
    String newPin = cmd.substring(7);
    if (isValidPin(newPin)) {
      currentPin = newPin;
      savePinToEEPROM(currentPin);
      setEvent("PIN_UPDATED");
      showLcd("PIN Updated", "Saved OK");
    } else {
      rejectAccess("PIN_INVALID", "PIN 4-8 digits");
      return;
    }
  } else if (cmd == "STATUS") {
    // No-op, just send current status.
  } else {
    setEvent("UNKNOWN_CMD");
  }

  sendStatusToNode();
}

void handleNodeSerial() {
  if (!NODE_BRIDGE_ENABLED) {
    return;
  }

  nodeSerial.listen();

  while (nodeSerial.available()) {
    char c = (char)nodeSerial.read();
    if (c == '\n') {
      String cmd = serialBuffer;
      serialBuffer = "";
      applyCommand(cmd);
    } else if (c != '\r') {
      serialBuffer += c;
      if (serialBuffer.length() > 96) {
        serialBuffer = "";
      }
    }
  }
}

void setup() {
  Serial.begin(9600);
  if (NODE_BRIDGE_ENABLED) {
    nodeSerial.begin(9600);
  }
  fingerSerial.begin(57600);

  pinMode(PIR_PIN, INPUT);
  pinMode(BULB_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BULB_PIN, LOW);

  // Servos will be attached/detached around actual moves to avoid jitter

  Wire.begin();
  lcd.init();
  lcd.backlight();
  keypadInit();

  SPI.begin();
  SPI.setClockDivider(SPI_CLOCK_DIV8);
  SPI.setDataMode(SPI_MODE0);
  SPI.setBitOrder(MSBFIRST);
  
  // Hard reset RC522
  Serial.println("RC522 Hard Reset...");
  pinMode(RFID_RST_PIN, OUTPUT);
  digitalWrite(RFID_RST_PIN, LOW);
  delay(100);
  digitalWrite(RFID_RST_PIN, HIGH);
  delay(100);

  // Initialize SPI and RC522 RFID
  SPI.begin();
  rfid.PCD_Init();

  loadPinFromEEPROM();
  loadRfidUidFromEEPROM();

  lockDoor();
  closeDoor();

  finger.begin(57600);
  if (finger.verifyPassword()) {
    setEvent("FINGERPRINT_READY");
  } else {
    setEvent("FINGERPRINT_NOT_FOUND");
  }

  showLcd("Smart Door Lock", "System Booting");
  delay(1200);
  showLcd("Door Closed", "System Ready");

  sendStatusToNode();
}

void loop() {
  handleNodeSerial();
  handleMotionAndBulb();
  handleKeypad();
  handleRfid();
  handleFingerprint();
  handleAutoClose();
  handleAlarmTimeout();

  if (millis() - lastStatusSentAt >= STATUS_INTERVAL_MS) {
    lastStatusSentAt = millis();
    sendStatusToNode();
  }
}
