#include "LIS3MDL.hpp"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "LIS3MDL";



esp_err_t LIS3MDL::init(i2c_master_bus_handle_t bus){
    i2c_device_config_t LIS3MDL_cfg{};
    LIS3MDL_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    LIS3MDL_cfg.device_address = 0x1C; //idendification addr
    LIS3MDL_cfg.scl_speed_hz = 100000; // 100 kHz standard I2C speed
    esp_err_t add_result = i2c_master_bus_add_device(bus, &LIS3MDL_cfg, &_dev);
    if(add_result != ESP_OK){
        ESP_LOGE(TAG, "Failed to add I2C device");
        return add_result;
    }
    uint8_t id_reg = 0x0F; // WHO_AM_I register address for LIS3MDL
    uint8_t chip_id = 0;
    esp_err_t read_result = i2c_master_transmit_receive(_dev, &id_reg, sizeof(id_reg), &chip_id, sizeof(chip_id), 100);
    if(read_result != ESP_OK){
        ESP_LOGE(TAG, "Failed to read WHO_AM_I register");
        return read_result;
    }
    if(chip_id != 0x3D){
        ESP_LOGE(TAG, "Unexpected chip ID: 0x%02X", chip_id);
        return ESP_FAIL;
    }
    else
    {
        //ESP_LOGI(TAG, "LIS3MDL initialized successfully");
    }
    const uint8_t bdu_write[2] = {0x24, 0x40};
    esp_err_t bdu_result = i2c_master_transmit(_dev, bdu_write, sizeof(bdu_write), 100);
    if(bdu_result != ESP_OK){
        ESP_LOGE(TAG, "Failed to write BDU");
        return bdu_result;
    }
    uint8_t mode_write[2] = {0x22, 0x00}; // CTRL_REG1: continuous-conversion mode
    esp_err_t write_result = i2c_master_transmit(_dev, mode_write, sizeof(mode_write), 100);
    if(write_result != ESP_OK){
        ESP_LOGE(TAG, "Failed to write CTRL_REG1");
        return write_result;
    }


    return ESP_OK;
}

esp_err_t LIS3MDL::read()
{
    uint8_t data_reg = 0x28 | 0x80; // Set auto-increment bit for multiple byte read
    uint8_t data[6] = {0};
    esp_err_t read_result = i2c_master_transmit_receive(_dev, &data_reg, sizeof(data_reg), data, sizeof(data), 100);
    if(read_result != ESP_OK){
        ESP_LOGE(TAG, "Failed to read data from LIS3MDL");
        return read_result;
    }
    int16_t x_row = (int16_t)(data[1] << 8 | data[0]);
    int16_t y_row = (int16_t)(data[3] << 8 | data[2]);
    int16_t z_row = (int16_t)(data[5] << 8 | data[4]);
    constexpr float counts_per_gauss = 6842.0f;
    _x_gauss = x_row / counts_per_gauss;
    _y_gauss = y_row / counts_per_gauss;
    _z_gauss = z_row / counts_per_gauss;
    ESP_LOGI(TAG, "Magnetometer readings: X: %.2f gauss, Y: %.2f gauss, Z: %.2f gauss",
             x_row / counts_per_gauss,
             y_row / counts_per_gauss,
             z_row / counts_per_gauss);
    
    

    return ESP_OK;
}