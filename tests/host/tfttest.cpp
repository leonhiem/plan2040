// tfttest: /dev/tft/backlight on the 4" ST7796 (apps/babywarmer/dev/tft.cpp,
// 2026-12-10). The panel's display_init() leaves the backlight off; it
// stays dark until written, is lit by the "tftflush" task after its next
// redraw, and comes on by itself 10 s after the display started if nothing
// wrote it (a /fram/boot without the boot script's line). (bwsim shows the
// boot script lighting it after the hours screen.) The real device and
// display code, a fake clock, GPIO and SPI; the task run every 1 ms.
#include <cstdio>
#include <cstring>
#include <stdint.h>
#include "kernel/fs.h"
#include "kernel/task.h"
#include "board.h"
#include "hardware/i2c.h"
#include "hardware/spi.h"

uint64_t fake_now = 0;
int fake_gpio[30];
void (*fake_gpio_hook)(unsigned, int);
i2c_inst_t *fake_i2c0, *fake_i2c1;
spi_inst_t *fake_spi0;
unsigned long fake_spi_bytes;
void dev_tft_register(void);

// The bytes sent to the panel when the backlight pin last went high.
static unsigned long spi_at_lit;
static void hook(unsigned pin, int v) { if (pin == PIN_TFT_LED && v) spi_at_lit = fake_spi_bytes; }

static void put(const char *p, const char *v) { int fd = fs_open(p); fs_write(fd, v, strlen(v)); fs_close(fd); }

// Run the tasks for `ms`; say when the backlight pin changes.
static int last;
static void run(int ms)
{
    for (int t = 0; t < ms; t++) {
        task_run();
        fake_now += 1000;
        if (fake_gpio[PIN_TFT_LED] != last) {
            last = fake_gpio[PIN_TFT_LED];
            printf("  %6.3f s  backlight %s\n", fake_now / 1e6, last ? "lit" : "dark");
        }
    }
}

int main()
{
    fake_gpio_hook = hook;
    fake_gpio[PIN_TFT_LED] = 1;   // as if lit before: display_init() must darken it
    printf("dev_tft_register(): display_init(), the warmer screen drawn\n");
    dev_tft_register();
    last = fake_gpio[PIN_TFT_LED];
    printf("  %6.3f s  backlight %s (display_init()'s ~0.8 s of panel waits)\n", fake_now / 1e6, last ? "lit" : "dark");
    printf("nothing writes /dev/tft/backlight for 12 s:\n");
    run(12000);
    printf("echo off > /dev/tft/backlight:\n");
    put("/dev/tft/backlight", "off\n");
    run(100);
    printf("echo text > /dev/tft/mode, echo on > /dev/tft/backlight (written together):\n");
    unsigned long before = fake_spi_bytes;
    put("/dev/tft/mode", "text\n");
    put("/dev/tft/backlight", "on\n");
    run(100);
    printf("  the text screen drawn before it was lit: %s\n", spi_at_lit > before ? "yes" : "no");
    char b[16] = "";
    int fd = fs_open("/dev/tft/backlight"); int n = fs_read(fd, b, sizeof b - 1); fs_close(fd);
    b[n < 0 ? 0 : n] = 0;
    printf("cat /dev/tft/backlight: %s", b);
    return 0;
}
