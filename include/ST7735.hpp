#pragma once
#include "esp_err.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include <cstdint>
#include <cstddef>


class ST7735
{
public:
    static constexpr int WIDTH = 160;
    static constexpr int HEIGHT = 128;
    static constexpr uint16_t BLACK = 0x0000;
    static constexpr uint16_t WHITE = 0xFFFF;
    static constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) 
    {
        r &= 0xF8; 
        g &= 0xFC; 
        b &= 0xF8; //redundant but ehh, ensures 5-6-5 bit alignment for RGB565 format
        return static_cast<uint16_t>((r << 8) | (g << 3) | (b >> 3)); // <- that shift already throws out bottom 3 bits
    }
    esp_err_t init();
    void fill_screen(uint16_t color);
    void fill_rect(int x, int y, int width, int height, uint16_t color);
    void draw_text(int x, int y, const char* text, uint16_t fg, uint16_t bg, int scale = 1);

private:
    void command(uint8_t cmd, const uint8_t* data = nullptr, size_t len = 0);
    void send_data(const uint8_t* data, size_t len);
    void set_window(int x0, int y0, int x1, int y1);
    void draw_char(int x, int y, char c, uint16_t fg, uint16_t bg, int scale = 1);
    static constexpr gpio_num_t PIN_MOSI = GPIO_NUM_11;
    static constexpr gpio_num_t PIN_SCLK = GPIO_NUM_12;
    static constexpr gpio_num_t PIN_CS = GPIO_NUM_10;
    static constexpr gpio_num_t PIN_DC = GPIO_NUM_4;
    static constexpr gpio_num_t PIN_RST = GPIO_NUM_5;
    static constexpr int SPI_HZ = 10000000; // 10 MHz
    static constexpr int MAX_SCALE = 4;
    spi_device_handle_t _spi = nullptr;
};