#pragma once
#include "IMUReading.hpp"
#include <cstdint>

enum class SecurityStatus
{
    disarmed = 0,
    arming = 1,
    armed = 2,
    alarm = 3
};

class SecurityMonitor
{
public:
    bool arm (int64_t now_ms);
    void reset();
    void update(const IMUReading& reading, int64_t now_ms);
    SecurityStatus state() const { return _status; }

private:
    SecurityStatus _status = SecurityStatus::disarmed;
    int64_t _arming_start_ms = 0;
    int64_t _still_since_ms = -1;
    float _base_x = 0.0f,
          _base_y = 0.0f,
          _base_z = 0.0f;

};


