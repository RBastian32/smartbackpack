#pragma once
#include "esp_err.h"
#include "driver/i2c_master.h"
#include <cstdint>


class INA226
{
public:
    esp_err_t init(i2c_master_bus_handle_t bus);
    esp_err_t read();
    float bus_voltage_V() const{return _bus_V;}
    float current_mA() const{return _current_mA;}
    float power_mW() const{return _power_mW;}

private:
    float _bus_V = 0.0f;
    float _current_mA = 0.0f;
    float _power_mW = 0.0f;
    esp_err_t read_reg(uint8_t reg, uint16_t& value); //pass by ref so we can actually read the value out and still return err
    esp_err_t write_reg(uint8_t reg, uint16_t value); //pass by value because we are just writing that copy in
    static constexpr uint8_t ADDRESS = 0x40; //default I2C address for INA226
    static constexpr uint8_t REG_CONFIG = 0x00; 
    static constexpr uint8_t REG_SHUNT_VOLTAGE = 0x01;
    static constexpr uint8_t REG_BUS_VOLTAGE = 0x02;
    static constexpr uint8_t REG_POWER = 0x03;
    static constexpr uint8_t REG_CURRENT = 0x04;
    static constexpr uint8_t REG_MFG_ID = 0xFE; //Manufacturer ID register for INA226
    static constexpr uint16_t EXPECTED_MFG_ID = 0x5449; //Expected manufacturer ID for INA226
    static constexpr uint16_t EXPECTED_DIE_ID = 0x2260; //Expected die ID for INA226
    static constexpr uint8_t REG_DIE_ID = 0xFF; //Die ID register for INA226
    static constexpr uint16_t CONFIG_AVG16 = 0x4527; //Configuration value for 16 averages
    static constexpr float SHUNT_OHMS = 0.01f; //Shunt resistor value in ohms
    i2c_master_dev_handle_t _dev = nullptr; //I2C device handle for communication with INA226
};

