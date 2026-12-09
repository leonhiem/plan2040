/**
 * prog/import.cpp — import /dev/eia0 | /dev/usb9p [/n/<name>]: files of
 * another board, or of the PC, here
 *
 *   import /dev/eia0           mounts it as /n/<its /dev/sysname>, e.g. /n/beta
 *   import /dev/eia0 /n/bench  under a name of your own; also when it
 *                              doesn't answer yet: then it keeps trying
 *   import /dev/usb9p          the PC (tools/p9pc serves it): /n/pc
 *                              (2026-12-02, step 6); both at once
 *
 * Then `cat /n/beta/dev/rtc`, `echo on > /n/beta/dev/lamp`, `cpu pc date`.
 * The other side must serve. Plan 9's import(4). See 9p/p9.h.
 */
#include "kernel/prog.h"
#include "kernel/errstr.h"
#include "9p/p9.h"
#include <cstdio>
#include <cstring>

static int import_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in; (void)inlen;
    if (argc < 1 || argc > 2) return prog_usage("import");
    int link = link_find(argv[0]);
    if (link < 0) { werrstr("%s: not a 9P link (/dev/eia0: another board, /dev/usb9p: the PC)", argv[0]); return -1; }
    char msg[ERRMAX + 40];
    if (mnt_import(link, argc == 2 ? argv[1] : 0, msg, sizeof(msg)) < 0) {
        werrstr("%s: %s", argv[0], msg);
        return -1;
    }
    return snprintf(out, outlen, "%s", msg);
}

static const program_t prog_import = {"import", import_run, "import /dev/eia0 | /dev/usb9p [/n/<name>]\nanother board's files (over the UART: /n/beta) or the PC's (USB: /n/pc)\nhere. The other side must serve (help serve). Undo: unmount"};

void prog_import_register(void)
{
    prog_register(&prog_import);
}
