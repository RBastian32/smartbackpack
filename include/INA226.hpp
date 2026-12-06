#pragma once
#include "esp_err.h"
#include "driver/i2c_master.h"
#include <cstdint>


class INA226
{
public:
    esp_err_t init(i2c_master_bus_handle_t bus);
    esp_err_t read();
    float bus_voltage_V() const {return _bus_V;}
    float current_mA() const {return _current_mA;}
    float power_mW() const {return _power_mW;}


private:
    float _bus_V = 0.0f;
    float _current_mA = 0.0f;
    float _power_mW = 0.0f;
    esp_err_t read_reg(uint8_t reg, uint16_t& value);
    esp_err_t write_reg(uint8_t reg, uint16_t value);
    static constexpr uint8_t ADDRESS = 0x40; 
    static constexpr uint8_t REG_CONFIG = 0x00;
    static constexpr uint8_t REG_SHUNT = 0x01;
    static constexpr uint8_t REG_BUS = 0x02;
    static constexpr uint8_t REG_MFG_ID = 0xFE;
    static constexpr uint8_t REG_DIE_ID = 0xFF;
    static constexpr uint16_t CONFIG_AVG16 = 0x4527;
    static constexpr float SHUNT_OHMS = 0.01;
    i2c_master_dev_handle_t _dev = nullptr;
};
