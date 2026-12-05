// tests/host/bibletest.cpp — bible (prog/bible.cpp), 2026-12-05: the real
// program and file layer, the text from a fake /n/pc mount that serves a
// sample of the Douay-Rheims (bible-sample.txt) as tools/bible lays it out:
// files/dra/<book>/<chapter>/<verse>.
#include <stdint.h>
uint64_t fake_now = 0;
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

static const program_t *reg[4]; static int nreg;
void prog_register(const program_t *p) { reg[nreg++] = p; }
int prog_usage(const char *) { werrstr("usage: %.*s", (int)strcspn(reg[0]->help, "\n"), reg[0]->help); return -1; }
void prog_bible_register(void);

// The sample: "JOH 3:16 text" lines, as the paths tools/bible makes.
static struct { char path[48]; char text[700]; } verse[300];
static int nverse;
static const char *code2name(const char *c)
{
    static const char *map[][2] = {{"JOH", "john"}, {"PSA", "psalms"}, {"1JO", "1john"}, {"TOB", "tobit"}};
    for (auto &m : map) if (!strcmp(c, m[0])) return m[1];
    return 0;
}
static void load(const char *file)
{
    FILE *f = fopen(file, "r");
    char line[800];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#') continue;
        char code[8]; int ch, v, off;
        if (sscanf(line, "%7s %d:%d %n", code, &ch, &v, &off) != 3) continue;
        line[strcspn(line, "\n")] = 0;
        snprintf(verse[nverse].path, sizeof verse[0].path, "files/dra/%s/%d/%d", code2name(code), ch, v);
        snprintf(verse[nverse].text, sizeof verse[0].text, "%s\n", line + off);
        nverse++;
    }
    fclose(f);
}

static int pc_read(const char *name, char *b, int len)
{
    for (int i = 0; i < nverse; i++)
        if (!strcmp(name, verse[i].path)) {
            int n = strlen(verse[i].text);
            if (n > len) n = len;
            memcpy(b, verse[i].text, n);
            return n;
        }
    werrstr("'%s': file does not exist", strrchr(name, '/') + 1);   // as the 9P client says it
    return -1;
}
static int pc_list(int, char *, int, int *) { return -1; }
static int pc_listdir(const char *dir, int i, char *n, int nl, int *sz)
{
    if (strcmp(dir, "files/dra") || i > 0) return -1;     // only the version folder exists
    snprintf(n, nl, "john/"); *sz = 0;
    return 0;
}
static int nope(void) { return -1; }
static int nodf(int *, int *) { return -1; }
static const mount_t pc = { "/n/pc", pc_read, 0, 0, pc_list, nope, nodf, 0, 0, pc_listdir, 0 };

static int fails;
static void run(const char *line, const char *expect_start, const char *expect_in = 0)
{
    char buf[200]; snprintf(buf, sizeof buf, "%s", line);
    char *argv[8]; int argc = 0;
    for (char *p = strtok(buf, " "); p; p = strtok(0, " ")) argv[argc++] = p;
    static char out[4096];
    errstr_clear();
    int n = reg[0]->run("", 0, argc, argv, out, sizeof out);
    char got[4200];
    if (n < 0) snprintf(got, sizeof got, "bible: %s\n", errstr());
    else snprintf(got, sizeof got, "%.*s", n, out);
    bool ok = !strncmp(got, expect_start, strlen(expect_start)) && (!expect_in || strstr(got, expect_in));
    printf("%s %% bible %s\n%s", ok ? "ok  " : "FAIL", line, got);
    if (!ok) { printf("     expected to start: %s\n", expect_start); fails++; }
}

int main()
{
    prog_bible_register();
    printf("-- without /n/pc\n");
    run("john 3:16", "bible: the Bible is on the PC");
    load("bible-sample.txt");
    fs_mount(&pc);

    printf("-- one verse, a range, a chapter\n");
    run("john 3:16", "John 3:16  For God so loved the world, as to give his only begotten Son; that\n"
                     "           whosoever believeth in him, may not perish, but may have life\n"
                     "           everlasting.\n");
    run("jn 3:16-18", "John 3\n16  For God so loved", "\n18  He that believeth in him is not judged.");
    run("john 3", "John 3\n 1  And there was a man of the Pharisees", "\n(more: bible jn 3:34-)\n");   // a bit over 4 KB
    run("john 3:35-", "John 3\n35  The Father loveth the Son", "\n36  ");
    printf("-- names\n");
    run("1 john 1:5", "1 John 1:5  And this is the declaration");
    run("1jn 1:5", "1 John 1:5  ");
    run("joh 3:16", "John 3:16  ");
    run("TOBIT 1:1", "Tobit 1:1  Tobias of the tribe");
    run("ps 118:1", "Psalm 118:1  ALEPH. Blessed are the undefiled in the way");
    printf("-- more than 4 KB: stops at a whole verse, says where to go on\n");
    run("ps 118", "Psalm 118\n  1  ", "(more: bible ps 118:");
    run("ps 118:100-176", "Psalm 118\n100  ", "(more: bible ps 118:");
    printf("-- mistakes, in words\n");
    run("jo 3:16", "bible: 'jo': joshua, job, joel, jonah, john?");              // in book order
    run("xyz 1:1", "bible: 'xyz': not a book");
    run("john 22", "bible: John 22: no such chapter");
    run("john 3:40", "bible: John 3:40: no such verse");
    run("john three", "bible: 'three': a chapter");
    run("-v kjv john 3:16", "bible: kjv: no such version in /n/pc/files");
    run("john", "bible: usage: bible");
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
