// tests/host/mantest.cpp — man (prog/man.cpp), 2026-12-05: the real
// program, program table and file layer; /n/pc faked, serving the source
// tree's man/ folder as files/man/<name>, at most 1 KB a read (as 9P does).
#include <stdint.h>
uint64_t fake_now = 0;
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstring>
#include <dirent.h>

void prog_man_register(void); void prog_wc_register(void);

static const char *MAN = "../../man";
static bool pc_down;
static int reads;

static bool page_path(const char *name, char *path, int len)
{
    if (strncmp(name, "files/man/", 10)) return false;
    snprintf(path, len, "%s/%s", MAN, name + 10);
    return true;
}
static int pc_pread(const char *name, char *b, int len, uint32_t off)
{
    reads++;
    if (pc_down) { werrstr("/n/pc: the PC isn't answering (link down)"); return -1; }
    char path[256];
    FILE *f = page_path(name, path, sizeof path) ? fopen(path, "r") : 0;
    if (!f) { werrstr("'%s': file does not exist", strrchr(name, '/') + 1); return -1; }
    if (len > 1024) len = 1024;
    fseek(f, off, SEEK_SET);
    int n = (int)fread(b, 1, len, f);
    fclose(f);
    return n;
}
static int pc_read(const char *name, char *b, int len) { return pc_pread(name, b, len, 0); }
static int pc_list(int, char *, int, int *) { return -1; }
static int pc_listdir(const char *dir, int i, char *n, int nl, int *sz)
{
    if (strcmp(dir, "files/man")) return -1;
    DIR *d = opendir(MAN);
    struct dirent *e;
    const char *names[40]; char keep[40][32]; int nn = 0;
    while ((e = readdir(d)) && nn < 40)
        if (e->d_name[0] != '.') snprintf(keep[nn++], 32, "%.31s", e->d_name);
    closedir(d);
    for (int a = 0; a < nn; a++) names[a] = keep[a];
    for (int a = 0; a < nn; a++) for (int c = a + 1; c < nn; c++)
        if (strcmp(names[a], names[c]) > 0) { const char *t = names[a]; names[a] = names[c]; names[c] = t; }
    if (i >= nn) return -1;
    snprintf(n, nl, "%s", names[i]); *sz = 0;
    return 0;
}
static int nope(void) { return -1; }
static int nodf(int *, int *) { return -1; }
static const mount_t pc = { "/n/pc", pc_read, 0, 0, pc_list, nope, nodf, 0, 0, pc_listdir, pc_pread };

static int fails;
static void run(const char *line, const char *expect_start, const char *expect_in = 0, const char *expect_end = 0)
{
    char buf[200]; snprintf(buf, sizeof buf, "%s", line);
    char *argv[8]; int argc = 0;
    for (char *p = strtok(buf, " "); p; p = strtok(0, " ")) argv[argc++] = p;
    static char out[4096];
    errstr_clear();
    int n = prog_find("man")->run("", 0, argc, argv, out, sizeof out);
    static char got[4200];
    if (n < 0) snprintf(got, sizeof got, "man: %s\n", errstr());
    else snprintf(got, sizeof got, "%.*s", n, out);
    int gl = strlen(got), el = expect_end ? strlen(expect_end) : 0;
    bool ok = !strncmp(got, expect_start, strlen(expect_start)) && (!expect_in || strstr(got, expect_in))
              && (!expect_end || (gl >= el && !strcmp(got + gl - el, expect_end)));
    printf("%s %% man %s   (%d bytes)\n", ok ? "ok  " : "FAIL", line, gl);
    // the start and the end of what came, not all of it
    int lines = 0, k = 0;
    for (; got[k] && lines < 3; k++) if (got[k] == '\n') lines++;
    printf("%.*s", k, got);
    if (got[k]) {
        int s = gl;
        for (int m = 0; s > k && m < 3; ) { s--; if (got[s - 1] == '\n') m++; }
        printf("     ...\n%s", got + s);
    }
    if (!ok) { printf("     expected to start: %s\n", expect_start); fails++; }
}

int main()
{
    prog_man_register();
    prog_wc_register();
    printf("-- without /n/pc: how to get it, and the help text\n");
    run("calc", "man: the manual is on the PC, /n/pc/files/man: import /dev/usb9p /n/pc\n");
    run("wc", "man: the manual is on the PC", "\nwc [-l]\n    count the lines");
    fs_mount(&pc);
    printf("-- the pages\n");
    run("", "man <name>, the pages:\nbible cal calc cpu cron dev fmt fram hexdump import man more proc readings\nrosary serve shell vi\n");
    run("fram", "FRAM(4) ", "\nA POWER CUT\n", "     prog/rm.cpp, prog/fsck.cpp, prog/mkfs.cpp\n");   // 2026-12-10: five more pages
    run("cron", "CRON(8) ", "\nTHE FIELDS\n");
    run("readings", "READINGS(1) ", "\nTHE CALENDAR\n", "(more: man readings 2)\n");     // 2026-12-10
    run("readings 2", "BUGS\n", "Felix Just");
    run("dev", "DEV(3) ", "/dev/usb9p");
    run("fmt", "FMT(1) ");
    run("hexdump", "HEXDUMP(1) ", "-- more: hexdump");
    run("bible", "BIBLE(1) ", "\nSYNOPSIS\n", "(more: man bible 2)\n");    // 5 KB since the Canisius
    run("bible 2", "", "SEARCH\n", "(more: man bible 3)\n");     // 3 parts since bible -s
    run("bible 3", "", "BUGS\n", "     words anywhere in a verse: bible -s liefde.*hoop.\n");
    reads = 0;
    run("calc", "CALC(1) ", "\nWORDS\n", "(more: man calc 2)\n");          // 4.5 KB: two parts
    printf("     (%d reads of at most 1 KB)\n", reads);
    run("calc 2", "", "COMPLEX NUMBERS\n", "(more: man calc 3)\n");   // 21.4 KB since step 4a: six parts
    run("calc 3", "UNITS\n", "PROGRAMS\n", "(more: man calc 4)\n");
    run("calc 4", "", "HOW THE EXAMPLES WORK\n", "(more: man calc 5)\n");
    run("calc 5", "", "Euclid's method", "(more: man calc 6)\n");
    run("calc 6", "EXAMPLES\n", "BUGS\n", "     20,000).\n");
    run("calc 7", "man: calc has 6 parts\n");
    printf("-- mistakes, in words\n");
    run("wc", "man: no page for 'wc' yet (man alone lists them). Meanwhile, help:\nwc [-l]\n");
    run("nothing", "man: no page for 'nothing' yet (man alone lists them).\n");
    run("../etc", "man: '../etc': not a page name (man alone lists them)\n");
    run("calc x", "man: 'x': a part is a number, 1, 2, ... (man calc 2)\n");
    run("a b c", "man: usage: man [<name> [<part>]]\n");
    pc_down = true;
    run("calc", "man: /n/pc/files/man/calc: ");                     // the PC's own words
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
