#pragma once
#include <stdint.h>
struct MockEEPROM {
  uint8_t mem[1024] = {0xFF};
  MockEEPROM() { for (auto &b : mem) b = 0xFF; }
  uint8_t read(int a) const { return mem[a]; }
  void update(int a, uint8_t v) { mem[a] = v; }
};
extern MockEEPROM EEPROM;
