#include "EEPROMManager.h"

EEPROMManager::EEPROMManager(uint8_t oneWirePin) : oneWire(oneWirePin) {}

void EEPROMManager::writeString(const String &data) {
  char dataChars[30];
  data.toCharArray(dataChars, 30);

  oneWire.reset();
  oneWire.select(deviceAddress);
  oneWire.write(0x0F, 1);  // Write ScratchPad
  oneWire.write(0x01, 1);  // TA1
  oneWire.write(0x09, 1);  // TA2
  for (int i = 0; i < data.length(); i++) {
    oneWire.write(dataChars[i], 1);
  }
  oneWire.reset();
  oneWire.select(deviceAddress);
  oneWire.write(0x0F, 1);  // Copy ScratchPad
}

String EEPROMManager::readString(int length) {
  byte dataBytes[30];
  oneWire.reset();
  oneWire.select(deviceAddress);
  oneWire.write(0xAA);  // Read Scratchpad
  for (int i = 0; i < length + 4; i++) {
    dataBytes[i] = oneWire.read();
  }
  return String((char*)dataBytes).substring(3);
}


