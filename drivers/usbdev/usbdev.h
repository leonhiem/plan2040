/**
 * drivers/usbdev/usbdev.h — plan2040's own USB description: the console
 * and a second serial port for 9P, in one USB cable (2026-12-02)
 *
 * The board shows up on the PC as two serial ports (Linux: two
 * /dev/ttyACMn; the udev rule names them /dev/alpha and /dev/alpha-9p by
 * their interface number, 00 and 02):
 *   port 1, interfaces 0-1   the console (printf, the shell), as before
 *   port 2, interfaces 2-3   bytes for 9P with the PC: /dev/usb9p
 *   interface 4              the reset interface (picotool reboot)
 * Same vendor/product (2E8A:000A) and serial number (the flash ID) as the
 * Pico SDK's own console. See plan2040_ideas/IDEAS.md 8.1 (step 3).
 *
 * C, for TinyUSB's callbacks; the rest of plan2040 calls these.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void usbdev_init(void);   // TinyUSB up, and the console as stdio's driver
void usbdev_task(void);   // TinyUSB's work: call often (a task, and in waits)
bool usbdev_console_connected(void);          // a terminal has the console open

// Port 2 (/dev/usb9p).
bool usbdev_9p_open(void);                    // a program on the PC has it open (DTR)
int  usbdev_9p_read(char *buf, int len);      // what has arrived, never waits
// Sends; at most the bytes' own time plus 100 ms. Bytes sent, or -1: the
// PC doesn't have the port open; -2: the PC stopped reading (timeout).
int  usbdev_9p_write(const char *buf, int len, int *sent);
void usbdev_9p_counts(uint32_t *rx, uint32_t *tx);
int  usbdev_9p_waiting(void);                 // bytes arrived, not read yet

#ifdef __cplusplus
}
#endif
