// Minimal Arduino API stubs so the sketch can be compiled (and smoke-run) on a PC.
// This checks that the firmware is valid C++; it does not emulate the hardware.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
using std::min;
typedef uint8_t byte;
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define HEX 16
#define F(s) (s)
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t, uint8_t) {}
inline void tone(uint8_t, unsigned, unsigned long) {}
inline void delay(unsigned long) {}
extern unsigned long mock_millis;
inline unsigned long millis() { return mock_millis; }
struct MockSerial {
  std::string input, output;
  void begin(long) {}
  int available() { return (int)input.size(); }
  int read() { char c = input[0]; input.erase(0, 1); return c; }
  void print(const char *s) { output += s; }
  void print(char c) { output += c; }
  void print(int v, int base = 10) { char b[16]; snprintf(b, sizeof b, base == 16 ? "%X" : "%d", v); output += b; }
  void println(const char *s = "") { output += s; output += '\n'; }
  void println(int v) { print(v); output += '\n'; }
};
extern MockSerial Serial;
