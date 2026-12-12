// caltest: cal (prog/cal.cpp), 2026-12-12: a month, a year, today in
// brackets (from a fake /dev/rtc), the ISO week numbers in Sunday-first
// rows (checked against known weeks), month names, and the mistakes.
// Step 2: the appointments (a fake /fram/calendar): the * marks, the list
// under a month, cal -r at the minute (and /dev/beep: dev/beep.cpp, its
// steps timed by hand here), the file's bad lines said.
#include <cstdio>
#include <cstring>
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"
#include "kernel/task.h"
int fake_gpio[30];
void (*fake_gpio_hook)(uint, int);
static task_fn_t beep_task;
void task_register(const char *, task_fn_t f, uint32_t) { beep_task = f; }
void dev_beep_register(void);

// /fram with one file, calendar ("" = no such file)
static char calendar[1100];
static int fram_read(const char *name, char *b, int len)
{
    if (strcmp(name, "calendar") || !calendar[0]) { werrstr("'%s': no such file", name); return -1; }
    int n = (int)strlen(calendar);
    if (n > len) n = len;
    memcpy(b, calendar, n);
    return n;
}
static int no_list(int, char *, int, int *) { return -1; }
static int nope(void) { return -1; }
static int nodf(int *, int *) { return -1; }
static const mount_t fram = { "/fram", fram_read, 0, 0, no_list, nope, nodf, 0, 0, 0, 0 };

// cal needs only rtc_parse() from the RTC driver: no chip here
i2c_inst_t *fake_i2c0, *fake_i2c1;
int i2c_write_timeout_us(i2c_inst_t *, uint8_t, const uint8_t *, size_t, bool, unsigned) { return -1; }
int i2c_read_timeout_us(i2c_inst_t *, uint8_t, uint8_t *, size_t, bool, unsigned) { return -1; }

static const program_t *reg; 
void prog_register(const program_t *p) { reg = p; }
int prog_usage(const char *) { werrstr("usage: %.*s", (int)strcspn(reg->help, "\n"), reg->help); return -1; }
void prog_cal_register(void);

static char rtcnow[32] = "2026-12-12 21:30:00";   // "" = the clock has no time
static int rtc_open(void) { return 0; }
static void rtc_close(void) {}
static int rtc_read(char *b, int len)
{
    if (!rtcnow[0]) { werrstr("the clock has no time"); return -1; }
    return snprintf(b, len, "%s\n", rtcnow);
}
static const device_t rtc = { "/dev/rtc", rtc_open, rtc_close, rtc_read, 0, 0, 0 };

static void beeps(void)          // the buzzer every 50 ms, as the task runs it
{
    printf("     /dev/beep: ");
    for (int i = 0; i < 16; i++) { printf("%d", fake_gpio[0]); beep_task(); }
    printf(" (each digit 50 ms)\n");
}

static int fails;
static void run(const char *line, const char *expect_in = 0)
{
    char buf[100]; snprintf(buf, sizeof buf, "%s", line);
    char *argv[8]; int argc = 0;
    for (char *p = strtok(buf, " "); p; p = strtok(0, " ")) argv[argc++] = p;
    static char out[4096];
    errstr_clear();
    int n = reg->run("", 0, argc, argv, out, sizeof out);
    char got[4200];
    if (n < 0) snprintf(got, sizeof got, "cal: %s\n", errstr());
    else snprintf(got, sizeof got, "%.*s", n, out);
    bool ok = !expect_in || strstr(got, expect_in);
    if (!ok) fails++;
    printf("%s %% cal %s  (%d bytes)\n%s", ok ? "ok  " : "FAIL", line, n, got);
}

int main()
{
    fs_register(&rtc);
    fs_mount(&fram);
    dev_beep_register();
    prog_cal_register();
     run("", " 50  6  7  8  9 10 11[12]\n");                // today, a Saturday: the bracket after it
    run("2 2026", "  6  1  2  3  4  5  6  7\n");           // ISO week 6 starts Mon 2 Feb 2026
    run("jan 2027", " 53                 1  2\n");          // 1-2 Jan 2027: still week 53 of 2026
    run("dec 2024", "  1 29 30 31\n");                       // Mon 30 Dec 2024: ISO week 1 of 2025
    run("2 2015", "  9 22 23 24 25 26 27 28\n");           // February 2015: exactly 4 rows, Sun 1 to Sat 28
    run("9 1752", "   September 1752");                      // Gregorian all through (BUGS)
    run("12", "    December 2026\n");                        // a month alone: this year's (Plan 9)
    run("August", "     August 2026");
    run("2027", "     January 2027              February 2027              March 2027");
    run("2026", "[12]");
    run("13", "        January 13");                      // 13 alone: the year 13, as in Unix
    run("10000", "cal: '10000': a month (1-12, jan..dec) or a year (1-9999)");
    run("ju 2026", "cal: 'ju': a month, 1-12 or jan..dec");
    run("12 0", "cal: '0': a year, 1-9999");
    run("1 2 3", "cal: usage: cal [[month] year]");

    printf("\n-- the appointments (/fram/calendar)\n");
    strcpy(calendar,
        "# appointments\n"
        "2026-12-13 10:30 mass in Cua Bac church\n"
        "12-25 Christmas\n"
        "2026-12-25 09:00 family breakfast\n"
        "2026-12-12 21:30 now\n"
        "2026-12-25 07:15 early\n"
        "2026-12-31\n"
        "12-26 Second Christmas day   \r\n"
        "2027-01-01 00:00 a new year\n"
        "13-01 not a month\n"
        "2026-12-14 25:00 not a time\n"
        "dentist tomorrow\n");
    run("", " 51 13*14 15 16 17 18 19\n");                     // 13 marked; 14's bad time: not marked
    run("", "\nSun 13 10:30  mass in Cua Bac church\nFri 25        Christmas\nFri 25 07:15  early\nFri 25 09:00  family breakfast\n");
    run("", "/fram/calendar line 12: not an appointment (2026-12-13 10:30 text, or 12-25 text): dentist tomorrow\n");
    run("2027", " 53                 1* 2    5");               // 2027-01-01 marked
    run("2027", " 51 19 20 21 22 23 24 25*\n");         // Christmas yearly: Dec 2027 too; Sat 25's * sticks out
    run("2027", " 52 26*27 28 29 30 31\n");
    run("feb 2026", " 9 22 23 24 25 26 27 28\n\n/fram/calendar line 10");   // no appointments: a blank line, then the bad lines
    run("dec 2025", "Thu 25        Christmas\nFri 26        Second Christmas day\n");   // only the yearly ones
    run("nov 2026", " 49 29 30\n\n/fram");
    printf("\n-- cal -r, from cron each minute\n");
    run("-r", "\acal: 21:30 now\n");                          // 2026-12-12 21:30, the fake clock
    beeps();
    strcpy(rtcnow, "2026-12-12 21:31:00");
    run("-r", "");                                            // nothing due: nothing printed
    beeps();
    strcpy(rtcnow, "2027-01-01 00:00:00");
    run("-r", "\acal: 00:00 a new year\n");
    calendar[0] = 0;
    run("-r", "");                                            // no file: quiet
    run("", " 53               [ 1] 2\n  1  3  4");            // no file: no marks, no list
    run("-r 12", "cal: usage: cal [[month] year]");
    run("-h", "cal: '-h': not an option (cal, cal -r; man cal)");

    printf("\n-- /dev/beep by hand\n");
    {
        int fd = fs_open("/dev/beep");
        fs_write(fd, "1\n", 2); beeps();
        fs_write(fd, "on", 2); beeps();
        fs_write(fd, "off", 3); beeps();
        errstr_clear();
        printf("     write 10: %d %s\n", fs_write(fd, "10", 2), errstr());
        fs_close(fd);
    }

    rtcnow[0] = 0;
    run("-r", "cal: no time: /dev/rtc gives no date (help /dev/rtc)");
    run("", "cal: which year? /dev/rtc gives no date: cal 12 2026, or set the clock (help /dev/rtc)");
    run("5", "which year?");
    run("5 2026", "      May 2026");                         // no clock, no today: no brackets
    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
