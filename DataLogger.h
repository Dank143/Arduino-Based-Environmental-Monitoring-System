#pragma once

#include <SdFat.h>
#include <RTClib.h>
#include "Sensors.h"

class DataLogger {
 public:
  explicit DataLogger(SdFs &sdFs);

  bool appendSensorData(const DateTime &timestamp, const SensorReadings &readings);
  bool appendAlert(const DateTime &timestamp, int exceededCount, bool isCritical,
                   float temperature, float humidity, float gasResistance, const String &alertMsg);

 private:
  bool appendLine(const char *filename, const char *header, const char *line);

  SdFs &sd;
};


