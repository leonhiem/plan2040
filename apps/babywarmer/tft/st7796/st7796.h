/*
 * st7796.h - Low-level ST7796S driver for RP2040
 *
 * Panel: ZJY400S110TTG01-ST7796, 4.0" 320x480, ST7796S controller,
 * 4-wire SPI. The module's touch controller (its own T_* pins) is not
 * used.
 *
 * Hardware (same pins and port as the ST7735 board):
 *   spi0 at 32 MHz on GPIO 22 (SCK) and GPIO 23 (MOSI); MISO unused
 *   CS, DC, RST, LED are software-controlled GPIOs
 *   (module header names: CS1, DC, RES, BLK; CS2 = touch CS, tied high)
 *
 * Display: 480x320 landscape (this is the `landscape` branch; portrait
 * is the tag `portrait-base`)
 *   x: 0..479 (width)
 *   y: 0..319 (height)
 *
 * Color format: RGB565
 */
#ifndef ST7796_H
#define ST7796_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ---- pin assignments (custom PCB) ---- */
#define ST7796_SPI_PORT     spi0
#define ST7796_SPI_BAUD     32000000u   /* 32 MHz */
#define ST7796_SCK_PIN      22
#define ST7796_MOSI_PIN     23
#define ST7796_CS_PIN       25
#define ST7796_DC_PIN       24          /* a.k.a. A0 */
#define ST7796_RST_PIN      21
#define ST7796_LED_PIN      20

/* ---- display geometry (landscape) ---- */
#define ST7796_WIDTH        480
#define ST7796_HEIGHT       320

/* ---- panel options: change these if the picture is wrong ----
 * MADCTL: 0x28 = MV | BGR, landscape: portrait (0x48 = MX | BGR) a
 *         quarter turn on. Both checked on the ZJY400S110TTG01 panel
 *         2026-12-02: orientation and colours right.
 *         The other landscape, rotated 180 degrees: 0xE8
 *         (MY | MX | MV | BGR). Red and blue swapped: clear bit 3.
 * INVERT: 1 if black shows as white (some panel batches are wired
 *         inverted and need INVON). */
#ifndef ST7796_MADCTL
#define ST7796_MADCTL       0x28
#endif
#ifndef ST7796_INVERT
#define ST7796_INVERT       0
#endif

/* ---- common RGB565 colors ---- */
#define COLOR_BLACK         0x0000
#define COLOR_WHITE         0xFFFF
#define COLOR_RED           0xF800
#define COLOR_DARK_RED      0x7800
#define COLOR_GREEN         0x07E0
#define COLOR_DARK_GREEN    0x03E0
#define COLOR_BLUE          0x001F
#define COLOR_DARK_BLUE     0x000F
#define COLOR_YELLOW        0xFFE0
#define COLOR_DARK_YELLOW   0x8400
#define COLOR_ORANGE        0xFC00
#define COLOR_DARK_ORANGE   0x7A00
#define COLOR_CYAN          0x07FF
#define COLOR_MAGENTA       0xF81F
#define COLOR_GREY          0x4208      /* dark grey for "off" icons */
#define COLOR_LIGHT_GREY    0x8410
#define COLOR_DIM_GREY      RGB565(55, 55, 55)  /* dim grey: divider line,
                                                    matches the icon "off" grey */
#define COLOR_SKIN          0xFE19      /* warm peach skin tone */
#define COLOR_SKIN_COLD     0xDEFB      /* pale-blue skin */
#define COLOR_SKIN_HOT      0xFE16      /* flushed pink */

/* RGB888 -> RGB565 helper (compile-time) */
#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

/* ---- low-level API ---- */
void st7796_init(void);              /* leaves the backlight off */
void st7796_backlight(bool on);
void st7796_set_addr_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void st7796_write_cmd(uint8_t cmd);
void st7796_write_data(uint8_t d);
void st7796_write_data_buf(const uint8_t *buf, size_t len);

/* ---- pixel-level primitive (used by gfx.c) ---- */
void st7796_draw_pixel(int16_t x, int16_t y, uint16_t color);

/* ---- bulk fill (much faster than per-pixel) ---- */
void st7796_fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
void st7796_fill_screen(uint16_t color);

/* ---- bitmap blit: draws a w*h RGB565 image (row-major) at (x, y).
 * `bitmap` is typically a `const` array stored in flash. */
void st7796_draw_bitmap(int16_t x, int16_t y, int16_t w, int16_t h, const uint16_t *bitmap);

#endif /* ST7796_H */
