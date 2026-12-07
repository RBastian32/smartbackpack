#pragma once
#include "esp_err.h"
#include "driver/i2c_master.h"

class LIS3MDL
{
public:
    esp_err_t init(i2c_master_bus_handle_t bus);
    esp_err_t read();
    float x_gauss()const { return _x_gauss; }
    float y_gauss()const { return _y_gauss; }
    float z_gauss()const { return _z_gauss; }
private:
    i2c_master_dev_handle_t _dev = nullptr;
    float _x_gauss = 0.0;
    float _y_gauss = 0.0;
    float _z_gauss = 0.0;
};