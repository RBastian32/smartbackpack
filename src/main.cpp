#include <cstdio>
#include "freertos/FreeRTOS.h"
#include "esp_log.h"           // to figure out whos talking
#include "driver/i2c_master.h" // to talk to the sensors
#include "bme280.hpp"
#include "freertos/task.h" // for scheduled readings
#include "LSM6DSOX.hpp"
#include "LIS3MDL.hpp"
//#include "INA219.hpp"
#include "INA226.hpp"
#include "BootButton.hpp"
#include "esp_timer.h"
#include "SerialCommands.hpp"
#include <unistd.h>
#include "GPS.hpp"
#include "pulse_monitor.hpp"
#include "SecurityMonitor.hpp"
#include <atomic>
#include "AlarmBuzzer.hpp"
#include "LockActuator.hpp"
#include "ST7735.hpp"
#include <cstdio>


i2c_master_bus_config_t cfg{};         // defailt configuration for the I2C bus
i2c_master_bus_handle_t bus = nullptr; // handle to the I2C bus


static const char *TAG = "backpack";
static const char *BME280_TAG = "BME280";
static const char *LSM6DSOX_TAG = "LSM6DSOX";
static const char *LIS3MDL_TAG = "LIS3MDL";
//static const char *INA219_TAG = "INA219";
static const char *INA226_TAG = "INA226";
static const char *BOOT_BUTTON_TAG = "BOOT_BUTTON";
static const char *SERIAL_COMMAND_TAG = "SERIAL_COMMAND";
//static const char *GPS_TAG = "GPS"; ended up doing this in the gps.cpp file
static const char *PULSE_MONITOR_TAG = "PULSE_MONITOR";
static const char *SECURITY_MONITOR_TAG = "SECURITY_MONITOR";
static const char *LOCK_ACTUATOR_TAG = "LOCK_ACTUATOR";
static const char *ST7735_TAG = "ST7735";
static const char *ALARM_BUZZER_TAG = "ALARM_BUZZER";

struct security_context{
    LSM6DSOX* imu = nullptr;
    SecurityMonitor monitor;
    std::atomic<bool> arm_request{false};
    std::atomic<bool> reset{false};
    std::atomic<SecurityStatus> status{SecurityStatus::disarmed};
};

struct display_context{
    ST7735* lcd = nullptr;
    INA226* power = nullptr;
    bool power_ok = false;
    security_context* security = nullptr;
};

static const char* status_name(SecurityStatus status)
{
    switch (status)
    {
        case SecurityStatus::disarmed: return "DISARMED";
        case SecurityStatus::arming: return "ARMING";
        case SecurityStatus::armed: return "ARMED";
        case SecurityStatus::alarm: return "ALARM";
        default: return "unknown";
    }
}

static void bme280_task(void *context)
{
    auto sensor = static_cast<BME280 *>(context);
    TickType_t last_wake = xTaskGetTickCount();
    while (true)
    {
        BME280Readings readings = sensor->read();
        if (readings.status != ESP_OK)
        {
            ESP_LOGE(BME280_TAG, "Failed to read BME280 sensor: %s", esp_err_to_name(readings.status));
        }
        else
        {
            ESP_LOGI(BME280_TAG, "Temperature: %.2f C", readings.temperature_celsius);
            ESP_LOGI(BME280_TAG, "Pressure: %.2f Pa", readings.pressure_pa);
            ESP_LOGI(BME280_TAG, "Humidity: %.2f %%", readings.humidity_rh_percent);
        }
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(1000)); // delay for 1 second between readings
    }
}
static void lsm6dsox_task(void *context)
{
    auto security = static_cast<security_context *>(context);
    TickType_t last_wake = xTaskGetTickCount();
    while(true)
    {
        const int64_t now_ms = esp_timer_get_time() / 1000; // current time in milliseconds
        if(security->arm_request.exchange(false))
        {
            security->monitor.arm(now_ms);
        }
        if(security->reset.exchange(false))
        {
            security->monitor.reset();
        }
        esp_err_t read_result = security->imu->read();
        
        if(read_result == ESP_OK)
        {
            security->monitor.update(security->imu->get_reading(), now_ms);
        }
        else
        {
            ESP_LOGE(LSM6DSOX_TAG, "Failed to read LSM6DSOX sensor: %s", esp_err_to_name(read_result));
        }
        security->status.store(security->monitor.state());
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(20)); // delay for 20 milliseconds between readings
    }
}
static void lis3mdl_task(void *context)
{
    auto sensor = static_cast<LIS3MDL *>(context);
    TickType_t last_wake = xTaskGetTickCount();
    while (true)
    {
        esp_err_t read_result = sensor->read();
        if (read_result != ESP_OK)
        {
            ESP_LOGE(LIS3MDL_TAG, "Failed to read LIS3MDL sensor: %s", esp_err_to_name(read_result));
        }
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(200)); // delay for 200 milliseconds between readings
    }
}
// static void ina219_task(void *context)
// {
//     auto sensor = static_cast<INA219 *>(context);
//     TickType_t last_wake = xTaskGetTickCount();
//     while (true)
//     {
//         esp_err_t read_result = sensor->read();
//         if (read_result != ESP_OK)
//         {
//             ESP_LOGE(INA219_TAG, "Failed to read INA219 sensor: %s", esp_err_to_name(read_result));
//         }
//         xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(200)); // delay for 200 milliseconds between readings
//     }
// }
static void ina226_task(void *context)
{
    auto sensor = static_cast<INA226 *>(context);
    TickType_t last_wake = xTaskGetTickCount();
    while (true)
    {
        esp_err_t read_result = sensor->read();
        if (read_result != ESP_OK)
        {
            ESP_LOGE(INA226_TAG, "Failed to read INA226: %s", esp_err_to_name(read_result));
        }
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(1000)); // one reading per second
    }
}

//lcd display task
static void display_task(void *context)
{
    auto ctx = static_cast<display_context *>(context);
    ST7735& lcd = *ctx->lcd;
    const uint16_t CYAN = ST7735::rgb(0, 200, 255);
    const uint16_t GREY = ST7735::rgb(120, 120, 120);

    // Labels that never change: draw once.
    lcd.fill_screen(ST7735::BLACK);
    lcd.draw_text(4, 2, "SMART BACKPACK", CYAN, ST7735::BLACK, 1);
    lcd.fill_rect(0, 12, ST7735::WIDTH, 1, GREY);
    lcd.draw_text(4, 18, "POWER (INA226)", GREY, ST7735::BLACK, 1);
    lcd.draw_text(4, 98, "SECURITY", GREY, ST7735::BLACK, 1);

    char line[16];
    while (true)
    {
        if (ctx->power_ok)
        {
            // Fixed-width formats ("%7.2f") so each new value fully covers the old one.
            snprintf(line, sizeof(line), "%7.2f V ", ctx->power->bus_voltage_V());
            lcd.draw_text(4, 30, line, ST7735::WHITE, ST7735::BLACK, 2);
            snprintf(line, sizeof(line), "%7.1f mA", ctx->power->current_mA());
            lcd.draw_text(4, 50, line, ST7735::WHITE, ST7735::BLACK, 2);
            snprintf(line, sizeof(line), "%7.0f mW", ctx->power->power_mW());
            lcd.draw_text(4, 70, line, ST7735::WHITE, ST7735::BLACK, 2);
        }
        else
        {
            lcd.draw_text(4, 30, "MISSING", ST7735::rgb(255, 80, 80), ST7735::BLACK, 2);
        }

        const SecurityStatus state = ctx->security->status.load();
        uint16_t color = ST7735::rgb(0, 220, 0);                                   // disarmed: green
        if (state == SecurityStatus::arming) color = ST7735::rgb(255, 200, 0);    // yellow
        if (state == SecurityStatus::armed)  color = CYAN;
        if (state == SecurityStatus::alarm)  color = ST7735::rgb(255, 40, 40);    // red
        snprintf(line, sizeof(line), "%-9s", status_name(state));                // pad to 9 chars
        lcd.draw_text(4, 108, line, color, ST7735::BLACK, 2);

        vTaskDelay(pdMS_TO_TICKS(500));   // refresh twice a second
    }
}


extern "C" void app_main(void)
{
    //terminal getting impossible to read, going to set it to warning and error only mode for now
    esp_log_level_set("BME280", ESP_LOG_WARN);
    esp_log_level_set("LSM6DSOX", ESP_LOG_WARN);
    esp_log_level_set("LIS3MDL", ESP_LOG_WARN);
    //esp_log_level_set("INA219", ESP_LOG_WARN);
    esp_log_level_set("GPS", ESP_LOG_WARN);
    esp_log_level_set("ST7735", ESP_LOG_WARN);
    esp_log_level_set("INA219", ESP_LOG_WARN);
    esp_log_level_set("SECURITY_MONITOR", ESP_LOG_WARN);
    esp_log_level_set("PULSE_MONITOR", ESP_LOG_WARN);


    // loop from address 0x08 to 0x77 and print out the addresses of any devices that respond to a ping

    cfg.sda_io_num = GPIO_NUM_8; // Set the SDA pin to GPIO 8
    cfg.scl_io_num = GPIO_NUM_9; // Set the SCL pin to GPIO 9
    cfg.i2c_port = I2C_NUM_0;
    cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    cfg.flags.enable_internal_pullup = true;
    cfg.glitch_ignore_cnt = 7; // ignore glitches shorter than 7 clock cycles;

    esp_err_t bus_result = i2c_new_master_bus(&cfg, &bus); // create a new I2C bus with the configuration
    if (bus_result != ESP_OK)
    {
        ESP_LOGE(LIS3MDL_TAG, "Failed to create I2C bus: %s", esp_err_to_name(bus_result));
        return;
    }

    // find all devices on the bus and print their addresses
    for (int i = 0x08; i <= 0x77; i++)
    {
        if (i2c_master_probe(bus, i, 100) == ESP_OK)
        {
            ESP_LOGI(TAG, "Found device at address 0x%02X", i);
        }
    }

    static BME280 sensor;
    esp_err_t sensor_result = sensor.init(bus);
    if (sensor_result != ESP_OK)
    {
        ESP_LOGE(BME280_TAG, "Failed to initialize BME280 sensor: %s", esp_err_to_name(sensor_result));
        return;
    }
    else
    {
        ESP_LOGI(BME280_TAG, "BME280 sensor initialized successfully");
    }
    BaseType_t task_result = xTaskCreate(bme280_task, "bme280_task", 4096, &sensor, 1, nullptr);
    if (task_result != pdPASS)
    {
        ESP_LOGE(TAG, "Failed to create BME280 task");
    }

    // Initialize LSM6DSOX sensor
    static LSM6DSOX lsm6dsox_sensor;
    esp_err_t lsm6dsox_result = lsm6dsox_sensor.init(bus);
    if (lsm6dsox_result != ESP_OK)
    {
        ESP_LOGE(LSM6DSOX_TAG, "Failed to initialize LSM6DSOX sensor: %s", esp_err_to_name(lsm6dsox_result));
        return;
    }
    else
    {
        ESP_LOGI(LSM6DSOX_TAG, "LSM6DSOX sensor initialized successfully");
    }

    // Start the LSM6DSOX task
    static security_context security;
    security.imu = &lsm6dsox_sensor;
    BaseType_t imu_task_result = xTaskCreate(lsm6dsox_task, "lsm6dsox_task", 4096, &security, 1, nullptr);
    if (imu_task_result != pdPASS)
    {
        ESP_LOGE(LSM6DSOX_TAG, "Failed to create LSM6DSOX task");
    }

    // initalize LIS3MDL sensor
    static LIS3MDL lis3mdl_sensor;
    esp_err_t lis3mdl_result = lis3mdl_sensor.init(bus);
    if (lis3mdl_result != ESP_OK)
    {
        ESP_LOGE(LIS3MDL_TAG, "Failed to initialize LIS3MDL sensor: %s", esp_err_to_name(lis3mdl_result));
        return;
    }
    else
    {
        ESP_LOGI(LIS3MDL_TAG, "LIS3MDL sensor initialized successfully");
    }
    // Start the LIS3MDL task
    BaseType_t lis3mdl_task_result = xTaskCreate(lis3mdl_task, "lis3mdl_task", 4096, &lis3mdl_sensor, 1, nullptr);
    if (lis3mdl_task_result != pdPASS)
    {
        ESP_LOGE(LIS3MDL_TAG, "Failed to create LIS3MDL task");
    }

    // Initialize INA219 sensor
    // static INA219 ina219_sensor;
    // const esp_err_t ina219_init_result = ina219_sensor.init(bus);
    // if (ina219_init_result != ESP_OK)
    // {
    //     ESP_LOGE(INA219_TAG, "Failed to initialize INA219 sensor");
    //     return;
    // }
    // else
    // {
    //     ESP_LOGI(INA219_TAG, "INA219 sensor initialized successfully");
    // }
    // // Start the INA219 task
    // BaseType_t ina219_task_result = xTaskCreate(ina219_task, "ina219_task", 4096, &ina219_sensor, 1, nullptr);
    // if (ina219_task_result != pdPASS)
    // {
    //     ESP_LOGE(INA219_TAG, "Failed to create INA219 task");
    // }

    // Initialize INA226 power sensor (partner's power system).
    // No return on failure: a missing power sensor must not stop the security system.
    static INA226 ina226_sensor;
    const esp_err_t ina226_init_result = ina226_sensor.init(bus);
    if (ina226_init_result != ESP_OK)
    {
        ESP_LOGE(INA226_TAG, "Failed to initialize INA226: %s", esp_err_to_name(ina226_init_result));
    }
    else
    {
        ESP_LOGI(INA226_TAG, "INA226 initialized successfully");
        BaseType_t ina226_task_result = xTaskCreate(ina226_task, "ina226_task", 4096, &ina226_sensor, 1, nullptr);
        if (ina226_task_result != pdPASS)
        {
            ESP_LOGE(INA226_TAG, "Failed to create INA226 task");
        }
    }

     // Initialize LCD and start the display task. No return on failure.
    static ST7735 lcd;
    const esp_err_t lcd_result = lcd.init();
    if (lcd_result != ESP_OK)
    {
        ESP_LOGE(ST7735_TAG, "Failed to initialize LCD: %s", esp_err_to_name(lcd_result));
    }
    else
    {
        static display_context display;
        display.lcd = &lcd;
        display.power = &ina226_sensor;
        display.power_ok = (ina226_init_result == ESP_OK);
        display.security = &security;
        if (xTaskCreate(display_task, "display_task", 4096, &display, 1, nullptr) != pdPASS)
        {
            ESP_LOGE(ST7735_TAG, "Failed to create display task");
        }
    }

    // Initialize Boot Button
    static BootButton boot_button;
    esp_err_t boot_button_result = boot_button.init();
    if (boot_button_result != ESP_OK)
    {
        ESP_LOGE(BOOT_BUTTON_TAG, "Failed to initialize Boot Button");
        return;
    }
    else
    {
        ESP_LOGI(BOOT_BUTTON_TAG, "Boot Button initialized successfully");
    }

    // Initialize Boot Button state variables
    bool was_pressed = boot_button.is_pressed();
    bool candidate_pressed = was_pressed;
    int64_t chanted_at_us = esp_timer_get_time();
    GPS gps;
    const esp_err_t gps_init_result = gps.init();
    
    //set up the pulse monitor
    static PulseMonitor pulse_monitor;
    bool pulse_sampling_started = false;
    uint64_t last_pulse_report = esp_timer_get_time();
    int raw_adc = 0;
    bool pulse_plot = false;
    int64_t last_pulse_plot_us = 0;
    int64_t last_summary_us = esp_timer_get_time();

    if(pulse_monitor.init() == ESP_OK && pulse_monitor.read_pulse(raw_adc) == ESP_OK)
    {
        ESP_LOGI("PulseMonitor", "Pulse monitor initialized successfully, raw ADC value: %d", raw_adc);
        pulse_sampling_started = pulse_monitor.start_sampling() == ESP_OK;
    }
    else
    {
        ESP_LOGE("PulseMonitor", "Failed to initialize Pulse monitor");
    }

    //set up Lock Actuator
    static LockActuator lock_actuator;
    esp_err_t lock_actuator_result = lock_actuator.init();
    if (lock_actuator_result != ESP_OK)
    {
        ESP_LOGE(LOCK_ACTUATOR_TAG, "Failed to initialize Lock Actuator");
    }
    else
    {
        ESP_LOGI(LOCK_ACTUATOR_TAG, "Lock Actuator initialized successfully");
    }
    
    //set up Alarm Buzzer
    static AlarmBuzzer alarm_buzzer;
    esp_err_t alarm_buzzer_result = alarm_buzzer.init();
    if (alarm_buzzer_result != ESP_OK)
    {
        ESP_LOGE(ALARM_BUZZER_TAG, "Failed to initialize Alarm Buzzer");
    }
    else
    {
        ESP_LOGI(ALARM_BUZZER_TAG, "Alarm Buzzer initialized successfully");
    }

    // Main loop
    SecurityStatus last_state = SecurityStatus::disarmed;
    while (true)
    {
        const int64_t now_us = esp_timer_get_time();
        lock_actuator.update(now_us);

        const SecurityStatus current_state = security.status.load();
        if(last_state != current_state)
        {
            ESP_LOGI(SECURITY_MONITOR_TAG, "Security state changed: %s -> %s", status_name(last_state),  status_name(current_state));
            const bool was_locked = last_state != SecurityStatus::disarmed;
            const bool now_locked = current_state != SecurityStatus::disarmed;
            if(now_locked && !was_locked)
            {
                lock_actuator.lock(now_us);
                ESP_LOGI(LOCK_ACTUATOR_TAG, "Lock Actuator locked");
            }
            else if(!now_locked && was_locked)
            {
                lock_actuator.unlock(now_us);
                ESP_LOGI(LOCK_ACTUATOR_TAG, "Lock Actuator unlocked");
            }
            alarm_buzzer.set(current_state == SecurityStatus::alarm);
            last_state = current_state;
        }
        const bool pressed = boot_button.is_pressed();
        if (pressed != candidate_pressed)
        {
            candidate_pressed = pressed;
            chanted_at_us = now_us;
        }
        if (candidate_pressed != was_pressed && (now_us - chanted_at_us) > 35000)
        {
            was_pressed = candidate_pressed;
            if (was_pressed)
            {
                ESP_LOGI(BOOT_BUTTON_TAG, "BOOT press detected");
                if(security.status.load() == SecurityStatus::disarmed)
                {
                    security.arm_request = true;
                }
                else
                {
                    security.reset = true;
                }
            }
        }
        char key{};
        const ssize_t bytes_read = read(STDIN_FILENO, &key, 1);
        if (bytes_read == 1 && decode_command(key) != SerialCommand::None)
        {
            ESP_LOGI(SERIAL_COMMAND_TAG, "Received command: %c", key);
            // Handle the command as needed
            if (decode_command(key) == SerialCommand::ReadPulse)
            {
                pulse_plot = !pulse_plot;
            }
            if(decode_command(key) == SerialCommand::Arm)
            {
                security.arm_request = true;
            }
            if(decode_command(key) == SerialCommand::Disarm)
            {
                security.reset = true;
            }
        }

        if (gps_init_result == ESP_OK)
        {
            gps.read();
        }

        if(pulse_sampling_started && pulse_plot && now_us - last_pulse_plot_us >= 20000)
        {
            std::printf("Signal: %d\n", pulse_monitor.average_raw());
            last_pulse_plot_us = now_us;
        }

        vTaskDelay(pdMS_TO_TICKS(10)); // Delay for 100ms to avoid busy looping
        if(!pulse_plot && now_us - last_summary_us >= 1000000)
        {
            last_summary_us = now_us;
            const BME280Readings env = sensor.last_readings();
            const IMUReading accel = lsm6dsox_sensor.get_reading();
            std::printf("\n---- %lld s | %s ----\n", now_us / 1000000, status_name(security.status.load()));
            if(env.status == ESP_OK)
            {
                std::printf("Temperature: %.2f C, Pressure: %.2f hPa, Humidity: %.2f %%\n",
                            env.temperature_celsius,
                            env.pressure_pa / 100.0,
                            env.humidity_rh_percent);
            }
            else std::printf("Failed to read environmental sensor data\n");
            std::printf("Acceleration: X: %.2f g, Y: %.2f g, Z: %.2f g\n", accel.accel_x, accel.accel_y, accel.accel_z);
            std::printf("MAG: X: %.2f gauss, Y: %.2f gauss, Z: %.2f gauss\n", lis3mdl_sensor.x_gauss(), lis3mdl_sensor.y_gauss(), lis3mdl_sensor.z_gauss()    );
            std::printf("GPS: Has Fix: %s\n", gps.has_fix() ? "Yes" : "No");
            if(gps.has_fix())
            {
                std::printf("GPS: Latitude: %.6f, Longitude: %.6f\n", gps.latitude(), gps.longitude());
            }
            std::printf("PULSE: BPM: %d, Interval: %d ms\n", pulse_monitor.bpm(), pulse_monitor.interval_ms());
            if(ina226_init_result == ESP_OK)
            {
                std::printf("INA226: Bus Voltage: %.2f V, Current: %.1f mA, Power: %.0lf mW\n", ina226_sensor.bus_voltage_V(), ina226_sensor.current_mA(), ina226_sensor.power_mW());
            }
            else std::printf("Failed to read INA226 sensor data\n");
        }
            

        

        if(pulse_sampling_started && now_us - last_pulse_report > 1000000){
            auto sample_count = pulse_monitor.take_sample_count();
            auto longest_gap_us = pulse_monitor.take_longest_gap_us();
            const unsigned beats = pulse_monitor.take_beats();
            const int interval = pulse_monitor.interval_ms();
            if(!pulse_plot)
            {
                if(interval > 0)
                {
                    ESP_LOGI(PULSE_MONITOR_TAG, "Pulse interval: %d ms, Beats: %u", interval, beats);
                    ESP_LOGI(PULSE_MONITOR_TAG, "BPM: %d", pulse_monitor.bpm());
                }
                else
                {
                    ESP_LOGI(PULSE_MONITOR_TAG, "Beats: %u(no interval)", beats);
                }
            }
            last_pulse_report = now_us;
        }
    }
}
