// Compiles the real .ino against the mocks and drives it through Serial in simulation mode.
#include "Arduino.h"
#include "EEPROM.h"
unsigned long mock_millis = 0;
MockSerial Serial;
MockEEPROM EEPROM;
#include "../firmware/rfid_access_control/rfid_access_control.ino"

static bool contains(const char *needle) { return Serial.output.find(needle) != std::string::npos; }

int main() {
  setup();
  int bad = !contains("ready");
  [[maybe_unused]] auto feed = [](const char *line) { Serial.input += line; Serial.input += '\n'; loop(); mock_millis += 1000; };
#if SIMULATE_READER
  feed("11 22 33 44");     bad += !contains("ACCESS DENIED");
  feed("A1 B2 C3 D4");     bad += !contains("PROGRAM MODE");
  feed("11 22 33 44");     bad += !contains("CARD ADDED");
  Serial.output.clear();
  feed("11 22 33 44");     bad += !contains("ACCESS GRANTED");
  bad += lock.pos != SERVO_LOCKED;  // relocked after the unlock window
  feed("list");            bad += !contains("1. 11 22 33 44");
  feed("99 99 99 99"); feed("98 98 98 98"); feed("97 97 97 97");
  bad += !contains("LOCKED OUT");
#endif
  printf("%s", Serial.output.c_str());
  printf("\nsmoke test: %s\n", bad ? "FAILED" : "passed");
  return bad;
}
