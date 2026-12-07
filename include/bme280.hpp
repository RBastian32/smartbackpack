#pragma once
#include "driver/i2c_master.h"
#include "esp_err.h"

struct BME280Readings{
    double temperature_celsius;
    double pressure_pa;
    double humidity_rh_percent;
    esp_err_t status = ESP_ERR_INVALID_STATE;
};

class BME280 {
public:
    esp_err_t init(i2c_master_bus_handle_t bus);
    BME280Readings read();
    BME280Readings last_readings() const { return _last_readings; }
    
private:
    i2c_master_dev_handle_t _dev = nullptr;
    static inline constexpr const char *BME280_TAG = "BME280";
    uint16_t dig_T1;
    int16_t dig_T2;
    int16_t dig_T3;

    uint16_t dig_P1;
    int16_t dig_P2;
    int16_t dig_P3;
    int16_t dig_P4;
    int16_t dig_P5;
    int16_t dig_P6;
    int16_t dig_P7;
    int16_t dig_P8;
    int16_t dig_P9;

    uint8_t dig_H1;
    int16_t dig_H2;
    uint8_t dig_H3;
    int16_t dig_H4;
    int16_t dig_H5;
    int8_t dig_H6;
    BME280Readings _last_readings{};
};

