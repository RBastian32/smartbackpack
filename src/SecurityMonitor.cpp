#include "SecurityMonitor.hpp"
#include <cmath>



bool SecurityMonitor::arm(int64_t now_ms)
{
    if(_status != SecurityStatus::disarmed)
    {
        return false;
    }
    _status = SecurityStatus::arming;
    _arming_start_ms = now_ms;
    _still_since_ms = -1;
    return true;
    
}

void SecurityMonitor::reset()
{
    _status = SecurityStatus::disarmed;
    _still_since_ms = -1;
}

void SecurityMonitor::update(const IMUReading& reading, int64_t now_ms)
{
    if(_status == SecurityStatus::disarmed || _status == SecurityStatus::alarm) return;
    const float mag = std::sqrt(reading.accel_x * reading.accel_x + reading.accel_y * reading.accel_y + reading.accel_z * reading.accel_z);
    const float gyro = std::sqrt(reading.gyro_x * reading.gyro_x + reading.gyro_y * reading.gyro_y + reading.gyro_z * reading.gyro_z);
    if(_status == SecurityStatus::armed)
    {
        const float dx = reading.accel_x - _base_x;
        const float dy = reading.accel_y - _base_y;
        const float dz = reading.accel_z - _base_z;
        const float dmag = std::sqrt(dx * dx + dy * dy + dz * dz);
        const bool shake = std::fabs(mag - 1.0f) > 0.45f;
        const bool moved = dmag > 0.18f || gyro > 25.0f;
        if(shake || moved)
        {
            _status = SecurityStatus::alarm;
        }
        return;
    }
    if(now_ms - _arming_start_ms >= 15000)//not settled
    {
        _status = SecurityStatus::alarm;
        return;
    } 
    const bool still = std::fabs(mag - 1.0f) <= 0.1 && gyro <= 8.0f;
    
    
    
    if(!still)
    {
        _still_since_ms = -1;
        return;
    }
    if(_still_since_ms == -1)
    {
        _still_since_ms = now_ms;
    }
    // check if still for long enough and arming period has passed an initial settling time
    if(now_ms - _still_since_ms >= 2000 && now_ms - _arming_start_ms >= 5000)
    {
        //set accell and gyro values
        _base_x = reading.accel_x;
        _base_y = reading.accel_y;
        _base_z = reading.accel_z;
        _status = SecurityStatus::armed;
    }
}
