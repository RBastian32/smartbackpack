#include "SecurityMonitor.hpp"
#include <iostream>

void check(const char *name, bool passed)
{
    std::cout << (passed ? "[PASS] " : "[FAIL] ") << name << std::endl;
}



int main()
{
    SecurityMonitor securityMonitor;
    
    check("Security system is disarmed", securityMonitor.state() == SecurityStatus::disarmed);
    bool armed_ok = securityMonitor.arm(0);
    check("Arming security system", armed_ok);
    check("State is arming after armed", securityMonitor.state() == SecurityStatus::arming);
    check("armd(100) returns false", securityMonitor.arm(100) == false);
    securityMonitor.reset();
    check("Reset security system", securityMonitor.state() == SecurityStatus::disarmed);

    IMUReading still ;
    still.accel_z = 1.0f;
    still.valid = true;

    SecurityMonitor securityMonitor2;
    securityMonitor2.arm(0);
    for(int64_t t = 0; t < 5000; t += 20)
    {
        securityMonitor2.update(still, t);
    }
    check("Still arming at 4980ms", securityMonitor2.state() == SecurityStatus::arming);
    securityMonitor2.update(still, 5000);
    check("armed at 5000ms", securityMonitor2.state() == SecurityStatus::armed);
    SecurityMonitor securityMonitor3;
    securityMonitor3.arm(0);
    IMUReading shake = still;
    shake.accel_z = 2.0f;
    shake.valid = true;
    //never settles triggers alarm
    for(int64_t t = 0; t <= 15000; t += 20)
    {
        securityMonitor3.update(shake, t);
    }
    check("Shake triggers alarm", securityMonitor3.state() == SecurityStatus::alarm);
    IMUReading tilt = still;
    tilt.accel_x = 1.0f;
    tilt.accel_z = 0.0f;
    
    securityMonitor2.update(still, 5020);
    check("Still while armed stays armed", securityMonitor2.state() == SecurityStatus::armed);
    securityMonitor2.update(tilt, 5040);
    check("Tilt triggers alarm after 5040ms", securityMonitor2.state() == SecurityStatus::alarm);
    securityMonitor2.update(still, 5060);
    check("Tilt triggers alarm after 5060ms", securityMonitor2.state() == SecurityStatus::alarm);
    
}