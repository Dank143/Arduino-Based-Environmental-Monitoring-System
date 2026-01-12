#pragma once

#include <OneWire.h>
#include <Arduino.h>

class EEPROMManager {
 public:
  explicit EEPROMManager(uint8_t oneWirePin);

  void writeString(const String &data);
  String readString(int length);

 private:
  OneWire oneWire;
  // DS28E07 fixed ROM address (provided)
  byte deviceAddress[8] = {0x2D, 0xDA, 0xC9, 0x67, 0x40, 0x00, 0x00, 0x2A};
};


