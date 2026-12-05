#pragma once
#include <cstdint>
#include <array>
#include <cstddef>





class BeatDetector
{
public:
    
    bool process(int sample, int64_t time_us);
    int last_interval_ms() const { return _last_interval_ms; }
    int peak() const { return _peak; }
    int trough() const { return _trough; }
    int bpm() const;

private:
    int64_t _last_beat_us = -1;
    int _last_interval_ms = 0;
    bool _in_beat = false;
    // fixed thresholds caused noisy readings and missed beats were
    // replaced by adaptive cycle max/min thresholds
    //int _lowthreshold; 
    //int _highthreshold;
    //adaptive cycle showed better performance than fixed thresholds
    // still haveing problems with outliers, trying 2s blocks now
    int _block_max = -1;
    int _block_min = 4097;
    bool _learning = true;
    int64_t _block_start_us = -1;
    int _outlier_count = 0;
    int _peak = 0;
    int _trough = 0;
    void end_block();
    std::array<int, 5> _last_values = {0};
    std::size_t _next_value_index = 0;
    int _current_value_count = 0;
};