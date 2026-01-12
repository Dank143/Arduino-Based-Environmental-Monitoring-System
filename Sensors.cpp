#include "Sensors.h"

Sensors::Sensors()
  : bme680(), bh1750(), bmeInitialized(false), bhInitialized(false) {}

Sensors::InitResult Sensors::begin(uint8_t bmeI2cAddress, uint8_t bh1750Address) {
  Sensors::InitResult result{false, false};

  Wire.begin();

  if (bme680.begin(bmeI2cAddress)) {
    // Match original configuration
    bme680.setTemperatureOversampling(BME680_OS_8X);
    bme680.setPressureOversampling(BME680_OS_8X);
    bme680.setHumidityOversampling(BME680_OS_2X);
    bme680.setIIRFilterSize(BME680_FILTER_SIZE_3);
    bme680.setGasHeater(320, 150);
    bmeInitialized = true;
    result.bme680Found = true;
  }

  // BH1750 uses default ctor address; library switches internally on begin()
  // Not all BH1750 libraries support setting address in ctor; begin() probes device.
  if (bh1750.begin()) {
    bhInitialized = true;
    result.bh1750Found = true;
  }

  return result;
}

bool Sensors::read(SensorReadings &outReadings) {
  if (!bmeInitialized) return false;
  if (!bme680.performReading()) return false;

  outReadings.temperature = bme680.temperature;
  outReadings.humidity = bme680.humidity;
  outReadings.pressure = bme680.pressure / 100.0f;         // hPa
  outReadings.gasResistance = bme680.gas_resistance / 1000.0f; // kOhms

  if (bhInitialized) {
    outReadings.lightIntensity = bh1750.readLightLevel();
  } else {
    outReadings.lightIntensity = 0.0f;
  }
  return true;
}


