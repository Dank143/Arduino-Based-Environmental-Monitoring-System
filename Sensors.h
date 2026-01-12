#pragma once

#include <Adafruit_BME680.h>
#include <BH1750.h>
#include <Wire.h>

struct SensorReadings {
  float temperature;
  float humidity;
  float pressure;
  float gasResistance;
  float lightIntensity;
};

class Sensors {
 public:
  struct InitResult {
    bool bme680Found;
    bool bh1750Found;
  };

  Sensors();

  InitResult begin(uint8_t bmeI2cAddress = 0x76, uint8_t bh1750Address = 0x23);
  bool read(SensorReadings &outReadings);

 private:
  Adafruit_BME680 bme680;
  BH1750 bh1750;
  bool bmeInitialized;
  bool bhInitialized;
};


