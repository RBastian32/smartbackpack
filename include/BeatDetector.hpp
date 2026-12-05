#pragma once
#include <cstdint>




class BeatDetector
{
public:
    
    bool process(int sample, int64_t time_us);
    int last_interval_ms() const { return _last_interval_ms; }

private:
    int64_t _last_beat_us = -1;
    int _last_interval_ms = 0;
    bool _in_beat = false;
    // fixed thresholds caused noisy readings and missed beats were
    // replaced by adaptive cycle max/min thresholds
    //int _lowthreshold; 
    //int _highthreshold;
    int _cycle_max = -1;
    int _cycle_min = 4097;
    bool _learning = true;
    int64_t _learning_start_us = -1;
    int _outlier_count = 0;
    int _peak = 0;
    int _trough = 0;
};