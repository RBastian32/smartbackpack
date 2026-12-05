#pragma once
#include "esp_adc/adc_oneshot.h"
#include <atomic>
#include "esp_timer.h"


class PulseMonitor
{
public:
    
    esp_err_t read_pulse(int &raw_adc);
    esp_err_t init();
    esp_err_t start_sampling();
    unsigned take_sample_count();
    unsigned take_longest_gap_us();
    int latest_raw() const;
    int average_raw () const;
    
private:
    adc_oneshot_unit_handle_t _adc_unit = nullptr;
    adc_channel_t _adc_channel = ADC_CHANNEL_0;
    static void sample_tick(void* context);
    esp_timer_handle_t _sample_timer = nullptr;
    std::atomic<unsigned> _samples_ok{0};
    int64_t _previous_sample_us = 0;
    std::atomic<unsigned> _longest_gap_us{0};
    std::atomic<int> _latest_raw{0};
    
    int _window_sum = 0;
    unsigned _window_count = 0;
    std::atomic<int> _average_raw{0};

};