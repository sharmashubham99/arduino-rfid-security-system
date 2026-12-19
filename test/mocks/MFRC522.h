#pragma once
#include <stdint.h>
class MFRC522 {
 public:
  enum PCD_Register { VersionReg = 0x37 };
  struct Uid { uint8_t size; uint8_t uidByte[10]; uint8_t sak; } uid{};
  MFRC522(uint8_t, uint8_t) {}
  void PCD_Init() {}
  uint8_t PCD_ReadRegister(PCD_Register) { return 0x92; }
  bool PICC_IsNewCardPresent() { return false; }
  bool PICC_ReadCardSerial() { return false; }
  uint8_t PICC_HaltA() { return 0; }
  void PCD_StopCrypto1() {}
};
