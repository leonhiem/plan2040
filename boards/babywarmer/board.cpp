/**
 * boards/babywarmer/board.cpp — bring the babywarmer PCB (with the
 * cpu_rp2040 board as its CPU) to a safe state: every output off first,
 * the heater above all (SSR off, safety relay released), then both I2C
 * buses and the push buttons.
 *
 * board_init() also lights the whole front panel at once (all digits and
 * LEDs, the TFT backlight), so power-on is visible immediately: the
 * kernel then waits up to 3 s for a USB terminal before the devices
 * start, and the display stayed dark meanwhile (users took it for ONOFF
 * not pressed). The seg7 device's own 1 s lamp test follows
 * and clears it; the TFT driver takes over the backlight.
 *
 * And a short beep with the alarm LED lit: a self-test
 * of the buzzer, and a reboot loop (a fault at every start, the watchdog
 * resetting it) can't go unnoticed: it beeps every ~12 s. The alarm job
 * turns the LED off once it runs, unless there is an alarm.
 */
#include "board.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"
#include "drivers/buttons.h"

static void out_off(int pin, int off_level)
{
    gpio_init(pin);
    gpio_put(pin, off_level);      // level first, then direction: no glitch
    gpio_set_dir(pin, GPIO_OUT);
}

void board_led_init(void)
{
    out_off(PIN_ALARM_LED, 1);     // inverted: 1 = dark
}

void board_lamp_init(void)
{
    out_off(PIN_LAMP, !PIN_LAMP_ON);
}

void board_pins_init(void)
{
    out_off(PIN_SSR, 0);           // heater off
    out_off(PIN_HEATERSAFE, 0);    // safety relay released
    out_off(PIN_SSR_BARGRPH, 0);   // the heater device makes it PWM later
    out_off(PIN_ALARM, 0);         // buzzer silent
    board_led_init();
    board_lamp_init();
    out_off(PIN_SEG_SER, 0);
    out_off(PIN_SEG_LATCH, 0);
    out_off(PIN_SEG_SCK, 0);
    out_off(PIN_TFT_LED, 0);       // backlight off until the TFT driver starts
}

static void bus_init(i2c_inst_t *i2c, int sda, int scl, int hz)
{
    i2c_init(i2c, hz);
    gpio_set_function(sda, GPIO_FUNC_I2C);
    gpio_set_function(scl, GPIO_FUNC_I2C);
    // Pull-ups: 4k7 on cpu_rp2040 (local), on the babywarmer PCB (header).
}

void board_i2c_init(void)
{
    bus_init(BOARD_I2C, BOARD_I2C_SDA, BOARD_I2C_SCL, BOARD_I2C_HZ);
    bus_init(HEADER_I2C, HEADER_I2C_SDA, HEADER_I2C_SCL, HEADER_I2C_HZ);
}

#define POWER_ON_BEEP_MS 150

// All digits, dots and LEDs on: the same 56 bits as apps/babywarmer/seg7's
// lamp test (init_seg7), shifted out MSB first, then latched; the alarm LED
// and a short beep. bringup doesn't call this (board_pins_init() only): it
// keeps every output off.
static void lamp_test_now(void)
{
    static const uint8_t bytes[7] = { 0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF };   // large, LEDs, small
    for (int b = 0; b < 7; b++)
        for (int i = 7; i >= 0; i--) {
            gpio_put(PIN_SEG_SER, (bytes[b] >> i) & 1);
            gpio_put(PIN_SEG_SCK, 1);
            gpio_put(PIN_SEG_SCK, 0);
        }
    gpio_put(PIN_SEG_LATCH, 1);
    gpio_put(PIN_SEG_LATCH, 0);
#if !defined(TFT_ST7796)
    gpio_put(PIN_TFT_LED, 1);                  // the 1.8" ST7735: lit, as always
#endif                                         // the 4": dark until the boot script's hours (dev/tft.cpp)
    gpio_put(PIN_ALARM_LED, 0);                // lit (inverted)
    gpio_put(PIN_ALARM, 1);                    // the power-on beep
    sleep_ms(POWER_ON_BEEP_MS);
    gpio_put(PIN_ALARM, 0);
}

void board_init(void)
{
    board_pins_init();
    lamp_test_now();
    board_i2c_init();
    buttons_init();
}
