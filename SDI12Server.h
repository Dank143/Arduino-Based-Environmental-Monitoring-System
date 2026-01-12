#pragma once

#include <Arduino.h>

class SDI12Server {
 public:
  SDI12Server(uint8_t dirPin);

  void setAddress(char address);
  char getAddress() const;

  void setTakeMeasurement(void (*fn)());
  void setAvailableValues(int count);

  void begin();
  void processInput();   // call from loop()
  void tick();           // manages continuous measurements timing

 private:
  void processCommand(const String &input);
  void sendMeasurementData(int idx);
  void sendLine(const String &message);

  uint8_t diroPin;
  String command;
  char sensorAddress;

  // Measurement control
  bool measurementRequested;
  unsigned long measurementTime;
  bool measurementComplete;
  int availableValues;
  bool continuousMeasurement;
  int continuousMeasurementType;
  unsigned long lastContinuousMeasurementTime;
  const unsigned long measurementIntervalMs = 1000;

  void (*takeMeasurementFn)();
};


