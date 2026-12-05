/**
 * dev/p9.cpp — /dev/9p: how 9P between boards (and with the PC) is doing
 *
 *   % cat /dev/9p
 *   /dev/eia0: serve read and write, 2 fids in use; frames 41 bad_crc 0 bad_cobs 1 too_long 0
 *   /dev/usb9p: serve read and write, 3 fids in use; frames 120 bad_crc 0 bad_cobs 0 too_long 0
 *   import: /n/beta up
 *
 * Also starts the "9p" task (9p/link.cpp), which does nothing until
 * `serve` or `import` takes a link for 9P. See 9p/p9.h.
 */
#include "9p/p9.h"
#include "kernel/fs.h"
#include <cstdio>

static int p9_read(char *buf, int len)
{
    static const char *how[] = { "off (no serve line)", "read and write", "read-only" };
    int n = 0;
    for (int l = 0; l < NLINK && n < len; l++) {
        if (!link_started(l)) {
            n += snprintf(buf + n, len - n, "%s: not used for 9P\n", link_name(l));
            continue;
        }
        const Framer *f = link_framer(l);
        n += snprintf(buf + n, len - n, "%s: serve %s, %d fids in use; frames %lu bad_crc %lu bad_cobs %lu too_long %lu dropped %lu\n",
                      link_name(l), how[srv_serving(l)], srv_fids(l),
                      (unsigned long)f->frames, (unsigned long)f->bad_crc,
                      (unsigned long)f->bad_cobs, (unsigned long)f->too_long,
                      (unsigned long)link_dropped(l));
    }
    if (n < len) n += mnt_status(buf + n, len - n);
    return n < len ? n : len;
}

static const device_t dev_p9 = {"/dev/9p", 0, 0, p9_read, 0, 0, "read: how 9P is doing: each link served (frames, errors), each import"};

void dev_p9_register(void)
{
    link_init();
    fs_register(&dev_p9);
}
