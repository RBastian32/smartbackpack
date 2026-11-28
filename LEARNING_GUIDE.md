# Smart Backpack programming guide (ESP-IDF, C++)

You write the prototype firmware in C++ on **ESP-IDF**, Espressif's own SDK for the ESP32-S3, not the Arduino framework. Use this guide for references and small tasks. The saved projects in `../smart backpack` are Arduino code: use them for wiring and expected behaviour, not as code to copy. The Arduino version of this lab is in `archive/arduino-starter/`.

## 1. What your environment does

You edit in Neovim in Herdr (VS Code also works). PlatformIO manages the compiler, ESP-IDF itself, and upload: `./pio run` builds, `./pio run -t upload` flashes, `./pio device monitor` shows output (Ctrl-C quits).

ESP-IDF is the layer that Arduino was built on. Without the Arduino layer:

- Your program starts in `extern "C" void app_main()`, which ESP-IDF calls once. There is no `setup()` and no `loop()`. If you want something to repeat, you write the loop.
- ESP-IDF runs **FreeRTOS**, a small real-time operating system. `app_main` is itself a FreeRTOS task, and other tasks (Wi-Fi, the idle task, your own) run alongside it. Waiting is done with `vTaskDelay`, which lets the other tasks run.
- Hardware is driven through ESP-IDF's drivers (`driver/i2c_master.h`, `driver/gpio.h`, ...). You configure each bus and device yourself, then talk to sensors register by register, using their datasheets.
- Most functions return an `esp_err_t`: `ESP_OK` (0) on success, an error code otherwise. Check it.

Code goes in `src/main.cpp` for now. When something works, move it into its own files: `.cpp` in `src/`, headers (`.hpp`) in `include/`. Every `.cpp` in `src/` is built automatically.

Build settings live in two places. `platformio.ini` picks the board and framework. `sdkconfig.defaults` holds ESP-IDF options (flash type, console port). If you change `sdkconfig.defaults`, delete `sdkconfig.esp32s3_wroom2_usb` so the next build picks it up.

### C++ on ESP-IDF

It is normal C++ (C++23 in this toolchain), with two defaults to know about: **exceptions are off** and RTTI is off. Report errors with return values (`esp_err_t`, `bool`, `std::optional`) instead of `throw`. Classes, references, `constexpr`, `std::array`, `std::string`, `std::vector` and lambdas all work.

ESP-IDF headers are C. Their config structs are often easiest to fill like this in C++:

```cpp
i2c_master_bus_config_t cfg = {};   // every field zero
cfg.sda_io_num = GPIO_NUM_8;        // then set the ones you need
```

C-style designated initializers (`{ .sda_io_num = ..., .flags.x = 1 }`) are stricter in C++: fields must be in declaration order and nested `.a.b =` is not allowed.

## 2. Arduino to ESP-IDF

| Arduino | ESP-IDF | Header |
| --- | --- | --- |
| `setup()` / `loop()` | `extern "C" void app_main()` with your own `while (true)` | none |
| `Serial.begin(115200)` | nothing: the console is ready at boot | none |
| `Serial.println("hi")` | `printf("hi\n")`, or `ESP_LOGI(TAG, "hi")` | `<cstdio>`, `esp_log.h` |
| `delay(1000)` | `vTaskDelay(pdMS_TO_TICKS(1000))` | `freertos/FreeRTOS.h`, `freertos/task.h` |
| `millis()` | `esp_timer_get_time() / 1000` (µs since boot, `int64_t`) | `esp_timer.h` |
| `Wire.begin(8, 9)` | `i2c_new_master_bus(&cfg, &bus)` | `driver/i2c_master.h` |
| `bme.begin(0x77, &Wire)` | `i2c_master_bus_add_device(...)`, then your own register reads | `driver/i2c_master.h` |
| `bme.readTemperature()` | read raw registers, apply the datasheet compensation formula | your code |
| `digitalWrite(pin, HIGH)` | `gpio_set_level(GPIO_NUM_x, 1)` after `gpio_config()` | `driver/gpio.h` |

## 3. Functions to learn first

Reference expressions, not a complete program.

| Expression | What it does / returns |
| --- | --- |
| `printf("T = %.2f C\n", t)` | Prints formatted text. Output appears when a line ends with `\n`. |
| `static const char *TAG = "backpack";` | A label for log lines from this file |
| `ESP_LOGI(TAG, "x = %d", x)` | Info log with time and tag. Also `ESP_LOGW` (warning), `ESP_LOGE` (error). |
| `vTaskDelay(pdMS_TO_TICKS(500))` | Pauses this task ~500 ms; other tasks keep running |
| `esp_timer_get_time()` | Microseconds since boot, as `int64_t` |
| `esp_err_to_name(err)` | Turns an `esp_err_t` into readable text, e.g. `"ESP_ERR_TIMEOUT"` |
| `ESP_ERROR_CHECK(expr)` | Aborts and prints the error if `expr` is not `ESP_OK`. Fine while learning; real firmware handles errors. |
| `i2c_new_master_bus(&bus_cfg, &bus)` | Creates the I²C bus (SDA, SCL pins, clock source, pull-ups) |
| `i2c_master_probe(bus, 0x77, 100)` | `ESP_OK` if a device answers at that address within 100 ms |
| `i2c_master_bus_add_device(bus, &dev_cfg, &dev)` | Registers one device (address, speed) on the bus |
| `i2c_master_transmit_receive(dev, &reg, 1, buf, n, 100)` | Writes a register number, then reads `n` bytes back |
| `i2c_master_transmit(dev, bytes, 2, 100)` | Writes bytes, e.g. `{register, value}` |

For the bus config, set: `i2c_port = I2C_NUM_0`, `sda_io_num = GPIO_NUM_8`, `scl_io_num = GPIO_NUM_9`, `clk_source = I2C_CLK_SRC_DEFAULT`, `glitch_ignore_cnt = 7`, `flags.enable_internal_pullup = true` (the Adafruit breakout also has its own pull-ups). For the device: `dev_addr_length = I2C_ADDR_BIT_LEN_7`, `device_address = 0x77`, `scl_speed_hz = 100000`.

### BME280 registers you will use

From the Bosch datasheet, section 5. All reads: write the register number, then read bytes.

| Register | Meaning |
| --- | --- |
| `0xD0` id | Always `0x60` on a BME280. Your first "is it really there?" check. |
| `0xE0` reset | Write `0xB6` to reset the chip |
| `0x88`–`0xA1`, `0xE1`–`0xE7` | Factory calibration values (`dig_T1`... `dig_H6`), different on every chip |
| `0xF2` ctrl_hum | Humidity oversampling. Only takes effect after the next write to `0xF4`. |
| `0xF4` ctrl_meas | Temperature/pressure oversampling and mode (`01` forced: one reading; `11` normal: continuous) |
| `0xF3` status | Bit 3 set while a measurement is running |
| `0xF7`–`0xFE` | Raw pressure (20 bit), temperature (20 bit), humidity (16 bit) |

Raw values are not °C or Pa. The datasheet's compensation formulas (section 4.2.3, code in section 8) turn them into real units using the calibration values. Pressure and humidity compensation both need `t_fine`, which the temperature formula computes, so always compensate temperature first.

Convert pressure from Pa to hPa by dividing by `100.0f`. °F = °C × 1.8 + 32. Local station pressure is lower than the sea-level pressure weather apps show.

The Adafruit breakout defaults to address `0x77`; grounding SDO selects `0x76`.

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
| [ESP-IDF Programming Guide, ESP32-S3, v5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/index.html) | Everything below; match this version, the one PlatformIO installed |
| [I²C master driver](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/peripherals/i2c.html) | Bus and device setup, transmit/receive, probe, timeouts |
| [Logging](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/log.html) | `ESP_LOGx`, log levels, per-tag levels |
| [FreeRTOS in ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/freertos_idf.html) | Tasks, `vTaskDelay`, `xTaskCreate`, queues |
| [esp_timer](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/esp_timer.html) | Time since boot, periodic timers |
| [Error codes](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/system/esp_err.html) | `esp_err_t`, `ESP_ERROR_CHECK` |
| [C++ support](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-guides/cplusplus.html) | What C++ features are on, exceptions, `extern "C"` |
| [Bosch BME280 datasheet (PDF)](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bme280-ds002.pdf) | Registers (section 5), compensation formulas (4.2.3 and 8), modes, timing |
| [Bosch BME280 Sensor API](https://github.com/boschsensortec/BME280_SensorAPI) | Bosch's official C driver. Read it to check your compensation code, or use it later instead of your own. |
| [Adafruit breakout pinout](https://learn.adafruit.com/adafruit-bme280-humidity-barometric-pressure-temperature-sensor-breakout/pinouts) | Wiring, VIN versus regulator output, I²C address |
| [ESP Component Registry](https://components.espressif.com) | Ready-made ESP-IDF drivers for other sensors |
| [ESP32-S3-WROOM-2 datasheet (PDF)](https://documentation.espressif.com/esp32-s3-wroom-2_datasheet_en.pdf) | Module pins, electrical limits, memory variants |
| [PlatformIO and ESP-IDF](https://docs.platformio.org/en/latest/frameworks/espidf.html) | Build settings, `sdkconfig`, components, menuconfig (`./pio run -t menuconfig`) |

## 5. Your milestones

Each one builds on the last. Build, flash and watch the monitor after each step; press the board's RST button to run it from the start again.

1. **Hello.** Print one message from `app_main` with `printf`. Then predict: what happens after `app_main` returns? (Look up what ESP-IDF does with the main task.)
2. **Your own loop.** Print a second message every second with `while (true)` and `vTaskDelay`. Then predict what happens if you remove the delay, try it, and explain the "task watchdog" message you get.
3. **Logs.** Switch to `ESP_LOGI` with a `TAG`. Compare the output with `printf`. Add one `ESP_LOGW` and one `ESP_LOGE` and see how they look.
4. **I²C bus.** Create the bus on GPIO8/GPIO9. Write a tiny scanner: probe every address from `0x08` to `0x77` and print the ones that answer. You should see `0x77`. Handle a failed `i2c_new_master_bus` without crashing.
5. **Who's there?** Add the BME280 as a device and read register `0xD0`. Print it in hex and check for `0x60`. Print `esp_err_to_name()` when a read fails, then unplug the sensor once to see that path run.
6. **Temperature.** Read the temperature calibration values (`dig_T1`–`dig_T3`), set oversampling and mode, read the raw temperature, and apply the datasheet formula. Print °C. Breathe on the sensor and watch it rise.
7. **Pressure and humidity.** Add both, reusing `t_fine`. Keep units explicit (Pa vs hPa, %RH) and reject impossible readings.
8. **Make it a class.** Move the sensor code into `include/bme280.hpp` and `src/bme280.cpp`: a `Bme280` class with `init()` and `read()` returning a struct of readings. `app_main` should shrink to a few lines.
9. **Timing without blocking.** Schedule readings with `esp_timer_get_time()` (compare elapsed time, not absolute time), or give the sensor its own FreeRTOS task with `xTaskCreate`. Explain which you chose and why.
10. **Next component.** Add one confirmed part at a time. For each: model, wiring, bus, ESP-IDF driver (Component Registry) or your own from the datasheet, initialisation, reads, units, and what happens when it fails.

For help, share your current code and what you expected versus what happened. We start with a hint, then explain the relevant function, and review your code before moving on.

## 6. Later prototype work

Once individual sensors work, organise readings into one struct, compute steps/distance/calories as separate tasks, and add the display or phone communication (ESP-IDF's Bluetooth LE stack is NimBLE). FreeRTOS queues are the usual way for a sensor task to hand readings to a display or BLE task.

Power matters for battery life: look at the BME280's forced mode and ESP-IDF's light sleep after basic readings work.

For each remaining component (GPS, heart rate, current monitor, display, IMU), confirm the exact chip first. The Arduino libraries the original project used will not build here; look for an ESP-IDF component or write a small driver from the datasheet, as you did for the BME280.
