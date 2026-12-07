#pragma once
#include "esp_err.h"
#include "driver/uart.h"
#include <cstddef>


class GPS{
    public:
        esp_err_t init();
        esp_err_t read();
        bool has_fix()const { return _has_fix;}
        double latitude()const { return _latitude;}
        double longitude()const { return _longitude;}
    private:
        char _sentence[128]{};
        double _latitude = 0.0;
        double _longitude = 0.0;
        bool _has_fix = false;
        int _fix_quality = 0;
        std::size_t _sentence_len = 0;
        void consume_byte(char byte);
        void parse_rmc();
        void parse_gga();
        
};