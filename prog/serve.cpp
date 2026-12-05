/**
 * prog/serve.cpp — serve [-r | off] [/dev/eia0 | /dev/usb9p]: answer 9P
 *
 *   serve                 this board's files, read and write, over /dev/eia0
 *   serve -r              read only (a babywarmer: decided 2026-11-24)
 *   serve off             stop answering ("<name> doesn't serve")
 *   serve /dev/usb9p      the same for the PC, over the second serial port
 *                         in the USB cable (2026-12-02; tools/p9pc there)
 *
 * Each link is served on its own (its own serve line, its own open files),
 * so another board over the UART and the PC over USB at the same time.
 * Without a port: /dev/eia0, as before. Nothing is served until a serve
 * line says so: in the boot script, or typed. Plan 9's exportfs (with -R
 * for read-only). See 9p/p9.h.
 */
#include "kernel/prog.h"
#include "kernel/errstr.h"
#include "9p/p9.h"
#include <cstdio>
#include <cstring>

static int serve_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in; (void)inlen;
    int how = SRV_RW;
    int link = LINK_EIA;
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "-r")) how = SRV_RO;
        else if (!strcmp(argv[i], "off")) how = SRV_OFF;
        else if (argv[i][0] == '/') {
            link = link_find(argv[i]);
            if (link < 0) { werrstr("%s: not a 9P link (/dev/eia0, /dev/usb9p)", argv[i]); return -1; }
        } else {
            return prog_usage("serve");
        }
    }
    if (!srv_serve(link, how)) return -1;
    char name[16];
    sysname_get(name, sizeof(name));
    if (how == SRV_OFF) return snprintf(out, outlen, "%s: not serving over %s\n", name, link_name(link));
    return snprintf(out, outlen, "%s: serving over %s%s\n", name, link_name(link), how == SRV_RO ? ", read-only" : "");
}

static const program_t prog_serve = {"serve", serve_run, "serve [-r | off] [/dev/eia0 | /dev/usb9p]\nlet another board (eia0, the UART) or the PC (usb9p) use this board's\nfiles over 9P; -r: read only; off: stop. Then there: import"};

void prog_serve_register(void)
{
    prog_register(&prog_serve);
}
