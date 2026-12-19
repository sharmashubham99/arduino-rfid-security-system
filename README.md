# Arduino RFID Automatic Security System

A card-based access control system built on an **Arduino Uno** and an **MFRC522 RFID reader**. Tap an authorised card and the servo latch opens for three seconds with a green light and a short beep. Tap an unknown card and you get a red light and a low tone. Three wrong cards in a row trigger an alarm and the reader ignores every card, including valid ones, for 30 seconds.

This was my diploma final-year project (Jan–Jun 2019) for securing labs and office rooms. This repository is a cleaned-up version: the access logic is separated from the hardware so it can be unit tested on a PC, cards are managed with a master card instead of being hard-coded, and there is a browser simulation you can try without any hardware.

## Features

- **RFID authentication** with 4- and 7-byte MIFARE UIDs
- **Master card enrolment**: tap the master card (yellow LED on), then tap any card to add it, or tap a stored card to remove it. Tap the master again to cancel.
- **EEPROM storage** for up to 20 cards and the master UID, so they survive power loss. Uses `EEPROM.update()` to avoid unnecessary write wear.
- **Brute-force lockout**: 3 consecutive failures lock the reader for 30 s. A successful scan resets the counter. Handles the `millis()` overflow after 49 days.
- **Feedback**: green, red and yellow LEDs, distinct buzzer patterns, servo latch.
- **Serial console** (9600 baud): `list`, `wipe`, `master <UID>`, plus a log of every scan.
- **Simulation mode** (`SIMULATE_READER 1`): type UIDs into the Serial Monitor instead of tapping cards.

## Try it without hardware (Wokwi)

1. Open [wokwi.com](https://wokwi.com/projects/new/arduino-uno) and start a new Arduino Uno project.
2. Replace `sketch.ino` and `diagram.json` with the files from [`wokwi/`](wokwi/), then add `AccessController.h` and `libraries.txt` from the same folder.
3. Press play and type into the Serial Monitor:

```
11 22 33 44        -> ACCESS DENIED (red LED, low tone)
A1 B2 C3 D4        -> PROGRAM MODE (this is the default master card)
11 22 33 44        -> CARD ADDED
11 22 33 44        -> ACCESS GRANTED (servo opens, green LED)
list               -> shows the master card and stored cards
```

## Build the real thing

Wiring and parts list: [docs/wiring.md](docs/wiring.md). In short: the MFRC522 is on SPI (SS D10, RST D9, **3.3 V**), the LEDs are on D4, D5 and D7, the buzzer on D6 and the servo on D3.

1. Install the **MFRC522** library (by GithubCommunity) and **Servo** from the Arduino Library Manager.
2. Open `firmware/rfid_access_control/rfid_access_control.ino` and upload it to the Uno.
3. Open the Serial Monitor at 9600 baud and tap your card. The UID is printed even when access is denied.
4. Make that card the master: `master DE AD BE EF` (your UID). Then use it to enrol other cards.

With arduino-cli:

```bash
arduino-cli lib install MFRC522 Servo
arduino-cli compile --fqbn arduino:avr:uno firmware/rfid_access_control
arduino-cli upload -p /dev/ttyACM0 --fqbn arduino:avr:uno firmware/rfid_access_control
```

## Tests

The decision logic (`AccessController.h`) has no Arduino dependencies, so it runs on a normal PC:

```bash
make test
```

This runs 65 unit checks (enrolment, removal, lockout and recovery, `millis()` overflow, full store, 4- vs 7-byte UIDs). It also compiles the real sketch against small Arduino stubs in both hardware and simulation mode and drives it through the serial console. GitHub Actions runs the same tests and compiles the firmware for the Uno with the official Arduino toolchain on every push.

## How it works

```
 card tapped ──> MFRC522 reads UID ──> AccessController.onCard(uid, millis())
                                            │
        ┌──────────────┬───────────────┬────┴─────────┬──────────────┐
     Granted        Denied         LockedOut     EnterProgram   CardAdded/Removed
  servo open 3 s   red + tone     alarm, ignore   yellow LED     EEPROM updated
  green + beep     failures++     cards for 30 s  next card →    3 flashes
```

| File | Purpose |
|---|---|
| `firmware/rfid_access_control/rfid_access_control.ino` | hardware: reader, LEDs, buzzer, servo, EEPROM, serial console |
| `firmware/rfid_access_control/AccessController.h` | pure logic: card list, master/programming mode, lockout |
| `test/` | PC unit tests, Arduino stubs, sketch smoke test |
| `wokwi/` | ready-to-run simulation (generated with `make wokwi`) |
| `docs/wiring.md` | parts list and pin map |

## Security notes

This is a learning project, not a commercial lock. MIFARE Classic UIDs can be cloned with cheap tools, so UID-only checks should not protect anything valuable. A real system would use cards with cryptographic authentication (for example MIFARE DESFire), keep an access log, and fail safe on power loss.

## Licence

MIT
