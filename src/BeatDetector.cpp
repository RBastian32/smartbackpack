#include "BeatDetector.hpp"
#include <algorithm>

static constexpr int64_t refractory_period_us = 400000;
static constexpr int64_t block_period_us = 2000000;

bool BeatDetector::process(int sample, int64_t time_us)
{
    _block_max = std::max(_block_max, sample);
    _block_min = std::min(_block_min, sample);

    // first block?
    if (_block_start_us == -1)
    {
        _block_start_us = time_us;
    }
    // block ended? call end_block() and empty the block stats

    if (time_us - _block_start_us > block_period_us)
    {
        end_block();
        _block_max = -1;
        _block_min = 4098; // initialize to a large value
        _block_start_us = time_us;
    }

    if (_learning)
    {
        return false;
    }

    const int amplitude = _peak - _trough;
    const int threshold = _trough + amplitude * 80 / 100;
    const int low = _trough + amplitude * 50 / 100;

    // deleted beat detection code repasted
    if (!_in_beat)
    {
        if (_last_beat_us == -1 || time_us - _last_beat_us > refractory_period_us)
        {
            if (sample > threshold)
            {
                if (_last_beat_us != -1)
                {
                    _last_interval_ms = static_cast<int>((time_us - _last_beat_us) / 1000);
                    if (_last_interval_ms >= 300 && _last_interval_ms <= 2000)
                    {

                        _last_values[_next_value_index] = _last_interval_ms;
                        _next_value_index = (_next_value_index + 1) % 5;
                        if (_current_value_count < 5)
                            _current_value_count++;
                    }
                }
                _in_beat = true;
                _last_beat_us = time_us;
                return true;
            }
        }
    }
    if (_in_beat && sample < low)
    {
        _in_beat = false;
    }
    return false;
}

void BeatDetector::end_block()
{
    if (_learning)
    {
        _peak = _block_max;
        _trough = _block_min;
        _learning = false;
        return;
    }
    const int amplitude = _peak - _trough;
    const int block_amplitude = _block_max - _block_min;
    const bool too_big = block_amplitude * 2 > amplitude * 3;
    const bool too_small = block_amplitude * 3 < amplitude * 2; // 2/3 of amplitude
    if (too_big || too_small)
    {
        _outlier_count++;
        // handle outlier
        if (_outlier_count >= 2)
        {
            _peak = _block_max;
            _trough = _block_min;
            _outlier_count = 0;
        }
        // smoothing
    }
    else
    {
        _outlier_count = 0;
        _peak = (3 * _peak + _block_max) / 4;
        _trough = (3 * _trough + _block_min) / 4;
    }
}

int BeatDetector::bpm() const
{
    if (_current_value_count < 5)
    {
        return 0;
    }
    std::array<int, 5> intervals = _last_values;
    // sort intervals to remove outliers
    std::sort(intervals.begin(), intervals.end());
    // take the middle element
    const int median_interval = intervals[2];
    return 60000 / median_interval;
}