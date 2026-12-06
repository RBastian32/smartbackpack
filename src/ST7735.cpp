#include "ST7735.hpp"
#include "Font5x7.hpp"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstring>

static const char* TAG = "ST7735";

//command codes pulled from datasheet
static constexpr uint8_t SWRESET = 0x01, SLPOUT = 0x11, NORON = 0x13, INVOFF = 0x20;
static constexpr uint8_t DISPON = 0x29, CASET = 0x2A, RASET = 0x2B, RAMWR = 0x2C;
static constexpr uint8_t MADCTL = 0x36, COLMOD = 0x3A;

static void delay_ms(int ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }

void ST7735::send_data(const uint8_t* data, size_t len)
{
    if (len == 0) return;
    gpio_set_level(PIN_DC, 1);
    spi_transaction_t t{};
    t.length = len * 8;          // in bits
    t.tx_buffer = data;
    spi_device_polling_transmit(_spi, &t);
}

void ST7735::command(uint8_t cmd, const uint8_t* data, size_t len)
{
    gpio_set_level(PIN_DC, 0);
    spi_transaction_t t{};
    t.length = 8;
    t.flags = SPI_TRANS_USE_TXDATA;   // send from t.tx_data, no separate buffer needed
    t.tx_data[0] = cmd;
    spi_device_polling_transmit(_spi, &t);
    send_data(data, len);
}

esp_err_t ST7735::init()
{
    // D/C and RESET are plain GPIO outputs.
    gpio_config_t io{};
    io.pin_bit_mask = (1ULL << PIN_DC) | (1ULL << PIN_RST);
    io.mode = GPIO_MODE_OUTPUT;
    esp_err_t err = gpio_config(&io);
    if (err != ESP_OK) return err;

    // SPI2 bus: only MOSI and SCK (the display is write-only, no MISO).
    spi_bus_config_t bus{};
    bus.mosi_io_num = PIN_MOSI;
    bus.miso_io_num = -1;
    bus.sclk_io_num = PIN_SCK;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = BUF_BYTES;
    err = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) return err;

    spi_device_interface_config_t dev{};
    dev.clock_speed_hz = SPI_HZ;
    dev.mode = 0;                 // SPI mode 0: clock idles low, sample on rising edge
    dev.spics_io_num = PIN_CS;
    dev.queue_size = 1;
    dev.flags = SPI_DEVICE_HALFDUPLEX;
    err = spi_bus_add_device(SPI2_HOST, &dev, &_spi);
    if (err != ESP_OK) return err;

    // Hardware reset pulse.
    gpio_set_level(PIN_RST, 1); delay_ms(10);
    gpio_set_level(PIN_RST, 0); delay_ms(10);
    gpio_set_level(PIN_RST, 1); delay_ms(120);

    // Init sequence for the black-tab 1.8" panel (same values as Adafruit's initR).
    command(SWRESET);  delay_ms(150);
    command(SLPOUT);   delay_ms(500);
    const uint8_t frmctr[] = {0x01, 0x2C, 0x2D};
    command(0xB1, frmctr, 3);
    command(0xB2, frmctr, 3);
    const uint8_t frmctr3[] = {0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D};
    command(0xB3, frmctr3, 6);
    const uint8_t invctr[] = {0x07};             command(0xB4, invctr, 1);
    const uint8_t pwctr1[] = {0xA2, 0x02, 0x84}; command(0xC0, pwctr1, 3);
    const uint8_t pwctr2[] = {0xC5};             command(0xC1, pwctr2, 1);
    const uint8_t pwctr3[] = {0x0A, 0x00};       command(0xC2, pwctr3, 2);
    const uint8_t pwctr4[] = {0x8A, 0x2A};       command(0xC3, pwctr4, 2);
    const uint8_t pwctr5[] = {0x8A, 0xEE};       command(0xC4, pwctr5, 2);
    const uint8_t vmctr1[] = {0x0E};             command(0xC5, vmctr1, 1);
    command(INVOFF);
    const uint8_t colmod[] = {0x05};             command(COLMOD, colmod, 1);   // 16 bits per pixel
    const uint8_t gamma_p[] = {0x02, 0x1C, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2D,
                               0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10};
    command(0xE0, gamma_p, sizeof(gamma_p));
    const uint8_t gamma_n[] = {0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D,
                               0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10};
    command(0xE1, gamma_n, sizeof(gamma_n));
    // MADCTL 0x60 = MX | MV: landscape "rotation 3", RGB colour order (black tab).
    const uint8_t madctl[] = {0x60};             command(MADCTL, madctl, 1);
    command(NORON);   delay_ms(10);
    command(DISPON);  delay_ms(100);

    fill_screen(BLACK);
    ESP_LOGI(TAG, "ST7735 initialized (%dx%d)", WIDTH, HEIGHT);
    return ESP_OK;
}

void ST7735::set_window(int x0, int y0, int x1, int y1)
{
    const uint8_t cols[] = {0, static_cast<uint8_t>(x0), 0, static_cast<uint8_t>(x1)};
    const uint8_t rows[] = {0, static_cast<uint8_t>(y0), 0, static_cast<uint8_t>(y1)};
    command(CASET, cols, 4);
    command(RASET, rows, 4);
    command(RAMWR);
}

void ST7735::fill_rect(int x, int y, int w, int h, uint16_t color)
{
    // Clip to the screen.
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > WIDTH)  w = WIDTH - x;
    if (y + h > HEIGHT) h = HEIGHT - y;
    if (w <= 0 || h <= 0) return;

    set_window(x, y, x + w - 1, y + h - 1);
    // Fill the buffer with the colour once (high byte first), then send it repeatedly.
    const size_t pixels_per_chunk = BUF_BYTES / 2;
    for (size_t i = 0; i < pixels_per_chunk; i++) {
        _buf[2 * i] = color >> 8;
        _buf[2 * i + 1] = color & 0xFF;
    }
    size_t remaining = static_cast<size_t>(w) * h;
    while (remaining > 0) {
        const size_t n = remaining < pixels_per_chunk ? remaining : pixels_per_chunk;
        send_data(_buf, n * 2);
        remaining -= n;
    }
}

void ST7735::fill_screen(uint16_t color) { fill_rect(0, 0, WIDTH, HEIGHT, color); }

void ST7735::draw_char(int x, int y, char c, uint16_t fg, uint16_t bg, int scale)
{
    if (c < FONT_FIRST_CHAR || c > FONT_LAST_CHAR) c = '?';
    if (scale < 1) scale = 1;
    if (scale > MAX_SCALE) scale = MAX_SCALE;
    const int w = 6 * scale, h = 8 * scale;
    if (x < 0 || y < 0 || x + w > WIDTH || y + h > HEIGHT) return;   // off screen: skip

    const uint8_t* glyph = &FONT_5X7[(c - FONT_FIRST_CHAR) * 5];
    // Build the whole character cell in the buffer, row by row, then send it in one go.
    size_t i = 0;
    for (int py = 0; py < h; py++) {
        const int row = py / scale;
        for (int px = 0; px < w; px++) {
            const int col = px / scale;
            const bool on = col < 5 && ((glyph[col] >> row) & 0x01);
            const uint16_t color = on ? fg : bg;
            _buf[i++] = color >> 8;
            _buf[i++] = color & 0xFF;
        }
    }
    set_window(x, y, x + w - 1, y + h - 1);
    send_data(_buf, i);
}

void ST7735::draw_text(int x, int y, const char* text, uint16_t fg, uint16_t bg, int scale)
{
    const int step = 6 * (scale < 1 ? 1 : (scale > MAX_SCALE ? MAX_SCALE : scale));
    for (const char* p = text; *p != '\0'; p++) {
        draw_char(x, y, *p, fg, bg, scale);
        x += step;
    }
}
