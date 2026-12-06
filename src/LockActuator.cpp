#include "LockActuator.hpp"
#include "esp_log.h"
#include "driver/gpio.h"
#include "esp_timer.h"



esp_err_t LockActuator::init() 
{
    gpio_config_t io_cfg{};
    io_cfg.pin_bit_mask = (1ULL << LockActuator::IN1_PIN) | (1ULL << LockActuator::IN2_PIN);
    io_cfg.mode = GPIO_MODE_OUTPUT;
    io_cfg.pull_up_en = GPIO_PULLUP_DISABLE;
    io_cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_cfg.intr_type = GPIO_INTR_DISABLE;
    esp_err_t err = gpio_config(&io_cfg);
    if(err != ESP_OK)
    {
        ESP_LOGE("LockActuator", "Failed to configure GPIO: %d", err);
        
        return err;
    }
    stop();
    return ESP_OK;
}

void LockActuator::drive(int in1, int in2, int64_t now_us)
{
    gpio_set_level(IN1_PIN,  0);
    gpio_set_level(IN2_PIN,  0);
    gpio_set_level(IN1_PIN, in1);
    gpio_set_level(IN2_PIN, in2);
    _moving = true;
    _started_us = now_us;
}

esp_err_t LockActuator::lock(int64_t now_us){drive(0, 1, now_us); return ESP_OK;}
esp_err_t LockActuator::unlock(int64_t now_us){drive(1, 0, now_us); return ESP_OK;}

esp_err_t LockActuator::update(int64_t now_us)
{
    if(_moving && (now_us - _started_us >= TRAVEL_US))
    {
        stop();
    }
    return ESP_OK;
}


void LockActuator::stop()
{
    gpio_set_level(IN1_PIN, 0);
    gpio_set_level(IN2_PIN, 0);
    _moving = false;
}