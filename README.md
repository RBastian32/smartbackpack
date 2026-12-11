# Smart Backpack

Firmware for an ESP32-S3 that turns a backpack into a small sensing and security device. It reads its sensors, shows live readings on a color LCD, and sounds an alarm and drives a lock if someone moves the bag while it is armed.

I wrote this firmware for our senior design project; my teammates worked on other parts of the project. It is written in C++ on ESP-IDF 5.5 (no Arduino), and every sensor driver talks to its chip register by register, written from the datasheets.

## What it does

- **Environment:** temperature, humidity and pressure from a BME280, with the datasheet's compensation formulas.
- **Motion and heading:** accelerometer and gyroscope from an LSM6DSOX, magnetometer from a LIS3MDL.
- **Power:** bus voltage, current and power from an INA226 power monitor.
- **GPS:** a UART driver and an NMEA parser that checks each sentence's checksum and converts the position to decimal degrees.
- **Pulse:** samples a pulse sensor on the ADC at a fixed rate and finds heartbeats with a peak detector.
- **Display:** my own SPI driver for the 160x128 ST7735 LCD: init sequence, RGB565 rectangles, and scaled text.
- **Security:** arm the bag and it waits until it is held still, takes a baseline, then watches for movement. A shake or move latches the alarm (buzzer) and drives the lock actuator until it is reset.
- **Controls:** single keys over the USB console (`a` arm, `d` disarm, `n` next page, `p` read pulse) and the BOOT button.

Each sensor runs in its own FreeRTOS task, alongside a display task and the command handler.

## Parts list

| Part | What it does | Module |
|---|---|---|
| ESP32-S3-DevKitC-1 (ESP32-S3-WROOM-2) | Main controller | Espressif |
| BME280 | Temperature, humidity and pressure | Adafruit 2652 |
| LSM6DSOX + LIS3MDL | Accelerometer, gyroscope and magnetometer | Adafruit 4517 |
| INA226 | Supply voltage, current and power (0.01 ohm shunt) | |
| PA1616D GPS | Position over UART | Adafruit 5440 |
| PulseSensor | Analog heart-rate sensor | |
| ST7735R 1.8" TFT, 160x128 | Color display | Adafruit 358 |
| DRV8833 | H-bridge driving the lock motor | |
| DC lock motor | Locks and unlocks the bag | |
| SFM-27 | Active buzzer for the alarm | |

## Hardware

| Part | Interface | ESP32-S3 pins |
|---|---|---|
| BME280, LSM6DSOX, LIS3MDL, INA226 | I2C | SDA 8, SCL 9 |
| GPS module | UART1, 9600 baud | TX 18, RX 17 |
| Pulse sensor | ADC1 channel 0 | GPIO 1 |
| ST7735 LCD | SPI, 10 MHz | MOSI 11, SCLK 12, CS 10, DC 4, RST 5 |
| Alarm buzzer | GPIO | 7 |
| Lock actuator (H-bridge) | GPIO | IN1 6, IN2 21 |
| BOOT button | GPIO | 0 |

The board is an ESP32-S3-WROOM-2 module using its native USB port for the console.

## Layout

| Path | What |
|---|---|
| `src/`, `include/` | One `.cpp`/`.hpp` pair per driver or module, and `main.cpp` |
| `host_test/` | Tests that run on a computer, with no board needed |
| `logs/` | Serial monitor logs from bench testing |

## Building

The project builds with PlatformIO (ESP-IDF framework):

```sh
pio run                # build
pio run -t upload      # flash
pio device monitor     # watch the console
```

Set `upload_port` and `monitor_port` in `platformio.ini` to your board's serial port.

## Host tests

The security state machine and the beat detector are plain C++ with no ESP-IDF headers, so they are tested on a computer:

- `security_test.cpp` walks the state machine through arming, settling, and alarm cases.
- `synthetic.cpp` feeds the beat detector a generated pulse waveform.
- `replay_capture.cpp` replays real ADC captures recorded from the sensor (the `*_capture_*.txt` files).

## Credits

The 5x7 font in `include/glcdfont.c` is from Adafruit GFX (BSD license, see `include/glcdfont_LICENSE.txt`).
