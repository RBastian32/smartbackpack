#pragma once
#include "esp_err.h"
#include "driver/gpio.h"
#include <cstdint>


class LockActuator {
public:
    esp_err_t init();
    esp_err_t lock(int64_t now_us);
    esp_err_t unlock(int64_t now_us);
    esp_err_t update(int64_t now_us);
    void stop();
private:
    void drive(int in1, int in2, int64_t now_us);
    static constexpr gpio_num_t IN1_PIN = GPIO_NUM_6;
    static constexpr gpio_num_t IN2_PIN = GPIO_NUM_21;
    static constexpr int64_t TRAVEL_US = 4500 * 1000; //4500 ms in microseconds
    bool _moving = false;
    int64_t _started_us = 0;
};