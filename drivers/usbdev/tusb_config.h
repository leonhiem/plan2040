/**
 * drivers/usbdev/tusb_config.h — TinyUSB's settings for plan2040's own
 * USB description (drivers/usbdev/usbdev.c): two serial ports.
 *
 * Found before the Pico SDK's own tusb_config.h (pico_stdio_usb, one
 * port), which steps back when a firmware links tinyusb_device itself
 * (LIB_TINYUSB_DEVICE): see CMakeLists.txt, PLAN2040_USBDEV.
 */
#pragma once

#define CFG_TUSB_RHPORT0_MODE   (OPT_MODE_DEVICE)
#define CFG_TUD_ENDPOINT0_SIZE  64

#define CFG_TUD_CDC             2      // 0: the console, 1: 9P (/dev/usb9p)
#define CFG_TUD_CDC_RX_BUFSIZE  256    // each port, each way (the SDK's size)
#define CFG_TUD_CDC_TX_BUFSIZE  256

// The reset interface (picotool) is a vendor interface with its own small
// driver in usbdev.c, not TinyUSB's vendor class.
#define CFG_TUD_VENDOR          0
