#include "SDI12Server.h"

SDI12Server::SDI12Server(uint8_t dirPin)
  : diroPin(dirPin),
    command(""),
    sensorAddress('0'),
    measurementRequested(false),
    measurementTime(0),
    measurementComplete(false),
    availableValues(5),
    continuousMeasurement(false),
    continuousMeasurementType(-1),
    lastContinuousMeasurementTime(0),
    takeMeasurementFn(nullptr) {}

void SDI12Server::setAddress(char address) { sensorAddress = address; }
char SDI12Server::getAddress() const { return sensorAddress; }

void SDI12Server::setTakeMeasurement(void (*fn)()) { takeMeasurementFn = fn; }
void SDI12Server::setAvailableValues(int count) { availableValues = count; }

void SDI12Server::begin() {
  Serial1.begin(1200, SERIAL_7E1);
  pinMode(diroPin, OUTPUT);
  digitalWrite(diroPin, HIGH); // Receive
}

void SDI12Server::processInput() {
  int byte;
  if (Serial1.available()) {
    byte = Serial1.read();
    if (byte == 33) { // '!'
      processCommand(command);
      command = "";
    } else if (byte != 0) {
      command += char(byte);
    }
  }
}

void SDI12Server::tick() {
  if (continuousMeasurement && (millis() - lastContinuousMeasurementTime) >= measurementIntervalMs) {
    if (takeMeasurementFn) takeMeasurementFn();
    lastContinuousMeasurementTime = millis();
  }
}

void SDI12Server::processCommand(const String &input) {
  if (input == "?") return sendLine(String(sensorAddress));
  if (input.length() == 0) return;
  if (input.charAt(0) != sensorAddress && input.charAt(0) != '?') return;

  char cmd = input.charAt(1);
  int len = input.length();

  if (len == 1) return sendLine(String(sensorAddress)); // a!

  if (cmd == 'A' && len == 3 && isalnum(input.charAt(2))) { // aAb!
    sensorAddress = input.charAt(2);
    sendLine(String(sensorAddress));
  } else if (cmd == 'I' && len == 2) { // aI!
    sendLine(String(sensorAddress) + "14ENG20009123456789");
  } else if (cmd == 'M' && len == 2) { // aM!
    continuousMeasurement = false;
    continuousMeasurementType = -1;
    measurementRequested = true;
    measurementComplete = false;
    measurementTime = millis() + 3000;
    sendLine(String(sensorAddress) + "003" + String(availableValues));
  } else if ((cmd == 'D' || cmd == 'R') && len == 3 && isdigit(input.charAt(2))) {
    int idx = input.charAt(2) - '0';
    if (cmd == 'R') {
      continuousMeasurement = true;
      continuousMeasurementType = idx;
      if (takeMeasurementFn) takeMeasurementFn();
      measurementComplete = true;
      lastContinuousMeasurementTime = millis();
    } else {
      if (measurementRequested && !measurementComplete) {
        if (millis() >= measurementTime) {
          if (takeMeasurementFn) takeMeasurementFn();
          measurementComplete = true;
        } else return sendLine(String(sensorAddress));
      } else if (!measurementComplete) {
        return sendLine(String(sensorAddress));
      }
      if (idx >= availableValues && idx != 5) {
        measurementRequested = false;
        measurementComplete = false;
      }
    }
    sendMeasurementData(idx);
  } else {
    sendLine(String(sensorAddress));
  }
}

void SDI12Server::sendMeasurementData(int idx) {
  extern float temperature, humidity, pressure, gasResistance, lightIntensity;
  String response = String(sensorAddress);
  if (idx <= 4) {
    float values[] = {temperature, humidity, pressure, gasResistance, lightIntensity};
    response += "+" + String(values[idx], 2);
  } else if (idx == 5) {
    response += "+" + String(temperature, 2) + "+" + String(humidity, 2) +
                "+" + String(pressure, 2) + "+" + String(gasResistance, 2) +
                "+" + String(lightIntensity, 2);
  }
  sendLine(response);
}

void SDI12Server::sendLine(const String &message) {
  digitalWrite(diroPin, LOW);  // Transmit
  delay(100);
  Serial1.print(message + String("\r\n"));
  Serial1.flush();
  Serial1.end();
  Serial1.begin(1200, SERIAL_7E1);
  digitalWrite(diroPin, HIGH); // Receive
}


