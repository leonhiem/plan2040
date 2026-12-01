/**
 * drivers/usbdev/usbdev.c — plan2040's own USB description: two serial
 * ports (the console and 9P) and the reset interface. See usbdev.h.
 *
 * Why our own: the Pico SDK's USB console (pico_stdio_usb) is one serial
 * port with a fixed description. This config builds without it
 * (CMakeLists.txt, PLAN2040_USBDEV) and links TinyUSB itself: the TinyUSB
 * settings (our tusb_config.h), the description, the reset interface and
 * the console (a stdio driver, so printf and the shell work as before)
 * are all here.
 *
 * One lock for every TinyUSB call (found 2026-12-02 on alpha: USB went
 * silent, console included, at the second write from the PC, while the
 * board ran on). TinyUSB 0.12's RP2040 driver has no lock between its
 * interrupt handler and the code that starts transfers
 * (_hw_endpoint_lock_update() is an empty "todo"). The SDK gets away with
 * that by running tud_task() inside an interrupt of the same priority as
 * USB's, which USB's can't cut into. plan2040 runs it from the scheduler,
 * so here every call into TinyUSB runs with the USB interrupt held off for
 * those microseconds (it fires right after; nothing is lost). That only
 * holds if no other code calls TinyUSB: hence the console here too, not
 * the SDK's (which calls it unlocked, tud_task() included).
 *
 * The description and the reset interface are adapted from the SDK's
 * stdio_usb_descriptors.c and reset_interface.c (Copyright (c) 2020-2021
 * Raspberry Pi (Trading) Ltd., BSD-3-Clause): the same vendor/product,
 * strings and serial number, one more CDC (interfaces 2-3, endpoints
 * 0x83/0x04/0x84), the reset interface moved to interface 4.
 */
#include "tusb.h"
#include "drivers/usbdev/usbdev.h"
#include "pico/usb_reset_interface.h"
#include "pico/stdio/driver.h"
#include "pico/unique_id.h"
#include "pico/bootrom.h"
#include "pico/time.h"
#include "hardware/watchdog.h"
#include "hardware/irq.h"
#include "device/usbd_pvt.h"

#define USBD_VID (0x2E8A)   // Raspberry Pi
#define USBD_PID (0x000a)   // Raspberry Pi Pico SDK CDC (as the SDK's console)

#define ITF_CONS      0     // + 1: a CDC takes two interfaces
#define ITF_9P        2
#define ITF_RESET     4
#define ITF_MAX       5

#define EP_CONS_CMD   0x81
#define EP_CONS_OUT   0x02
#define EP_CONS_IN    0x82
#define EP_9P_CMD     0x83
#define EP_9P_OUT     0x04
#define EP_9P_IN      0x84
#define CDC_CMD_SIZE  8
#define CDC_DATA_SIZE 64

#define STR_LANG      0
#define STR_MANUF     1
#define STR_PRODUCT   2
#define STR_SERIAL    3
#define STR_CONS      4
#define STR_9P        5
#define STR_RESET     6

#define RESET_DESC_LEN 9
#define DESC_LEN (TUD_CONFIG_DESC_LEN + 2 * TUD_CDC_DESC_LEN + RESET_DESC_LEN)

#define CDC_CONS      0     // TinyUSB's CDC instances: port 1, the console
#define CDC_9P        1     //   and port 2, 9P

// As the SDK's console (pico/stdio_usb.h defaults).
#define MAGIC_BAUD        1200     // a terminal setting this: reboot into BOOTSEL
#define FLASH_DELAY_MS    100      // picotool's reboot to the program
#define STDOUT_TIMEOUT_US 500000   // printf gives up when the PC reads nothing

// The lock: the USB interrupt held off (see the top). Nests: it puts back
// what it found.
static bool lock(void)
{
    bool was = irq_is_enabled(USBCTRL_IRQ);
    irq_set_enabled(USBCTRL_IRQ, false);
    return was;
}

static void unlock(bool was)
{
    if (was) irq_set_enabled(USBCTRL_IRQ, true);
}

static const tusb_desc_device_t desc_device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC,          // several functions: IAD
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = USBD_VID,
    .idProduct = USBD_PID,
    .bcdDevice = 0x0100,
    .iManufacturer = STR_MANUF,
    .iProduct = STR_PRODUCT,
    .iSerialNumber = STR_SERIAL,
    .bNumConfigurations = 1,
};

static const uint8_t desc_cfg[DESC_LEN] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_MAX, STR_LANG, DESC_LEN, 0, 250),
    TUD_CDC_DESCRIPTOR(ITF_CONS, STR_CONS, EP_CONS_CMD, CDC_CMD_SIZE,
                       EP_CONS_OUT, EP_CONS_IN, CDC_DATA_SIZE),
    TUD_CDC_DESCRIPTOR(ITF_9P, STR_9P, EP_9P_CMD, CDC_CMD_SIZE,
                       EP_9P_OUT, EP_9P_IN, CDC_DATA_SIZE),
    // the reset interface: no endpoints, picotool talks to it on EP0
    9, TUSB_DESC_INTERFACE, ITF_RESET, 0, 0, TUSB_CLASS_VENDOR_SPECIFIC,
    RESET_INTERFACE_SUBCLASS, RESET_INTERFACE_PROTOCOL, STR_RESET,
};

static char serial_str[PICO_UNIQUE_BOARD_ID_SIZE_BYTES * 2 + 1];

static const char *const desc_str[] = {
    [STR_MANUF]   = "Raspberry Pi",
    [STR_PRODUCT] = "Pico",
    [STR_SERIAL]  = serial_str,
    [STR_CONS]    = "plan2040 console",
    [STR_9P]      = "plan2040 9P",
    [STR_RESET]   = "Reset",
};

const uint8_t *tud_descriptor_device_cb(void)
{
    return (const uint8_t *)&desc_device;
}

const uint8_t *tud_descriptor_configuration_cb(uint8_t index)
{
    (void)index;
    return desc_cfg;
}

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)langid;
    static uint16_t d[20];
    if (!serial_str[0]) pico_get_unique_board_id_string(serial_str, sizeof(serial_str));
    uint8_t len;
    if (index == STR_LANG) {
        d[1] = 0x0409;                        // English
        len = 1;
    } else {
        if (index >= sizeof(desc_str) / sizeof(desc_str[0]) || !desc_str[index]) return NULL;
        const char *s = desc_str[index];
        for (len = 0; len < 19 && s[len]; len++) d[1 + len] = s[len];
    }
    d[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * len + 2));
    return d;
}

/* ── the reset interface (picotool reboot, reboot -u) ───────────────── */

static uint8_t reset_itf;

static void resetd_init(void) {}
static void resetd_reset(uint8_t rhport) { (void)rhport; reset_itf = 0; }

static uint16_t resetd_open(uint8_t rhport, tusb_desc_interface_t const *itf, uint16_t max_len)
{
    (void)rhport;
    TU_VERIFY(TUSB_CLASS_VENDOR_SPECIFIC == itf->bInterfaceClass &&
              RESET_INTERFACE_SUBCLASS == itf->bInterfaceSubClass &&
              RESET_INTERFACE_PROTOCOL == itf->bInterfaceProtocol, 0);
    TU_VERIFY(max_len >= sizeof(tusb_desc_interface_t), 0);
    reset_itf = itf->bInterfaceNumber;
    return sizeof(tusb_desc_interface_t);
}

static bool resetd_control_xfer_cb(uint8_t rhport, uint8_t stage, tusb_control_request_t const *req)
{
    (void)rhport;
    if (stage != CONTROL_STAGE_SETUP) return true;
    if (req->wIndex != reset_itf) return false;
    if (req->bRequest == RESET_REQUEST_BOOTSEL) {
        uint32_t gpio_mask = (req->wValue & 0x100) ? 1u << (req->wValue >> 9u) : 0u;
        reset_usb_boot(gpio_mask, req->wValue & 0x7f);
    }
    if (req->bRequest == RESET_REQUEST_FLASH) {
        watchdog_reboot(0, 0, FLASH_DELAY_MS);
        return true;
    }
    return false;
}

static bool resetd_xfer_cb(uint8_t rhport, uint8_t ep, xfer_result_t r, uint32_t n)
{
    (void)rhport; (void)ep; (void)r; (void)n;
    return true;
}

static const usbd_class_driver_t resetd = {
#if CFG_TUSB_DEBUG >= 2
    .name = "RESET",
#endif
    .init = resetd_init,
    .reset = resetd_reset,
    .open = resetd_open,
    .control_xfer_cb = resetd_control_xfer_cb,
    .xfer_cb = resetd_xfer_cb,
    .sof = NULL,
};

usbd_class_driver_t const *usbd_app_driver_get_cb(uint8_t *count)
{
    *count = 1;
    return &resetd;
}

// The console's old way into BOOTSEL: a terminal setting 1200 baud.
void tud_cdc_line_coding_cb(uint8_t itf, cdc_line_coding_t const *coding)
{
    if (itf == CDC_CONS && coding->bit_rate == MAGIC_BAUD)
        reset_usb_boot(0, 0);
}

/* ── the console: printf and the shell (port 1) ─────────────────────── */

// As the SDK's stdio_usb_out_chars(), with the lock: nothing is sent
// while no terminal has the port open; a terminal that stops reading
// holds printf up at most STDOUT_TIMEOUT_US.
static void cons_out(const char *buf, int len)
{
    uint64_t last = time_us_64();
    int i = 0;
    while (i < len) {
        bool s = lock();
        if (!tud_cdc_n_connected(CDC_CONS)) { unlock(s); return; }
        uint32_t room = tud_cdc_n_write_available(CDC_CONS);
        uint32_t want = (uint32_t)(len - i);
        uint32_t n = room ? tud_cdc_n_write(CDC_CONS, buf + i, want < room ? want : room) : 0;
        tud_task();
        tud_cdc_n_write_flush(CDC_CONS);
        unlock(s);
        i += (int)n;
        if (n) last = time_us_64();
        else if (time_us_64() > last + STDOUT_TIMEOUT_US) return;
    }
}

static int cons_in(char *buf, int len)
{
    bool s = lock();
    int n = 0;
    if (tud_cdc_n_connected(CDC_CONS) && tud_cdc_n_available(CDC_CONS))
        n = (int)tud_cdc_n_read(CDC_CONS, buf, (uint32_t)len);
    unlock(s);
    return n ? n : PICO_ERROR_NO_DATA;
}

static stdio_driver_t cons = {
    .out_chars = cons_out,
    .in_chars = cons_in,
#if PICO_STDIO_ENABLE_CRLF_SUPPORT
    .crlf_enabled = true,             // '\n' -> "\r\n", as the SDK's console
#endif
};

/* ── plan2040's side ───────────────────────────────────────────────── */

static uint32_t n_rx, n_tx;

void usbdev_init(void)
{
    tusb_init();
    stdio_set_driver_enabled(&cons, true);
}

void usbdev_task(void)
{
    bool s = lock();
    tud_task();
    unlock(s);
}

bool usbdev_console_connected(void)
{
    bool s = lock();
    bool c = tud_cdc_n_connected(CDC_CONS);
    unlock(s);
    return c;
}

bool usbdev_9p_open(void)
{
    bool s = lock();
    bool c = tud_cdc_n_connected(CDC_9P);
    unlock(s);
    return c;
}

int usbdev_9p_read(char *buf, int len)
{
    bool s = lock();
    tud_task();
    int n = tud_cdc_n_available(CDC_9P) ? (int)tud_cdc_n_read(CDC_9P, buf, (uint32_t)len) : 0;
    unlock(s);
    n_rx += n;
    return n;
}

int usbdev_9p_waiting(void)
{
    bool s = lock();
    tud_task();
    int n = (int)tud_cdc_n_available(CDC_9P);
    unlock(s);
    return n;
}

int usbdev_9p_write(const char *buf, int len, int *sent)
{
    *sent = 0;
    if (!usbdev_9p_open()) return -1;
    // Full speed moves 64 bytes per packet, many per millisecond; allow
    // the bytes their time plus 100 ms for a PC that is busy for a moment.
    absolute_time_t give_up = make_timeout_time_ms(100 + len / 50);
    while (*sent < len) {
        bool s = lock();
        uint32_t room = tud_cdc_n_write_available(CDC_9P);
        uint32_t want = (uint32_t)(len - *sent);
        uint32_t n = room ? tud_cdc_n_write(CDC_9P, buf + *sent, want < room ? want : room) : 0;
        tud_cdc_n_write_flush(CDC_9P);
        tud_task();
        bool open = tud_cdc_n_connected(CDC_9P);
        unlock(s);
        *sent += (int)n;
        n_tx += n;
        if (*sent < len) {
            if (!open) return -1;
            if (time_reached(give_up)) return -2;
        }
    }
    return len;
}

void usbdev_9p_counts(uint32_t *rx, uint32_t *tx)
{
    *rx = n_rx;
    *tx = n_tx;
}
