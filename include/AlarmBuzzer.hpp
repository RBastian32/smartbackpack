#pragma once
#include "esp_err.h"
#include "driver/gpio.h"


class AlarmBuzzer
{
public:
    esp_err_t init();
    void set(bool on);

private:
    static constexpr gpio_num_t BUZZER_PIN = GPIO_NUM_7;
    static constexpr bool BUZZER_ON = true; // active high


};