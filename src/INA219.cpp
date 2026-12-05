#include "INA219.hpp"
#include "esp_log.h"
#include "driver/i2c_master.h"

static const char* TAG = "INA219";


esp_err_t INA219::init(i2c_master_bus_handle_t bus){
    i2c_device_config_t INA219_cfg{};
    INA219_cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    INA219_cfg.device_address = 0x40; // Default I2C address for INA219
    INA219_cfg.scl_speed_hz = 100000; // 100 kHz standard I2C speed
    esp_err_t add_result = i2c_master_bus_add_device(bus, &INA219_cfg, &_dev);
    if(add_result != ESP_OK){
        ESP_LOGE(TAG, "Failed to add I2C device");
        return add_result;
    }
    uint8_t config_reg = 0x00; // Identification register for INA219
    uint8_t config_bytes[2];
    esp_err_t read_result = i2c_master_transmit_receive(_dev, &config_reg, sizeof(config_reg), config_bytes, sizeof(config_bytes), 100);
    if(read_result != ESP_OK){
        ESP_LOGE(TAG, "Failed to read identification register");
        return read_result;
    }
    //else ESP_LOGI(TAG, "INA219 initialized successfully");
    ESP_LOGI(TAG, "Read configuration register: 0x%02X 0x%02X", config_bytes[0], config_bytes[1]);

    const uint16_t config = static_cast<uint16_t>((config_bytes[0] << 8) | config_bytes[1]);
    ESP_LOGI(TAG, "Configuration: 0x%04X", config);


    return ESP_OK;
}

esp_err_t INA219::read(){
    uint8_t reg_addr = 0x02; 
    uint8_t data[2] = {0};
    esp_err_t read_result = i2c_master_transmit_receive(_dev, &reg_addr, sizeof(reg_addr), data, sizeof(data), 100);
    if(read_result != ESP_OK){
        ESP_LOGE(TAG, "Failed to read bus voltage register");
        return read_result;
    }
    const uint16_t raw_val = static_cast<uint16_t>((data[0] << 8) | data[1]);
    const uint16_t counts = raw_val >> 3;
    const float bus_voltage = counts * 0.004f; // Each count represents 4 mV
    ESP_LOGI(TAG, "Bus voltage: %.3f V", bus_voltage);
    
    uint8_t shunt_reg_addr = 0x01; 
    uint8_t shunt_data[2] = {0};
    esp_err_t shunt_read_result = i2c_master_transmit_receive(_dev, &shunt_reg_addr, sizeof(shunt_reg_addr), shunt_data, sizeof(shunt_data), 100);
    if(shunt_read_result != ESP_OK){
        ESP_LOGE(TAG, "Failed to read shunt voltage register");
        return shunt_read_result;
    }
    const int16_t shunt_count = static_cast<int16_t>((shunt_data[0] << 8) | shunt_data[1]);
    const float shunt_voltage = shunt_count * 0.01f; // Each count represents 10 uV
    ESP_LOGI(TAG, "Shunt voltage: %.3f mV", shunt_voltage);
    constexpr float shunt_resistance_ohms = 0.1f; 
    const float current_ma = shunt_voltage / shunt_resistance_ohms; // Convert to mA
    const float power_mw = bus_voltage * current_ma; // Power in mW
    ESP_LOGI(TAG, "Power: %.3f mW", power_mw);
    ESP_LOGI(TAG, "Current: %.3f mA", current_ma);

    return ESP_OK;
}