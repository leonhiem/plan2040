// The panel: 480x320 pixels in memory; a byte sent costs 0.256 us, as at 31.25 MHz.
#include <stdint.h>
#include <stddef.h>
#define ST7796_SPI_PORT 0
#define ST7796_SPI_BAUD 32000000
uint16_t panel[320][480]; uint32_t fake_us; long sent; bool panel_lit;
static int wx0, wy0, wx1, wy1, wx, wy;
static void st7796_set_addr_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) { wx = wx0 = x0; wy = wy0 = y0; wx1 = x1; wy1 = y1; fake_us += 12; }
static void st7796_write_data_buf(const uint8_t *b, size_t n)
{
    static double part;
    for (size_t i = 0; i + 1 < n; i += 2) { panel[wy][wx] = b[i] << 8 | b[i + 1]; if (++wx > wx1) { wx = wx0; if (++wy > wy1) wy = wy0; } }
    sent += n; part += n * 0.256; fake_us += (uint32_t)part; part -= (uint32_t)part;
}
static void st7796_backlight(bool on) { panel_lit = on; }
static void st7796_init(void) {}
static void spi_set_baudrate(int, unsigned) {}
