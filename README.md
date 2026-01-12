## Environmental Monitoring System (Arduino Due)

### Overview
An Arduino Due–based environmental monitor that:
- **Measures** temperature, humidity, pressure, gas resistance (BME680) and ambient light (BH1750)
- **Displays** data and history graphs on an ST7735 TFT
- **Keeps time** with a DS3231 RTC
- **Logs** readings to SD card as CSV, with configurable automatic save period
- **Emulates an SDI‑12 sensor**, supporting address, identification, measurement, and data commands
- **Alerts** on potential fire risk (high temperature, low humidity, high gas resistance), with buzzer and on-screen warning

The sketch is organized with small classes for clarity and testability:
- **Sensors**: BME680/BH1750 initialization and readings
- **DataLogger**: Append sensor and alert rows to `SENSOR.CSV` and `ALERTS.CSV`
- **EEPROMManager**: Persist SDI‑12 address on a DS28E07 OneWire EEPROM
- **SDI12Server**: SDI‑12 command parsing, response handling, and continuous reads
- **AlertSystem**: Threshold checks, buzzer timing, and alert display

## Hardware

### MCU
- Arduino Due (SAM3X8E, 3.3 V logic)
- Note: Use 3.3 V–compatible modules or level shifting where required.

### Sensors and Peripherals
- BME680 (I2C, default address 0x76)
- BH1750 (I2C, default address 0x23)
- DS3231 RTC (I2C)
- ST7735 TFT (SPI)
- microSD card (SPI, SdFat with software SPI driver)
- DS28E07 OneWire EEPROM (for SDI‑12 address persistence)
- 4x momentary push buttons (menu control)
- Buzzer (alert sounder)
- Status LED (timer blink)
- SDI‑12 electrical interface (requires appropriate transceiver/level shifting)

### Pinout (as defined in the sketch)
- **Buttons**
  - PB1 (Up): D2
  - PB2 (Down): D3
  - PB3 (Select): D4
  - PB4 (Back): D5
- **Buzzer**: D50
- **Timer LED**: D9
- **OneWire (DS28E07)**: D8
- **TFT ST7735 (SPI)**
  - CS: D10
  - RST: D6
  - DC: D7
  - SCLK: D13
  - MOSI: D11
- **SD Card (SdFat, software SPI)**
  - CS: A3
  - MISO: D12
  - MOSI: D11
  - SCK: D13
- **SDI‑12 interface**
  - DIRO (direction control): D7
  - UART: Serial1 (1200 baud, 7E1)

Important: The current definitions map both `TFT_DC` and `DIRO` to D7. This is a physical conflict and must be resolved in your wiring and/or code by assigning a different pin to one of them.

### Buses and Power
- I2C: Wire (SDA/SCL per Due)
- SPI: Shared lines for TFT and SD; SD uses SdFat Soft SPI driver
- Power: Ensure all modules are 3.3 V compatible. Do not drive 5 V logic into the Due.
- SDI‑12: The protocol requires specific electrical characteristics; use an appropriate SDI‑12 transceiver or interface board. `DIRO` controls transceiver direction, and Serial1 handles the 7E1 framing.

## Features
- Main menu with:
  - **All sensors** view (compact numeric readout)
  - **RTC clock** (analog + textual)
  - **Save to SD** (manual, uses `SENSOR.CSV`)
  - **Help**
- Sensors sub‑menu:
  - Temperature (°C), Humidity (%), Pressure (hPa), Gas (kΩ), Light (lx)
  - Simple line graph with last 40 points per metric
- Auto‑save schedule:
  - Configure start/end time window and ON/OFF in the UI
  - Saves every 10 seconds (configurable in code) when within window
- Alerts:
  - Defaults: temp > 35 °C, humidity < 25 %, gas > 5000 kΩ
  - On alert: screen flashes WARNING/CRITICAL, buzzer beeps
  - Press SELECT to acknowledge; system disables for 5 minutes then re‑enables
- Watchdog:
  - Due WDT configured for ~4 seconds; ISR prints message and continues
- SDI‑12 support:
  - Address query `?`
  - Acknowledge `a!`
  - Change address `aAb!`
  - Identification `aI!`
  - Start measurement `aM!` (3 s wait, returns “003n” where n = number of values)
  - Data `aD0…aD9!`
  - Continuous `aR0…aR9!` (1 s interval)

## File Logging
- `SENSOR.CSV` (header created if new):

```text
Date,Time,Temperature(C),Humidity(%),Pressure(hPa),Gas(KOhms),Light(lx)
```

- `ALERTS.CSV` (header created if new):

```text
Date,Time,ExceededParam,AlertLevel,Temperature(C),Humidity(%),Gas(KOhms)
```

## Project Structure
- `main.ino`: App entry, UI, menus, timers, and system orchestration
- `Sensors.h/.cpp`: BME680/BH1750 setup and reading
- `DataLogger.h/.cpp`: CSV append for readings and alerts (SdFat)
- `EEPROMManager.h/.cpp`: DS28E07 OneWire read/write for SDI‑12 address
- `SDI12Server.h/.cpp`: SDI‑12 protocol handling, Serial1 I/O
- `AlertSystem.h/.cpp`: Threshold checks, buzzer cadence, alert UI
- `libraries/`: Bundled third‑party libraries (Adafruit, SdFat, DueTimer, etc.)

## Required Libraries
You can use the bundled copies under `libraries/` or install via Library Manager:
- **Adafruit BME680 Library**
- **Adafruit Unified Sensor**
- **BH1750** (varies by author; the project includes one)
- **Adafruit GFX Library**
- **Adafruit ST7735 and ST7789 Library**
- **Adafruit BusIO** (dependency)
- **RTClib**
- **SdFat**
- **OneWire**
- **DueTimer** (for Arduino Due)

Ensure the libraries used at compile time match the APIs referenced in this project (the bundled versions are known‑working).

## Build and Upload (Arduino IDE)
1. Boards Manager: install “Arduino SAM Boards (32‑bits ARM Cortex‑M3)” for Arduino Due.
2. Select Board: Arduino Due (Programming Port).
3. Open `main.ino`.
4. Insert a FAT/FAT32 microSD card (optional for logging), then connect the Due via USB.
5. Verify/Compile, then Upload.

## Configuration and Use
- Buttons: PB1=Up, PB2=Down, PB3=Select, PB4=Back
- Auto‑save: UI → Save Period; toggle ON/OFF and set start/end times
- SDI‑12:
  - Default address is `'0'`
  - Change via command `aAb!` (where `a` is current address, `b` is new alphanumeric address)
  - The address is persisted in DS28E07 EEPROM
- Thresholds: see `AlertSystem.h` (`AlertThresholds`) for defaults; adjust as needed
- BME680 heater and oversampling: configured in `Sensors::begin()`

## Known Notes / Caveats
- **Pin conflict**: `TFT_DC` and `DIRO` are both set to D7; assign a different pin to one of them before wiring.
- **SDI‑12 electrical layer**: Requires a proper SDI‑12 transceiver/level shifter. The code toggles a direction pin and uses Serial1 at 1200 baud, 7E1, but hardware interfacing is still necessary.
- **Voltage levels**: Arduino Due is 3.3 V; ensure peripherals and breakout boards are 3.3 V–safe or use level shifters.
- **Timers**: Uses DueTimer (microseconds). If timing is changed, keep in mind screen update vs. alert refresh interactions.
- **CSV growth**: Files append indefinitely; manage card space as needed.

## Troubleshooting
- TFT blank or garbled:
  - Verify SPI wiring and that ST7735 variant matches (`INITR_BLACKTAB`)
  - Resolve any pin conflicts (see D7 note)
- SD card errors:
  - Use FAT/FAT32, check `SD_CS_PIN` (A3) and software SPI lines (D11/12/13)
  - Try a lower SPI speed if needed (SdFat config)
- No sensor readings:
  - Confirm I2C addresses: BME680 `0x76`, BH1750 `0x23`
  - Check I2C pull‑ups and voltage compatibility
- SDI‑12 not responding:
  - Verify transceiver wiring, `DIRO` operation, and 7E1 framing on Serial1
  - Check stored address in EEPROM; send `?` to discover


