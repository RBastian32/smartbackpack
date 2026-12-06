#pragma once
#include "esp_err.h"
#include "driver/i2c_master.h"
#include "IMUReading.hpp"





class LSM6DSOX
{
public:
    esp_err_t init(i2c_master_bus_handle_t bus);
    esp_err_t read();
    IMUReading get_reading() const { return _reading; }
private:
    i2c_master_dev_handle_t _dev;
    IMUReading _reading;
    
    

};