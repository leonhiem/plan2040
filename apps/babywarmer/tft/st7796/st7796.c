/*
 * st7796.c - Low-level ST7796S driver (320x480, 4-wire SPI)
 *
 * Same API and structure as the ST7735 driver it replaces; the
 * differences are the init sequence, 16-bit column/row addresses (480
 * doesn't fit in a byte) and the panel options in st7796.h.
 */
#include "st7796.h"

#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"

/* ---- ST7796S command set ---- */
#define CMD_SWRESET     0x01
#define CMD_SLPOUT      0x11
#define CMD_INVOFF      0x20
#define CMD_INVON       0x21
#define CMD_DISPON      0x29
#define CMD_CASET       0x2A
#define CMD_RASET       0x2B
#define CMD_RAMWR       0x2C
#define CMD_MADCTL      0x36
#define CMD_COLMOD      0x3A
#define CMD_DIC         0xB4    /* display inversion control */
#define CMD_DFC         0xB6    /* display function control */
#define CMD_PWR2        0xC1
#define CMD_PWR3        0xC2
#define CMD_VCMPCTL     0xC5
#define CMD_PGC         0xE0    /* positive gamma */
#define CMD_NGC         0xE1    /* negative gamma */
#define CMD_DOCA        0xE8    /* display output ctrl adjust */
#define CMD_CSCON       0xF0    /* command set control */

/* ---- low-level SPI / GPIO helpers ---- */

static inline void cs_low(void)  { gpio_put(ST7796_CS_PIN, 0); }
static inline void cs_high(void) { gpio_put(ST7796_CS_PIN, 1); }
static inline void dc_cmd(void)  { gpio_put(ST7796_DC_PIN, 0); }
static inline void dc_data(void) { gpio_put(ST7796_DC_PIN, 1); }

void st7796_write_cmd(uint8_t cmd) {
    dc_cmd();
    cs_low();
    spi_write_blocking(ST7796_SPI_PORT, &cmd, 1);
    cs_high();
}

void st7796_write_data(uint8_t d) {
    dc_data();
    cs_low();
    spi_write_blocking(ST7796_SPI_PORT, &d, 1);
    cs_high();
}

void st7796_write_data_buf(const uint8_t *buf, size_t len) {
    dc_data();
    cs_low();
    spi_write_blocking(ST7796_SPI_PORT, buf, len);
    cs_high();
}

void st7796_set_addr_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    /* CASET: column address set (16-bit, big-endian) */
    st7796_write_cmd(CMD_CASET);
    uint8_t col[4] = { (uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1 };
    st7796_write_data_buf(col, 4);

    /* RASET: row address set */
    st7796_write_cmd(CMD_RASET);
    uint8_t row[4] = { (uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1 };
    st7796_write_data_buf(row, 4);

    /* RAMWR: prepare to receive pixel data */
    st7796_write_cmd(CMD_RAMWR);
}

/* ---- hardware reset pulse ---- */
static void st7796_hw_reset(void) {
    gpio_put(ST7796_RST_PIN, 1);
    sleep_ms(5);
    gpio_put(ST7796_RST_PIN, 0);
    sleep_ms(20);
    gpio_put(ST7796_RST_PIN, 1);
    sleep_ms(150);
}

void st7796_backlight(bool on) {
    gpio_put(ST7796_LED_PIN, on ? 1 : 0);
}

/* ---- single-pixel draw ---- */
void st7796_draw_pixel(int16_t x, int16_t y, uint16_t color) {
    if (x < 0 || y < 0 || x >= ST7796_WIDTH || y >= ST7796_HEIGHT) return;

    st7796_set_addr_window((uint16_t)x, (uint16_t)y, (uint16_t)x, (uint16_t)y);

    uint8_t hi = (uint8_t)(color >> 8);
    uint8_t lo = (uint8_t)(color & 0xFF);
    uint8_t px[2] = { hi, lo };

    dc_data();
    cs_low();
    spi_write_blocking(ST7796_SPI_PORT, px, 2);
    cs_high();
}

/* ---- bulk rectangle fill ----
 * Sets the address window once, then streams pixel bytes.
 * Uses a small stack buffer to send 32 pixels per SPI call,
 * which is much faster than 1 pixel at a time.
 */
void st7796_fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    /* clip to display bounds */
    if (x >= ST7796_WIDTH || y >= ST7796_HEIGHT) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (w <= 0 || h <= 0) return;
    if (x + w > ST7796_WIDTH)  w = ST7796_WIDTH  - x;
    if (y + h > ST7796_HEIGHT) h = ST7796_HEIGHT - y;

    st7796_set_addr_window((uint16_t)x, (uint16_t)y, (uint16_t)(x + w - 1), (uint16_t)(y + h - 1));

    /* prepare a small chunk of identical pixels */
    enum { CHUNK = 32 };
    uint8_t buf[CHUNK * 2];
    uint8_t hi = (uint8_t)(color >> 8);
    uint8_t lo = (uint8_t)(color & 0xFF);
    for (int i = 0; i < CHUNK; i++) {
        buf[2 * i + 0] = hi;
        buf[2 * i + 1] = lo;
    }

    uint32_t total = (uint32_t)w * (uint32_t)h;

    dc_data();
    cs_low();
    while (total >= CHUNK) {
        spi_write_blocking(ST7796_SPI_PORT, buf, sizeof(buf));
        total -= CHUNK;
    }
    if (total > 0) {
        spi_write_blocking(ST7796_SPI_PORT, buf, total * 2);
    }
    cs_high();
}

void st7796_fill_screen(uint16_t color) {
    st7796_fill_rect(0, 0, ST7796_WIDTH, ST7796_HEIGHT, color);
}

/* ---- bitmap blit ----
 * Same address-window + streaming approach as fill_rect, but each pixel
 * comes from `bitmap` instead of being constant. No clipping (unlike
 * fill_rect/draw_pixel) - callers are expected to place bitmaps fully
 * on-screen, since off-screen clipping would require skipping source
 * pixels too, which the addr-window approach can't do mid-stream.
 */
void st7796_draw_bitmap(int16_t x, int16_t y, int16_t w, int16_t h, const uint16_t *bitmap) {
    if (w <= 0 || h <= 0) return;
    if (x < 0 || y < 0 || x + w > ST7796_WIDTH || y + h > ST7796_HEIGHT) return;

    st7796_set_addr_window((uint16_t)x, (uint16_t)y, (uint16_t)(x + w - 1), (uint16_t)(y + h - 1));

    enum { CHUNK = 32 };
    uint8_t buf[CHUNK * 2];
    uint32_t total = (uint32_t)w * (uint32_t)h;
    uint32_t idx = 0;

    dc_data();
    cs_low();
    while (idx < total) {
        uint32_t n = total - idx;
        if (n > CHUNK) n = CHUNK;
        for (uint32_t i = 0; i < n; i++) {
            uint16_t color = bitmap[idx + i];
            buf[2 * i + 0] = (uint8_t)(color >> 8);
            buf[2 * i + 1] = (uint8_t)(color & 0xFF);
        }
        spi_write_blocking(ST7796_SPI_PORT, buf, n * 2);
        idx += n;
    }
    cs_high();
}

/* ---- init sequence ---- */
void st7796_init(void) {
    /* SPI setup */
    spi_init(ST7796_SPI_PORT, ST7796_SPI_BAUD);
    gpio_set_function(ST7796_SCK_PIN,  GPIO_FUNC_SPI);
    gpio_set_function(ST7796_MOSI_PIN, GPIO_FUNC_SPI);

    /* control GPIOs */
    gpio_init(ST7796_CS_PIN);
    gpio_set_dir(ST7796_CS_PIN, GPIO_OUT);
    gpio_put(ST7796_CS_PIN, 1);

    gpio_init(ST7796_DC_PIN);
    gpio_set_dir(ST7796_DC_PIN, GPIO_OUT);
    gpio_put(ST7796_DC_PIN, 1);

    gpio_init(ST7796_RST_PIN);
    gpio_set_dir(ST7796_RST_PIN, GPIO_OUT);
    gpio_put(ST7796_RST_PIN, 1);

    gpio_init(ST7796_LED_PIN);
    gpio_set_dir(ST7796_LED_PIN, GPIO_OUT);
    gpio_put(ST7796_LED_PIN, 0);   /* backlight off: the caller lights it
                                    * (display_backlight()), when there's
                                    * something to show (2026-12-10) */

    /* hardware reset pulse */
    st7796_hw_reset();

    /* software reset + sleep out */
    st7796_write_cmd(CMD_SWRESET);
    sleep_ms(150);
    st7796_write_cmd(CMD_SLPOUT);
    sleep_ms(120);

    /* unlock the extended command set (C3 = part 1, 96 = part 2) */
    st7796_write_cmd(CMD_CSCON);
    st7796_write_data(0xC3);
    st7796_write_cmd(CMD_CSCON);
    st7796_write_data(0x96);

    /* memory access control: orientation + RGB/BGR, see st7796.h */
    st7796_write_cmd(CMD_MADCTL);
    st7796_write_data(ST7796_MADCTL);

    /* 16-bit color (RGB565) */
    st7796_write_cmd(CMD_COLMOD);
    st7796_write_data(0x55);

    /* 1-dot inversion */
    st7796_write_cmd(CMD_DIC);
    st7796_write_data(0x01);

    /* display function control: source/gate scan, 480 lines */
    st7796_write_cmd(CMD_DFC);
    {
        uint8_t d[3] = { 0x80, 0x02, 0x3B };
        st7796_write_data_buf(d, 3);
    }

    st7796_write_cmd(CMD_DOCA);
    {
        uint8_t d[8] = { 0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33 };
        st7796_write_data_buf(d, 8);
    }

    /* power control 2/3, VCOM */
    st7796_write_cmd(CMD_PWR2);
    st7796_write_data(0x06);
    st7796_write_cmd(CMD_PWR3);
    st7796_write_data(0xA7);
    st7796_write_cmd(CMD_VCMPCTL);
    st7796_write_data(0x18);
    sleep_ms(120);

    /* gamma curves (the common ST7796S module defaults) */
    st7796_write_cmd(CMD_PGC);
    {
        uint8_t d[14] = {
            0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F,
            0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B
        };
        st7796_write_data_buf(d, 14);
    }
    st7796_write_cmd(CMD_NGC);
    {
        uint8_t d[14] = {
            0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B,
            0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B
        };
        st7796_write_data_buf(d, 14);
    }
    sleep_ms(120);

    /* lock the extended command set again */
    st7796_write_cmd(CMD_CSCON);
    st7796_write_data(0x3C);
    st7796_write_cmd(CMD_CSCON);
    st7796_write_data(0x69);

    st7796_write_cmd(ST7796_INVERT ? CMD_INVON : CMD_INVOFF);

    /* display on */
    st7796_write_cmd(CMD_DISPON);
    sleep_ms(100);

    /* clear */
    st7796_fill_screen(COLOR_BLACK);
}
