#include "AlertSystem.h"

AlertSystem::AlertSystem(uint8_t buzzerPin, Adafruit_ST7735 &tftRef, DataLogger &loggerRef, RTC_DS3231 &rtcRef)
  : buzzerPin(buzzerPin),
    tft(tftRef),
    logger(loggerRef),
    rtc(rtcRef),
    thresholds(),
    criticalAlertActive(false),
    alertLevel(0),
    alertFlashState(false),
    lastAlertFlash(0),
    buzzerActive(false),
    buzzerState(false),
    lastBuzzerToggle(0),
    alertSystemEnabled(true),
    alertDisableTime(0) {}

void AlertSystem::setThresholds(const AlertThresholds &t) { thresholds = t; }
const AlertThresholds& AlertSystem::getThresholds() const { return thresholds; }

void AlertSystem::setEnabled(bool enabled) { alertSystemEnabled = enabled; }
bool AlertSystem::isEnabled() const { return alertSystemEnabled; }
void AlertSystem::start() { alertSystemEnabled = true; }

int AlertSystem::checkCriticalThresholds(float temperature, float humidity, float gasResistance) {
  int exceededCount = 0;
  String alertMsg = "";
  if (temperature > thresholds.tempHigh) {
    exceededCount++;
    alertMsg += "HIGH TEMP (" + String(temperature, 1) + "*C) ";
  }
  if (humidity < thresholds.humidityLow) {
    exceededCount++;
    alertMsg += "LOW HUMIDITY (" + String(humidity, 1) + "%) ";
  }
  if (gasResistance > thresholds.gasHigh) {
    exceededCount++;
    alertMsg += "SMOKE DETECTED (" + String(gasResistance, 1) + "KOhms) ";
  }
  if (exceededCount > 0) {
    saveCriticalAlert(exceededCount, alertMsg, temperature, humidity, gasResistance);
  }
  return exceededCount;
}

void AlertSystem::saveCriticalAlert(int exceededCount, const String &alertMsg,
                                    float temperature, float humidity, float gasResistance) {
  DateTime now = rtc.now();
  bool ok = logger.appendAlert(now, exceededCount, (alertLevel == 2),
                               temperature, humidity, gasResistance, alertMsg);
  if (ok) {
    Serial.println("Data alert saved to SD card");
  } else {
    Serial.println("Error writing ALERTS.CSV");
  }
}

void AlertSystem::showAlertScreen(int level, float temperature, float humidity, float gasResistance) {
  uint16_t color = (level == 1) ? ST77XX_YELLOW : ST77XX_RED;
  String text = (level == 1) ? "WARNING" : "CRITICAL";
  String desc = (level == 1) ? "Potential fire hazard" : "Fire detected!";
  tft.fillScreen(color);
  tft.setTextColor(ST77XX_BLACK);
  tft.setTextSize(3);
  tft.setCursor((level == 1) ? 19 : 10, 40);
  tft.println(text);
  tft.setTextSize(1);
  tft.setCursor((level == 1) ? 19 : 42, 70);
  tft.println(desc);

  int y = 95;
  if (temperature > thresholds.tempHigh) {
    tft.setCursor(5, y); tft.print("TEMP:"); tft.print(temperature, 1); tft.println("C"); y += 10;
  }
  if (humidity < thresholds.humidityLow) {
    tft.setCursor(5, y); tft.print("HUM:"); tft.print(humidity, 1); tft.println("%"); y += 10;
  }
  if (gasResistance > thresholds.gasHigh) {
    tft.setCursor(5, y); tft.print("GAS:"); tft.print(gasResistance, 1); tft.println("KOhms");
  }
}

void AlertSystem::process(bool &selectPressed, float temperature, float humidity, float gasResistance) {
  // Handle SELECT button alert acknowledgment
  if (selectPressed && criticalAlertActive) {
    criticalAlertActive = false;
    alertLevel = 0;
    digitalWrite(buzzerPin, LOW);
    buzzerActive = buzzerState = false;
    alertSystemEnabled = false;
    alertDisableTime = millis();

    Serial.println("NORMAL PRESS: Alert acknowledged - system disabled for 5 minutes");

    tft.fillScreen(ST77XX_BLUE);
    tft.setTextColor(ST77XX_WHITE);
    tft.setTextSize(3);
    tft.setCursor(37, 37); tft.println("ALERT");
    tft.setCursor(54, 70); tft.println("OFF");
    delay(3000);
    selectPressed = false;
    return;
  }

  // Re-enable alert system after timeout
  if (!alertSystemEnabled && millis() - alertDisableTime >= alertDisableDuration) {
    alertSystemEnabled = true;
    Serial.println("Alert system re-enabled");
  }

  // Process buzzer timing
  if (criticalAlertActive && buzzerActive) {
    unsigned long currentTime = millis();
    if (buzzerState && currentTime - lastBuzzerToggle >= buzzerOnDuration) {
      digitalWrite(buzzerPin, LOW);
      buzzerState = false;
      lastBuzzerToggle = currentTime;
    } else if (!buzzerState && currentTime - lastBuzzerToggle >= buzzerOffDuration) {
      digitalWrite(buzzerPin, HIGH);
      buzzerState = true;
      lastBuzzerToggle = currentTime;
    }
  } else if (buzzerActive) {
    digitalWrite(buzzerPin, LOW);
    buzzerActive = buzzerState = false;
  }

  // Check thresholds
  if (alertSystemEnabled) {
    int exceededCount = checkCriticalThresholds(temperature, humidity, gasResistance);
    if (exceededCount == 0) {
      if (criticalAlertActive) {
        criticalAlertActive = false;
        alertLevel = 0;
        digitalWrite(buzzerPin, LOW);
        buzzerActive = buzzerState = false;
      }
    } else {
      int newLevel = (exceededCount >= 3) ? 2 : 1;
      if (!criticalAlertActive || alertLevel != newLevel) {
        Serial.println((newLevel == 2 ? "CRITICAL: " : "WARNING: ") + String(exceededCount) +
                       (newLevel == 2 ? " parameters exceeded" : " parameter(s) exceeded"));
        criticalAlertActive = true;
        alertLevel = newLevel;
        buzzerActive = true;
        lastBuzzerToggle = millis();
      }
    }
  }

  // Handle display flashing
  if (criticalAlertActive && millis() - lastAlertFlash >= alertFlashInterval) {
    lastAlertFlash = millis();
    alertFlashState = !alertFlashState;
    if (alertFlashState) {
      showAlertScreen(alertLevel, temperature, humidity, gasResistance);
    }
  }
}


