/**
 * 9p/p9.h — 9P between boards and with the PC: the links, the server, the
 * client
 *
 * Two links, each carrying 9P both ways: /dev/eia0 (drivers/eia, the UART
 * to another board) and /dev/usb9p (drivers/usbdev, the second serial
 * port in the USB cable, to the PC's tools/p9pc). On each, this board's
 * client talks to the other side's server and the other way round.
 * Requests (T-messages) have even type numbers and replies (R-messages)
 * odd ones, so every frame that arrives goes to the right side: T to the
 * server (9p/srv.cpp), R to the client (9p/mnt.cpp). The server keeps a
 * session per link, the client an import per link; the server also
 * serves the imports (hops: /n/beta/n/pc). See plan2040_ideas/IDEAS.md,
 * sections 1 and 8.1.
 *
 *   serve                 this board answers 9P on /dev/eia0 (serve -r: read-only)
 *   serve /dev/usb9p      ... and to the PC
 *   import /dev/eia0      the other board's files appear as /n/<its name>
 *   import /dev/usb9p /n/pc   the PC's
 *   cat /n/beta/dev/rtc   ... read like local ones
 *
 * Nothing is served until `serve` says so (decided 2026-11-24): a board
 * is never open to the network by accident. Until `serve` or `import`
 * runs, a link stays a plain serial port.
 *
 * Plain C++ subset.
 */
#pragma once

#include <stdint.h>
#include "9p/frame.h"

// The links (9p/link.cpp), 2026-12-02: /dev/eia0 (the UART, another
// board) and /dev/usb9p (the second serial port in the USB cable, the PC;
// only where the config builds it in, PLAN2040_USBDEV). Each has its own
// framer; a request is answered on the link it came in on.
#define LINK_EIA 0
#define LINK_USB 1
#define NLINK    2
// What a link takes in: P9_MSIZE from another board; from the PC 4 KB
// more, as Linux's 9P client won't use a server under 4096 (we still send
// at most iounit, 1 KB, of data per message).
#define P9_MSIZE_PC (4096 + IOHDRSZ)
void link_init(void);                           // registers the "9p" task
int  link_find(const char *dev);                // "/dev/usb9p" -> LINK_USB, or -1
const char *link_name(int link);                // LINK_EIA -> "/dev/eia0"
bool link_start(int link);                      // take it for 9P; false: not built in (errstr)
bool link_started(int link);
bool link_any_started(void);
unsigned link_msize(int link);                  // the largest message it takes in
void link_poll(void);                           // frames in -> server / client, every link
bool link_send(int link, const uint8_t *msg, unsigned n); // false, reason in errstr
const Framer *link_framer(int link);            // counters for /dev/9p
uint32_t link_dropped(int link);                // requests dropped: one already put aside (hops)

// The server (9p/srv.cpp): a session per link.
#define SRV_OFF 0
#define SRV_RW  1
#define SRV_RO  2
bool srv_serve(int link, int how);               // false: the link can't (errstr)
int  srv_serving(int link);
int  srv_fids(int link);                         // in use
// A T-message arrived. False: not now (a hop while the client waits for
// an answer itself): the link puts it aside and offers it again later.
bool srv_request(int link, uint8_t *msg, unsigned n);

// The client (9p/mnt.cpp).
// One import per link (2026-12-02): /n/beta over the UART, /n/pc over USB.
int  mnt_import(int link, const char *mountpoint, char *msg, int msglen); // 0, or -1 (msg says why)
int  mnt_unmount(const char *mountpoint, char *msg, int msglen);
void mnt_reply(int link, uint8_t *msg, unsigned n); // an R-message arrived on link
void mnt_tick(void);                             // retry a link that went quiet
int  mnt_status(char *buf, int len);
bool mnt_import_state(int link, const char **prefix, bool *up);   // false: no import on it
int  mnt_link_of(const char *path);             // the link of the import path is in, or -1
int  mnt_wait_link(void);                       // the link a client request waits on, or -1

// dev/sysname.cpp: this board's name.
int sysname_get(char *buf, int len);
