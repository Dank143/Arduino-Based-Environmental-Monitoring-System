#include <Adafruit_Sensor.h>
#include <Adafruit_BME680.h>
#include <BH1750.h>
#include <Adafruit_GFX.h>    
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <SdFat.h>
#include <RTClib.h>
#include <OneWire.h>
#include <DueTimer.h>
#include "Sensors.h"
#include "DataLogger.h"
#include "EEPROMManager.h"
#include "SDI12Server.h"
#include "AlertSystem.h"

// TFT Display Pins 
#define TFT_CS    10
#define TFT_RST   6 
#define TFT_DC    7 
#define TFT_SCLK 13   
#define TFT_MOSI 11   

// Push Buttons 
#define PB1 2
#define PB2 3
#define PB3 4
#define PB4 5

// Buzzer Pin
#define BUZZER 50

// SDI-12 Communication Pin
#define DIRO 7

// Timer LED Pin
#define TIMER_LED 9

// OneWire Pin
#define ONEWIRE_PIN 8

// SD Card Pin
const uint8_t SD_CS_PIN = A3;

// Software SPI Pins
const uint8_t SOFT_MISO_PIN = 12;
const uint8_t SOFT_MOSI_PIN = 11;
const uint8_t SOFT_SCK_PIN  = 13;

// TFT Display
Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST);

// Sensors
Sensors sensors;
SensorReadings currentReadings;

// RTC Module
RTC_DS3231 rtc;

// OneWire EEPROM Manager
EEPROMManager eepromMgr(ONEWIRE_PIN);

// SD Card configuration
SdFs sd;
DataLogger logger(sd);
AlertSystem alertSystem(BUZZER, tft, logger, rtc);

// SdFat software SPI template
SoftSpiDriver<SOFT_MISO_PIN, SOFT_MOSI_PIN, SOFT_SCK_PIN> softSpi;

// SD configuration with software SPI
#define SD_CONFIG SdSpiConfig(SD_CS_PIN, SHARED_SPI, SD_SCK_MHZ(0), &softSpi)

// SDI-12 
String command;
SDI12Server sdi12(DIRO);
char sensorAddress = '0';  // Default address is 0 as required
String deviceIdentification = "allccccccccmmmmmmvvvxxx";

// Measurement control variables
bool measurementRequested = false;
unsigned long measurementTime = 0;
bool measurementComplete = false;
int availableValues = 5; // Number of values our sensor provides (temp, humidity, pressure, gas, light)
bool continuousMeasurement = false;
int continuousMeasurementType = -1;  // No continuous measurement
unsigned long lastContinuousMeasurementTime = 0;
const unsigned long measurementInterval = 1000;

// Current sensor readings
float temperature, humidity, pressure, gasResistance, lightIntensity;

// Historical data for graphs
#define GRAPH_POINTS 40
float tempHistory[GRAPH_POINTS] = {0};
float humidityHistory[GRAPH_POINTS] = {0};
float pressureHistory[GRAPH_POINTS] = {0};
float gasHistory[GRAPH_POINTS] = {0};
float lightHistory[GRAPH_POINTS] = {0};
int historyIndex = 0;

// Menu state enumeration
enum MenuState {
  MAIN_MENU,
  SENSORS_MENU,
  TEMPERATURE_MENU,
  HUMIDITY_MENU,
  PRESSURE_MENU,
  GAS_MENU,
  LIGHT_MENU,
  ALL_DATA_MENU,
  RTC_MENU,
  SAVE_DATA_MENU,
  HELP_MENU,
  SAVE_PERIOD_MENU  
};

// Menu index enumeration
enum MenuIndex {
  MU_MAIN,
  MU_SENSORS,
  MU_TEMP,
  MU_HUMIDITY,
  MU_PRESSURE,
  MU_GAS,
  MU_LIGHT,
  MU_ALL,
  MU_RTC,
  MU_SAVE,
  MU_HELP,
  MU_PERIOD
};

// Menu state variables
MenuState currentMenu = MAIN_MENU;
MenuIndex menuIndex = MU_MAIN;
int selectedOption = 0;
int mainMenuSelection = 0;
int sensorsMenuSelection = 0;

// Menu constants for sensor menus
const MenuState SENSOR_MENUS[] = {TEMPERATURE_MENU, HUMIDITY_MENU, PRESSURE_MENU, GAS_MENU, LIGHT_MENU, ALL_DATA_MENU};

// Menu display constants
#define ICON_SIZE 40
#define ICON_COLOR ST77XX_WHITE
#define MENU_BG ST77XX_BLUE

// Button state variables 
volatile bool buttonFlags[4] = {false, false, false, false}; // Flags for UP, DOWN, SELECT, BACK buttons
const unsigned long debounceDelay = 200; // Debounce time in milliseconds
volatile unsigned long lastInterruptTimes[4] = {0, 0, 0, 0}; // Last interrupt time for each button

// Timer state variables
int timer_state = LOW;

// Screen refresh timer variables
volatile bool refreshScreen = false;
volatile unsigned long lastRefreshTime = 0;
const unsigned long refreshInterval = 6900000; // 6.9 seconds in microseconds

// Priority variables for interrupt handling
volatile bool screenRefreshPending = false;
volatile bool isRefreshing = false;
volatile bool ledBlinkPending = false;
const int ISR_ALERT_PRIORITY = 0;   // Highest priority
const int ISR_BUTTON_PRIORITY = 1;  // 2nd Highest priority
const int ISR_LED_PRIORITY = 2;     // 2nd Lowest priority
const int ISR_SCREEN_PRIORITY = 3;  // Lowest priority

// Alert threshold structure
struct alertThresholds {
  float tempHigh = 35.0; // °C
  float humidityLow = 25.0; // %
  float gasHigh = 5000.0; // KOhms - potential smoke detection
};
alertThresholds thresholds;

// Alert state variables
volatile bool criticalAlertActive = false;
volatile int alertLevel = 0; // 0 = none, 1 = yellow (1-3 params), 2 = red (4-5 params)
volatile bool alertFlashState = false;
volatile unsigned long lastAlertFlash = 0;
const unsigned long alertFlashInterval = 1000; // 1 second in microseconds

// Alert control variables
volatile bool alertSystemEnabled = true;
volatile unsigned long alertDisableTime = 0;
const unsigned long alertDisableDuration = 300000; // 5 minute interval

// Alert timer variables
volatile bool alertTimerRunning = false;
volatile bool alertCheckPending = false;

// Alert colors
#define ALERT_YELLOW  ST77XX_YELLOW // Yellow for warning
#define ALERT_RED ST77XX_RED // Red for critical

// Buzzer control
volatile bool buzzerActive = false;
volatile bool buzzerState = false;
volatile unsigned long lastBuzzerToggle = 0;
volatile unsigned long buzzerOnDuration = 200; // set to 0??
volatile unsigned long buzzerOffDuration = 800;

// Auto-save configuration
bool autoSaveEnabled = false;
int startHour = 17, startMinute = 50, startSecond = 0;
int endHour = 17, endMinute = 55, endSecond = 0;
int selectedTimeField = 0; // 0-2 for start time (H:M:S), 3-5 for end time (H:M:S)
unsigned long lastAutoSaveTime = 0;
const unsigned long autoSaveInterval = 10000; // Save every 10 seconds when in the configured period

// Watchdog Configuration
#define WDT_KEY (0xA5)  // Security key needed for watchdog operations
void watchdogSetup(void){ }

// DS28E07 EEPROM chip address
byte addr[] = {0x2D, 0xDA , 0xC9 , 0x67 , 0x40 , 0x0 , 0x0 , 0x2A}; // Insert the Address of EEPROM value 

// Alert timer interrupt handler (called by Timer2)
void alertTimerISR() {
  if (alertTimerRunning) { // Set flag if timer is running
    alertCheckPending = true;
  }
}

// Button interrupt handlers
void isr_handler(int buttonIndex) {
  unsigned long interruptTime = millis();
  if (interruptTime - lastInterruptTimes[buttonIndex] > debounceDelay) {
    buttonFlags[buttonIndex] = true;
    lastInterruptTimes[buttonIndex] = interruptTime;
  }
}

void isr_up() { isr_handler(0); }
void isr_down() { isr_handler(1); }
void isr_select() { isr_handler(2); }
void isr_back() { isr_handler(3); }

// Timer interrupt handlers
void timerBlink() {
  // Set the flag instead of directly changing the LED state
  ledBlinkPending = true;
}

void screenRefresh() {
  // Set the flag instead of directly refreshing the screen
  screenRefreshPending = true;
}

// Utility functions
void safeScreenRefresh() {
  resetWatchdog(); // Reset WDT during long operations
  if (isRefreshing) return;  // Prevent re-entrance
  
  isRefreshing = true;
  refreshCurrentScreen();
  isRefreshing = false;
}

void processPendingInterrupts() {
  // Process alert system (highest priority)
  alertSystem.process(buttonFlags[2], temperature, humidity, gasResistance);

  // Process LED blink (medium priority)
  if (ledBlinkPending) {
    timer_state = !timer_state;
    digitalWrite(TIMER_LED, timer_state);
    ledBlinkPending = false;
  }
  
  // Process screen refresh (lowest priority)
  if (screenRefreshPending && !isRefreshing && !criticalAlertActive) {
    safeScreenRefresh();
    screenRefreshPending = false;
    lastRefreshTime = micros();
  }
}

void setup() {
  // Arduino IDE Serial Monitor
  Serial.begin(9600);
  
  // Initialize timer LED
  pinMode(TIMER_LED, OUTPUT);

  // Initialize buttons
  pinMode(PB1, INPUT_PULLUP);  // Up
  pinMode(PB2, INPUT_PULLUP);  // Down
  pinMode(PB3, INPUT_PULLUP);  // Select
  pinMode(PB4, INPUT_PULLUP);  // Back

  // Initialise buzzer
  pinMode(BUZZER, OUTPUT);

  // Set interrupt priorities (highest number = highest priority)
  NVIC_SetPriority(PIOA_IRQn, ISR_BUTTON_PRIORITY);  // For button interrupts
  NVIC_SetPriority(TC0_IRQn, ISR_LED_PRIORITY);      // For Timer0 (LED blink)
  NVIC_SetPriority(TC1_IRQn, ISR_SCREEN_PRIORITY);   // For Timer1 (screen refresh)
  NVIC_SetPriority(TC2_IRQn, ISR_ALERT_PRIORITY);    // For Timer2 (alert system) 
  
  // Set up interrupts
  attachInterrupt(digitalPinToInterrupt(PB1), isr_up, FALLING);
  attachInterrupt(digitalPinToInterrupt(PB2), isr_down, FALLING);
  attachInterrupt(digitalPinToInterrupt(PB3), isr_select, FALLING);
  attachInterrupt(digitalPinToInterrupt(PB4), isr_back, FALLING);

  // Initialize timers
  Timer0.attachInterrupt(timerBlink);
  Timer0.start(1000000);

  Timer1.attachInterrupt(screenRefresh);
  Timer1.start(refreshInterval);
  
  Timer2.attachInterrupt(alertTimerISR);
  Timer2.start(2000000);
  alertTimerRunning = true;

  // Initialize TFT
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(3);
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(0, 5);
  tft.println("Initializing...");

  // Initialize SD card 
  Serial.print("Initializing SD card...");
  if (!sd.begin(SD_CONFIG)) {
    Serial.println("Card failed or not present");
    tft.println("SD Card failed");
    delay(2000);
  } else {
    Serial.println("SD card initialized.");
    tft.println("SD Card OK");
  }
  
  // Initialize RTC
  rtc.begin();
  rtc.adjust(DateTime(__DATE__, __TIME__));
  if (!rtc.begin()) {
    Serial.println("Couldn't find RTC");
    tft.println("RTC not found");
    delay(2000);
  } else {
    Serial.println("RTC initialized");
    tft.println("RTC OK");
  }

  // Initialize Sensors (BME680 + BH1750)
  auto sensorInit = sensors.begin(0x76, 0x23);
  if (sensorInit.bme680Found) {
    Serial.println("BME680 initialized");
    tft.println("BME680 OK");
  } else {
    Serial.println("Could not find a valid BME680 sensor");
    tft.println("BME680 not found");
    delay(2000);
  }
  if (sensorInit.bh1750Found) {
    Serial.println("BH1750 initialized");
    tft.println("BH1750 OK");
  } else {
    Serial.println("Could not find a valid BH1750 sensor");
    tft.println("BH1750 not found");
    delay(2000);
  }

  // Initialize SDI-12 
  sdi12.setAddress(sensorAddress);
  sdi12.setTakeMeasurement(takeMeasurement);
  sdi12.setAvailableValues(availableValues);
  sdi12.begin();
  Serial.println("SDI-12 Sensor initialized with address " + String(sdi12.getAddress()));
  tft.println("SDI-12 initialized");

  // Initialize EEPROM
  delay(2000);
  Serial.println("Reading from EEPROM");       
  String EEPROMString = readFromEEPROM(8);

  // Only extract the first character if the EEPROM contains valid data
  if (EEPROMString.length() > 0) {
    char storedAddress = EEPROMString.charAt(0);
    
    // Validate the address (should be alphanumeric)
    if (isalnum(storedAddress)) {
      sensorAddress = storedAddress;
      sdi12.setAddress(sensorAddress);
      Serial.println("Loaded address from EEPROM: " + String(sensorAddress));
    } else {
      Serial.println("Invalid address in EEPROM, using default: " + String(sensorAddress));
    }
  } else {
    Serial.println("No valid address found in EEPROM, using default: " + String(sensorAddress));
  }
  // Configure and enable watchdog timer
  WDT->WDT_MR = WDT_MR_WDD(0xFFF) |    // Maximum delta
              WDT_MR_WDFIEN |          // Trigger interrupt instead of reset
              WDT_MR_WDV(256 * 4);     // 4 second timeout (256Hz clock × 4 seconds)
  NVIC_EnableIRQ(WDT_IRQn);            // Enable watchdog interrupt
  uint32_t status = (RSTC->RSTC_SR & RSTC_SR_RSTTYP_Msk) >> RSTC_SR_RSTTYP_Pos /*8*/; // Get status from the last Reset
  Serial.print("RSTTYP = 0b"); Serial.println(status, BIN);  // Should be 0b010 after first watchdog reset
  Serial.println("Watchdog timer enabled with 4-second timeout");
  displayMainMenu();
}

void loop() {
  // Reset watchdog timer
  resetWatchdog();

  // while(true) { /* Watchdog test - infinite loop */ }

  if (measurementRequested && !measurementComplete) {
    if (millis() >= measurementTime) {
      takeMeasurement();
      measurementComplete = true;
    }
  }
  
  // Handle continuous measurements if enabled
  if (continuousMeasurement && (millis() - lastContinuousMeasurementTime) >= measurementInterval) {
    takeMeasurement();
    lastContinuousMeasurementTime = millis();
  }
  
  // Check if it's time to auto-save data
  checkAutoSave();

  // Process button flags
  processButtonFlags(); 

  // Process pending interrupt tasks
  processPendingInterrupts();

  // Handle SDI-12 communication
  sdi12.processInput();
  sdi12.tick();

  // Process alert system 
  // handled in processPendingInterrupts()
}

void drawClockIcon(int x, int y, bool isSelected = false) {
  uint16_t color = isSelected ? ST77XX_YELLOW : ICON_COLOR;
  int centerX = x + ICON_SIZE/2;
  int centerY = y + ICON_SIZE/2;
  int radius = ICON_SIZE/2 - 5;

  tft.drawCircle(centerX, centerY, radius, color);
  tft.fillCircle(centerX, centerY, 2, color);

  for (int i = 0; i < 12; i++) {
    float angle = i * 30 * PI / 180.0;
    int x1 = centerX + (radius - 2) * sin(angle);
    int y1 = centerY - (radius - 2) * cos(angle);
    int x2 = centerX + radius * sin(angle);
    int y2 = centerY - radius * cos(angle);
    tft.drawLine(x1, y1, x2, y2, color);
  }

  float hourAngle = 10 * 30 * PI / 180.0;
  tft.drawLine(centerX, centerY, 
              centerX + (radius * 0.5) * sin(hourAngle),
              centerY - (radius * 0.5) * cos(hourAngle), color);

  float minAngle = 2 * 30 * PI / 180.0;
  tft.drawLine(centerX, centerY, 
              centerX + (radius * 0.7) * sin(minAngle),
              centerY - (radius * 0.7) * cos(minAngle), color);
}

void drawIcon(bool isSelected = false) {
  const int xOffset = 0, yOffset = 52;
  uint16_t outline = isSelected ? ST77XX_YELLOW : ST7735_WHITE;

  // Bulb outline - vertical ranges
  int outlineData[][3] = {
    {107, 39, 42}, {108, 37, 38}, {108, 43, 44}, {109, 34, 36}, {109, 45, 47}, {110, 32, 33},
    {112, 51, 58}, {114, 62, 63}, {120, 62, 63}, {121, 50, 51}, {121, 59, 61}, {122, 51, 58},
    {123, 45, 47}, {124, 32, 33}, {124, 43, 44}, {125, 34, 36}, {125, 45, 47}, {126, 37, 38},
    {126, 43, 44}, {127, 39, 42}
  };
  
  for (auto &o : outlineData) {
    for (int y = o[1]; y <= o[2]; y++) tft.drawPixel(o[0] + xOffset, y + yOffset, outline);
  }

  // Single outline pixels
  int singleOutline[][2] = {
    {110, 48}, {111, 31}, {111, 49}, {112, 30}, {112, 49}, {113, 29}, {113, 50}, {113, 53},
    {113, 56}, {113, 59}, {113, 60}, {113, 61}, {114, 29}, {114, 53}, {114, 56}, {114, 59},
    {115, 28}, {115, 43}, {115, 48}, {115, 53}, {115, 56}, {115, 59}, {115, 64}, {116, 28},
    {116, 43}, {116, 47}, {116, 49}, {116, 52}, {116, 55}, {116, 58}, {116, 64}, {117, 28},
    {117, 44}, {117, 47}, {117, 49}, {117, 52}, {117, 55}, {117, 58}, {117, 65}, {118, 28},
    {118, 44}, {118, 46}, {118, 50}, {118, 52}, {118, 55}, {118, 58}, {118, 64}, {119, 28},
    {119, 44}, {119, 46}, {119, 50}, {119, 52}, {119, 55}, {119, 58}, {119, 64}, {120, 29},
    {120, 45}, {120, 51}, {120, 54}, {120, 57}, {121, 29}, {121, 54}, {121, 57}, {122, 30},
    {122, 49}, {123, 31}, {123, 49}, {124, 48}, {125, 49}
  };
  
  for (auto &p : singleOutline) {
    tft.drawPixel(p[0] + xOffset, p[1] + yOffset, outline);
  }
}

void selectAllIcon(bool isSelected = false) {
  uint16_t tick = isSelected ? ST77XX_YELLOW : ST7735_WHITE;
  int offsetX = -1, offsetY = -52;

  // Horizontal lines
  for (int x = 29; x <= 46; x++) {
    tft.drawPixel(x + offsetX, 89 + offsetY, tick);
    tft.drawPixel(x + offsetX, 91 + offsetY, tick);
    tft.drawPixel(x + offsetX, 114 + offsetY, tick);
    tft.drawPixel(x + offsetX, 116 + offsetY, tick);
  }
  for (int x = 42; x <= 58; x++) {
    tft.drawPixel(x + offsetX, 82 + offsetY, tick);
    tft.drawPixel(x + offsetX, 84 + offsetY, tick);
  }
  for (int x = 53; x <= 58; x++) {
    tft.drawPixel(x + offsetX, 107 + offsetY, tick);
    tft.drawPixel(x + offsetX, 109 + offsetY, tick);
  }

  // Complex patterns - remaining pixels
  int complexData[][3] = {
    {24, 93, 112} ,{25, 92, 92}, {25, 113, 113}, {26, 91, 91}, {26, 94, 111}, {26, 114, 114}, {27, 90, 90},
    {27, 93, 93}, {27, 112, 112}, {27, 115, 115}, {28, 89, 89}, {28, 92, 92}, {28, 113, 113},
    {28, 116, 116}, {29, 103, 104}, {30, 103, 105}, {31, 104, 106}, {32, 105, 107}, {33, 106, 108},
    {34, 107, 109}, {35, 108, 110}, {36, 86, 87}, {36, 107, 109}, {37, 85, 85}, {37, 105, 108},
    {38, 84, 84}, {38, 87, 87}, {38, 104, 106}, {39, 83, 83}, {39, 86, 86}, {39, 102, 105},
    {40, 82, 82}, {40, 85, 85}, {40, 101, 103}, {41, 82, 82}, {41, 85, 85}, {41, 99, 102},
    {42, 98, 100}, {43, 96, 99}, {44, 95, 97}, {45, 94, 96}, {46, 94, 95}, {47, 89, 89},
    {47, 92, 92}, {47, 113, 113}, {47, 116, 116}, {48, 90, 90}, {48, 93, 93}, {48, 112, 112},
    {48, 115, 115}, {49, 91, 91}, {49, 94, 111}, {49, 114, 114}, {50, 92, 92}, {50, 113, 113},
    {51, 93, 112}, {63, 86, 105}
  };
  
  for (auto &c : complexData) {
    for (int y = c[1]; y <= c[2]; y++) tft.drawPixel(c[0] + offsetX, y + offsetY, tick);
  }

  // Single pixels for complex parts
  int singlePixels[][2] = {
    {59, 82}, {59, 85}, {59, 106}, {59, 109}, {60, 83}, {60, 86}, {60, 105}, {60, 108},
    {61, 84}, {61, 87}, {61, 88}, {61, 89}, {61, 90}, {61, 91}, {61, 92}, {61, 93},
    {61, 94}, {61, 95}, {61, 96}, {61, 97}, {61, 98}, {61, 99}, {61, 100}, {61, 101},
    {61, 102}, {61, 103}, {61, 104}, {61, 107}, {62, 85}, {62, 106}
  };
  
  for (auto &p : singlePixels) {
    tft.drawPixel(p[0] + offsetX, p[1] + offsetY, tick);
  }
}

void SDCardIcon(bool isSelected = false) {
  uint16_t sd = isSelected ? ST77XX_YELLOW : ST7735_WHITE;
  int offsetX = -75, offsetY = 0;

  // Main outline
  for (int x = 106; x <= 129; x++) tft.drawPixel(x + offsetX, 116 + offsetY, sd);
  for (int x = 111; x <= 129; x++) tft.drawPixel(x + offsetX, 82 + offsetY, sd);

  // Vertical lines and ranges
  int verticalData[][3] = {
    {106, 87, 94}, {106, 97, 115}, {108, 87, 92}, {109, 87, 92}, {128, 90, 100}, 
    {129, 82, 90}, {129, 93, 94}, {129, 100, 115}
  };
  
  for (auto &v : verticalData) {
    for (int y = v[1]; y <= v[2]; y++) tft.drawPixel(v[0] + offsetX, y + offsetY, sd);
  }

  // Pattern sections
  int patternCols[] = {111, 112, 114, 115, 117, 118, 120, 121, 123, 124, 126, 127};
  for (int col : patternCols) {
    for (int y = 84; y <= 88; y++) tft.drawPixel(col + offsetX, y + offsetY, sd);
  }

  // SD text patterns
  int textData[][3] = {
    {115, 107, 109}, {115, 112, 113}, {116, 106, 110}, {116, 113, 114}, {117, 106, 107},
    {117, 109, 111}, {117, 113, 114}, {118, 106, 107}, {118, 109, 111}, {118, 113, 114},
    {119, 106, 107}, {119, 110, 114}, {122, 106, 114}, {123, 106, 114}, {125, 106, 108},
    {125, 112, 114}, {126, 107, 113}, {127, 108, 112}
  };
  
  for (auto &t : textData) {
    for (int y = t[1]; y <= t[2]; y++) tft.drawPixel(t[0] + offsetX, y + offsetY, sd);
  }

  // Single pixels
  int singleSD[][2] = {
    {107, 86}, {107, 94}, {107, 95}, {107, 96}, {107, 97}, {108, 85}, {109, 84}, {110, 83},
    {128, 82}, {124, 106}, {124, 107}, {124, 113}, {124, 114}, {120, 107}, {120, 108},
    {120, 111}, {120, 112}, {120, 113}
  };
  
  for (auto &p : singleSD) {
    tft.drawPixel(p[0] + offsetX, p[1] + offsetY, sd);
  }
}

void displayMainMenu() {
  tft.fillScreen(ST7735_BLACK); // Clear screen before drawing
  
  tft.setCursor(27, 4);
  tft.setTextColor(ST7735_CYAN);
  tft.setTextSize(2);
  tft.print("MAIN MENU");
  
  chosenOptionDraw(selectedOption);
}

void chosenOptionDraw(int selectedOption) {
  uint16_t colors[] = {
    (selectedOption == 0) ? ST77XX_YELLOW : ST77XX_WHITE,
    (selectedOption == 1) ? ST77XX_YELLOW : ST77XX_WHITE,
    (selectedOption == 2) ? ST77XX_YELLOW : ST77XX_WHITE,
    (selectedOption == 3) ? ST77XX_YELLOW : ST77XX_WHITE
  };
  
  // Set text size once
  tft.setTextSize(1);
  
  tft.drawRoundRect(10, 25, 65, 44, 5, colors[0]);
  selectAllIcon(selectedOption == 0);
  tft.setCursor(10, 70);
  tft.setTextColor(colors[0] == ST77XX_YELLOW ? ST77XX_YELLOW : ST7735_CYAN);
  tft.print("All sensors");
  
  tft.drawRoundRect(85, 25, 65, 44, 5, colors[1]);
  drawClockIcon(98, 27, selectedOption == 1);
  tft.setCursor(109, 70);
  tft.setTextColor(colors[1] == ST77XX_YELLOW ? ST77XX_YELLOW : ST7735_CYAN);
  tft.print("RTC");
  
  tft.drawRoundRect(10, 80, 65, 40, 5, colors[2]);
  SDCardIcon(selectedOption == 2);
  tft.setCursor(12, 121);
  tft.setTextColor(colors[2] == ST77XX_YELLOW ? ST77XX_YELLOW : ST7735_CYAN);
  tft.print("Save to SD");
  
  tft.drawRoundRect(85, 80, 65, 40, 5, colors[3]);
  drawIcon(selectedOption == 3);
  tft.setCursor(105, 121);
  tft.setTextColor(colors[3] == ST77XX_YELLOW ? ST77XX_YELLOW : ST7735_CYAN);
  tft.print("Help");
}

void refreshCurrentScreen() {
  // Only refresh if not currently in the middle of a menu transition
  static unsigned long lastCallTime = 0;
  unsigned long currentTime = millis();
  
  // Debounce the refresh calls - don't allow refreshes too close together
  if (currentTime - lastCallTime < 500) {
    return;
  }
  lastCallTime = currentTime;
  
  // Disable interrupts during screen updates to prevent corruption
  noInterrupts();
  
  switch (currentMenu) {
    case TEMPERATURE_MENU:
      displayTemperatureMenu();
      break;
    case HUMIDITY_MENU:
      displayHumidityMenu();
      break;
    case PRESSURE_MENU:
      displayPressureMenu();
      break;
    case GAS_MENU:
      displayGasMenu();
      break;
    case LIGHT_MENU:
      displayLightMenu();
      break;
    case ALL_DATA_MENU:
      displayAllDataMenu();
      break;
    case RTC_MENU:
      displayRTCMenu();
      break;
    default:
      // Don't refresh other screens
      break;
  }
  
  // Re-enable interrupts
  interrupts();
}

void processButtonFlags() {
  const int buttonPins[] = {PB1, PB2, PB3, PB4};
  for (int i = 0; i < 4; i++) {
    if (buttonFlags[i]) {
      if (digitalRead(buttonPins[i]) == LOW) {
        switch (i) {
          case 0: navigateMenu(-1); break;
          case 1: navigateMenu(1); break;
          case 2: selectMenuOption(); break;
          case 3: goBack(); break;
        }
      }
      buttonFlags[i] = false;
      resetWatchdog(); // Reset watchdog during button handling
      delay(50);
    }
  }
}

void processSDI12Input() {
  resetWatchdog(); // Reset WDT during long operations
  int byte;
  //Receive SDI-12 over UART and then print to Serial Monitor
  if(Serial1.available()) {
    byte = Serial1.read();        // Reads incoming communication in bytes
    if (byte == 33) {             // If byte is command terminator (!)
      Serial.print("Received command: ");
      Serial.println(command + "!");
      processSDI12Command(command);
      command = "";               // Reset command string
    } else {
      if (byte != 0) {            // Do not add start bit (0)
        command += char(byte);    // Append byte to command string
      }
    }
  }
}

void writeToEEPROM(String data) {
  eepromMgr.writeString(data);
}

String readFromEEPROM(int length) {
  return eepromMgr.readString(length);
}

void navigateSensorMenus(int direction) {
  sensorsMenuSelection = (sensorsMenuSelection + direction + 6) % 6;
  selectedOption = sensorsMenuSelection;
  currentMenu = SENSOR_MENUS[sensorsMenuSelection];
  
  // Call appropriate display function based on selection
  switch (sensorsMenuSelection) {
    case 0: displayTemperatureMenu(); break;
    case 1: displayHumidityMenu(); break;
    case 2: displayPressureMenu(); break;
    case 3: displayGasMenu(); break;
    case 4: displayLightMenu(); break;
    case 5: displayAllDataMenu(); break;
  }
  resetRefreshTimer();
}

void navigateMenu(int direction) {
  switch (currentMenu) {
    case MAIN_MENU:
      selectedOption = (selectedOption + direction + 4) % 4; 
      chosenOptionDraw(selectedOption);
      break;
    case SENSORS_MENU:
      selectedOption = (selectedOption + direction + 6) % 6;
      displaySensorsMenu();
      break;
    case TEMPERATURE_MENU:
    case HUMIDITY_MENU:
    case PRESSURE_MENU:
    case GAS_MENU:
    case LIGHT_MENU:
    case ALL_DATA_MENU:
      navigateSensorMenus(direction);
      break;
    case RTC_MENU:
    case SAVE_DATA_MENU:
    case HELP_MENU:
      break;
    case SAVE_PERIOD_MENU:
      switch (selectedTimeField) { 
        // PB3 decrease time, PB4 increase time
        case 0: startHour = (startHour - direction + 24) % 24; break;
        case 1: startMinute = (startMinute - direction + 60) % 60; break;
        case 2: startSecond = (startSecond - direction + 60) % 60; break;
        case 3: endHour = (endHour - direction + 24) % 24; break;
        case 4: endMinute = (endMinute - direction + 60) % 60; break;
        case 5: endSecond = (endSecond - direction + 60) % 60; break;
        case 6: autoSaveEnabled = !autoSaveEnabled; break;
      }
      displaySavePeriodMenu();
      break;
  }
}

void showSaveConfirmation(const char* msg1, const char* msg2) {
  tft.fillRect(30, 50, 100, 40, ST77XX_BLUE);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(1);
  tft.setCursor(35, 60);
  tft.println(msg1);
  tft.setCursor(35, 75);
  tft.println(msg2);
  delay(1000);
}

void selectMenuOption() {
  resetWatchdog();
  switch (currentMenu) {
    case MAIN_MENU:
      mainMenuSelection = selectedOption;
      switch (selectedOption) {
        case 0: currentMenu = SENSORS_MENU; displaySensorsMenu(); break;
        case 1: currentMenu = RTC_MENU; displayRTCMenu(); resetRefreshTimer(); break;
        case 2: currentMenu = SAVE_PERIOD_MENU; selectedTimeField = 0; displaySavePeriodMenu(); break;
        case 3: currentMenu = HELP_MENU; displayHelpMenu(); break;
      }
      break;

    case SAVE_PERIOD_MENU:
      autoSaveEnabled = !autoSaveEnabled;
      if (autoSaveEnabled) {
        showSaveConfirmation("Saved! Autosave", "is enabled");
      } else {
        showSaveConfirmation("Saved! Autosave", "is disabled");
      }
      displaySavePeriodMenu();
      break;

    case TEMPERATURE_MENU:
    case HUMIDITY_MENU:
    case PRESSURE_MENU:
    case GAS_MENU:
    case LIGHT_MENU:
      break;
      
    case ALL_DATA_MENU:
      Timer1.stop();
      takeMeasurement();
      saveDataToSD();
      showSaveConfirmation("Data Saved", "to SENSOR.CSV");
      displayAllDataMenu();
      resetRefreshTimer();
      break;
      
    case RTC_MENU:
      displayRTCMenu();
      resetRefreshTimer();
      break;

    case SENSORS_MENU:
      sensorsMenuSelection = selectedOption;
      if (selectedOption < 6) {
        currentMenu = SENSOR_MENUS[selectedOption];
        switch (selectedOption) {
          case 0: displayTemperatureMenu(); break;
          case 1: displayHumidityMenu(); break;
          case 2: displayPressureMenu(); break;
          case 3: displayGasMenu(); break;
          case 4: displayLightMenu(); break;
          case 5: displayAllDataMenu(); break;
        }
        resetRefreshTimer();
      }
      break;

    case HELP_MENU:
      displayHelpMenu();
      break;
  }
}

void goBack() {
  resetWatchdog();
  switch (currentMenu) {
    case MAIN_MENU:
      break;
    case SENSORS_MENU:
      currentMenu = MAIN_MENU;
      selectedOption = mainMenuSelection;
      displayMainMenu();
      break;
    case TEMPERATURE_MENU:
    case HUMIDITY_MENU:
    case PRESSURE_MENU:
    case GAS_MENU:
    case LIGHT_MENU:
    case ALL_DATA_MENU:
      currentMenu = SENSORS_MENU;
      selectedOption = sensorsMenuSelection;
      displaySensorsMenu();
      break;
    case RTC_MENU:
    case SAVE_DATA_MENU:
    case HELP_MENU:
      currentMenu = MAIN_MENU;
      selectedOption = mainMenuSelection;
      displayMainMenu();
      break;
    case SAVE_PERIOD_MENU:
      if (selectedTimeField < 6) {
        selectedTimeField = (selectedTimeField + 1) % 7;
        displaySavePeriodMenu();
      } else {
        currentMenu = MAIN_MENU;
        selectedOption = mainMenuSelection;
        displayMainMenu();
      }
      break;
  }
}

void resetRefreshTimer() {
  lastRefreshTime = micros();  
  refreshScreen = false;       
  Timer1.stop();               
  Timer1.start(refreshInterval); 
}

void checkAutoSave() {
  if (!autoSaveEnabled) return;
  
  // Get current time
  DateTime now = rtc.now();
  int currentHour = now.hour();
  int currentMinute = now.minute();
  int currentSecond = now.second();
  
  // Convert all times to seconds for easier comparison
  long currentTimeSeconds = currentHour * 3600 + currentMinute * 60 + currentSecond;
  long startTimeSeconds = startHour * 3600 + startMinute * 60 + startSecond;
  long endTimeSeconds = endHour * 3600 + endMinute * 60 + endSecond;
  
  // Check if current time is within the specified period
  bool isWithinSavePeriod = false;
  
  // Handle the case where end time is earlier than start time (spans midnight)
  if (endTimeSeconds < startTimeSeconds) {
    isWithinSavePeriod = (currentTimeSeconds >= startTimeSeconds || currentTimeSeconds <= endTimeSeconds);
  } else {
    isWithinSavePeriod = (currentTimeSeconds >= startTimeSeconds && currentTimeSeconds <= endTimeSeconds);
  }
  
  // If we're within the save period and enough time has passed since last save, save data
  if (isWithinSavePeriod && (millis() - lastAutoSaveTime >= autoSaveInterval)) {
    takeMeasurement();
    saveDataToSD();
    lastAutoSaveTime = millis();
    
    // Log that auto-save happened (only to Serial, not to display to avoid interrupting UI)
    Serial.print("Auto-save performed at ");
    Serial.print(currentHour);
    Serial.print(":");
    Serial.print(currentMinute);
    Serial.print(":");
    Serial.println(currentSecond);
  }
}

void updateSensorHistory() {
  // Update the history arrays with the current readings
  tempHistory[historyIndex] = temperature;
  humidityHistory[historyIndex] = humidity;
  pressureHistory[historyIndex] = pressure;
  gasHistory[historyIndex] = gasResistance;
  lightHistory[historyIndex] = lightIntensity;
  
  // Update index for next time
  historyIndex = (historyIndex + 1) % GRAPH_POINTS;
}

void displaySensorsMenu() {
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(2);
  tft.setCursor(10, 10);
  tft.setTextColor(ST77XX_CYAN);
  tft.println("MEASUREMENTS");
  
  tft.setTextSize(1);
  tft.setCursor(10, 35);
  tft.setTextColor(selectedOption == 0 ? ST77XX_YELLOW : ST77XX_WHITE);
  tft.println("1. Temperature (C)");
  
  tft.setCursor(10, 50);
  tft.setTextColor(selectedOption == 1 ? ST77XX_YELLOW : ST77XX_WHITE);
  tft.println("2. Humidity (%)");
  
  tft.setCursor(10, 65);
  tft.setTextColor(selectedOption == 2 ? ST77XX_YELLOW : ST77XX_WHITE);
  tft.println("3. Pressure (hPa)");
  
  tft.setCursor(10, 80);
  tft.setTextColor(selectedOption == 3 ? ST77XX_YELLOW : ST77XX_WHITE);
  tft.println("4. Gas (KOhms)");
  
  tft.setCursor(10, 95);
  tft.setTextColor(selectedOption == 4 ? ST77XX_YELLOW : ST77XX_WHITE);
  tft.println("5. Light intensity (Lx)");
  
  tft.setCursor(10, 110);
  tft.setTextColor(selectedOption == 5 ? ST77XX_YELLOW : ST77XX_WHITE);
  tft.println("6. All data");
  
  // Button legend
  tft.setCursor(10, 130);
  tft.setTextColor(ST77XX_GREEN);
  tft.print("SELECT: Choose");
  tft.setCursor(125, 130);
  tft.print("BACK");
}

void drawLineGraph(float history[], int size, float minVal, float maxVal, int x, int y, int width, int height, uint16_t color, int interval) {
  // Set text settings for graph and labels
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);

  // Set position and width
  x = 40;
  width = 100;

  // Draw graph frame
  tft.drawRect(x, y, width, height, ST77XX_WHITE);

  // Axes
  tft.drawFastHLine(x, y + height - 1, width, ST77XX_WHITE); // X axis
  tft.drawFastVLine(x, y, height, ST77XX_WHITE);             // Y axis

  // Y-axis ticks and labels
  int numIntervals = (maxVal - minVal) / interval;
  for (int i = 0; i <= numIntervals; i++) {
    float value = minVal + i * interval;
    int yPos = y + height - 1 - (height - 2) * i / numIntervals;

    tft.drawFastHLine(x - 3, yPos, 3, ST77XX_WHITE);

    String valueStr = String(int(value));
    tft.setCursor(x - 6 - valueStr.length() * 6, yPos - 3);
    tft.print(valueStr);
  }

  // Plot the line graph
  int currentIndex = historyIndex;

  int startIdx = 0;
  while (startIdx < size && history[(historyIndex + startIdx) % size] == 0) startIdx++;
  if (startIdx >= size) return;

  int firstValidIdx = (historyIndex + startIdx) % size;
  int prevX = x + 1;
  int prevY = map(constrain(history[firstValidIdx], minVal, maxVal), minVal, maxVal, y + height - 2, y + 1);

  for (int i = startIdx + 1; i < size; i++) {
    currentIndex = (historyIndex + i) % size;
    if (history[currentIndex] == 0) continue;

    int newX = x + 1 + map(i, 0, size - 1, 0, width - 3);
    int newY = map(constrain(history[currentIndex], minVal, maxVal), minVal, maxVal, y + height - 2, y + 1);
    tft.drawLine(prevX, prevY, newX, newY, color);

    prevX = newX;
    prevY = newY;
  }
}

void timeAtBottom() {
  // Draw time at the bottom of the screen
  DateTime now = rtc.now();
  tft.setTextSize(1);
  tft.setCursor(65, 115);
  tft.setTextColor(ST77XX_WHITE);
  if (now.hour() < 10) tft.print('0');
  tft.print(now.hour());
  tft.print(':');
  if (now.minute() < 10) tft.print('0');
  tft.print(now.minute());
  tft.print(':');
  if (now.second() < 10) tft.print('0');
  tft.print(now.second());
}

void displaySensorMenu(const char* title, float value, const char* unit, float* history, 
                      uint16_t color, int minVal, int maxVal, int interval, int titleOffset = 35) {
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(2);
  tft.setCursor(titleOffset, 5);
  tft.setTextColor(ST77XX_CYAN);
  tft.println(title);
  
  // Display current value
  tft.setTextSize(2);
  tft.setCursor(title[0] == 'G' ? 20 : (title[0] == 'T' ? 50 : (title[0] == 'L' ? 35 : (title[0] == 'P' ? 25 : 45))), 25);
  tft.setTextColor(ST77XX_YELLOW);
  tft.print(value, 1);
  tft.println(unit);
  
  drawLineGraph(history, GRAPH_POINTS, minVal, maxVal, 10, 45, 140, 60, color, interval);
  timeAtBottom();
}

void displayTemperatureMenu() {
  displaySensorMenu("TEMPERATURE", temperature, " C", tempHistory, ST77XX_RED, 0, 50, 10, 15);
}

void displayHumidityMenu() {
  displaySensorMenu("HUMIDITY", humidity, " %", humidityHistory, ST77XX_CYAN, 0, 100, 20);
}

void displayPressureMenu() {
  displaySensorMenu("PRESSURE", pressure, " hPa", pressureHistory, ST77XX_MAGENTA, 0, 1500, 300);
}

void displayGasMenu() {
  displaySensorMenu("GAS", gasResistance, " KOhms", gasHistory, ST77XX_GREEN, 0, 100, 20, 65);
}

void displayLightMenu() {
  displaySensorMenu("LIGHT", lightIntensity, " Lx", lightHistory, ST77XX_YELLOW, 0, 2000, 500, 55);
}

void displayAllDataMenu() {
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(2);
  tft.setCursor(35, 5);
  tft.setTextColor(ST77XX_CYAN);
  tft.println("ALL DATA");
  
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  
  // Sensor data array for compact display
  const char* labels[] = {"Temp: ", "Humidity: ", "Pressure: ", "Gas: ", "Light: "};
  const char* units[] = {" C", " %", " hPa", " KOhms", " Lx"};
  float values[] = {temperature, humidity, pressure, gasResistance, lightIntensity};
  
  for (int i = 0; i < 5; i++) {
    tft.setCursor(10, 30 + i * 15);
    tft.print(labels[i]);
    tft.print(values[i], 1);
    tft.println(units[i]);
  }
  
  // Display current date and time
  DateTime now = rtc.now();
  tft.setCursor(10, 105);
  tft.print("Date: ");
  tft.print(now.year());
  tft.print('/');
  tft.print(now.month());
  tft.print('/');
  tft.print(now.day());
  
  displayTime(now, 10, 120, "Time: ");
}

void displayRTCMenu() {
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(2);
  tft.setCursor(10, 5);
  tft.setTextColor(ST77XX_CYAN);
  tft.println("CURRENT TIME");
  
  DateTime now = rtc.now();
  drawAnalogClock(now, 80, 60, 40);
  
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  
  // Display date
  tft.setCursor(52, 105);
  tft.print(now.day());
  tft.print('/');
  if (now.month() < 10) tft.print('0');
  tft.print(now.month());
  tft.print('/');
  tft.print(now.year());
  
  displayTime(now, 56, 120, "");
}

// Helper function for time display
void displayTime(DateTime time, int x, int y, const char* prefix) {
  tft.setCursor(x, y);
  tft.print(prefix);
  if (time.hour() < 10) tft.print('0');
  tft.print(time.hour());
  tft.print(':');
  if (time.minute() < 10) tft.print('0');
  tft.print(time.minute());
  tft.print(':');
  if (time.second() < 10) tft.print('0');
  tft.print(time.second());
}

void drawAnalogClock(DateTime time, int centerX, int centerY, int radius) {
  radius = 35;
  tft.drawCircle(centerX, centerY, radius, ST77XX_WHITE);
  
  // Draw hour markers
  for (int h = 0; h < 12; h++) {
    float angle = h * 30 * PI / 180;
    int markerX = centerX + (radius - 2) * sin(angle);
    int markerY = centerY - (radius - 2) * cos(angle);
    
    if (h % 3 == 0) {
      tft.fillCircle(markerX, markerY, 2, ST77XX_YELLOW);
    } else {
      tft.drawPixel(markerX, markerY, ST77XX_WHITE);
    }
  }
  
  // Calculate hand angles and draw
  float angles[] = {
    ((time.hour() % 12) * 30 + time.minute() * 0.5) * PI / 180,  // hour
    time.minute() * 6 * PI / 180,                                  // minute
    time.second() * 6 * PI / 180                                   // second
  };
  
  float lengths[] = {radius * 0.5, radius * 0.7, radius * 0.8};
  uint16_t colors[] = {ST77XX_WHITE, ST77XX_GREEN, ST77XX_RED};
  
  for (int i = 0; i < 3; i++) {
    int handX = centerX + lengths[i] * sin(angles[i]);
    int handY = centerY - lengths[i] * cos(angles[i]);
    tft.drawLine(centerX, centerY, handX, handY, colors[i]);
  }
  
  tft.fillCircle(centerX, centerY, 3, ST77XX_WHITE);
}

void displayHelpMenu() {
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(2);
  tft.setCursor(20, 10);
  tft.setTextColor(ST77XX_CYAN);
  tft.println("HOW TO USE");
  
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  
  const char* buttons[] = {"PB1: Up", "PB2: Down", "PB3: Select", "PB4: Back"};
  for (int i = 0; i < 4; i++) {
    tft.setCursor(20, 40 + i * 20);
    tft.println(buttons[i]);
  }
}

void displaySavePeriodMenu() {
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(2);
  tft.setCursor(15, 5);
  tft.setTextColor(ST77XX_CYAN);
  tft.println("SAVE PERIOD");
  
  tft.setTextSize(1);
  
  // Auto save status
  tft.setCursor(10, 30);
  tft.setTextColor(ST77XX_WHITE);
  tft.println("Auto save: ");
  tft.setCursor(80, 30);
  tft.setTextColor(selectedTimeField == 6 ? ST77XX_YELLOW : (autoSaveEnabled ? ST77XX_GREEN : ST77XX_RED));
  tft.println(autoSaveEnabled ? "ON" : "OFF");
  
  // Time display function
  auto displayTimeRange = [&](const char* label, int hour, int minute, int second, int fieldOffset, int y) {
    tft.setCursor(10, y);
    tft.setTextColor(ST77XX_WHITE);
    tft.print(label);
    
    int times[] = {hour, minute, second};
    for (int i = 0; i < 3; i++) {
      tft.setTextColor(selectedTimeField == (fieldOffset + i) ? ST77XX_YELLOW : ST77XX_WHITE);
      if (times[i] < 10) tft.print("0");
      tft.print(times[i]);
      if (i < 2) {
        tft.setTextColor(ST77XX_WHITE);
        tft.print(":");
      }
    }
  };
  
  displayTimeRange("From: ", startHour, startMinute, startSecond, 0, 45);
  displayTimeRange("To:   ", endHour, endMinute, endSecond, 3, 60);
  
  // Status and button guide
  tft.setCursor(10, 75);
  tft.setTextColor(ST77XX_WHITE);
  tft.println(autoSaveEnabled ? "Auto save is active" : "Auto save is disabled");
  
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(5, 100);
  tft.println("PB1: -  PB2: +  PB3: Save");
  tft.setCursor(5, 115);
  tft.println("PB4: Next Field/Back");
}

void saveDataToSD() {
  resetWatchdog();
  takeMeasurement(); // Take fresh data
  
  DateTime now = rtc.now();
  SensorReadings toWrite{temperature, humidity, pressure, gasResistance, lightIntensity};
  if (logger.appendSensorData(now, toWrite)) {
    Serial.println("Data saved to SD card");
  } else {
    Serial.println("Error writing SENSOR.CSV");
  }
}

void takeMeasurement() {
  resetWatchdog(); // Reset WDT during long operations
  if (!sensors.read(currentReadings)) {
    Serial.println("Failed to perform BME680 reading");
    return;
  }
  temperature = currentReadings.temperature; 
  humidity = currentReadings.humidity;
  pressure = currentReadings.pressure;
  gasResistance = currentReadings.gasResistance;
  lightIntensity = currentReadings.lightIntensity;
  
  // Update sensor history
  updateSensorHistory();
  
  Serial.println("Measurement taken:");
  Serial.print("Temperature: "); Serial.print(temperature); Serial.println(" *C");
  Serial.print("Humidity: "); Serial.print(humidity); Serial.println(" %");
  Serial.print("Pressure: "); Serial.print(pressure); Serial.println(" hPa");
  Serial.print("Gas: "); Serial.print(gasResistance); Serial.println(" KOhms");
  Serial.print("Light: "); Serial.print(lightIntensity); Serial.println(" lx");
}

int checkCriticalThresholds() {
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
    Serial.println("FIRE RISK ALERT: " + String(exceededCount) + " indicator(s) - " + alertMsg);
    saveCriticalAlert(exceededCount, alertMsg);
  }
  return exceededCount;
}

void processAlertSystem() {
  // Handle SELECT button alert acknowledgment
  if (buttonFlags[2] && criticalAlertActive) {
    criticalAlertActive = false;
    alertLevel = 0;
    alertTimerRunning = false;
    digitalWrite(BUZZER, LOW);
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
    
    currentMenu = MAIN_MENU;
    selectedOption = mainMenuSelection;
    displayMainMenu();
    buttonFlags[2] = false;
    return;
  }
  
  // Re-enable alert system after timeout
  if (!alertSystemEnabled && millis() - alertDisableTime >= alertDisableDuration) {
    alertSystemEnabled = true;
    alertTimerRunning = true;
    Serial.println("Alert system re-enabled");
  }
  
  // Process buzzer timing
  if (criticalAlertActive && buzzerActive) {
    unsigned long currentTime = millis();
    if (buzzerState && currentTime - lastBuzzerToggle >= buzzerOnDuration) {
      digitalWrite(BUZZER, LOW);
      buzzerState = false;
      lastBuzzerToggle = currentTime;
    } else if (!buzzerState && currentTime - lastBuzzerToggle >= buzzerOffDuration) {
      digitalWrite(BUZZER, HIGH);
      buzzerState = true;
      lastBuzzerToggle = currentTime;
    }
  } else if (buzzerActive) {
    digitalWrite(BUZZER, LOW);
    buzzerActive = buzzerState = false;
  }

  // Check thresholds and update alert level
  if (alertCheckPending && alertSystemEnabled && alertTimerRunning) {
    alertCheckPending = false;
    int exceededCount = checkCriticalThresholds();

    if (exceededCount == 0) {
      if (criticalAlertActive) {
        criticalAlertActive = false;
        alertLevel = 0;
        digitalWrite(BUZZER, LOW);
        buzzerActive = buzzerState = false;
        refreshCurrentScreen();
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
      uint16_t color = (alertLevel == 1) ? ALERT_YELLOW : ALERT_RED;
      String text = (alertLevel == 1) ? "WARNING" : "CRITICAL";
      String desc = (alertLevel == 1) ? "Potential fire hazard" : "Fire detected!";
      
      tft.fillScreen(color);
      tft.setTextColor(ST77XX_BLACK);
      tft.setTextSize(3);
      tft.setCursor((alertLevel == 1) ? 19 : 10, 40);
      tft.println(text);
      
      tft.setTextSize(1);
      tft.setCursor((alertLevel == 1) ? 19 : 42, 70);
      tft.println(desc);
      
      // Show critical readings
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
    } else {
      refreshCurrentScreen();
    }
  }
  
  // Handle normal SELECT button menu operation
  if (buttonFlags[2] && !criticalAlertActive) {
    selectMenuOption();
    buttonFlags[2] = false;
  }
}

void saveCriticalAlert(int exceededCount, String alertMsg) {
  DateTime now = rtc.now();
  bool ok = logger.appendAlert(now, exceededCount, (alertLevel == 2),
                               temperature, humidity, gasResistance, alertMsg);
  if (ok) {
    Serial.println("Data alert saved to SD card");
  } else {
    Serial.println("Error writing ALERTS.CSV");
  }
}

void processSDI12Command(String input) {
  resetWatchdog();
  
  // Address Query ?!
  if (input == "?") return SDI12Send(String(sensorAddress));
  
  // Check command is for this sensor
  if (input.charAt(0) != sensorAddress && input.charAt(0) != '?') return;
  
  char cmd = input.charAt(1);
  int len = input.length();
  
  // Acknowledge Active a!
  if (len == 1) return SDI12Send(String(sensorAddress));
  
  // Change Address aAb!
  if (cmd == 'A' && len == 3 && isalnum(input.charAt(2))) {
    sensorAddress = input.charAt(2);
    SDI12Send(String(sensorAddress));
    Serial.print("Address changed to: "); Serial.println(sensorAddress);
    Serial.println("Writing to EEPROM");
    writeToEEPROM(String(sensorAddress));
  }
  // Send Identification aI!
  else if (cmd == 'I' && len == 2) {
    SDI12Send(String(sensorAddress) + "14ENG20009123456789");
  }
  // Start Measurement aM!
  else if (cmd == 'M' && len == 2) {
    continuousMeasurement = false;
    continuousMeasurementType = -1;
    measurementRequested = true;
    measurementComplete = false;
    measurementTime = millis() + 3000;
    SDI12Send(String(sensorAddress) + "003" + String(availableValues));
  }
  // Send Data aD0-9! or Continuous aR0-9!
  else if ((cmd == 'D' || cmd == 'R') && len == 3 && isdigit(input.charAt(2))) {
    int idx = input.charAt(2) - '0';
    
    if (cmd == 'R') {
      // Continuous measurement setup
      continuousMeasurement = true;
      continuousMeasurementType = idx;
      takeMeasurement();
      measurementComplete = true;
      lastContinuousMeasurementTime = millis();
    } else {
      // Data request handling
      if (measurementRequested && !measurementComplete) {
        if (millis() >= measurementTime) {
          takeMeasurement();
          measurementComplete = true;
        } else return SDI12Send(String(sensorAddress));
      } else if (!measurementComplete) {
        return SDI12Send(String(sensorAddress));
      }
      
      // Reset flags if sending last data
      if (idx >= availableValues && idx != 5) {
        measurementRequested = false;
        measurementComplete = false;
      }
    }
    
    sendMeasurementData(idx);
  }
  // Unknown command
  else SDI12Send(String(sensorAddress));
}

void sendMeasurementData(int idx) {
  String response = String(sensorAddress);
  
  if (idx <= 4) {
    float values[] = {temperature, humidity, pressure, gasResistance, lightIntensity};
    response += "+" + String(values[idx], 2);
  } else if (idx == 5) {
    response += "+" + String(temperature, 2) + "+" + String(humidity, 2) + 
               "+" + String(pressure, 2) + "+" + String(gasResistance, 2) + 
               "+" + String(lightIntensity, 2);
  }
  
  SDI12Send(response);
}

void SDI12Send(String message) {
  resetWatchdog();
  Serial.print("Sending: "); 
  Serial.println(message);
  
  digitalWrite(DIRO, LOW);  // Set to transmit mode
  delay(100);
  Serial1.print(message + String("\r\n"));
  Serial1.flush();    // Wait for print to finish
  Serial1.end();
  Serial1.begin(1200, SERIAL_7E1);
  digitalWrite(DIRO, HIGH);  // Return to receive mode
}

void resetWatchdog() {
  // Reset the watchdog timer
  WDT->WDT_CR = WDT_CR_KEY(WDT_KEY) | WDT_CR_WDRSTT;
}

void WDT_Handler(void) {
  // Clear status bit to acknowledge interrupt
  WDT->WDT_SR;

  Serial.println("Watchdog interrupt triggered!");
}