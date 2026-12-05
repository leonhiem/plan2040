/**
 * prog/df.cpp — df: space on every mount
 *
 *   % df
 *   /fram     7360 total   1216 used   6144 free
 *
 * Space comes in 64-byte blocks, so a 3-byte file uses 64.
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include <cstdio>

static int df_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in; (void)inlen; (void)argc; (void)argv;
    int pos = 0;
    for (int i = 0; i < fs_mount_count(); i++) {
        const char *m = fs_mount_name(i);
        int f, t, n, avail = outlen - pos;
        errstr_clear();
        int r = fs_df(m, &f, &t);
        if (r < 0 && errstr()[0])     // says why: /proc, /n/beta, a FRAM not answering
            n = snprintf(out + pos, avail, "%-8s %s\n", m, errstr());
        else if (r < 0)
            n = snprintf(out + pos, avail, "%-8s no filesystem (mkfs %s)\n", m, m);
        else
            n = snprintf(out + pos, avail, "%-8s %5d total %5d used %5d free\n", m, t, t - f, f);
        if (n < 0 || n >= avail) break;
        pos += n;
    }
    return pos;
}

static const program_t prog_df = {"df", df_run, "df\nspace on every mount: total, used and free bytes (in 64-byte blocks)"};

void prog_df_register(void)
{
    prog_register(&prog_df);
}
