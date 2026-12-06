#include "LSM6DSOX.hpp"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

esp_err_t LSM6DSOX::init(i2c_master_bus_handle_t bus)
{
    // Initialize the sensor here
    i2c_device_config_t LSM6DSOX_cfg {};
    LSM6DSOX_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    LSM6DSOX_cfg.device_address = 0x6A; // default I2C address for LSM6DSOX
    LSM6DSOX_cfg.scl_speed_hz = 100000; // 100 kHz i2c speed
    esp_err_t add_return = i2c_master_bus_add_device(bus, &LSM6DSOX_cfg, &_dev);
    if (add_return != ESP_OK) {
        ESP_LOGE("LSM6DSOX", "Failed to add device to I2C bus");
        return add_return;
    }
    uint8_t id_reg = 0x0F; // WHO_AM_I returns the chip id when used
    uint8_t chip_id = 0;
    esp_err_t read_result = i2c_master_transmit_receive(_dev, &id_reg, 1, &chip_id, 1, 100);
    if (read_result != ESP_OK) {
        ESP_LOGE("LSM6DSOX", "Failed to read chip id register");
        return read_result;
    }
    if(chip_id != 0x6C) { // Expected chip ID for LSM6DSOX
        ESP_LOGE("LSM6DSOX", "Unexpected chip id: 0x%02X", chip_id);
        return ESP_FAIL;
    }
    else{
        //ESP_LOGI("LSM6DSOX", "LSM6DSOX initialized successfully");
    }

    uint8_t accel_config_write[2] = {0x10, 0x30}; // accelerometer control register 1: address 0x10, value 0x10
    esp_err_t accel_config_result = i2c_master_transmit(_dev, accel_config_write, sizeof(accel_config_write), 100);
    if (accel_config_result != ESP_OK) {
        ESP_LOGE("LSM6DSOX", "Failed to configure accelerometer");
        return accel_config_result;
    }
    uint8_t gyro_config_write[2] = {0x11, 0x30}; // gyroscope control register 1: address 0x11, value 0x30
    esp_err_t gyro_config_result = i2c_master_transmit(_dev, gyro_config_write, sizeof(gyro_config_write), 100);
    if (gyro_config_result != ESP_OK) {
        ESP_LOGE("LSM6DSOX", "Failed to configure gyroscope");
        return gyro_config_result;
    }
    const uint8_t read_config_write[2] = {0x12, 0x44};

    return i2c_master_transmit(_dev, read_config_write, sizeof(read_config_write), 100); // return success if both accelerometer and gyroscope are configured successfully
}

esp_err_t LSM6DSOX::read()
{
    uint8_t motion_reg = 0x22; // address of the motion status register
    uint8_t motion_data[12]{};
    constexpr float g_per_count = 0.000061;
    constexpr float dps_per_count = 0.00875;
    esp_err_t read_result = i2c_master_transmit_receive(_dev, &motion_reg, 1, motion_data, sizeof(motion_data), 100);
    if (read_result != ESP_OK) {
        ESP_LOGE("LSM6DSOX", "Failed to read motion status register");
        _reading.valid = false;
        return read_result;
    }
    int16_t x_raw  = static_cast<int16_t>(motion_data[6] | motion_data[7] << 8);
    int16_t y_raw  = static_cast<int16_t>(motion_data[8] | motion_data[9] << 8);
    int16_t z_raw  = static_cast<int16_t>(motion_data[10] | motion_data[11] << 8);
    
    int16_t gx_raw = static_cast<int16_t>(motion_data[0] | motion_data[1] << 8);
    int16_t gy_raw = static_cast<int16_t>(motion_data[2] | motion_data[3] << 8);
    int16_t gz_raw = static_cast<int16_t>(motion_data[4] | motion_data[5] << 8);
    ESP_LOGI("LSM6DSOX", "Accelerometer data - X: %.6f g, Y: %.6f g, Z: %.6f g", x_raw * g_per_count, y_raw * g_per_count, z_raw * g_per_count);
    ESP_LOGI("LSM6DSOX", "Gyroscope data - X: %.6f dps, Y: %.6f dps, Z: %.6f dps", gx_raw * dps_per_count, gy_raw * dps_per_count, gz_raw * dps_per_count);
    //put the readings into the _reading struct
    _reading.accel_x = x_raw * g_per_count;
    _reading.accel_y = y_raw * g_per_count;
    _reading.accel_z = z_raw * g_per_count;
    _reading.gyro_x = gx_raw * dps_per_count;
    _reading.gyro_y = gy_raw * dps_per_count;
    _reading.gyro_z = gz_raw * dps_per_count;
    _reading.valid = true;

    return ESP_OK;
}


