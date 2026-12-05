/**
 * dev/usb9p.cpp — /dev/usb9p: the second serial port in the USB cable,
 * for 9P with the PC (2026-12-02, step 3 of plan2040_ideas IDEAS.md 8.1)
 *
 *   PC:    cat /dev/alpha-9p              (the udev rule's name for it)
 *   alpha% echo hi > /dev/usb9p           the PC shows: hi
 *   PC:    echo hello > /dev/alpha-9p
 *   alpha% cat /dev/usb9p                 hello
 *   alpha% cat /dev/usb9pctl              open yes waiting 0 rx 6 tx 3
 *                                         (waiting: arrived, not read yet)
 *
 * A byte pipe, as /dev/eia0: a read gives what has arrived and never
 * waits; a write sends. `serve /dev/usb9p` takes it for 9P with the PC
 * (tools/p9pc there, step 4); then plain reads and writes are refused, as
 * they'd steal 9P's bytes. Nothing is lost when nobody reads here: the
 * PC simply can't send more until the board reads (USB's own flow
 * control, 256 bytes buffered).
 *
 * The port itself is drivers/usbdev (our own USB description); this
 * config builds it in with PLAN2040_USBDEV (configs/cpu_rp2040.cmake).
 * TinyUSB's work runs as the "usb" task, every pass of the scheduler.
 */
#include "kernel/fs.h"
#include "kernel/task.h"
#include "kernel/errstr.h"
#include "drivers/usbdev/usbdev.h"
#include "9p/p9.h"
#include <cstdio>

// Taken by 9P (serve /dev/usb9p): a plain read would steal its bytes.
static bool taken(void)
{
    if (!link_started(LINK_USB)) return false;
    werrstr("used for 9P (serve /dev/usb9p); see /dev/9p");
    return true;
}

static int usb9p_read(char *buf, int len)
{
    if (taken()) return -1;
    return usbdev_9p_read(buf, len);
}

static int usb9p_write(const char *buf, int len)
{
    if (taken()) return -1;
    int sent;
    int r = usbdev_9p_write(buf, len, &sent);
    if (r == -1) {
        werrstr("no program on the PC has the 9P port open (/dev/<board>-9p); %d of %d sent", sent, len);
        return -1;
    }
    if (r == -2) {
        werrstr("the PC stopped reading the 9P port; %d of %d sent", sent, len);
        return -1;
    }
    return len;
}

static int usb9pctl_read(char *buf, int len)
{
    uint32_t rx, tx;
    usbdev_9p_counts(&rx, &tx);
    return snprintf(buf, len, "open %s waiting %d rx %lu tx %lu\n", usbdev_9p_open() ? "yes" : "no",
                    usbdev_9p_waiting(), (unsigned long)rx, (unsigned long)tx);
}

static const device_t dev_usb9p    = {"/dev/usb9p", 0, 0, usb9p_read, usb9p_write, 0, "read: what arrived from the PC on the USB cable's second serial port;\nwrite: send it. In use by 9P after serve /dev/usb9p (tools/p9pc on the PC)"};
static const device_t dev_usb9pctl = {"/dev/usb9pctl", 0, 0, usb9pctl_read, 0, 0, "read: open (the PC has the port open), waiting, rx and tx counters"};

void dev_usb9p_register(void)
{
    fs_register(&dev_usb9p);
    fs_register(&dev_usb9pctl);
    task_register("usb", usbdev_task, 1);   // TinyUSB's work, every pass
}
