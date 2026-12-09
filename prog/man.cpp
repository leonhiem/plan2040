/**
 * prog/man.cpp — man [<name> [<part>]]: the manual (2026-12-05)
 *
 *   % man calc            the page, laid out already (79 columns)
 *   % man calc 2          its second part: one output is at most 4 KB,
 *                         a part ends at a whole line with "(more: man calc 2)"
 *   % man                 the pages there are
 *
 * The second level of help (the first: `help <name>`, a line or three in
 * the firmware, always there). The pages are text files, man/<name> in
 * the source tree, put on the PC by tools/man-install
 * (~/plan2040-pc/man) and read through /n/pc: no flash for them, and a
 * board's own flash disk can take them later (one line: MANDIR). Without
 * /n/pc, or without a page, man says so and shows the help text instead.
 * Plan 9's man(1), and the Unix manual (Bell Labs, 1971) before it.
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

#define MANDIR "/n/pc/files/man"   // where the pages are (later: the board's own flash)
#define PIECE  1024                // a 9P read gives at most 1 KB

// Up to len bytes of an open file from offset off; -1: read failed.
static int read_at(int fd, uint32_t off, char *buf, int len)
{
    int got = 0;
    while (got < len) {
        int want = len - got < PIECE ? len - got : PIECE;
        int n = fs_pread(fd, buf + got, want, off + got);
        if (n < 0) return -1;
        if (n == 0) break;
        got += n;
    }
    return got;
}

// The help text of a program or a device (0: none); *prog: a program's.
static const char *find_help(const char *name, bool *prog)
{
    const char *t = 0;
    const program_t *p = prog_find(name);
    *prog = p != 0;
    if (p) return p->help;
    char dev[40];
    snprintf(dev, sizeof(dev), "/dev/%s", name);
    if (!fs_help(dev, &t)) fs_help(name, &t);
    return t;
}

// The help text, as `help` shows it: a program's first line, then the
// rest indented. Bytes written.
static int help_text(const char *name, char *out, int len)
{
    bool p;
    const char *t = find_help(name, &p);
    if (!t) return 0;
    int n = 0;
    for (int i = 0; *t && n < len - 8; i++) {
        int k = strcspn(t, "\n");
        n += snprintf(out + n, len - n, "%s%.*s\n", i == 0 && p ? "" : "    ", k, t);
        t += k;
        if (*t) t++;
    }
    return n;
}

static bool page_name(const char *s)
{
    if (!*s || strlen(s) > 20) return false;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '-' || *s == '_')) return false;
    return true;
}

static bool pc_there(void)
{
    for (int i = 0; i < fs_mount_count(); i++)
        if (!strcmp(fs_mount_name(i), "/n/pc")) return true;
    return false;
}

static int man_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in; (void)inlen;
    if (argc > 2) return prog_usage("man");
    if (!pc_there()) {
        int n = snprintf(out, outlen, "man: the manual is on the PC, %s: import /dev/usb9p /n/pc\n"
                                      "(tools/p9pc and tools/man-install there).%s\n",
                         MANDIR, argc ? " Meanwhile, help:" : "");
        if (argc) n += help_text(argv[0], out + n, outlen - n);
        return n;
    }

    if (argc == 0) {                               // the pages there are
        int n = snprintf(out, outlen, "man <name>, the pages:\n");
        int col = 0;
        char name[FS_NAME_MAX];
        int size;
        for (int i = 0; fs_list(MANDIR, i, name, sizeof(name), &size) >= 0 && n < outlen - 40; i++) {
            const char *b = strrchr(name, '/');
            b = b && b[1] ? b + 1 : name;          // a listing may give whole paths
            if (b[0] == '.' || !strcmp(b, "README")) continue;
            int k = strlen(b);
            if (col + k + 1 > 79) { out[n++] = '\n'; col = 0; }
            n += snprintf(out + n, outlen - n, "%s%s", col ? " " : "", b);
            col += k + (col ? 1 : 0);
        }
        if (col == 0 && n > 0 && out[n - 1] == '\n') {
            werrstr("%s: no pages (tools/man-install on the PC)", MANDIR);
            return -1;
        }
        out[n++] = '\n';
        return n;
    }

    const char *name = argv[0];
    int part = 1;
    if (argc == 2) {
        char *e;
        part = (int)strtol(argv[1], &e, 10);
        if (*e || part < 1) { werrstr("'%s': a part is a number, 1, 2, ... (man %s 2)", argv[1], name); return -1; }
    }
    if (!page_name(name)) { werrstr("'%s': not a page name (man alone lists them)", name); return -1; }
    char path[48];
    snprintf(path, sizeof(path), "%s/%s", MANDIR, name);
    int fd = fs_open(path);
    int room = outlen - 48;                        // a part, and the "(more: ...)" line
    int n = fd < 0 ? -1 : 0;
    uint32_t off = 0;
    for (int k = 1; fd >= 0 && k <= part; k++) {   // parts before this one: only where they end
        n = read_at(fd, off, out, room);
        if (n < 0) break;
        if (n == 0 && k > 1) {
            fs_close(fd);
            werrstr("%s has %d part%s", name, k - 1, k - 1 == 1 ? "" : "s");
            return -1;
        }
        int cut = n;
        if (n == room) {                           // full: end between sections (an empty
            int blank = n;                         // line) in the last third, else at a line
            while (blank > 1 && !(out[blank - 1] == '\n' && out[blank - 2] == '\n')) blank--;
            while (cut > 0 && out[cut - 1] != '\n') cut--;
            if (blank > 1 && blank >= room * 2 / 3) cut = blank;
            if (cut == 0) cut = n;
        }
        if (k < part) { off += cut; continue; }
        n = cut;
        char next;
        if (read_at(fd, off + cut, &next, 1) == 1)
            n += snprintf(out + n, outlen - n, "(more: man %s %d)\n", name, part + 1);
    }
    if (fd >= 0) fs_close(fd);
    if (n < 0) {
        if (!strstr(errstr(), "does not exist")) return -1;      // the PC can't be reached: its words
        bool prog;
        int m = snprintf(out, outlen, "man: no page for '%s' yet (man alone lists them).%s\n", name,
                         find_help(name, &prog) ? " Meanwhile, help:" : "");
        return m + help_text(name, out + m, outlen - m);
    }
    return n;
}

static const program_t prog_man = {"man", man_run,
    "man [<name> [<part>]]\n"
    "the manual page of a program or device: the whole story, with examples\n"
    "(help <name>: a short reminder). man alone: the pages. Pages are on the PC"};

void prog_man_register(void)
{
    prog_register(&prog_man);
}
