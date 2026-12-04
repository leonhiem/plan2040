/**
 * 9p/link.cpp — 9P frames over the links, both directions (see p9.h)
 *
 * Two links (2026-12-02): /dev/eia0, the UART to another board, and
 * /dev/usb9p, the second serial port in the USB cable, to the PC (only
 * where the config builds it in: PLAN2040_USBDEV, drivers/usbdev). Each
 * has its own framer and buffer: the PC's is bigger, as Linux's 9P
 * client wants a server that takes at least 4096-byte messages.
 *
 * link_poll() takes what each started link received, puts it through
 * that link's framer, and hands each whole, checked message to the
 * server (a request, answered on the same link) or the client (a reply).
 * It runs from the "9p" task every millisecond, and from inside the
 * client while it waits for a reply: so a board waiting for an answer
 * still answers the other board, and two boards reading each other at
 * the same moment can't get stuck waiting for each other (decided
 * 2026-11-24, "wait, but keep serving"). It also keeps USB serviced
 * while a client waits (usbdev_9p_read() runs TinyUSB's task).
 */
#include "9p/p9.h"
#include "drivers/eia.h"
#include "kernel/task.h"
#include "kernel/errstr.h"
#if PLAN2040_USBDEV
#include "drivers/usbdev/usbdev.h"
#endif
#include <cstring>

static uint8_t rx_eia[FRAME_BUF];
#if PLAN2040_USBDEV
static uint8_t rx_usb[FRAME_BUF_FOR(P9_MSIZE_PC)];
#endif

typedef struct {
    const char *name;
    Framer rx;
    bool started;
} Link;

static Link links[NLINK] = { { "/dev/eia0", {}, false }, { "/dev/usb9p", {}, false } };
// Hops (2026-12-04): the server may answer a request by asking another
// board itself (/n/beta/... asked by the PC): a client wait inside
// link_poll(). That nested link_poll() reads only the link the client
// waits on and hands it its replies; requests arriving meanwhile can't be
// served (the server is in the middle of one) and are put aside, one per
// link, to be served once the outer request is done. So is a hop that
// comes in while the client is already waiting (srv_request() says so).
// A second one on the same link is dropped and counted: its sender's own
// timeout and retry cover it (rule 2).
static int depth;      // link_poll() calls running, one inside another

typedef struct {
    bool     used;
    unsigned n;
    uint8_t  m[P9_MSIZE];
    uint32_t dropped;
} Aside;
static Aside aside[NLINK];

static void put_aside(int l, const uint8_t *m, unsigned n)
{
    if (aside[l].used || n > sizeof(aside[l].m)) { aside[l].dropped++; return; }
    memcpy(aside[l].m, m, n);
    aside[l].n = n;
    aside[l].used = true;
}

// The requests put aside, now that the server is free. One the server
// still can't take (a hop while the client waits) stays.
static void serve_aside(void)
{
    for (int l = 0; l < NLINK; l++)
        if (aside[l].used && srv_request(l, aside[l].m, aside[l].n))
            aside[l].used = false;
}

uint32_t link_dropped(int link)
{
    return (link >= 0 && link < NLINK) ? aside[link].dropped : 0;
}

// What we send is at most P9_MSIZE on every link (see p9.h).
static uint8_t txframe[FRAME_MAX(P9_MSIZE)];

int link_find(const char *dev)
{
    for (int i = 0; i < NLINK; i++)
        if (!strcmp(dev, links[i].name)) return i;
    return -1;
}

const char *link_name(int link)
{
    return (link >= 0 && link < NLINK) ? links[link].name : "?";
}

unsigned link_msize(int link)
{
    return link == LINK_USB ? P9_MSIZE_PC : P9_MSIZE;
}

bool link_start(int link)
{
    if (link < 0 || link >= NLINK) { werrstr("no such link"); return false; }
    Link *l = &links[link];
    if (l->started) return true;
    if (link == LINK_EIA) {
        frame_init(&l->rx, rx_eia, sizeof(rx_eia));
        eia_claim("9P");
    } else {
#if PLAN2040_USBDEV
        frame_init(&l->rx, rx_usb, sizeof(rx_usb));
#else
        werrstr("/dev/usb9p: not in this firmware (configs: PLAN2040_USBDEV)");
        return false;
#endif
    }
    l->started = true;
    return true;
}

bool link_started(int link)
{
    return link >= 0 && link < NLINK && links[link].started;
}

bool link_any_started(void)
{
    for (int i = 0; i < NLINK; i++)
        if (links[i].started) return true;
    return false;
}

const Framer *link_framer(int link)
{
    return &links[link].rx;
}

static int link_write(int link, const char *buf, int len)
{
    if (link == LINK_EIA) return eia_write(buf, len);
#if PLAN2040_USBDEV
    int sent;
    int r = usbdev_9p_write(buf, len, &sent);
    if (r == -1) { werrstr("the PC's 9P port isn't open (p9pc not running?); %d of %d sent", sent, len); return -1; }
    if (r == -2) { werrstr("the PC stopped reading the 9P port; %d of %d sent", sent, len); return -1; }
    return r;
#else
    (void)buf; (void)len;
    return -1;
#endif
}

static int link_read(int link, char *buf, int len)
{
    if (link == LINK_EIA) return eia_read(buf, len);
#if PLAN2040_USBDEV
    return usbdev_9p_read(buf, len);
#else
    (void)buf; (void)len;
    return 0;
#endif
}

bool link_send(int link, const uint8_t *msg, unsigned n)
{
    if (!link_started(link)) { werrstr("%s isn't used for 9P", link_name(link)); return false; }
    unsigned f = frame_encode(msg, n, txframe, sizeof(txframe));
    if (f == 0) { werrstr("message too long for a frame (%u bytes)", n); return false; }
    return link_write(link, (const char *)txframe, (int)f) == (int)f;
}

void link_poll(void)
{
    bool nested = depth > 0;                     // a hop: the server waits for an import
    int only = nested ? mnt_wait_link() : -1;    // ...on this link
    depth++;
    if (!nested) serve_aside();
    char b[64];                                  // not static: link_poll() nests
    for (int l = 0; l < NLINK; l++) {
        if (!links[l].started) continue;
        if (nested && only >= 0 && l != only) continue;   // the others wait (flow control)
        Framer *rx = &links[l].rx;
        int n;
        while ((n = link_read(l, b, sizeof(b))) > 0) {
            for (int i = 0; i < n; i++) {
                unsigned m = frame_rx(rx, (uint8_t)b[i]);
                if (m < 7) continue;            // nothing yet, or too short for 9P
                if ((rx->buf[4] & 1) == 0) {
                    if (nested || !srv_request(l, rx->buf, m)) put_aside(l, rx->buf, m);
                } else {
                    mnt_reply(l, rx->buf, m);
                }
            }
        }
    }
    if (!nested) serve_aside();
    depth--;
}

static void task_9p(void)
{
    link_poll();
    mnt_tick();
}

void link_init(void)
{
    task_register("9p", task_9p, 1);
}
