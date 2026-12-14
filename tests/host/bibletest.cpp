// tests/host/bibletest.cpp — bible (prog/bible.cpp), 2026-12-05: the real
// program and file layer, the text from a fake /n/pc mount that serves a
// sample of the Douay-Rheims (bible-sample.txt) as tools/bible lays it out:
// files/dra/<book>/<chapter>/<verse>; since 2026-12-06 also samples of the
// KJV and the Canisius, and a fake /fram holding /fram/bible (the default).
// Since 2026-12-10 also readings (prog/readings.cpp): day files as
// tools/readings makes them, in the same fake /n/pc, and a fake /dev/rtc.
// Since 2026-12-14 also rosary (prog/rosary.cpp): the mysteries by the
// weekday, one with its Bible text (Luke 1:26-38 in the Canisius
// sample), and a prayers file (a stand-in text: the real one is Leon's,
// on his PC, not in the repository).
#include <stdint.h>
uint64_t fake_now = 0;
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <regex.h>
#include "prog/cpu.h"
#include "hardware/i2c.h"

// readings needs only rtc_parse() from the RTC driver: no chip here
i2c_inst_t *fake_i2c0, *fake_i2c1;
int i2c_write_timeout_us(i2c_inst_t *, uint8_t, const uint8_t *, size_t, bool, unsigned) { return -1; }
int i2c_read_timeout_us(i2c_inst_t *, uint8_t, uint8_t *, size_t, bool, unsigned) { return -1; }

static const program_t *reg[4]; static int nreg;
void prog_register(const program_t *p) { reg[nreg++] = p; }
const program_t *prog_find(const char *name)
{
    for (int i = 0; i < nreg; i++) if (!strcmp(reg[i]->name, name)) return reg[i];
    return 0;
}
int prog_usage(const char *name) { const program_t *p = prog_find(name); werrstr("usage: %.*s", (int)strcspn(p->help, "\n"), p->help); return -1; }
void prog_bible_register(void);
void prog_readings_register(void);
void prog_rosary_register(void);

// The sample: "JOH 3:16 text" lines, as the paths tools/bible makes.
static struct { char path[48]; char text[700]; } verse[400];   // 2026-12-14: 320 -> 400 (Luke 1:26-38 for rosary)
static int nverse;
static const char *code2name(const char *c)
{
    static const char *map[][2] = {{"JOH", "john"}, {"PSA", "psalms"}, {"1JO", "1john"}, {"TOB", "tobit"}, {"SUS", "susanna"},
                                   {"DAN", "daniel"}, {"1CO", "1corinthians"}, {"MAR", "mark"},
                                   {"LUK", "luke"}};
    for (auto &m : map) if (!strcmp(c, m[0])) return m[1];
    return 0;
}
static void load(const char *file, const char *version = "dra")
{
    FILE *f = fopen(file, "r");
    char line[800];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#') continue;
        char code[8]; int ch, v, off;
        if (sscanf(line, "%7s %d:%d %n", code, &ch, &v, &off) != 3) continue;
        line[strcspn(line, "\n")] = 0;
        snprintf(verse[nverse].path, sizeof verse[0].path, "files/%s/%s/%d/%d", version, code2name(code), ch, v);
        snprintf(verse[nverse].text, sizeof verse[0].text, "%s\n", line + off);
        nverse++;
    }
    fclose(f);
}

// bible -s (2026-12-09): the PC's job faked. cpu_job() does what grep and
// tail would do on the PC, over <version>/all made from the samples as
// tools/bible makes it ("joh 3:16 text"), and p9pc's 4 KB cut; the
// output is served as /n/pc/proc/1/out, 1 KB a read (as 9P).
static char jobout[16384]; static int jobout_len;
static char lastline[128];
static bool tail_allowed = true;
static int jobs_run;
static const char *short_form(const char *version, const char *book)
{
    static const char *map[][3] = {{"john", "jn", "joh"}, {"psalms", "ps", "ps"}, {"1john", "1jn", "1joh"},
                                   {"tobit", "tob", "tob"}, {"susanna", "sus", "sus"}, {"daniel", "dan", "dan"},
                                   {"1corinthians", "1cor", "1kor"}};
    for (auto &m : map) if (!strcmp(book, m[0])) return !strcmp(version, "can") ? m[2] : m[1];
    return "?";
}
int cpu_job(const char *b, const char *line, char *outpath, int len)
{
    jobs_run++;
    snprintf(lastline, sizeof lastline, "%s", line);
    char pat[64], ver[16]; int from = 1; bool cnt = false;
    if (sscanf(line, "grep -ic %63s %15[^/]/all", pat, ver) == 2) cnt = true;
    else if (sscanf(line, "grep -i %63s %15[^/]/all | tail -n +%d", pat, ver, &from) < 2) { werrstr("fake: '%s'?", line); return -1; }
    if (strstr(line, "| tail") && !tail_allowed) { werrstr("%s: tail: not allowed on the PC (add it to ~/.config/p9pc/allow)", b); return -1; }
    regex_t re;
    if (regcomp(&re, pat, REG_ICASE | REG_NOSUB)) { werrstr("fake: bad pattern"); return -1; }
    static char all[65536]; int al = 0, found = 0;
    char dir[32]; snprintf(dir, sizeof dir, "files/%s/", ver);
    for (int i = 0; i < nverse; i++) {
        if (strncmp(verse[i].path, dir, strlen(dir))) continue;
        char book[24]; int ch, v;
        sscanf(verse[i].path + strlen(dir), "%23[^/]/%d/%d", book, &ch, &v);
        char one[800];
        snprintf(one, sizeof one, "%s %d:%d %s", short_form(ver, book), ch, v, verse[i].text);   // text ends in \n
        one[strlen(one) - 1] = 0;
        if (regexec(&re, one, 0, 0, 0)) continue;
        if (++found < from) continue;
        al += snprintf(all + al, sizeof all - al, "%s\n", one);
    }
    regfree(&re);
    if (cnt) jobout_len = snprintf(jobout, sizeof jobout, "%d\n", found);
    else if (al <= 4096) { memcpy(jobout, all, al); jobout_len = al; }
    else {                                          // tools/p9pc fit()
        int keep = 4096 - 64;
        while (keep > 0 && all[keep - 1] != '\n') keep--;
        int more = 0;
        for (int k = keep; k < al; k++) if (all[k] == '\n') more++;
        memcpy(jobout, all, keep);
        jobout_len = keep + snprintf(jobout + keep, sizeof jobout - keep, "(cut at 4 KB: %d more line%s; narrow it down)\n", more, more == 1 ? "" : "s");
    }
    snprintf(outpath, len, "/n/pc/proc/1/out");
    return 1;
}
void cpu_done(int) {}
static int out_pread(char *b, int len, uint32_t off)
{
    if (len > 1024) len = 1024;
    if ((int)off >= jobout_len) return 0;
    int n = jobout_len - (int)off < len ? jobout_len - (int)off : len;
    memcpy(b, jobout + off, n);
    return n;
}
static int pc_pread(const char *name, char *b, int len, uint32_t off)
{
    if (!strcmp(name, "proc/1/out")) return out_pread(b, len, off);
    for (int i = 0; i < nverse; i++)                               // a file, from off (rosary gebeden)
        if (!strcmp(name, verse[i].path)) {
            int n = (int)strlen(verse[i].text) - (int)off;
            if (n <= 0) return 0;
            if (n > len) n = len;
            memcpy(b, verse[i].text + off, n);
            return n;
        }
    werrstr("'%s': file does not exist", strrchr(name, '/') + 1);
    return -1;
}

static int pc_read(const char *name, char *b, int len)
{
    if (!strcmp(name, "proc/1/out")) return out_pread(b, len, 0);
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
    // a folder exists if some verse is inside it; its first entry is enough here
    if (i > 0) return -1;
    int dl = strlen(dir);
    for (int k = 0; k < nverse; k++)
        if (!strncmp(verse[k].path, dir, dl) && verse[k].path[dl] == '/') {
            snprintf(n, nl, "%s", verse[k].path + dl + 1); *sz = 0;
            return 0;
        }
    return -1;
}
static int nope(void) { return -1; }

// /fram with one file, bible: the default version ("" = no such file)
static char myversion[16];
static int fram_read(const char *name, char *b, int len)
{
    if (strcmp(name, "bible") || !myversion[0]) { werrstr("'%s': file does not exist", name); return -1; }
    snprintf(b, len, "%s\n", myversion);
    return (int)strlen(b);
}
static int nodf(int *, int *) { return -1; }
static const mount_t pc = { "/n/pc", pc_read, 0, 0, pc_list, nope, nodf, 0, 0, pc_listdir, pc_pread };
static const mount_t fram = { "/fram", fram_read, 0, 0, pc_list, nope, nodf, 0, 0, 0, 0 };

// /dev/rtc for readings ("" = no clock)
static char rtcnow[32] = "2026-12-06 10:00:00";
static int dev_read(const char *name, char *b, int len)
{
    if (strcmp(name, "rtc") || !rtcnow[0]) { werrstr("'%s': file does not exist", name); return -1; }
    return snprintf(b, len, "%s\n", rtcnow);
}
static const mount_t dev = { "/dev", dev_read, 0, 0, pc_list, nope, nodf, 0, 0, 0, 0 };
static void day_file(const char *date, const char *text)
{
    snprintf(verse[nverse].path, sizeof verse[0].path, "files/readings/%s", date);
    snprintf(verse[nverse].text, sizeof verse[0].text, "%s", text);
    nverse++;
}

static int fails;
static const char *prog = "bible";
static void run(const char *line, const char *expect_start, const char *expect_in = 0)
{
    char buf[200]; snprintf(buf, sizeof buf, "%s", line);
    char *argv[8]; int argc = 0;
    for (char *p = strtok(buf, " "); p; p = strtok(0, " ")) argv[argc++] = p;
    static char out[4096];
    errstr_clear();
    int n = prog_find(prog)->run("", 0, argc, argv, out, sizeof out);
    char got[4200];
    if (n < 0) snprintf(got, sizeof got, "%s: %s\n", prog, errstr());
    else snprintf(got, sizeof got, "%.*s", n, out);
    bool ok = !strncmp(got, expect_start, strlen(expect_start)) && (!expect_in || strstr(got, expect_in));
    printf("%s %% %s %s\n%s", ok ? "ok  " : "FAIL", prog, line, got);
    if (!ok) { printf("     expected to start: %s\n", expect_start); fails++; }
}

int main()
{
    prog_bible_register();
    prog_readings_register();
    prog_rosary_register();
    printf("-- without /n/pc\n");
    run("john 3:16", "bible: the Bible is on the PC");
    prog = "readings";
    run("", "readings: the readings are on the PC, /n/pc/files/readings: import /dev/usb9p /n/pc");
    prog = "bible";
    load("bible-sample.txt");
    load("bible-sample-kjv.txt", "kjv");
    load("bible-sample-can.txt", "can");
    fs_mount(&pc);
    fs_mount(&fram);
    snprintf(myversion, sizeof myversion, "dra");         // these checks: the Douay-Rheims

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
    run("-v nab john 3:16", "bible: nab: no such version in /n/pc/files");
    printf("-- the King James Version (2026-12-06)\n");
    run("-v kjv john 3:16", "John 3:16  For God so loved the world, that he gave his only begotten Son, that\n"
                            "           whosoever believeth in him should not perish, but have everlasting\n"
                            "           life.\n");
    run("-v kjv ps 23:1-2", "Psalm 23\n  1  A Psalm of David. The LORD is my shepherd; I shall not want.\n");
    run("-v kjv sus 1:1", "Susanna 1:1  There dwelt a man in Babylon, called Joacim:\n");
    run("sus 1:1", "bible: Susanna: not in dra (Daniel 13 there)\n");
    run("-v kjv tob 1:1", "bible: Tobit: not in kjv\n");          // (not in this small sample)
    run("1esd 1:1", "bible: 1 Esdras: not in dra\n");
    run("john", "bible: usage: bible");
    printf("-- references as the lectionary writes them (2026-12-10)\n");
    run("jn 3:16-17,20", "John 3\n16  For God so loved", "\n17  For God sent not his Son into the world, to judge the world, but that the\n"
        "    world may be saved by him.\n    ...\n20  ");                           // a gap: ...
    run("jn 3:36;4:1", "John 3\n36  He that believeth in the Son", "\nJohn 4\n 1  When Jesus therefore understood");
    run("jn 3:35-4:2", "John 3\n35  The Father loveth", "\nJohn 4\n 1  When Jesus");   // across chapters
    run("jn 3:35-4:9", "John 3\n35  ", "\n 3  He left Judea");   // ends where the chapter does (the sample: 4:1-3)
    run("jn 3:16,40", "bible: John 3:40: no such verse");
    run("jn 3:16-;", "bible: '3:16-;': a chapter");
    run("jn 3:17-16", "bible: '3:17-16': a chapter");
    run("jn 4:1-3:5", "bible: '4:1-3:5': a chapter");          // across chapters: only forward
    run("ps 118:1-60,100-176", "Psalm 118\n  1  ", "(more: bible ps 118:");
    printf("-- (more: ...) keeps the -v typed\n");
    run("-v dra ps 118", "Psalm 118\n  1  ", "(more: bible -v dra ps 118:");
    printf("-- the Canisius, the default without /fram/bible; Dutch names (2026-12-06)\n");
    myversion[0] = 0;
    run("joh 3:16", "Johannes 3:16  Want zo lief heeft God de wereld gehad, dat Hij zijn eengeboren\n");
    run("john 3:16-17", "Johannes 3\n16  Want zo lief");
    run("ps 23:1-2", "Psalm 23\n  1  Een psalm van David. Mijn Herder is Jahweh!");
    run("1 kor 13:1", "1 Korintiers 13:1  ");
    run("1korintiers 13:2", "1 Korintiers 13:2  ");
    run("dan 13:2", "Daniel 13:2  Hij had zich een vrouw genomen, Susanna genaamd");
    run("sus 1:1", "bible: Susanna: not in can (Daniel 13 there)\n");
    run("jo 3:16", "bible: 'jo': jozua, job, joel, jonas, johannes?");
    run("hand 1:1", "bible: Handelingen: not in can\n");               // (not in this small sample)
    run("-v kjv joh 3:16", "John 3:16  For God so loved");             // the version's own language
    snprintf(myversion, sizeof myversion, "nab");
    run("joh 3:16", "bible: nab (the default, in /fram/bible): no such version in /n/pc/files\n");
    printf("-- bible -s: grep on the PC (2026-12-09)\n");
    myversion[0] = 0;                                  // the Canisius
    run("-s liefde", "1 Korintiers 13:1  Al spreek ik de talen van mensen en engelen, Maar ik heb de\n");
    printf("     PC: %s\n", lastline);
    run("-s LIEFDE niet", "1 Korintiers 13:1  ", "(1 verse)\n");      // two words in a row, any case
    printf("     PC: %s\n", lastline);
    run("-s joh", "bible: 'joh': not in can\n");             // the reference isn't searched
    run("-v kjv -s world", "John 3:16  For God so loved the world", "(2 verses)\n");
    snprintf(myversion, sizeof myversion, "dra");
    run("-s eternal", "1 John 1:2  For the life was manifested", "(1 verse)\n");   // dra: John 3:15 says "life everlasting"
    printf("-- more than fits: stops at a whole verse, says how many and how to go on\n");
    run("-s thy", "Psalm 118:", "verses; more: bible -s thy +");
    printf("     PC: %s\n", lastline);
    run("-s thy +150", "Psalm 118:", "verses 150-");
    printf("     PC: %s\n", lastline);
    run("-s thy +500", "bible: 'thy': ");                     // past the end: says how many there are
    run("-v dra -s thy", "Psalm 118:", "; more: bible -v dra -s thy +");
    printf("-- mistakes, in words\n");
    run("-s", "bible: -s: which words? (bible -s eeuwige leven)\n");
    run("-s a;b", "bible: 'a;b': letters and digits only (and . * [ ] for grep)\n");
    run("-s joh:", "bible: 'joh:': letters and digits only (and . * [ ] for grep)\n");
    run("-s thy +x", "bible: '+x': from the n-th verse found is +n (+27)\n");
    run("-v nab -s love", "bible: nab: no such version in /n/pc/files\n");
    tail_allowed = false;
    run("-s thy +20", "bible: pc: tail: not allowed on the PC (add it to ~/.config/p9pc/allow)\n");
    tail_allowed = true;

    printf("-- the Canisius has no Mark 9:44 (as modern texts): stepped over (2026-12-10)\n");
    myversion[0] = 0;
    run("mar 9:43-45", "Marcus 9\n43  ", "\n45  ");

    printf("-- readings (2026-12-10): the day's file, one reading by bible\n");
    prog = "readings";
    // as tools/readings writes them, with references the samples have
    day_file("2026-12-06", "2nd Sunday of Advent (year B)\n1 joh 3:16-17\nps ps 23:1-2\n2 1kor 13:1-2\n"
                           "ev -v dra jn 3:35-4:2\nx -v kjv ps 23:1 (kjv: a note, as for Sirach)\n");
    day_file("2026-12-07", "Monday, 2nd week of Advent\n1 dan 13:2\nps ps 23:1\nev joh 3:16\n");
    run("", "readings: which day? /dev/rtc gives no date");   // no /dev yet: no clock
    fs_mount(&dev);
    run("", "Sun 2026-12-06  2nd Sunday of Advent (year B)\n1   joh 3:16-17\nps  ps 23:1-2\n2   1kor 13:1-2\n"
            "ev  -v dra jn 3:35-4:2\nx   -v kjv ps 23:1 (kjv: a note, as for Sirach)\n");
    run("1", "Johannes 3\n16  Want zo lief");
    run("ev", "John 3\n35  ", "\nJohn 4\n 1  ");
    run("x", "(kjv: a note, as for Sirach)\nPsalm 23:1  A Psalm of David. The LORD is my shepherd");
    run("+1", "Mon 2026-12-07  Monday, 2nd week of Advent\n1   dan 13:2\n");
    run("+1 1", "Daniel 13:2  Hij had zich een vrouw genomen");
    run("2026-12-07 ev", "Johannes 3:16  Want zo lief");
    snprintf(rtcnow, sizeof rtcnow, "2026-12-08 00:00:01");
    run("-1", "Mon 2026-12-07  ");                            // yesterday
    run("-2 ps", "Psalm 23\n  1  Een psalm van David");
    printf("-- mistakes, in words\n");
    run("", "readings: 2026-12-08: not in /n/pc/files/readings (on the PC: tools/readings 2026)\n");
    run("+400", "readings: 2028-01-12: not in /n/pc/files/readings (on the PC: tools/readings 2028)\n");
    run("2026-12-06 3", "readings: 2026-12-06 has no reading '3' (there are: 1 ps 2 ev x)\n");
    run("2026-02-30", "readings: '2026-02-30': a date as 2026-12-06\n");
    run("1 2", "readings: usage: readings [<date>|+n|-n] [<reading>]\n");
    rtcnow[0] = 0;
    run("", "readings: which day? /dev/rtc gives no date: readings 2026-12-06, or set the clock (help /dev/rtc)\n");
    run("2026-12-06 ps", "Psalm 23\n");                     // no clock, a date given: fine

    printf("-- rosary (2026-12-14): the mysteries of the day, in Dutch\n");
    prog = "rosary";
    snprintf(rtcnow, sizeof rtcnow, "2026-12-14 08:00:00");   // a Monday: blijde
    run("", "Maandag: de blijde geheimen\n  1  lc 1:26-38    De aankondiging van de geboorte van de Heer\n");
    run("1", "Het eerste blijde geheim: De aankondiging van de geboorte van de Heer\nLucas 1\n26  In de zesde maand",
        "\n38  Nu sprak Maria");
    snprintf(rtcnow, sizeof rtcnow, "2026-12-17 08:00:00");   // a Thursday
    run("", "Donderdag: de lichtende geheimen\n");
    snprintf(rtcnow, sizeof rtcnow, "2026-12-13 08:00:00");   // a Sunday
    run("", "Zondag: de glorierijke geheimen\n");
    run("4", "Het vierde glorierijke geheim: De tenhemelopneming van Maria\n(geen Bijbeltekst: de overlevering van de Kerk)\n");
    run("droevige", "De droevige geheimen (dinsdag en vrijdag)\n");
    run("sorrowful 5", "Het vijfde droevige geheim: De kruisiging en de dood van Jezus\n(lc 23:33-46: ");   // not in the sample: the title, and why
    run("gebeden", "rosary: the prayers are in a file on the PC, /n/pc/files/rosary/gebeden");
    day_file("x", "");
    snprintf(verse[nverse - 1].path, sizeof verse[0].path, "files/rosary/gebeden");
    snprintf(verse[nverse - 1].text, sizeof verse[0].text, "# a stand-in, not the prayers\nHet kruisteken\n# more\nDe geloofsbelijdenis\n");
    run("gebeden", "Het kruisteken\nDe geloofsbelijdenis\n");
    printf("-- mistakes, in words\n");
    run("6", "rosary: '6': a mystery is 1-5\n");
    run("vrolijke", "rosary: 'vrolijke': not a set of mysteries (blijde, lichtende, droevige, glorierijke) or gebeden\n");
    run("1 2 3", "rosary: usage: rosary [blijde|lichtende|droevige|glorierijke] [1-5]");
    rtcnow[0] = 0;
    run("", "rosary: which day? /dev/rtc gives no date: rosary blijde");
    run("blijde 2", "Het tweede blijde geheim: Het bezoek van Maria aan Elisabet\n(lc 1:39-56: ");   // no clock, a set given: fine
    prog = "bible";
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
