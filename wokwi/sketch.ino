#define SIMULATE_READER 1
/*
  Arduino RFID Automatic Security System
  --------------------------------------
  Arduino Uno + MFRC522 RFID reader. Authorised cards open a servo lock; unknown
  cards trigger the red LED and an alarm tone. A master card enrols or removes
  cards, which are stored in EEPROM so they survive power cuts. Three wrong cards
  in a row lock the reader for 30 seconds.

  Wiring (see docs/wiring.md):
    MFRC522  SDA->D10  SCK->D13  MOSI->D11  MISO->D12  RST->D9  3.3V  GND
    Green LED D4, Red LED D5, Yellow (program mode) LED D7, Buzzer D6, Servo D3

  Set SIMULATE_READER to 1 to type card UIDs into the Serial Monitor instead of
  using a real reader (this is how the Wokwi simulation runs).
*/

#ifndef SIMULATE_READER
#define SIMULATE_READER 0
#endif

#include <EEPROM.h>
#include <Servo.h>
#include <SPI.h>
#if !SIMULATE_READER
#include <MFRC522.h>
#endif

#include "AccessController.h"

// ---- pins ---------------------------------------------------------------
const uint8_t PIN_SS = 10, PIN_RST = 9;
const uint8_t PIN_GREEN = 4, PIN_RED = 5, PIN_BUZZER = 6, PIN_PROG = 7, PIN_SERVO = 3;

// ---- behaviour -----------------------------------------------------------
const uint16_t UNLOCK_MS = 3000;
const uint8_t SERVO_LOCKED = 0, SERVO_OPEN = 90;
const char *DEFAULT_MASTER = "A1 B2 C3 D4";  // replace with your own master card's UID

// ---- EEPROM layout -------------------------------------------------------
// [0]      magic byte (0x5A once initialised)
// [1]      number of stored cards
// [2..9]   master UID (len + 7 bytes)
// [10..]   cards, 8 bytes each (len + 7 bytes)
const int EE_MAGIC = 0, EE_COUNT = 1, EE_MASTER = 2, EE_CARDS = 10;
const uint8_t MAGIC = 0x5A, SLOT = 1 + UID_MAX_LEN;

class EepromStore : public CardStore {
 public:
  void begin() {
    if (EEPROM.read(EE_MAGIC) != MAGIC) {
      Uid m;
      parseUid(DEFAULT_MASTER, m);
      writeUid(EE_MASTER, m);
      EEPROM.update(EE_COUNT, 0);
      EEPROM.update(EE_MAGIC, MAGIC);
    }
  }
  uint8_t count() const override { return min(EEPROM.read(EE_COUNT), MAX_CARDS); }
  Uid get(uint8_t i) const override { return readUid(EE_CARDS + i * SLOT); }
  void set(uint8_t i, const Uid &u) override { writeUid(EE_CARDS + i * SLOT, u); }
  void setCount(uint8_t n) override { EEPROM.update(EE_COUNT, n); }
  Uid master() const override { return readUid(EE_MASTER); }
  void setMaster(const Uid &u) { writeUid(EE_MASTER, u); }

 private:
  static Uid readUid(int addr) {
    Uid u;
    u.len = min(EEPROM.read(addr), UID_MAX_LEN);
    for (uint8_t i = 0; i < UID_MAX_LEN; i++) u.bytes[i] = EEPROM.read(addr + 1 + i);
    return u;
  }
  static void writeUid(int addr, const Uid &u) {
    EEPROM.update(addr, u.len);  // update() only writes changed bytes, saving EEPROM wear
    for (uint8_t i = 0; i < UID_MAX_LEN; i++) EEPROM.update(addr + 1 + i, i < u.len ? u.bytes[i] : 0);
  }
};

EepromStore store;
AccessController access(store);
Servo lock;
#if !SIMULATE_READER
MFRC522 reader(PIN_SS, PIN_RST);
#endif

void printUid(const Uid &u) {
  for (uint8_t i = 0; i < u.len; i++) {
    if (u.bytes[i] < 0x10) Serial.print('0');
    Serial.print(u.bytes[i], HEX);
    if (i + 1 < u.len) Serial.print(' ');
  }
}

void beep(uint16_t freq, uint16_t ms) {
  tone(PIN_BUZZER, freq, ms);
  delay(ms);
}

void flash(uint8_t pin, uint8_t times, uint16_t ms) {
  for (uint8_t i = 0; i < times; i++) {
    digitalWrite(pin, HIGH);
    delay(ms);
    digitalWrite(pin, LOW);
    delay(ms);
  }
}

void grant() {
  Serial.println(F("ACCESS GRANTED"));
  digitalWrite(PIN_GREEN, HIGH);
  beep(1800, 120);
  lock.write(SERVO_OPEN);
  delay(UNLOCK_MS);
  lock.write(SERVO_LOCKED);
  digitalWrite(PIN_GREEN, LOW);
}

void deny() {
  Serial.print(F("ACCESS DENIED ("));
  Serial.print(access.failures());
  Serial.println(F(" failed in a row)"));
  digitalWrite(PIN_RED, HIGH);
  beep(400, 600);
  digitalWrite(PIN_RED, LOW);
}

void alarm() {
  Serial.println(F("LOCKED OUT: too many failed attempts, try again in 30 s"));
  for (uint8_t i = 0; i < 6; i++) {
    digitalWrite(PIN_RED, HIGH);
    beep(2500, 120);
    digitalWrite(PIN_RED, LOW);
    beep(1500, 120);
  }
}

void handle(const Uid &uid) {
  Serial.print(F("Card: "));
  printUid(uid);
  Serial.print(F("  ->  "));

  switch (access.onCard(uid, millis())) {
    case Decision::Granted: grant(); break;
    case Decision::Denied: deny(); break;
    case Decision::LockedOut: alarm(); break;
    case Decision::EnterProgram:
      Serial.println(F("PROGRAM MODE: tap a card to add it, or a stored card to remove it"));
      digitalWrite(PIN_PROG, HIGH);
      beep(1200, 80); beep(1600, 80);
      break;
    case Decision::ExitProgram:
      Serial.println(F("Left program mode"));
      digitalWrite(PIN_PROG, LOW);
      beep(1600, 80); beep(1200, 80);
      break;
    case Decision::CardAdded:
      Serial.print(F("CARD ADDED. Stored cards: "));
      Serial.println(store.count());
      digitalWrite(PIN_PROG, LOW);
      flash(PIN_GREEN, 3, 120);
      break;
    case Decision::CardRemoved:
      Serial.print(F("CARD REMOVED. Stored cards: "));
      Serial.println(store.count());
      digitalWrite(PIN_PROG, LOW);
      flash(PIN_RED, 3, 120);
      break;
    case Decision::StoreFull:
      Serial.println(F("STORE FULL: remove a card first"));
      digitalWrite(PIN_PROG, LOW);
      flash(PIN_RED, 5, 80);
      break;
  }
}

// Serial commands, available in both modes:
//   list            print master + stored cards
//   wipe            delete all stored cards (keeps master)
//   master <UID>    set a new master UID
//   <UID>           (SIMULATE_READER only) pretend this card was tapped
void handleSerial() {
  static char buf[40];
  static uint8_t n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') {
      if (n < sizeof(buf) - 1) buf[n++] = c;
      continue;
    }
    if (n == 0) continue;
    buf[n] = 0;
    n = 0;

    if (strcmp(buf, "list") == 0) {
      Serial.print(F("Master: "));
      printUid(store.master());
      Serial.println();
      for (uint8_t i = 0; i < store.count(); i++) {
        Serial.print(i + 1);
        Serial.print(F(". "));
        printUid(store.get(i));
        Serial.println();
      }
      if (store.count() == 0) Serial.println(F("(no cards stored)"));
    } else if (strcmp(buf, "wipe") == 0) {
      store.setCount(0);
      Serial.println(F("All cards removed"));
    } else if (strncmp(buf, "master ", 7) == 0) {
      Uid u;
      if (parseUid(buf + 7, u)) {
        store.setMaster(u);
        Serial.println(F("Master card updated"));
      } else {
        Serial.println(F("Bad UID. Use 4 or 7 hex bytes, e.g. master 1A 2B 3C 4D"));
      }
    } else {
#if SIMULATE_READER
      Uid u;
      if (parseUid(buf, u)) handle(u);
      else Serial.println(F("Unknown command. Type a UID like DE AD BE EF, or list / wipe / master <UID>"));
#else
      Serial.println(F("Unknown command. Try: list, wipe, master <UID>"));
#endif
    }
  }
}

void setup() {
  Serial.begin(9600);
  pinMode(PIN_GREEN, OUTPUT);
  pinMode(PIN_RED, OUTPUT);
  pinMode(PIN_PROG, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  lock.attach(PIN_SERVO);
  lock.write(SERVO_LOCKED);
  store.begin();

#if !SIMULATE_READER
  SPI.begin();
  reader.PCD_Init();
  delay(10);
  byte version = reader.PCD_ReadRegister(MFRC522::VersionReg);
  if (version == 0x00 || version == 0xFF) {
    Serial.println(F("MFRC522 not found. Check wiring (3.3 V, not 5 V)."));
    flash(PIN_RED, 10, 100);
  }
#endif

  Serial.println(F("RFID access control ready."));
  Serial.print(F("Master card: "));
  printUid(store.master());
  Serial.print(F("  |  stored cards: "));
  Serial.println(store.count());
#if SIMULATE_READER
  Serial.println(F("Simulation: type a card UID (e.g. A1 B2 C3 D4) and press Enter."));
#endif
  flash(PIN_GREEN, 1, 200);
}

void loop() {
  handleSerial();
  digitalWrite(PIN_PROG, access.programming() ? HIGH : LOW);

#if !SIMULATE_READER
  if (!reader.PICC_IsNewCardPresent() || !reader.PICC_ReadCardSerial()) return;
  Uid uid;
  uid.len = min(reader.uid.size, UID_MAX_LEN);
  memcpy(uid.bytes, reader.uid.uidByte, uid.len);
  handle(uid);
  reader.PICC_HaltA();
  reader.PCD_StopCrypto1();
  delay(300);  // debounce: ignore the same card being held on the reader
#endif
}
