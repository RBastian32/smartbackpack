// Smart Backpack firmware: ESP-IDF, written in C++.
#include <cstdio>
#include "freertos/FreeRTOS.h"
#include "esp_log.h"           // to figure out whos talking
#include "driver/i2c_master.h" // to talk to the sensors
#include "bme280.hpp"
#include "freertos/task.h" // for scheduled readings
#include "LSM6DSOX.hpp"
#include "LIS3MDL.hpp"
#include "INA219.hpp"


i2c_master_bus_config_t cfg{};         // defailt configuration for the I2C bus
i2c_master_bus_handle_t bus = nullptr; // handle to the I2C bus

static const char *TAG = "backpack";
static const char *BME280_TAG = "BME280";
static const char *LSM6DSOX_TAG = "LSM6DSOX";
static const char *LIS3MDL_TAG = "LIS3MDL";
static const char *INA219_TAG = "INA219";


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
    auto sensor = static_cast<LSM6DSOX *>(context);
    TickType_t last_wake = xTaskGetTickCount();
    while (true)
    {
        esp_err_t read_result = sensor->read();
        if (read_result != ESP_OK)
        {
            ESP_LOGE(LSM6DSOX_TAG, "Failed to read LSM6DSOX sensor: %s", esp_err_to_name(read_result));
        }
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(200)); // delay for 200 milliseconds between readings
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
static void ina219_task(void *context)
{
    auto sensor = static_cast<INA219 *>(context);
    TickType_t last_wake = xTaskGetTickCount();
    while (true)
    {
        esp_err_t read_result = sensor->read();
        if (read_result != ESP_OK)
        {
            ESP_LOGE(INA219_TAG, "Failed to read INA219 sensor: %s", esp_err_to_name(read_result));
        }
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(200)); // delay for 200 milliseconds between readings
    }
}

// ESP-IDF calls app_main() once after the chip starts, like main() in a
// desktop program. `extern "C"` lets the SDK, which is written in C, find it.
extern "C" void app_main(void)
{
    // Your startup code goes here.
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
    BaseType_t imu_task_result = xTaskCreate(lsm6dsox_task, "lsm6dsox_task", 4096, &lsm6dsox_sensor, 1, nullptr);
    if (imu_task_result != pdPASS)
    {
        ESP_LOGE(LSM6DSOX_TAG, "Failed to create LSM6DSOX task");
    }

    //initalize LIS3MDL sensor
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
    static INA219 ina219_sensor;
    const esp_err_t ina219_init_result = ina219_sensor.init(bus);
    if(ina219_init_result != ESP_OK){
        ESP_LOGE(TAG, "Failed to initialize INA219 sensor");
        return;
    }
    else
    {
        ESP_LOGI(TAG, "INA219 sensor initialized successfully");
    }
    // Start the INA219 task
    BaseType_t ina219_task_result = xTaskCreate(ina219_task, "ina219_task", 4096, &ina219_sensor, 1, nullptr);
    if (ina219_task_result != pdPASS)
    {
        ESP_LOGE(TAG, "Failed to create INA219 task");
    }

    
}
