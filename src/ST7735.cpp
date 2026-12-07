#include "ST7735.hpp"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "glcdfont.c" // adafruit GFX library 5x7 font



static const char* TAG = "ST7735";

void ST7735::send_data(const uint8_t* data, size_t len)
{
    if(len == 0) return;
    gpio_set_level(PIN_DC, 1); // Set DC high for data
    spi_transaction_t t{};
    t.length = len * 8;
    t.tx_buffer = data;
    spi_device_transmit(_spi, &t);
}

void ST7735::command(uint8_t cmd, const uint8_t* data, size_t len)
{
    gpio_set_level(PIN_DC, 0); // Set DC low for command
    spi_transaction_t t{};
    t.length = 8; // one byte command send
    t.tx_buffer = &cmd;
    spi_device_transmit(_spi, &t);
    if(data && len > 0) { //data and legth might be 0
        send_data(data, len);
    }

}

esp_err_t ST7735::init()
{
    gpio_config_t cfg{};
    spi_bus_config_t buscfg{};
    cfg.pin_bit_mask = (1ULL << PIN_DC) | (1ULL << PIN_RST);
    cfg.mode = GPIO_MODE_OUTPUT;
    esp_err_t pin_result = gpio_config(&cfg);
    if(pin_result != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to configure GPIO pins");
        return pin_result;
    }
    buscfg.mosi_io_num = PIN_MOSI;
    buscfg.sclk_io_num = PIN_SCLK;
    buscfg.miso_io_num = -1;
    buscfg.quadwp_io_num = -1;
    buscfg.quadhd_io_num = -1;
    buscfg.max_transfer_sz = WIDTH * 2;
    esp_err_t bus_result = spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if(bus_result != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to initialize SPI bus");
        return bus_result;
    }
    spi_device_interface_config_t devcfg{};
    devcfg.clock_speed_hz = 10000000; // 10 MHz
    devcfg.mode = 0; 
    devcfg.spics_io_num = PIN_CS;
    devcfg.queue_size = 1;
    esp_err_t dev_result = spi_bus_add_device(SPI2_HOST, &devcfg, &_spi);
    if(dev_result != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to add SPI device");
        return dev_result;
    }
    vTaskDelay(pdMS_TO_TICKS(10)); // Small delay to allow the device to stabilize
    gpio_set_level(PIN_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(10)); // Small delay after releasing reset
    gpio_set_level(PIN_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(10)); // Small delay after asserting reset
    gpio_set_level(PIN_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(120)); // Small delay after releasing reset

    // Send initialization commands to the display
    const uint8_t colmod = 0x05;
    const uint8_t madctl = 0x60;
    command(0x01); // Software reset
    vTaskDelay(pdMS_TO_TICKS(120));
    command(0x11); // Sleep out
    vTaskDelay(pdMS_TO_TICKS(120));
    command(0x3A, &colmod, 1); // Set color mode
    command(0x36, &madctl, 1); // Set memory access control
    vTaskDelay(pdMS_TO_TICKS(120)); // Small delay after setting color mode and memory access control
    command(0x29); // Display on
    vTaskDelay(pdMS_TO_TICKS(120)); // Small delay after turning display on
    ESP_LOGI(TAG, "ST7735 initialization complete");
    return ESP_OK;
}

void ST7735::set_window(int x0, int y0, int x1, int y1)
{
    const uint8_t cols[4] = {0, static_cast<uint8_t>(x0), 0, static_cast<uint8_t>(x1)};
    const uint8_t rows[4] = {0, static_cast<uint8_t>(y0), 0, static_cast<uint8_t>(y1)};
    command(0x2A, cols, 4); // Set column address
    command(0x2B, rows, 4); // Set row address
    command(0x2C); // Write memory start
} 


void ST7735::fill_screen(uint16_t color)
{
    set_window(0, 0, WIDTH - 1, HEIGHT - 1);
    uint8_t hi = color >> 8;
    uint8_t lo = color & 0xFF;
    uint8_t row[WIDTH * 2];
    
    //fully build each row, really only building one row of pixels to send repeatedly
    for(int i = 0; i < WIDTH; i++)
    {
        row[i * 2] = hi;
        row[i * 2 + 1] = lo;
        
    }

    // send each row to the display to fill 
    for(int i = 0; i < HEIGHT; i++)
    {
        send_data(row, sizeof(row));
    }
}

void ST7735::fill_rect(int x, int y, int width, int height, uint16_t color)
{
    if(x + width > WIDTH)
    {
        width = WIDTH - x;
    }
    if(y + height > HEIGHT)
    {
        height = HEIGHT - y;
    }
    if(width <= 0 || height <= 0) return;
    set_window(x, y, x + width - 1, y + height - 1);
    uint8_t hi = color >> 8;
    uint8_t lo = color & 0xFF;
    uint8_t row[WIDTH * 2];
    for(int i = 0; i < width ; i++)
    {
        row[i * 2] = hi;
        row[i * 2 + 1] = lo;
    }
    for(int i = 0; i < height; i++)
    {
        send_data(row, width * 2);
    }
}

void ST7735::draw_text(int x, int y, const char* text, uint16_t fg, uint16_t bg, int scale)
{
    while(*text != '\0')
    {
        draw_char(x, y, *text, fg, bg, scale);
        x += 6 * scale; // Move to the next character position scaled
        text++;
    }
}

void ST7735::draw_char(int x, int y, char c, uint16_t fg, uint16_t bg, int scale)
{
    if(scale < 1) scale = 1;
    if(scale > MAX_SCALE) scale = MAX_SCALE;
    const int char_width = 6 * scale;
    const int char_height = 8 * scale;
    if(x + char_width > WIDTH || y + char_height > HEIGHT) return;
    set_window(x, y, x + char_width - 1, y + char_height - 1);
    const uint8_t* glyph = &font[static_cast<uint8_t>(c) * 5];
    uint8_t line[6 * MAX_SCALE * 2]; 
    for(int sy = 0; sy < char_height; sy++)
    {
        const int row = sy / scale;
        for(int sx = 0; sx < char_width; sx++)
        {
            const int col = sx / scale;
            bool on = (col < 5) && ((glyph[col] >> row) & 1);
            uint16_t color = on ? fg : bg;
            line[sx * 2] = color >> 8;
            line[sx * 2 + 1] = color & 0xFF;
        }
        send_data(line, char_width * 2);
    }


}