#include "GPS.hpp"
#include "esp_err.h"
#include "esp_log.h"
#include <cstdint>
#include <charconv>
#include <cstring>
#include <cmath>

static const char *TAG = "GPS";
esp_err_t GPS::init()
{
    uart_config_t cfg{};
    cfg.baud_rate = 9600;
    cfg.data_bits = UART_DATA_8_BITS;
    cfg.parity = UART_PARITY_DISABLE;
    cfg.stop_bits = UART_STOP_BITS_1;
    cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    cfg.source_clk = UART_SCLK_DEFAULT;

    const esp_err_t cfg_result = uart_param_config(UART_NUM_1, &cfg);
    if (cfg_result != ESP_OK)
    {
        return cfg_result;
    }
    const esp_err_t pins_result = uart_set_pin(UART_NUM_1, 18, 17, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    // rx, tx, last 2 unused for handshake shenanigans
    if (pins_result != ESP_OK)
        return pins_result;
    return uart_driver_install(UART_NUM_1, 4096, 0, 0, nullptr, 0);
    // 4096 is recieve buffer size, 0 skips transmit buffer,
    // 0, nullptr skips the event queue
    // final 0 for default interrupt flags
}

esp_err_t GPS::read()
{
    char buffer[64];
    const int count = uart_read_bytes(UART_NUM_1, buffer, sizeof(buffer), 0);
    if (count < 0) return ESP_FAIL;
    if (count > 0) ESP_LOGI(TAG, "RX: %.*s", count, buffer);

    for(int i = 0; i < count; i++){
        consume_byte(buffer[i]);
    }
    return ESP_OK;
}

void GPS::consume_byte(char byte)
{
    if(byte == '$'){
        _sentence[0] = byte;
        _sentence_len = 1;
        return;
    }
    //0 check
    if(_sentence_len == 0) return;
    //line ending check
    if(byte == '\r' || byte == '\n')
        {
            _sentence[_sentence_len] = '\0';
            //checksum Per NMEA protocol
            std::uint8_t checksum = 0;
            // 1 because we want to skip the $ that marks a sentence
            std::size_t i = 1;
            //xor all characters between $ and * to calculate checksum
            while (i < _sentence_len && _sentence[i] != '*'){
                checksum ^= static_cast<std::uint8_t>(_sentence[i]);
                i++;
            }
            //valid checksum check if i + 3 which would be your 2 chars and * = sentence length, then it might be valid so we proceed to parse it
            if(i + 3 == _sentence_len){
                const char *digits = &_sentence[i+1];
                unsigned int received_checksum;
                if(std::from_chars(digits, digits + 2, received_checksum, 16).ec == std::errc())
                {
                    if(received_checksum == checksum){
                        ESP_LOGI(TAG, "Checksum valid");
                        ESP_LOGI(TAG, "NMEA: %s", _sentence);
                        //start after the $and two chars and check if it's an RMC sentence
                        if(i >= 7 && std::strncmp(_sentence + 3,"RMC,", 4) == 0)
                        {
                            parse_rmc();
                        }
                        else if(i >= 7 && std::strncmp(_sentence + 3,"GGA,", 4) == 0)
                        {
                            parse_gga();
                        }
                    } else {
                        ESP_LOGW(TAG, "Checksum invalid");
                    }
                }
            }
            _sentence_len = 0;
            return;
        }
    if(_sentence_len >= sizeof(_sentence) - 1)
    {
        _sentence_len = 0;
         return;
    }
    _sentence[_sentence_len] = byte;
    _sentence_len++;

}

void GPS::parse_rmc()
{
    //start by handling utc time
    const char* utc = _sentence + 7; // skip "$GPRMC," to get to the UTC time field
    const std::size_t utc_len = std::strcspn(utc, ",*"); // length of the UTC time field until , or * or and endline stops it
    if(utc_len == 0) return;
    if(utc[utc_len] != ',') return;
    ESP_LOGI(TAG, "UTC Time: %.*s", static_cast<int>(utc_len), utc);
    if(utc[utc_len] != ',') return;
    const char* status = utc + utc_len + 1;
    if(status[0] == ',') return;
    if(status[0] == 'A')
    {
        ESP_LOGI(TAG, "Status: Active");
        if(status[1] == ',')
        {
            // gather raw latitude and longitude data, and dir
            _has_fix = false;
            const char* latitude = status + 2;
            const std::size_t lat_len = std::strcspn(latitude, ",*");
            if(lat_len == 0) return;
            ESP_LOGI(TAG, "Latitude: %.*s", static_cast<int>(lat_len), latitude);
            if(latitude[lat_len] != ',') return;
            const char* lat_dir = latitude + lat_len + 1;
            if(lat_dir[0] == ',') return;
            if(lat_dir[1] != ',') return;
            if( lat_dir[0] != 'N' && lat_dir[0] != 'S') return;
            ESP_LOGI(TAG, "Latitude Direction: %c", lat_dir[0]);
            const char* longitude = lat_dir + 2;
            const std::size_t lon_len = std::strcspn(longitude, ",*");
            if(lon_len == 0) return;
            ESP_LOGI(TAG, "Longitude: %.*s", static_cast<int>(lon_len), longitude);
            if(longitude[lon_len] != ',') return;
            const char* lon_dir = longitude + lon_len + 1;
            if(lon_dir[0] == ',') return;
            if(lon_dir[1] != ',') return;
            if(lon_dir[0] != 'E' && lon_dir[0] != 'W') return;
            ESP_LOGI(TAG, "Longitude Direction: %c", lon_dir[0]);
            // convert latitude and longitude to decimal degrees
            char* end = nullptr;
            double raw_lat = std::strtod(latitude, &end);
            if(!std::isfinite(raw_lat) || raw_lat < 0 || raw_lat > 9000) return;
            if(end != latitude + lat_len) return;
            double raw_lon = std::strtod(longitude, &end);
            if(!std::isfinite(raw_lon) || raw_lon < 0 || raw_lon > 18000) return;
            if(end != longitude + lon_len) return;
            double lat_deg = std::floor(raw_lat / 100);
            double lat_min = raw_lat - lat_deg * 100;
            double lat_decimal = lat_deg + lat_min / 60;
            if(lat_dir[0] == 'S') lat_decimal = -lat_decimal;
            double lon_deg = std::floor(raw_lon / 100);
            double lon_min = raw_lon - lon_deg * 100;
            double lon_decimal = lon_deg + lon_min / 60;
            if(lon_dir[0] == 'W') lon_decimal = -lon_decimal;
            if(lat_min >= 60 || lon_min >= 60) return;
            ESP_LOGI(TAG, "Latitude (decimal): %f", lat_decimal);
            ESP_LOGI(TAG, "Longitude (decimal): %f", lon_decimal);
            _latitude = lat_decimal;
            _longitude = lon_decimal;
            _has_fix = true;
            
        }
    }
    else if(status[0] == 'V')
    {
        ESP_LOGI(TAG, "Status: Void");
    }
    

}

void GPS::parse_gga()
{
    //were going to parse the GGA field for fix information
    // lat calculations ripped from above because its the same format as the RMC sentence
    const char* gga = _sentence + 7; // skip $--GGA,
    
    //handle fix quality by skipping the first 5 fields to reach it
    // when i did lat and long first they early return and i lose fix quality
    const char* quality = gga;
    for(int i = 0; i < 5; i++){
        const std::size_t quality_len = std::strcspn(quality, ",*");
        if(quality[quality_len] != ',') return;
        quality += quality_len + 1;
    }
    //handle fix quality field first
    if(quality[0] < '0' || quality[0] > '9') return;
    if(quality[1] != ',') return; // fix quality should be a single digit followed by a comma
    int fix_quality = quality[0] - '0';
    ESP_LOGI(TAG, "GGA Fix Quality: %d", fix_quality);
    _fix_quality = fix_quality;
    _has_fix = false;
    if(fix_quality == 0) return;


    const size_t utc_len = std::strcspn(gga, ",*");
    if(gga[utc_len] != ',') return;
    const char* gga_lat = gga + utc_len + 1;
    const size_t gga_lat_len = std::strcspn(gga_lat, ",*");
    if(gga_lat_len == 0) return;
    if(gga_lat[gga_lat_len] != ',') return;
    const char* gga_lat_dir = gga_lat + gga_lat_len + 1;
    if(gga_lat_dir[0] == ',') return;
    if(gga_lat_dir[1] != ',') return;
    if(gga_lat_dir[0] != 'N' && gga_lat_dir[0] != 'S') return;
    ESP_LOGI(TAG, "GGA Latitude Direction: %c", gga_lat_dir[0]);
    // convert latitude to decimal degrees
    char* end = nullptr;
    double raw_lat = std::strtod(gga_lat, &end);
    if(!std::isfinite(raw_lat) || raw_lat < 0 || raw_lat > 9000) return;
    if(end != gga_lat + gga_lat_len) return;
    double lat_deg = std::floor(raw_lat / 100);
    double lat_min = raw_lat - lat_deg * 100;
    double lat_decimal = lat_deg + lat_min / 60;
    if(gga_lat_dir[0] == 'S') lat_decimal = -lat_decimal;
    if(lat_min >= 60) return;
    ESP_LOGI(TAG, "GGA Latitude (decimal): %f", lat_decimal);

    //lets handle longitude next
    const char* gga_lon = gga_lat_dir + 2;
    const size_t gga_lon_len = std::strcspn(gga_lon, ",*");
    if(gga_lon_len == 0) return;
    if(gga_lon[gga_lon_len] != ',') return;
    const char* gga_lon_dir = gga_lon + gga_lon_len + 1;
    if(gga_lon_dir[0] == ',') return;
    if(gga_lon_dir[1] != ',') return;
    if(gga_lon_dir[0] != 'E' && gga_lon_dir[0] != 'W') return;
    ESP_LOGI(TAG, "GGA Longitude Direction: %c", gga_lon_dir[0]);
    // convert longitude to decimal degrees
    double raw_lon = std::strtod(gga_lon, &end);
    if(!std::isfinite(raw_lon) || raw_lon < 0 || raw_lon > 18000) return;
    if(end != gga_lon + gga_lon_len) return;
    double lon_deg = std::floor(raw_lon / 100);
    double lon_min = raw_lon - lon_deg * 100;
    double lon_decimal = lon_deg + lon_min / 60;
    if(gga_lon_dir[0] == 'W') lon_decimal = -lon_decimal;
    if(lon_min >= 60) return;
    ESP_LOGI(TAG, "GGA Longitude (decimal): %f", lon_decimal);

   
    
    _latitude = lat_decimal;
    _longitude = lon_decimal;
    _has_fix = true;
    

    


}