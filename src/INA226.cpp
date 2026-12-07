#include "INA226.hpp"
#include "esp_log.h"


esp_err_t INA226::read_reg(uint8_t reg, uint16_t& value)
{
    uint8_t data[2]; //2bytes of 8-bit data
    esp_err_t read_result = i2c_master_transmit_receive(_dev, &reg, sizeof(reg), data, sizeof(data), 100);
    if (read_result != ESP_OK) {
        return read_result;
    }
    value = (static_cast<uint16_t>(data[0]) << 8) | data[1];
    return ESP_OK;
}

esp_err_t INA226::write_reg(uint8_t reg, uint16_t value)
{
    uint8_t highbit =  static_cast<uint8_t>(value >> 8); //mask off highbyte, shift down 8 bits
    uint8_t lowbit = static_cast<uint8_t>(value & 0xFF); // mask off lowbyte, & with 0xFF
    uint8_t data[3] = {reg, highbit, lowbit}; //build array to transmit 1 byte at a time over i2c
    return i2c_master_transmit(_dev, data, sizeof(data), 100);
}

esp_err_t INA226::init(i2c_master_bus_handle_t bus)
{
    i2c_device_config_t cfg = {};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address = ADDRESS;
    cfg.scl_speed_hz = 100000; // set the I2C clock speed to 100kHz
    esp_err_t add_result = i2c_master_bus_add_device(bus, &cfg, &_dev);
    if (add_result != ESP_OK) {
        ESP_LOGE("INA226", "Failed to add device to I2C bus: %s", esp_err_to_name(add_result));
        return add_result;
    }
    else ESP_LOGI("INA226", "Device added to I2C bus successfully");

    uint16_t mfg_id = 0;
    esp_err_t mfg_result = read_reg(REG_MFG_ID, mfg_id);
    if(mfg_result != ESP_OK) {
        ESP_LOGE("INA226", "Failed to read manufacturer ID: %s", esp_err_to_name(mfg_result));
        return mfg_result;
    }
    if(mfg_id != EXPECTED_MFG_ID) 
    {
        ESP_LOGE("INA226", "Unexpected manufacturer ID: 0x%04X", mfg_id);
        return ESP_FAIL;
    }
    else ESP_LOGI("INA226", "Manufacturer ID verified: 0x%04X", mfg_id);

    uint16_t die_id = 0;
    esp_err_t die_result = read_reg(REG_DIE_ID, die_id);
    if(die_result != ESP_OK) {
        ESP_LOGE("INA226", "Failed to read die ID: %s", esp_err_to_name(die_result));
        return die_result;
    }
    if(die_id != EXPECTED_DIE_ID) 
    {
        ESP_LOGE("INA226", "Unexpected die ID: 0x%04X", die_id);
        return ESP_FAIL;
    }
    else 
    {
        ESP_LOGI("INA226", "Die ID verified: 0x%04X", die_id);
    }

    return write_reg(REG_CONFIG, CONFIG_AVG16);
}

esp_err_t INA226::read()
{
    uint16_t bus_voltage_raw = 0;
    esp_err_t bus_result = read_reg(REG_BUS_VOLTAGE, bus_voltage_raw);
    if(bus_result != ESP_OK) 
    {
        ESP_LOGE("INA226", "Failed to read bus voltage: %s", esp_err_to_name(bus_result));
        return bus_result;
    }
    uint16_t shunt_voltage_raw = 0;
    esp_err_t shunt_result = read_reg(REG_SHUNT_VOLTAGE, shunt_voltage_raw);
    if(shunt_result != ESP_OK) 
    {
        ESP_LOGE("INA226", "Failed to read shunt voltage: %s", esp_err_to_name(shunt_result));
        return shunt_result;
    }
    _bus_V = static_cast<float>(bus_voltage_raw) * 1.25e-3f;//1.25mV per count so multiply by 1.25e-3 to get volts
    _current_mA = static_cast<int16_t>(shunt_voltage_raw) * 2.5e-3f / SHUNT_OHMS;//2.5mV per count so multiply by 2.5e-3 to get volts and divide by shunt resistance to get current in mA
    _power_mW = _bus_V * _current_mA;

    return ESP_OK;
}