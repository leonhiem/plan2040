// tests/host/imptest.cpp — the 9P client with two imports at once (9p/mnt.cpp,
// 2026-12-02, step 6), against the real server (9p/srv.cpp) and file layer.
// The board imports itself over a faked loop: the client on /dev/eia0 talks to
// the server's /dev/usb9p session and the client on /dev/usb9p to the server's
// /dev/eia0 session, so both imports and both sessions run together.
#include <stdint.h>
uint64_t fake_now = 0;
#include "9p/p9.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include "fs/framfs.h"
#include <cstdio>
#include <cstring>

static int fails = 0;
#define CHECK(c) do{ if(!(c)){ printf("FAIL line %d: %s\n",__LINE__,#c); fails++; } }while(0)

// The faked links: what is sent waits in a queue; link_poll() delivers it,
// a request to the server on the other link, a reply to the client on the
// other link. A link can be cut (the PC switched off).
static struct { int link; unsigned n; uint8_t m[P9_MSIZE_PC]; } q[16];
static int qn;
static bool cut[NLINK];
static int other(int l) { return l == LINK_EIA ? LINK_USB : LINK_EIA; }

bool link_send(int link, const uint8_t *msg, unsigned n)
{
    // Cut: the import on that link hears nothing: its requests (sent on
    // it) and the replies meant for it (the server sends them on the
    // other link, here) go into nothing.
    bool request = (msg[4] & 1) == 0;
    if (request ? cut[link] : cut[other(link)]) return true;
    if (qn == 16) { printf("queue full\n"); return false; }
    q[qn].link = link; q[qn].n = n; memcpy(q[qn].m, msg, n); qn++;
    return true;
}
void link_poll(void)
{
    fake_now += 1000;                           // 1 ms passes per poll
    static uint8_t m[P9_MSIZE_PC];
    while (qn > 0) {
        int link = q[0].link; unsigned n = q[0].n; memcpy(m, q[0].m, n);
        memmove(q, q + 1, sizeof(q[0]) * (qn - 1)); qn--;
        if ((m[4] & 1) == 0) srv_request(other(link), m, n);   // a request: to the server
        else                 mnt_reply(other(link), m, n);     // a reply: to the client
    }
}
bool link_start(int) { return true; }
bool link_any_started(void) { return true; }
unsigned link_msize(int l) { return l == LINK_USB ? P9_MSIZE_PC : P9_MSIZE; }
const char *link_name(int l) { return l == LINK_EIA ? "/dev/eia0" : "/dev/usb9p"; }
int link_find(const char *d) { return !strcmp(d, "/dev/eia0") ? LINK_EIA : !strcmp(d, "/dev/usb9p") ? LINK_USB : -1; }
int sysname_get(char *b, int n) { return snprintf(b, n, "alpha"); }

static int name_read(char *b, int n) { return snprintf(b, n, "alpha\n"); }
static const device_t d_name = {"/dev/sysname", 0, 0, name_read, 0};
void dev_fram_register(void);

static char got[1100];
static int cat(const char *path)
{
    int fd = fs_open(path);
    if (fd < 0) { snprintf(got, sizeof got, "%s", errstr()); return -1; }
    int n = fs_read(fd, got, sizeof(got) - 1);
    fs_close(fd);
    if (n < 0) { snprintf(got, sizeof got, "%s", errstr()); return -1; }
    got[n] = 0;
    return n;
}
static int put(const char *path, const char *text)
{
    int fd = fs_open(path, FS_CREATE);
    if (fd < 0) return -1;
    int n = fs_write(fd, text, strlen(text));
    fs_close(fd);
    return n;
}
static void status(void) { char s[300]; mnt_status(s, sizeof s); printf("%s", s); }

int main()
{
    fs_register(&d_name);
    dev_fram_register();
    framfs_mkfs(); framfs_mount();
    srv_serve(LINK_EIA, SRV_RW);
    srv_serve(LINK_USB, SRV_RW);
    char msg[200];

    printf("-- two imports\n");
    int r = mnt_import(LINK_EIA, 0, msg, sizeof msg); printf("%d %s", r, msg); CHECK(r == 0 && !strcmp(msg, "/n/alpha\n"));
    r = mnt_import(LINK_USB, 0, msg, sizeof msg); printf("%d %s\n", r, msg); CHECK(r < 0);   // the same name: refused
    r = mnt_import(LINK_USB, "/n/pc", msg, sizeof msg); printf("%d %s", r, msg); CHECK(r == 0 && !strcmp(msg, "/n/pc\n"));
    r = mnt_import(LINK_USB, "/n/x", msg, sizeof msg); printf("%d %s\n", r, msg); CHECK(r < 0);  // one per link
    status();

    printf("-- both in use\n");
    CHECK(cat("/n/alpha/dev/sysname") > 0); printf("/n/alpha/dev/sysname: %s", got);
    CHECK(cat("/n/pc/dev/sysname") > 0); printf("/n/pc/dev/sysname: %s", got);
    CHECK(put("/n/pc/fram/x", "over usb\n") == 9);
    CHECK(cat("/n/alpha/fram/x") == 9 && !strcmp(got, "over usb\n")); printf("/n/alpha/fram/x: %s", got);
    char name[32]; int size, n = 0;
    for (int i = 0; fs_list("/n/pc/fram", i, name, sizeof name, &size) == 0; i++) { printf("  /n/pc/fram/%s %d\n", name, size); n++; }
    CHECK(n == 1);
    CHECK(fs_remove("/n/alpha/fram/x") == 0);
    CHECK(cat("/n/pc/fram/x") < 0); printf("/n/pc/fram/x after rm: %s\n", got);

    printf("-- the PC switched off: /n/pc down, /n/alpha goes on\n");
    cut[LINK_USB] = true;
    CHECK(cat("/n/pc/dev/sysname") < 0); printf("%s\n", got);
    CHECK(cat("/n/pc/dev/sysname") < 0); printf("%s\n", got);    // at once now, in words
    CHECK(cat("/n/alpha/dev/sysname") > 0); printf("/n/alpha/dev/sysname: %s", got);
    status();
    cut[LINK_USB] = false;
    for (int i = 0; i < 1500; i++) { fake_now += 1000; mnt_tick(); link_poll(); }
    status();
    CHECK(cat("/n/pc/dev/sysname") > 0); printf("/n/pc/dev/sysname: %s", got);

    printf("-- unmount one\n");
    r = mnt_unmount("/n/pc", msg, sizeof msg); printf("%d %s", r, msg); CHECK(r == 0);
    r = mnt_unmount("/n/pc", msg, sizeof msg); printf("%d %s\n", r, msg); CHECK(r < 0);
    status();
    CHECK(cat("/n/alpha/dev/sysname") > 0);
    r = mnt_import(LINK_USB, "/n/pc", msg, sizeof msg); printf("%d %s", r, msg); CHECK(r == 0);   // again
    status();

    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
