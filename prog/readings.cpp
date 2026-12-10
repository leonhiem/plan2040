/**
 * prog/readings.cpp — readings [<date>|+n|-n] [<reading>]
 * (2026-12-10, plan2040_ideas IDEAS.md 8.6)
 *
 *   % readings                  today's readings at Mass: the day, then
 *   Sun 2026-12-06  2nd Sunday of Advent (year B)     a reading a line
 *   1   jes 40:1-5,9-11
 *   ps  ps 85:8-13
 *   2   2petr 3:8-14
 *   ev  mc 1:1-8
 *   % readings ev               one of them, its text (bible)
 *   % readings +1               tomorrow; -1 yesterday
 *   % readings 2026-12-25 1     another day
 *
 * The calendar isn't worked out here: tools/readings on the PC writes a
 * file per date (TEXT/readings/2026-12-06: the day's name, then a line
 * per reading, a label and bible's arguments), from tools/lectionary.txt
 * (Felix Just S.J.'s tables, catholic-resources.org). This reads the day's
 * file and, for one reading, hands its line to bible. A reading the
 * Canisius doesn't have as the lectionary does says so in brackets and
 * is read from the King James: "1 -v kjv sir 3:2-6 (kjv: ...)".
 *
 * No calendar math, no static RAM: the file is read into out, the one
 * line wanted copied to the stack. Today is /dev/rtc's date.
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include "drivers/pcf8563.h"     // rtc_parse(), rtc_weekday_of(): pure functions
#include <cstdio>
#include <cstring>
#include <cstdlib>

#define DIR "/n/pc/files/readings"

// Days since 1970-01-01 and back (H. Hinnant's civil calendar algorithms).
static long days_of(int y, int m, int d)
{
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    long yoe = y - era * 400;
    long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static void date_of(long z, int *y, int *m, int *d)
{
    z += 719468;
    long era = (z >= 0 ? z : z - 146096) / 146097;
    long doe = z - era * 146097;
    long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yoe + era * 400 + (*m <= 2));
}

// "2026-12-06" -> y, m, d (checked). false if it isn't one.
static bool parse_date(const char *s, int *y, int *m, int *d)
{
    char *e;
    *y = (int)strtol(s, &e, 10);
    if (e != s + 4 || *e != '-') return false;
    *m = (int)strtol(e + 1, &e, 10);
    if (*e != '-') return false;
    *d = (int)strtol(e + 1, &e, 10);
    if (*e || *y < 2000 || *m < 1 || *m > 12 || *d < 1 || *d > 31) return false;
    int y2, m2, d2;
    date_of(days_of(*y, *m, *d), &y2, &m2, &d2);
    return m2 == *m;                               // not 2026-02-30
}

static int readings_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in; (void)inlen;
    int y, m, d;
    const char *label = 0;
    long shift = 0;
    bool dated = false;
    for (int i = 0; i < argc; i++) {
        const char *a = argv[i];
        if ((a[0] == '+' || a[0] == '-') && a[1] >= '0' && a[1] <= '9') {
            char *e;
            shift = strtol(a, &e, 10);
            if (*e || shift < -400 || shift > 400) return prog_usage("readings");
        } else if (a[0] >= '0' && a[0] <= '9' && strchr(a, '-')) {
            if (!parse_date(a, &y, &m, &d)) {
                werrstr("'%s': a date as 2026-12-06", a);
                return -1;
            }
            dated = true;
        } else if (!label) {
            label = a;
        } else {
            return prog_usage("readings");
        }
    }
    // the PC first: without it no date helps
    bool there = false;                            // the PC's files mounted?
    for (int i = 0; i < fs_mount_count(); i++)
        if (!strncmp(DIR, fs_mount_name(i), strlen(fs_mount_name(i)))) there = true;
    if (!there) {
        werrstr("the readings are on the PC, %s: import /dev/usb9p /n/pc (and tools/p9pc on the PC)", DIR);
        return -1;
    }
    if (!dated) {                                  // today, from the clock
        char buf[32];
        rtc_time t;
        int fd = fs_open("/dev/rtc");
        int n = fd < 0 ? -1 : fs_read(fd, buf, sizeof(buf) - 1);
        if (fd >= 0) fs_close(fd);
        if (n <= 0 || (buf[n] = '\0', !rtc_parse(buf, &t))) {
            werrstr("which day? /dev/rtc gives no date: readings 2026-12-06, or set the clock (help /dev/rtc)");
            return -1;
        }
        y = t.year; m = t.month; d = t.day;
    }
    date_of(days_of(y, m, d) + shift, &y, &m, &d);

    char path[48];
    snprintf(path, sizeof(path), "%s/%04d-%02d-%02d", DIR, y, m, d);
    int fd = fs_open(path);
    if (fd < 0) {
        if (strstr(errstr(), "does not exist"))
            werrstr("%04d-%02d-%02d: not in %s (on the PC: tools/readings %d)", y, m, d, DIR, y);
        return -1;
    }
    int n = fs_read(fd, out, outlen - 1);          // the file, in out for now
    fs_close(fd);
    if (n < 0) return -1;
    out[n] = '\0';

    static const char *wd[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    if (!label) {                                  // the list: the day's name above
        char head[24];
        int k = snprintf(head, sizeof(head), "%s %04d-%02d-%02d  ", wd[rtc_weekday_of(y, m, d)], y, m, d);
        if (n + k >= outlen) n = outlen - k - 1;
        memmove(out + k, out, n + 1);
        memcpy(out, head, k);
        n += k;
        // "1 jes ..." -> "1   jes ...": the labels in a column
        for (char *p = strchr(out, '\n'); p && p[1]; p = strchr(p + 1, '\n')) {
            int w = (int)strcspn(p + 1, " \n");
            if (w < 4 && n + 4 - w < outlen) {
                memmove(p + 1 + 4, p + 1 + w + 1, n - (p + 1 + w + 1 - out) + 1);
                memset(p + 1 + w, ' ', 4 - w);
                n += 4 - w - 1;
            }
        }
        return n;
    }

    // One reading: its line, after the first (the day's name).
    char line[160];
    line[0] = '\0';
    size_t ll = strlen(label);
    for (char *p = strchr(out, '\n'); p && p[1]; p = strchr(p + 1, '\n')) {
        if (!strncmp(p + 1, label, ll) && p[1 + ll] == ' ') {
            int k = (int)strcspn(p + 1 + ll + 1, "\n");
            if (k >= (int)sizeof(line)) k = sizeof(line) - 1;
            memcpy(line, p + 1 + ll + 1, k);
            line[k] = '\0';
            break;
        }
    }
    if (!line[0]) {
        // which labels there are, in words
        char have[64];
        int h = 0;
        have[0] = '\0';
        for (char *p = strchr(out, '\n'); p && p[1] && h < (int)sizeof(have) - 8; p = strchr(p + 1, '\n'))
            h += snprintf(have + h, sizeof(have) - h, "%s%.*s", h ? " " : "", (int)strcspn(p + 1, " \n"), p + 1);
        werrstr("%04d-%02d-%02d has no reading '%s' (there are: %s)", y, m, d, label, have);
        return -1;
    }
    const program_t *bible = prog_find("bible");
    if (!bible) {
        werrstr("needs bible, not in this firmware: %s", line);
        return -1;
    }
    // "-v kjv sir 3:2-6 (kjv: ...)": the note to show, the words to bible
    int k = 0;
    char *note = strstr(line, " (");
    if (note) {
        *note = '\0';
        k = snprintf(out, outlen, "%s\n", note + 1);
    }
    char *args[6];
    int na = 0;
    for (char *t = strtok(line, " "); t && na < 6; t = strtok(0, " ")) args[na++] = t;
    int r = bible->run("", 0, na, args, out + k, outlen - k);
    return r < 0 ? -1 : k + r;
}

static const program_t prog_readings = {"readings", readings_run, "readings [<date>|+n|-n] [<reading>]\nthe readings at Mass (the files are on the PC, /n/pc, made by\ntools/readings): readings (today's), readings ev (its Gospel; 1, ps, 2\nthe others), readings +1 (tomorrow), readings 2026-12-25 1"};

void prog_readings_register(void)
{
    prog_register(&prog_readings);
}
