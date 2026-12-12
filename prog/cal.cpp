/**
 * prog/cal.cpp — cal [[month] year]: a calendar (2026-12-12, TODO.md 10)
 *
 *   % cal              this month, today in brackets: [12]; its appointments below
 *   % cal 2027         the whole year, three months across
 *   % cal 12 2026      one month (a month alone, 1-12 or jan..dec: this year's)
 *   % cal -r           the appointments due this minute, for cron:
 *                        * * * * *  cal -r > /dev/cons
 *
 * The appointments (step 2, 2026-12-12): /fram/calendar, the name of
 * Unix V7's calendar file, one per line, plain text (cat > or vi):
 *
 *   2026-12-13 10:30 mass in Cua Bac church     once
 *   12-25 Christmas                             every year (no year)
 *
 * The time is optional (without one: all day, no reminder); # starts a
 * comment. cal marks the days that have one with a *, a month lists its
 * appointments under it (Leon: one program, not Unix's cal + calendar).
 * cal -r prints the ones due now with the terminal's bell (Ctrl-G) and
 * beeps twice (/dev/beep, if there); nothing due: nothing printed.
 *
 * As old as Unix (First Edition, 1971) and in Plan 9 too; the single
 * month number (cal 12: December, not the year 12) is Plan 9's. Weeks
 * start on Sunday, as in Unix (Leon). Added: the week number in front
 * of each row, the ISO week (as Dutch diaries have it) of the row's
 * Monday: its Monday to Saturday are in that week, only the Sunday in
 * front is in the one before. Today in brackets, not in reverse video:
 * no escape codes in a file or a pipe.
 *
 * No tables: the weekday and the week from the date (H. Hinnant's
 * days-from-civil). No static RAM. The Gregorian calendar for every
 * year, also before 1582 (Unix cal shows England's 1752 switch).
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include "drivers/pcf8563.h"     // rtc_parse(): a pure function
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <stdint.h>

static const char *const MONTH[12] = { "January", "February", "March", "April", "May", "June", "July",
                                       "August", "September", "October", "November", "December" };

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

static int year_of(long z)
{
    z += 719468;
    long era = (z >= 0 ? z : z - 146096) / 146097;
    long doe = z - era * 146097;
    long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long mp = (5 * doy + 2) / 153;
    return (int)(yoe + era * 400 + (mp >= 10));
}

static int weekday(long z) { return (int)(((z % 7) + 11) % 7); }   // 0 Sunday (1970-01-01: Thursday)

static int iso_week(long monday)                 // the ISO week a Monday starts
{
    long thu = monday + 3;                       // the week is the year its Thursday is in
    return (int)((thu - days_of(year_of(thu), 1, 1)) / 7 + 1);
}

// One line of a month, 24 columns: line 0 the name, 1 the weekdays, 2-7
// the weeks (empty past the month's last). today: the day to bracket, or
// 0; mark: bit d set: day d has an appointment (a * after it). Writes
// into l (at least 27 bytes): a ] or * after a Saturday sticks out one
// column.
static void month_line(int y, int m, int line, int today, uint32_t mark, char *l)
{
    memset(l, ' ', 25);
    l[25] = '\0';
    if (line == 0) {
        char t[24];
        int n = snprintf(t, sizeof(t), "%s %d", MONTH[m - 1], y);
        memcpy(l + 3 + (21 - n) / 2, t, n);
        return;
    }
    if (line == 1) { memcpy(l, " wk Su Mo Tu We Th Fr Sa", 24); return; }
    long first = days_of(y, m, 1);
    int ndays = (int)(days_of(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1) - first);
    long sunday = first - weekday(first) + 7 * (line - 2);   // the row's Sunday
    if (sunday > first + ndays - 1) return;
    char wk[4];
    snprintf(wk, sizeof(wk), "%3d", iso_week(sunday + 1));
    memcpy(l, wk, 3);
    for (int i = 0; i < 7; i++) {
        int d = (int)(sunday + i - first) + 1;
        if (d < 1 || d > ndays) continue;
        char *c = l + 3 + 3 * i;
        c[1] = d >= 10 ? (char)('0' + d / 10) : ' ';
        c[2] = (char)('0' + d % 10);
        if (d == today) { c[0] = '['; c[3] = ']'; }
        else if (mark >> d & 1 && c[3] != ']') c[3] = '*';
    }
}

// ---- the appointments: /fram/calendar ---------------------------------------

#define CALFILE "/fram/calendar"
#define CALMAX 1024              // a /fram file's most

// One line of the file: "2026-12-13 10:30 text" or "12-25 text" (every
// year), the time optional. 1: an appointment (*y 0 for every year,
// *hm -1 without a time, *text, *tlen: what it says); 0: empty or a
// comment; -1: not a date.
static int parse_appt(const char *s, int len, int *y, int *m, int *d, int *hm, const char **text, int *tlen)
{
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == ' ')) len--;
    int i = 0;
    while (i < len && s[i] == ' ') i++;
    if (i == len || s[i] == '#') return 0;
    int v[3], nv = 0;
    while (nv < 3) {
        int k = 0, x = 0;
        while (i < len && s[i] >= '0' && s[i] <= '9' && k < 5) { x = x * 10 + s[i++] - '0'; k++; }
        if (!k) return -1;
        v[nv++] = x;
        if (i < len && s[i] == '-') i++;
        else break;
    }
    if (nv == 3) { *y = v[0]; *m = v[1]; *d = v[2]; }
    else if (nv == 2) { *y = 0; *m = v[0]; *d = v[1]; }
    else return -1;
    if (*m < 1 || *m > 12 || *d < 1 || *d > 31 || (nv == 3 && (*y < 1 || *y > 9999))) return -1;
    if (i < len && s[i] != ' ') return -1;
    while (i < len && s[i] == ' ') i++;
    *hm = -1;
    if (i + 5 <= len && s[i + 2] == ':' && (i + 5 == len || s[i + 5] == ' ')) {
        int h = (s[i] - '0') * 10 + s[i + 1] - '0', mi = (s[i + 3] - '0') * 10 + s[i + 4] - '0';
        bool digits = s[i] >= '0' && s[i] <= '9' && s[i + 1] >= '0' && s[i + 1] <= '9'
                      && s[i + 3] >= '0' && s[i + 3] <= '9' && s[i + 4] >= '0' && s[i + 4] <= '9';
        if (!digits || h > 23 || mi > 59) return -1;
        *hm = h * 60 + mi;
        i += 5;
        while (i < len && s[i] == ' ') i++;
    }
    *text = s + i;
    *tlen = len - i;
    return 1;
}

// The file, read into f (CALMAX + 1 bytes). Bytes, 0 if there is none (or
// no /fram): no appointments then, not an error.
static int read_calendar(char *f)
{
    int fd = fs_open(CALFILE);
    if (fd < 0) return 0;
    int n = fs_read(fd, f, CALMAX);
    fs_close(fd);
    return n < 0 ? 0 : n;
}

// Walk the file's lines: each call gives the next one (s, len), its
// number in *no; false at the end. *pos: 0 to start.
static bool next_line(const char *f, int n, int *pos, int *no, const char **s, int *len)
{
    if (*pos >= n) return false;
    const char *e = (const char *)memchr(f + *pos, '\n', n - *pos);
    *s = f + *pos;
    *len = e ? (int)(e - *s) : n - *pos;
    *pos += *len + 1;
    (*no)++;
    return true;
}

// The days of month m in year y that have an appointment: bit d.
static uint32_t marks(const char *f, int n, int y, int m)
{
    uint32_t bits = 0;
    int pos = 0, no = 0, len, ay, am, ad, hm, tl;
    const char *s, *t;
    while (next_line(f, n, &pos, &no, &s, &len))
        if (parse_appt(s, len, &ay, &am, &ad, &hm, &t, &tl) == 1 && am == m && (!ay || ay == y))
            bits |= 1u << ad;
    return bits;
}

static int put_line(char *out, int *n, int outlen, const char *l)
{
    int k = (int)strlen(l);
    while (k > 0 && l[k - 1] == ' ') k--;        // no spaces at the ends of lines
    if (*n + k + 1 >= outlen) { werrstr("output over %d bytes", outlen); return -1; }
    memcpy(out + *n, l, k);
    *n += k;
    out[(*n)++] = '\n';
    return 0;
}

static int month_of(const char *a)               // 1-12 or jan..dec (any case, 3 letters or more); 0 if not
{
    char *e;
    long v = strtol(a, &e, 10);
    if (e != a && !*e) return v >= 1 && v <= 12 ? (int)v : 0;
    if (strlen(a) < 3) return 0;
    for (int m = 0; m < 12; m++) {
        const char *n = MONTH[m];
        int i = 0;
        while (a[i] && n[i] && (a[i] | 0x20) == (n[i] | 0x20)) i++;
        if (!a[i]) return m + 1;
    }
    return 0;
}

static int year_arg(const char *a)               // 1-9999; 0 if not
{
    char *e;
    long v = strtol(a, &e, 10);
    return e != a && !*e && v >= 1 && v <= 9999 ? (int)v : 0;
}

// cal -r: the appointments due this minute (today, at hh:mm now), with
// the terminal's bell, and two beeps. Nothing due: nothing printed.
static int remind(const char *f, int fn, const rtc_time *t, char *out, int outlen)
{
    int n = 0, pos = 0, no = 0, len, ay, am, ad, hm, tl;
    const char *s, *tx;
    int now = t->hour * 60 + t->min;
    while (next_line(f, fn, &pos, &no, &s, &len)) {
        if (parse_appt(s, len, &ay, &am, &ad, &hm, &tx, &tl) != 1) continue;
        if (hm != now || am != t->month || ad != t->day || (ay && ay != t->year)) continue;
        int k = snprintf(out + n, outlen - n, "\acal: %02d:%02d %.*s\n", hm / 60, hm % 60, tl, tx);
        if (k >= outlen - n) break;
        n += k;
    }
    if (n > 0) {                                 // the buzzer too, where there is one
        int fd = fs_open("/dev/beep");
        if (fd >= 0) { fs_write(fd, "2", 1); fs_close(fd); }
    }
    return n;
}

// Under a month: its appointments, by day and time ("Sun 13 10:30 mass"),
// then the lines that aren't one, said in words.
static int list(const char *f, int fn, int y, int m, char *out, int *n, int outlen)
{
    static const char *const WD[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    long first = days_of(y, m, 1);
    int ndays = (int)(days_of(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1) - first);
    char l[160];
    bool blank = false;
    for (int d = 1; d <= ndays; d++) {
        for (int when = -1; when < 24 * 60; ) {  // all day first, then by time
            int next = 24 * 60;
            int pos = 0, no = 0, len, ay, am, ad, hm, tl;
            const char *s, *tx;
            while (next_line(f, fn, &pos, &no, &s, &len)) {
                if (parse_appt(s, len, &ay, &am, &ad, &hm, &tx, &tl) != 1) continue;
                if (am != m || ad != d || (ay && ay != y)) continue;
                if (hm > when && hm < next) next = hm;
                if (hm != when) continue;
                if (!blank && put_line(out, n, outlen, "") < 0) return -1;
                blank = true;
                char hhmm[8] = "     ";
                if (hm >= 0) snprintf(hhmm, sizeof(hhmm), "%02d:%02d", hm / 60, hm % 60);
                snprintf(l, sizeof(l), "%s %2d %s  %.*s", WD[weekday(first + d - 1)], d, hhmm, tl, tx);
                if (put_line(out, n, outlen, l) < 0) return -1;
            }
            if (when == -1 && next == 24 * 60) break;
            when = next;
        }
    }
    int pos = 0, no = 0, len, ay, am, ad, hm, tl;
    const char *s, *tx;
    while (next_line(f, fn, &pos, &no, &s, &len))
        if (parse_appt(s, len, &ay, &am, &ad, &hm, &tx, &tl) < 0) {
            if (!blank && put_line(out, n, outlen, "") < 0) return -1;
            blank = true;
            snprintf(l, sizeof(l), "%s line %d: not an appointment (2026-12-13 10:30 text, or 12-25 text): %.40s",
                     CALFILE, no, s);
            if (char *e = strchr(l, '\n')) *e = '\0';
            if (put_line(out, n, outlen, l) < 0) return -1;
        }
    return 0;
}

static int cal_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in; (void)inlen;
    bool r = argc >= 1 && !strcmp(argv[0], "-r");
    if (r) { argc--; argv++; }
    if (argc > 2 || (r && argc > 0)) return prog_usage("cal");
    for (int i = 0; i < argc; i++)
        if (argv[i][0] == '-') { werrstr("'%s': not an option (cal, cal -r; man cal)", argv[i]); return -1; }
    rtc_time t;
    int ty = 0, tm = 0, td = 0;                  // today, from the clock; 0 if it has none
    {
        char buf[32];
        int fd = fs_open("/dev/rtc");
        int n = fd < 0 ? -1 : fs_read(fd, buf, sizeof(buf) - 1);
        if (fd >= 0) fs_close(fd);
        if (n > 0 && (buf[n] = '\0', rtc_parse(buf, &t))) { ty = t.year; tm = t.month; td = t.day; }
    }
    // The file at the end of out: the calendar's text stays under it (a
    // year is about 2.3 KB). No static RAM.
    if (outlen < CALMAX + 1 + 2600) { werrstr("output buffer too small"); return -1; }
    char *f = out + outlen - (CALMAX + 1);
    int fn = read_calendar(f);
    outlen -= CALMAX + 1;
    if (r) {
        if (!ty) { werrstr("no time: /dev/rtc gives no date (help /dev/rtc)"); return -1; }
        return remind(f, fn, &t, out, outlen);
    }
    int y = 0, m = 0;
    if (argc == 2) {
        m = month_of(argv[0]);
        y = year_arg(argv[1]);
        if (!m) { werrstr("'%s': a month, 1-12 or jan..dec", argv[0]); return -1; }
        if (!y) { werrstr("'%s': a year, 1-9999", argv[1]); return -1; }
    } else if (argc == 1) {
        m = month_of(argv[0]);                   // 1-12 alone: a month of this year (Plan 9)
        if (!m) {
            y = year_arg(argv[0]);
            if (!y) { werrstr("'%s': a month (1-12, jan..dec) or a year (1-9999)", argv[0]); return -1; }
        }
    }
    if ((argc == 0 || (argc == 1 && m)) && !ty) {
        werrstr("which year? /dev/rtc gives no date: cal 12 2026, or set the clock (help /dev/rtc)");
        return -1;
    }
    if (!y) y = ty;
    if (argc == 0) m = tm;

    char l[96];
    int n = 0;
    if (m) {                                     // one month, its appointments under it
        uint32_t mk = marks(f, fn, y, m);
        for (int line = 0; line < 8; line++) {
            month_line(y, m, line, y == ty && m == tm ? td : 0, mk, l);
            if (line >= 2 && l[2] == ' ') break;  // past the last week
            if (put_line(out, &n, outlen, l) < 0) return -1;
        }
        if (list(f, fn, y, m, out, &n, outlen) < 0) return -1;
        return n;
    }
    snprintf(l, sizeof(l), "%*d", 38 + 2, y);   // the year, over the middle
    if (put_line(out, &n, outlen, l) < 0) return -1;
    for (int q = 0; q < 4; q++) {                // three months across
        if (put_line(out, &n, outlen, "") < 0) return -1;
        uint32_t mk[3];
        for (int k = 0; k < 3; k++) mk[k] = marks(f, fn, y, q * 3 + k + 1);
        for (int line = 0; line < 8; line++) {
            char part[28];
            memset(l, ' ', 78);
            l[78] = '\0';
            for (int k = 0; k < 3; k++) {
                int mm = q * 3 + k + 1;
                month_line(y, mm, line, y == ty && mm == tm ? td : 0, mk[k], part);
                int len = (int)strlen(part);
                memcpy(l + 26 * k, part, len);   // 24 columns, 2 between; a ] or * after a Saturday uses one
            }
            if (put_line(out, &n, outlen, l) < 0) return -1;
        }
    }
    return n;
}

static const program_t prog_cal = {"cal", cal_run, "cal [[month] year]      cal -r\na calendar: cal (this month), cal 2027 (a year), cal 12 2026, cal dec;\nweeks start on Sunday; the week number (ISO) in front; today as [12].\nAppointments: /fram/calendar (2026-12-13 10:30 text, 12-25 text):\nmarked with *, listed under a month. cal -r: the ones due now, with\nbeeps (cron: * * * * * cal -r > /dev/cons)"};

void prog_cal_register(void)
{
    prog_register(&prog_cal);
}
