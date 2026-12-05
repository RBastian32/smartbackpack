#include <fstream>
#include <iostream>
#include "BeatDetector.hpp"


int main()
{
    std::ifstream file("host_test/pulse_capture_20ms.txt");
    if (!file)
    {
        std::cerr << "Failed to open pulse_capture_20ms.txt" << std::endl;
        return 1;
    }
    int value;
    BeatDetector detector;
    int64_t counter = 0;

    while (file >> value)
    {
        int64_t timestamp = counter * 20000;
        if(detector.process(value, timestamp))
        {
            std::cout << "Beat detected at timestamp: " << timestamp << std::endl;
            std::cout << "Detector Last Interval: " << detector.last_interval_ms() << std::endl;
        }
        counter++;
    }
    std::cout << "Detector Peak: " << detector.peak() << std::endl;
    std::cout << "Detector Trough: " << detector.trough() << std::endl;
    
    return 0;
}