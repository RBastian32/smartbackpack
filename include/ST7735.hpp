#pragma once
#include "esp_err.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include <cstdint>
#include <cstddef>

// Adafruit 1.8" 128x160 ST7735R (black tab), landscape (rotation 3): 160 wide x 128 high.
class ST7735 {
public:
    static constexpr int WIDTH = 160;
    static constexpr int HEIGHT = 128;

    // RGB565 colour: 5 bits red, 6 bits green, 5 bits blue packed into 16 bits.
    static constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b)
    {
        return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    }
    static constexpr uint16_t BLACK = 0x0000;
    static constexpr uint16_t WHITE = 0xFFFF;

    esp_err_t init();
    void fill_screen(uint16_t color);
    void fill_rect(int x, int y, int w, int h, uint16_t color);
    // Text in a 6x8 cell per character, times `scale`. The background colour is painted
    // too, so new text cleanly overwrites old text without clearing first (no flicker).
    void draw_text(int x, int y, const char* text, uint16_t fg, uint16_t bg, int scale = 1);

private:
    void command(uint8_t cmd, const uint8_t* data = nullptr, size_t len = 0);
    void send_data(const uint8_t* data, size_t len);
    void set_window(int x0, int y0, int x1, int y1);
    void draw_char(int x, int y, char c, uint16_t fg, uint16_t bg, int scale);

    static constexpr gpio_num_t PIN_MOSI = GPIO_NUM_11;
    static constexpr gpio_num_t PIN_SCK  = GPIO_NUM_12;
    static constexpr gpio_num_t PIN_CS   = GPIO_NUM_10;
    static constexpr gpio_num_t PIN_DC   = GPIO_NUM_4;   // low = command, high = data
    static constexpr gpio_num_t PIN_RST  = GPIO_NUM_5;
    static constexpr int SPI_HZ = 10 * 1000 * 1000;      // datasheet max is about 15 MHz
    static constexpr int MAX_SCALE = 3;
    static constexpr size_t BUF_BYTES = WIDTH * 8 * 2;   // 8 rows of pixels, 2 bytes each

    spi_device_handle_t _spi = nullptr;
    uint8_t _buf[BUF_BYTES];                             // pixel buffer for one transfer
};
