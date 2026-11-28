// Smart Backpack firmware: ESP-IDF, written in C++.
#include <cstdio>
#include "freertos/FreeRTOS.h"
#include "esp_log.h" // to figure out whos talking
#include "driver/i2c_master.h" // to talk to the sensors

i2c_master_bus_config_t cfg{}; // defailt configuration for the I2C bus
i2c_master_bus_handle_t bus = nullptr; // handle to the I2C bus



static const char *TAG = "backpack";
static const char *BME280_TAG = "BME280";

// ESP-IDF calls app_main() once after the chip starts, like main() in a
// desktop program. `extern "C"` lets the SDK, which is written in C, find it.
extern "C" void app_main(void)
{
    // Your startup code goes here.
    //loop from address 0x08 to 0x77 and print out the addresses of any devices that respond to a ping
    
    cfg.sda_io_num = GPIO_NUM_8; // Set the SDA pin to GPIO 8
    cfg.scl_io_num = GPIO_NUM_9; // Set the SCL pin to GPIO 9
    cfg.i2c_port = I2C_NUM_0;
    cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    cfg.flags.enable_internal_pullup = true;
    cfg.glitch_ignore_cnt = 7; // ignore glitches shorter than 7 clock cycles;


    i2c_new_master_bus(&cfg, &bus); // create a new I2C bus with the configuration
    //find all devices on the bus and print their addresses
    for(int i = 0x08; i <= 0x77; i++)
    {
        if(i2c_master_probe(bus, i, 100) == ESP_OK)
        {
            ESP_LOGI(TAG, "Found device at address 0x%02X", i);
        }
    }
    
    //setup config, and add it to the bus
    //once we added to bus check that we found the right id
    //if not throw and error and return

    i2c_device_config_t bme280_cfg{};
    bme280_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    bme280_cfg.device_address = 0x77;
    bme280_cfg.scl_speed_hz = 100000;
    i2c_master_dev_handle_t dev = nullptr;
    uint8_t BME280reg = 0xD0;
    uint8_t BME280id = 0;
    i2c_master_bus_add_device(bus, &bme280_cfg, &dev);
    esp_err_t result = i2c_master_transmit_receive(dev, &BME280reg, 1, &BME280id, 1, 100);

    if(result != ESP_OK)
    {
        esp_err_to_name(result);
        ESP_LOGE(BME280_TAG, "ID read failed: %s", esp_err_to_name(result));
        return;
    }
    
    if(BME280id != 0x60)
    {
        ESP_LOGE(BME280_TAG, "Expected ID 0x60, got 0x%02X", BME280id);
        return;
    }
    else
    {
        ESP_LOGI(BME280_TAG, "ID CONFIRMED");
    }

    //reading the sensor

    uint8_t cal_reg = 0x88;
    uint8_t cal_bytes[6]{};
    esp_err_t cal_result = i2c_master_transmit_receive(dev, &cal_reg, 1, cal_bytes, sizeof(cal_bytes), 100);

    if(cal_result != ESP_OK)
    {
        ESP_LOGE(BME280_TAG, "Calibration read failed: %s", esp_err_to_name(cal_result));
        return;
    }
    
    ESP_LOG_BUFFER_HEX(BME280_TAG, cal_bytes, sizeof(cal_bytes));

    uint16_t dig_T1 = (cal_bytes[1] << 8) | cal_bytes[0];
    int16_t dig_T2 = static_cast<int16_t>((cal_bytes[3] << 8) | cal_bytes[2]);
    int16_t dig_T3 = static_cast<int16_t>((cal_bytes[5] << 8) | cal_bytes[4]);

    //trigger 1 measurement
    uint8_t ctrl_meas_write[] = {0xF4, 0b00100001};
    esp_err_t write_result = i2c_master_transmit(dev, ctrl_meas_write, sizeof(ctrl_meas_write), 100);

    if(write_result != ESP_OK)
    {
        ESP_LOGE(BME280_TAG, "write failed: %s", esp_err_to_name(write_result));
        return;
    }
    
    //wait for measurement to complete
    vTaskDelay(pdMS_TO_TICKS(20));
    //read the temperature register
    uint8_t temp_reg = 0xFA;
    uint8_t temp_bytes[3]{};
    esp_err_t temp_result = i2c_master_transmit_receive(dev, &temp_reg, 1, temp_bytes, sizeof(temp_bytes), 100);
    if(temp_result != ESP_OK)
    {
        ESP_LOGE(BME280_TAG, "Temperature read failed: %s", esp_err_to_name(temp_result));
        return;
    }
    ESP_LOG_BUFFER_HEX(BME280_TAG, temp_bytes, sizeof(temp_bytes));
    uint32_t raw_temp = (static_cast<uint32_t>(temp_bytes[0]) << 12) | (static_cast<uint32_t>(temp_bytes[1]) << 4) | (static_cast<uint32_t>(temp_bytes[2]) >> 4);
    




}
