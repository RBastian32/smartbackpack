#include "AlarmBuzzer.hpp"
#include "esp_log.h"



esp_err_t AlarmBuzzer::init()
{
    gpio_config_t io_cfg = {};
    io_cfg.pin_bit_mask = 1ULL << BUZZER_PIN;
    io_cfg.mode = GPIO_MODE_OUTPUT;
    io_cfg.pull_up_en = GPIO_PULLUP_DISABLE;
    io_cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_cfg.intr_type = GPIO_INTR_DISABLE;
    esp_err_t err = gpio_config(&io_cfg);
    if(err != ESP_OK)
    {
        ESP_LOGE("AlarmBuzzer", "Failed to configure GPIO: %s", esp_err_to_name(err));
        return err;
    }
    set(false);
    return ESP_OK;
}

void AlarmBuzzer::set(bool on)
{
    gpio_set_level(BUZZER_PIN, on == BUZZER_ON ? 1 : 0);
}

