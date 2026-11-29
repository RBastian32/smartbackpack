#pragma once
#include "esp_err.h"
#include "driver/i2c_master.h"

class LIS3MDL
{
public:
    esp_err_t init(i2c_master_bus_handle_t bus);
    esp_err_t read();
private:
    i2c_master_dev_handle_t _dev = nullptr;
};