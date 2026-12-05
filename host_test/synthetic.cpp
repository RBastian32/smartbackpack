#include <cstdint>
#include <iostream>
#include "BeatDetector.hpp"

int ramp(int64_t t, int64_t t0, int a, int64_t t1, int b)
{
    // point slope form: y = a + (t - t0) * (b - a) / (t1 - t0)
    return static_cast<int>(a + (t - t0) * (b - a) / (t1 - t0)); 
}

int fake_sample(int64_t ms_in_beat, int trough, int swing)
{
    const int peak = trough + swing;
    const int dip30 = trough + (swing * 30 / 100);
    const int low10 = trough + (swing * 10 / 100);
    const int bump = trough + (swing * 72 / 100);

    if(ms_in_beat < 80) return ramp(ms_in_beat, 0, trough, 80, peak);
    if(ms_in_beat < 200) return ramp(ms_in_beat, 80, peak, 200, dip30);
    if(ms_in_beat < 300) return ramp(ms_in_beat, 200, dip30, 300, low10);
    if(ms_in_beat < 600) return ramp(ms_in_beat, 300, low10, 600, bump);
    if(ms_in_beat < 700) return ramp(ms_in_beat, 600, bump, 700, low10);
    if(ms_in_beat < 800) return ramp(ms_in_beat, 700, low10, 800, trough);
    return trough;
}

int main()
{
    constexpr int64_t beat_ms = 950;
    constexpr int64_t step_us = 2000; // 2 ms
    constexpr int64_t total_us = 30 * beat_ms * 1000;

    BeatDetector detector;

    for(int64_t time_us = 0; time_us < total_us; time_us += step_us)
    {
        const int64_t beat_number = time_us / 1000 / beat_ms;
        const int64_t ms_in_beat = (time_us / 1000) % beat_ms;
        int swing = 1000;
        if(beat_number == 12) swing = 2000;
        if(beat_number >= 18) swing = 1800;
        int sample = fake_sample(ms_in_beat, 1500, swing);
        if(detector.process(sample, time_us))
        {
            std::cout << "Beat " << beat_number
            << " at " << ms_in_beat << " ms in"
            << " interval " << detector.last_interval_ms()
            << " peak " << detector.peak() 
            << " trough " << detector.trough()
            << std::endl;

        }
    }
    return 0;
}