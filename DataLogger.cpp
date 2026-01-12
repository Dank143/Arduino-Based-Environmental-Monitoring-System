#include "DataLogger.h"

DataLogger::DataLogger(SdFs &sdFs) : sd(sdFs) {}

bool DataLogger::appendSensorData(const DateTime &timestamp, const SensorReadings &readings) {
  char line[200];
  snprintf(line, sizeof(line),
           "%04d/%02d/%02d,%02d:%02d:%02d,%.2f,%.2f,%.2f,%.2f,%.2f",
           timestamp.year(), timestamp.month(), timestamp.day(),
           timestamp.hour(), timestamp.minute(), timestamp.second(),
           readings.temperature, readings.humidity, readings.pressure,
           readings.gasResistance, readings.lightIntensity);

  const char *header = "Date,Time,Temperature(C),Humidity(%),Pressure(hPa),Gas(KOhms),Light(lx)";
  return appendLine("SENSOR.CSV", header, line);
}

bool DataLogger::appendAlert(const DateTime &timestamp, int exceededCount, bool isCritical,
                             float temperature, float humidity, float gasResistance, const String &alertMsg) {
  char line[220];
  snprintf(line, sizeof(line),
           "%04d/%02d/%02d,%02d:%02d:%02d,%d,%s,%.1f,%.1f,%.1f,%s",
           timestamp.year(), timestamp.month(), timestamp.day(),
           timestamp.hour(), timestamp.minute(), timestamp.second(),
           exceededCount, (isCritical ? "CRITICAL" : "WARNING"),
           temperature, humidity, gasResistance, alertMsg.c_str());

  const char *header = "Date,Time,ExceededParam,AlertLevel,Temperature(C),Humidity(%),Gas(KOhms)";
  return appendLine("ALERTS.CSV", header, line);
}

bool DataLogger::appendLine(const char *filename, const char *header, const char *line) {
  FsFile file;
  if (!file.open(filename, O_RDWR | O_CREAT)) {
    return false;
  }
  if (file.size() == 0) {
    file.println(header);
  } else {
    file.seekEnd();
  }
  file.println(line);
  file.close();
  return true;
}


