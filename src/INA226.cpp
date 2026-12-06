#include "INA226.hpp"
#include "esp_log.h"

static const char* TAG = "INA226";

// Read one 16-bit register: send the register number, read 2 bytes (high byte first).
esp_err_t INA226::read_reg(uint8_t reg, uint16_t& value)
{
    uint8_t data[2] = {0};
    esp_err_t err = i2c_master_transmit_receive(_dev, &reg, 1, data, 2, 100);
    if (err != ESP_OK) return err;
    value = static_cast<uint16_t>((data[0] << 8) | data[1]);
    return ESP_OK;
}

// Write one 16-bit register: register number, then high byte, then low byte.
esp_err_t INA226::write_reg(uint8_t reg, uint16_t value)
{
    const uint8_t out[3] = {reg, static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value & 0xFF)};
    return i2c_master_transmit(_dev, out, sizeof(out), 100);
}

esp_err_t INA226::init(i2c_master_bus_handle_t bus)
{
    i2c_device_config_t cfg{};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address = ADDRESS;
    cfg.scl_speed_hz = 100000;
    esp_err_t err = i2c_master_bus_add_device(bus, &cfg, &_dev);
    if (err != ESP_OK) return err;

    // Prove it's really an INA226 (the INA219 has no ID registers).
    uint16_t mfg = 0, die = 0;
    err = read_reg(REG_MFG_ID, mfg);
    if (err != ESP_OK) return err;
    err = read_reg(REG_DIE_ID, die);
    if (err != ESP_OK) return err;
    ESP_LOGI(TAG, "Manufacturer ID 0x%04X, die ID 0x%04X", mfg, die);
    if (mfg != 0x5449 || die != 0x2260)
    {
        ESP_LOGE(TAG, "Not an INA226 at 0x%02X", ADDRESS);
        return ESP_ERR_NOT_FOUND;
    }

    // Default config is 0x4127; 0x4527 = average 16 samples so a motor load reads steady.
    return write_reg(REG_CONFIG, CONFIG_AVG16);
}

esp_err_t INA226::read()
{
    uint16_t raw_bus = 0, raw_shunt = 0;
    esp_err_t err = read_reg(REG_BUS, raw_bus);
    if (err != ESP_OK) return err;
    err = read_reg(REG_SHUNT, raw_shunt);
    if (err != ESP_OK) return err;

    _bus_V = raw_bus * 0.00125f;                                       // 1.25 mV per count, no shift
    const float shunt_mV = static_cast<int16_t>(raw_shunt) * 0.0025f;  // 2.5 uV per count, signed
    _current_mA = shunt_mV / SHUNT_OHMS;
    _power_mW = _bus_V * _current_mA;
    ESP_LOGI(TAG, "%.3f V  %.1f mA  %.1f mW", _bus_V, _current_mA, _power_mW);
    return ESP_OK;
}

