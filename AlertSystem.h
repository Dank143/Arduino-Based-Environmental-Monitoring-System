#pragma once

#include <Arduino.h>
#include <RTClib.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include "DataLogger.h"

struct AlertThresholds {
  float tempHigh = 35.0;
  float humidityLow = 25.0;
  float gasHigh = 5000.0;
};

class AlertSystem {
 public:
  AlertSystem(uint8_t buzzerPin, Adafruit_ST7735 &tftRef, DataLogger &loggerRef, RTC_DS3231 &rtcRef);

  void setThresholds(const AlertThresholds &t);
  const AlertThresholds& getThresholds() const;

  void process(bool &selectPressed, float temperature, float humidity, float gasResistance);
  void setEnabled(bool enabled);
  bool isEnabled() const;
  void start();

 private:
  int checkCriticalThresholds(float temperature, float humidity, float gasResistance);
  void saveCriticalAlert(int exceededCount, const String &alertMsg,
                         float temperature, float humidity, float gasResistance);
  void showAlertScreen(int alertLevel, float temperature, float humidity, float gasResistance);

  uint8_t buzzerPin;
  Adafruit_ST7735 &tft;
  DataLogger &logger;
  RTC_DS3231 &rtc;

  AlertThresholds thresholds;

  volatile bool criticalAlertActive;
  volatile int alertLevel; // 0 none, 1 warning, 2 critical
  volatile bool alertFlashState;
  unsigned long lastAlertFlash;
  const unsigned long alertFlashInterval = 1000;

  bool buzzerActive;
  bool buzzerState;
  unsigned long lastBuzzerToggle;
  unsigned long buzzerOnDuration = 200;
  unsigned long buzzerOffDuration = 800;

  bool alertSystemEnabled;
  unsigned long alertDisableTime;
  const unsigned long alertDisableDuration = 300000;
};


