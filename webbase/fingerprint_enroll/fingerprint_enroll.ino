#include <SoftwareSerial.h>
#include <Adafruit_Fingerprint.h>

// UNO wiring:
// R307 TX -> D4 (UNO RX)
// R307 RX -> D5 (UNO TX)
SoftwareSerial fingerSerial(4, 5);
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&fingerSerial);

uint8_t readNumber() {
  while (!Serial.available()) {
    delay(50);
  }
  return (uint8_t)Serial.parseInt();
}

uint8_t waitForFingerImage(uint8_t slot) {
  int p = -1;
  while (p != FINGERPRINT_OK) {
    p = finger.getImage();
    switch (p) {
      case FINGERPRINT_OK:
        Serial.println("Image taken");
        break;
      case FINGERPRINT_NOFINGER:
        break;
      case FINGERPRINT_PACKETRECIEVEERR:
        Serial.println("Communication error");
        break;
      case FINGERPRINT_IMAGEFAIL:
        Serial.println("Imaging error");
        break;
      default:
        Serial.println("Unknown error");
        break;
    }
    delay(50);
  }

  p = finger.image2Tz(slot);
  switch (p) {
    case FINGERPRINT_OK:
      Serial.println("Image converted");
      return p;
    case FINGERPRINT_IMAGEMESS:
      Serial.println("Image too messy");
      return p;
    case FINGERPRINT_PACKETRECIEVEERR:
      Serial.println("Communication error");
      return p;
    case FINGERPRINT_FEATUREFAIL:
      Serial.println("Could not find fingerprint features");
      return p;
    case FINGERPRINT_INVALIDIMAGE:
      Serial.println("Could not find fingerprint features");
      return p;
    default:
      Serial.println("Unknown error");
      return p;
  }
}

uint8_t getFingerprintEnroll(uint8_t id) {
  for (uint8_t attempt = 1; attempt <= 3; attempt++) {
    Serial.print("Enrollment attempt ");
    Serial.print(attempt);
    Serial.println(" of 3");

    Serial.print("Place finger for ID #");
    Serial.println(id);
    uint8_t p = waitForFingerImage(1);
    if (p != FINGERPRINT_OK) {
      Serial.println("First scan failed, retrying...");
      continue;
    }

    Serial.println("Remove finger");
    delay(2000);
    while (finger.getImage() != FINGERPRINT_NOFINGER) {
      delay(50);
    }

    Serial.println("Place same finger again");
    p = waitForFingerImage(2);
    if (p != FINGERPRINT_OK) {
      Serial.println("Second scan failed, retrying...");
      continue;
    }

    p = finger.createModel();
    if (p == FINGERPRINT_OK) {
      Serial.println("Prints matched");
    } else if (p == FINGERPRINT_PACKETRECIEVEERR) {
      Serial.println("Communication error");
      continue;
    } else if (p == FINGERPRINT_ENROLLMISMATCH) {
      Serial.println("Fingerprints did not match");
      continue;
    } else {
      Serial.println("Unknown error");
      continue;
    }

    p = finger.storeModel(id);
    if (p == FINGERPRINT_OK) {
      Serial.println("Stored successfully");
      return FINGERPRINT_OK;
    } else if (p == FINGERPRINT_PACKETRECIEVEERR) {
      Serial.println("Communication error");
    } else if (p == FINGERPRINT_BADLOCATION) {
      Serial.println("Could not store in that location");
    } else if (p == FINGERPRINT_FLASHERR) {
      Serial.println("Error writing to flash");
    } else {
      Serial.println("Unknown error");
    }
  }

  Serial.println("Enrollment failed after 3 attempts");
  return FINGERPRINT_PACKETRECIEVEERR;
}

void setup() {
  Serial.begin(9600);
  finger.begin(57600);

  Serial.println();
  Serial.println("Fingerprint enroll ready");

  if (finger.verifyPassword()) {
    Serial.println("Found fingerprint sensor");
  } else {
    Serial.println("Did not find fingerprint sensor");
    while (1) {
      delay(1);
    }
  }

  Serial.println("Enter ID number (1-127) to enroll:");
}

void loop() {
  Serial.println("Waiting for ID...");
  uint8_t id = readNumber();
  if (id == 0) {
    Serial.println("Invalid ID");
    return;
  }

  Serial.print("Enrolling ID #");
  Serial.println(id);

  uint8_t result = getFingerprintEnroll(id);
  if (result == FINGERPRINT_OK) {
    Serial.println("Enrollment complete");
  } else {
    Serial.println("Enrollment failed");
  }

  Serial.println("Enter another ID number (1-127) to enroll:");
  delay(1000);
}
