#include "BeatDetector.hpp"


static constexpr int64_t refractory_period_us = 400000;

bool BeatDetector::process(int sample, int64_t time_us)
{
    if(!_in_beat)
    {
        if(_last_beat_us == -1 || time_us - _last_beat_us > refractory_period_us)
        {
            if(sample > _highthreshold)
            {
                if(_last_beat_us != -1)
                {
                    _last_interval_ms = static_cast<int>((time_us - _last_beat_us) / 1000);
                }
                _in_beat = true;
                _last_beat_us = time_us;
                return true;
            }
            
        }
    }
    if(_in_beat && sample < _lowthreshold)
    {
        _in_beat = false;
    }
    return false;
}