# Wiring

## Parts

| Part | Qty | Notes |
|---|---|---|
| Arduino Uno R3 | 1 | any ATmega328P board works |
| MFRC522 RFID reader module (13.56 MHz) | 1 | usually sold with one card and one key fob |
| MIFARE Classic cards / fobs | 2+ | one becomes the master card |
| SG90 micro servo | 1 | stands in for the door latch |
| LEDs: green, red, yellow | 1 each | |
| 220 Ω resistors | 3 | one per LED |
| Active or passive buzzer | 1 | passive gives proper tones |
| Breadboard + jumper wires | | |

## MFRC522 → Uno

| MFRC522 pin | Uno pin |
|---|---|
| SDA (SS) | D10 |
| SCK | D13 |
| MOSI | D11 |
| MISO | D12 |
| IRQ | not connected |
| GND | GND |
| RST | D9 |
| 3.3V | **3.3V** (not 5 V, the module is not 5 V tolerant on its supply) |

## Outputs

| Component | Uno pin | Notes |
|---|---|---|
| Green LED (access granted) | D4 | through 220 Ω to GND |
| Red LED (denied / alarm) | D5 | through 220 Ω to GND |
| Yellow LED (program mode) | D7 | through 220 Ω to GND |
| Buzzer + | D6 | buzzer − to GND |
| Servo signal (orange) | D3 | red to 5V, brown to GND |

```
            +-----------------+
  MFRC522   |   Arduino Uno   |      outputs
  SDA  ---->| D10         D3  |----> servo signal
  SCK  ---->| D13         D4  |--[220R]--> green LED --> GND
  MOSI ---->| D11         D5  |--[220R]--> red LED   --> GND
  MISO <----| D12         D6  |----> buzzer + (− to GND)
  RST  ---->| D9          D7  |--[220R]--> yellow LED --> GND
  3.3V ---->| 3.3V        5V  |----> servo V+
  GND  ---->| GND         GND |----> common ground
            +-----------------+
```

If the servo makes the board reset when it moves, power it from a separate 5 V supply and join the grounds.
