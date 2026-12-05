#include "pulse_monitor.hpp"
#include "esp_log.h"

esp_err_t PulseMonitor::init()
{
    adc_oneshot_unit_init_cfg_t init_cfg = {};
    init_cfg.unit_id = ADC_UNIT_1;
    const esp_err_t result = adc_oneshot_new_unit(&init_cfg, &_adc_unit);
    if (result != ESP_OK)
    {
        ESP_LOGE("PulseMonitor", "Failed to initialize ADC unit");
        return result;
    }
    adc_oneshot_chan_cfg_t channel_cfg = {};
    channel_cfg.atten = ADC_ATTEN_DB_12;
    channel_cfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    const esp_err_t chan_result = adc_oneshot_config_channel(_adc_unit, _adc_channel, &channel_cfg);
    if (chan_result != ESP_OK)
    {
        ESP_LOGE("PulseMonitor", "Failed to configure ADC channel");
        adc_oneshot_del_unit(_adc_unit);
        _adc_unit = nullptr;
        return chan_result;
    }

    return ESP_OK;
}

esp_err_t PulseMonitor::read_pulse(int &raw_adc)
{

    return adc_oneshot_read(_adc_unit, _adc_channel, &raw_adc);
}

esp_err_t PulseMonitor::start_sampling()
{
    esp_timer_create_args_t args{};
    args.callback = sample_tick;
    args.arg = this;
    args.dispatch_method = ESP_TIMER_TASK;
    const esp_err_t timer_result = esp_timer_create(&args, &_sample_timer);
    if (timer_result != ESP_OK)
    {
        ESP_LOGE("PulseMonitor", "Failed to create sample timer");
        _sample_timer = nullptr;
        return timer_result;
    }
    const esp_err_t start_result = esp_timer_start_periodic(_sample_timer, 2000);
    if (start_result != ESP_OK)
    {
        ESP_LOGE("PulseMonitor", "Failed to start sample timer");
        esp_timer_delete(_sample_timer);
        _sample_timer = nullptr;
        return start_result;
    }

    return ESP_OK;
}

void PulseMonitor::sample_tick(void *context)
{
    PulseMonitor *self = static_cast<PulseMonitor *>(context);
    int raw_adc;
    if (self->read_pulse(raw_adc) == ESP_OK)
    {
        const int64_t now_us = esp_timer_get_time();
        if (self->_beat_detector.process(raw_adc, now_us))
        {
            self->_beats++;
            self->_interval_ms.store(self->_beat_detector.last_interval_ms());
            self->_bpm.store(self->_beat_detector.bpm());
        }
        self->_samples_ok++;
        self->_latest_raw.store(raw_adc);
        self->_window_sum += raw_adc;
        self->_window_count++;
        if (self->_window_count >= 10)
        {
            self->_average_raw.store(self->_window_sum / static_cast<int>(self->_window_count));
            self->_window_sum = 0;
            self->_window_count = 0;
        }
        if (self->_previous_sample_us != 0)
        {
            const unsigned gap_us = static_cast<unsigned>(now_us - self->_previous_sample_us);
            unsigned current = self->_longest_gap_us.load();
            while (gap_us > current && !self->_longest_gap_us.compare_exchange_weak(current, gap_us))
            {
            };
        }
        self->_previous_sample_us = now_us;
    }
}

unsigned PulseMonitor::take_sample_count()
{
    return _samples_ok.exchange(0);
}

unsigned PulseMonitor::take_longest_gap_us()
{
    return _longest_gap_us.exchange(0);
}

int PulseMonitor::latest_raw() const
{
    return _latest_raw.load();
}

int PulseMonitor::average_raw() const
{
    return _average_raw.load();
}
unsigned PulseMonitor::take_beats()
{
    return _beats.exchange(0);
}

int PulseMonitor::interval_ms() const
{
    return _interval_ms.load();
}

int PulseMonitor::bpm() const
{
    return _bpm.load();
}


