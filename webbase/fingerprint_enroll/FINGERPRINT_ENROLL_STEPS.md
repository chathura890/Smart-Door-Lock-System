# Fingerprint Enrollment Steps

Me sketch eka use karala R307 sensor memory eke fingerprints save karanna puluwan.

## Wiring

| R307 Pin | UNO Pin |
|----------|---------|
| VCC | 5V |
| GND | GND |
| TX | D4 |
| RX | D5 |

## Upload

Upload this sketch to UNO:

`webbase/fingerprint_enroll/fingerprint_enroll.ino`

## Serial Monitor

Open Serial Monitor at **9600 baud**.

## How to enroll

1. Power on UNO + fingerprint sensor.
2. Serial monitor eke `Enter ID number (1-127) to enroll:` message eka enne.
3. Type an unused ID number, for example `1`, and press Enter.
4. First finger placement prompt එද්දී finger එක sensor එක උඩ තියන්න.
5. Finger එක read උනාට පස්සේ finger remove කරන්න.
6. Same finger same way second time place කරන්න.
7. If both match, sensor stores it.
8. Use another ID for another finger.

## Important

- Same ID twice use කරන්න එපා.
- ID `0` use කරන්න එපා.
- Fingerprints are stored inside the R307 sensor, not in UNO EEPROM.
- After enrolling, main door firmware will match the saved fingerprints.

## Troubleshooting

- If sensor not found, check TX/RX wiring.
- If enroll mismatch, clean the finger and try again.
- If communication error, verify baud and power.
