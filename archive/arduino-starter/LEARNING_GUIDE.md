# Smart Backpack programming guide

You write the prototype firmware. Use this guide for references and small tasks; the saved diagnostic programs are optional examples to consult when you want them.

## 1. What your environment does

VS Code is your editor. PlatformIO manages the compiler, framework, libraries, and upload. The Arduino framework provides hardware functions callable from C++.

`setup()` runs once after power-on or reset. `loop()` is called repeatedly afterward. This project starts with both empty so you can decide what to add.

Code belongs in `src/main.cpp` for now. Later, as features work, you can split them into `.cpp` files in `src` and headers in `include`. You do not need a large architecture before your first sensor reading.

## 2. Libraries available now

| Header / library | Purpose | How it is supplied |
| --- | --- | --- |
| `Arduino.h` | Serial output, timing, GPIO, Arduino entry points | ESP32 Arduino framework |
| `Wire.h` | I²C communication | ESP32 Arduino framework |
| `Adafruit_BME280.h` / Adafruit BME280 Library | BME280 initialization and compensated readings | `lib_deps` in `platformio.ini` |
| Adafruit Unified Sensor | Common sensor interface used by Adafruit libraries | `lib_deps` |
| Adafruit BusIO | Bus communication helpers used internally by the sensor library | `lib_deps` |

PlatformIO downloads the declared libraries when building. You generally call the BME280 library rather than BusIO directly. Adding a library to the configuration does not automatically initialize a sensor; your firmware does that.

## 3. Functions to learn first

These are reference expressions, not a complete program. `bme` represents an object you declare with type `Adafruit_BME280`.

| Expression | What it does / returns | Typical location |
| --- | --- | --- |
| `Serial.begin(115200)` | Initializes the serial interface | `setup()` |
| `Serial.println("your message")` | Prints text and a newline | Either function |
| `Serial.print(value)` | Prints a value without a newline | Either function |
| `Wire.begin(8, 9)` | Starts I²C with SDA on GPIO8, SCL on GPIO9; returns success as `bool` | `setup()`, before sensor initialization |
| `bme.begin(0x77, &Wire)` | Initializes the sensor; returns `true` on success | `setup()`; check its result |
| `bme.readTemperature()` | Returns temperature as `float`, in °C | Only after successful initialization |
| `bme.readHumidity()` | Returns relative humidity as `float`, in % | Only after successful initialization |
| `bme.readPressure()` | Returns pressure as `float`, in Pa | Only after successful initialization |
| `delay(1000)` | Pauses execution for about 1000 ms | Useful for your first simple exercise |
| `millis()` | Returns elapsed milliseconds as an unsigned integer | Later: schedule tasks without pausing everything |

Convert pressure from Pa to hPa by dividing by `100.0f`. Convert °C to °F using `C * 1.8f + 32.0f`. Local station pressure can differ from a weather app's sea-level-adjusted pressure.

The Adafruit breakout defaults to address `0x77`; grounding SDO selects `0x76`. With the wiring below and no address modification, start with `0x77`. `&Wire` passes the address of the I²C bus object to the library; it is ordinary C++ pointer syntax.

### Recorded wiring

| Adafruit BME280 | ESP32 |
| --- | --- |
| VIN | 3V3 |
| GND | G / GND |
| SDI (SDA) | GPIO8 |
| SCK (SCL) | GPIO9 |
| 3Vo, SDO, CS | Unconnected |

Disconnect USB before changing wiring. Use printed GPIO labels, not physical pin positions. Breakout header pins must be soldered; the side connectors provide another connection option with suitable cables.

## 4. References and when to use them

| Reference | What to look up |
| --- | --- |
| [Adafruit breakout pinout](https://learn.adafruit.com/adafruit-bme280-humidity-barometric-pressure-temperature-sensor-breakout/pinouts) | Wiring, VIN versus regulator output, I²C address |
| [Adafruit BME280 function reference](https://adafruit.github.io/Adafruit_BME280_Library/html/class_adafruit___b_m_e280.html) | Parameters, return types, reading functions, sampling options |
| [Adafruit wiring and test guide](https://learn.adafruit.com/adafruit-bme280-humidity-barometric-pressure-temperature-sensor-breakout/arduino-test) | Optional worked example; board-specific Arduino UNO pins differ from yours |
| [Bosch BME280 datasheet (PDF)](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bme280-ds002.pdf) | Sensor accuracy, limits, measurement modes, power consumption, registers |
| [ESP32 Arduino I²C API](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/i2c.html) | `Wire`, pin selection, bus speed, timeouts |
| [Arduino language reference](https://docs.arduino.cc/language-reference/) | `setup`, `loop`, `Serial`, `delay`, `millis`, GPIO |
| [ESP32-S3-WROOM-2 datasheet (PDF)](https://documentation.espressif.com/esp32-s3-wroom-2_datasheet_en.pdf) | Module pin definitions, electrical limits, memory variants |
| [PlatformIO VS Code documentation](https://docs.platformio.org/en/latest/integration/ide/vscode.html) | Build, upload, libraries, serial monitor |

Use the Adafruit guide for your breakout board's wiring and the Bosch datasheet for the sensor chip's specifications. The module datasheet describes module pins; your development board's header layout also needs its own exact board pinout. Confirm the full board model before relying on physical positions.

The project pins PlatformIO's ESP32 platform to 6.12.0 (Arduino-ESP32 2.0.17). Online `latest` API documentation can describe newer framework versions; check the installed header or versioned source if an API differs. No toolchain update is needed to begin these exercises.

## 5. Your first milestones

1. Initialize serial output and print a message once from `setup()`. Build, upload, and check it in the monitor. Reset to see it again.
2. Print a second message repeatedly from `loop()` with a pause between prints. Explain why it repeats and the first message does not.
3. Include the I²C and BME280 headers, declare a sensor object, and initialize the bus and sensor. Print whether initialization succeeded. Do not read the sensor when initialization fails.
4. Read temperature into a variable and print it with a unit.
5. Add humidity and pressure. Keep units explicit and check for invalid readings.
6. Replace the pause with scheduling based on `millis()`. Use unsigned subtraction to compare elapsed time, so timer rollover works.
7. Add one confirmed hardware component at a time. For each, identify its model, wiring, library, initialization, read functions, units, and failure behavior before integrating it.

For help, share your current code and what you expected versus what happened. We can start with a hint, then explain the relevant function, and review your implementation before moving on.

## 6. Later prototype work

Once individual sensors work, organize readings, compute steps/distance/calories as separate tasks, and add display or phone communication. Power management and sensor sampling rates matter for battery life; inspect sensor sleep/forced modes after basic readings work.

Choose libraries for the remaining components after confirming their exact part numbers. A GPS receiver, heart-rate board, current monitor, and display can require different drivers depending on their chips and interfaces. Do not assume a library from a similar-looking board is compatible.
