#pragma once
#include "esp_err.h"
#include "driver/gpio.h"


class BootButton {
public:
   
    esp_err_t init();
    bool is_pressed();
    

private:
    gpio_num_t _pin = GPIO_NUM_0; // Default to GPIO0 for the boot button

};