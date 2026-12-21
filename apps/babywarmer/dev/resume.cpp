/**
 * apps/babywarmer/dev/resume.cpp — after a short power cut, carry on as before
 *
 *   cat /fram/resume     auto 36.5 10 2026-11-24 10:31:05
 *                        (mode, setpoint, manual %, the RTC time of the save)
 *   cat /dev/resume      what this boot did, and why:
 *                        restored: auto, 36.5 C, manual 10 %; power was off 3 min
 *                        defaults: power was off 25 min (more than 10)
 *
 * During a power cut the RP2040 is dead and the hardware's own buzzer
 * sounds, from a supercapacitor. Power back is a cold boot: without this
 * the warmer would start with the defaults (auto, setpoint 35.0), and a
 * baby's setpoint or manual mode would silently be lost.
 *
 * The "resume" kernel task, once a second, saves the nurse's settings in
 * /fram/resume when they change, and the RTC time at least once a minute.
 * At its first run after boot it reads them back, and restores them when
 * the power was off less than RESUME_MAX_S (10 minutes): after a longer
 * outage the baby under the warmer may be another one. Anything it can't
 * be sure of (no file, an unreadable one, the RTC without a valid time,
 * the clock gone back) means the defaults, with the reason in /dev/resume.
 *
 * The setpoint comes back within /dev/setpoint's range (it clamps it, if
 * the range changed meanwhile). Auto mode restarts with a warm-up,
 * watched by the guard as any switch to auto. While the guard says
 * "none" it has switched to manual itself, not the nurse: the mode and
 * the manual % saved before stay, the time is still saved.
 *
 * It also keeps the guard's "blind heat" clock (/dev/guard/blind: seconds
 * since the last boost or safe), appended as " blind <s>": a
 * power cycle within 5 minutes of a boost then starts in safe, not in a
 * new boost (dev/guard.cpp). The guard waits for this task's first run.
 * When the time off can't be known (no valid time, or a clock earlier than
 * the last save), the settings go to the defaults but the blind heat
 * counts as if the power had just gone off: no new boost on a guess.
 *
 * And the heater's off-time (/dev/heater/off: seconds since it last
 * heated), appended as " heater <s>": after a short cut the rod is still
 * warm, no rod warm-up (warmup.h). The time off unknown: as if the power
 * had just gone off (no extra heat on a guess); off 10 minutes or more:
 * not written back, the rod counts as cold.
 *
 * framfs replaces a file safely: a cut during a save leaves the old one.
 */
#include "kernel/fs.h"
#include "kernel/fsutil.h"
#include "kernel/task.h"
#include "kernel/errstr.h"
#include "fs/framfs.h"
#include "drivers/pcf8563.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define RESUME_MAX_S  600     // restore only after an outage shorter than this
#define SAVE_EVERY_S  60      // the RTC time saved at least this often
#define FILE_NAME     "resume"

struct settings { bool autom; float setpoint, percent; };

static char why[160] = "not yet (the resume task runs 1 s after boot)";
static bool restored_once;
static settings saved;          // what /fram/resume holds now
static int  since_save_s;

// ---- small helpers ----------------------------------------------------------

// Seconds since an arbitrary day: only differences are used.
static long seconds(const rtc_time &t)
{
    long y = t.year, m = t.month;
    if (m <= 2) { y--; m += 12; }
    long days = 365 * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + t.day;
    return ((days * 24 + t.hour) * 60 + t.min) * 60 + t.sec;
}

// The RTC's time, or false with the reason in *err.
static bool now(rtc_time *t, const char **err)
{
    if (!rtc_get(t))  { *err = errstr(); return false; }
    if (t->vl)        { *err = "the RTC lost its time (VL; set it: echo \"YYYY-MM-DD HH:MM:SS\" > /dev/rtc)"; return false; }
    if (!rtc_valid(t)) { *err = "the RTC's time is out of range"; return false; }
    return true;
}

static settings current(void)
{
    char b[24];
    settings s;
    s.autom    = fs_get("/dev/heaterauto", b, sizeof(b)) > 0 && strncmp(b, "on", 2) == 0;
    s.setpoint = fs_get("/dev/setpoint", b, sizeof(b)) > 0 ? strtof(b, 0) : 35.0f;
    s.percent  = fs_get("/dev/percent", b, sizeof(b)) > 0 ? strtof(b, 0) : 10.0f;
    return s;
}

// ---- restore, once at boot -------------------------------------------------------

static void restore(void)
{
    char line[96];
    int n = framfs_read(FILE_NAME, line, sizeof(line) - 1);
    if (n < 0) { snprintf(why, sizeof(why), "defaults: /fram/resume: %s", errstr()); return; }
    line[n] = '\0';

    char mode[8], date[24];
    settings s;
    rtc_time then;
    if (sscanf(line, "%7s %f %f %23[0-9: -]", mode, &s.setpoint, &s.percent, date) != 4
        || (strcmp(mode, "auto") != 0 && strcmp(mode, "manual") != 0)
        || !rtc_parse(date, &then)) {
        snprintf(why, sizeof(why), "defaults: /fram/resume not understood");
        return;
    }
    s.autom = strcmp(mode, "auto") == 0;
    for (int i = (int)strlen(date) - 1; i >= 0 && date[i] == ' '; i--) date[i] = '\0';
    long blind = -1, heater = -1;
    const char *b = strstr(line, " blind ");
    if (b) blind = strtol(b + 7, 0, 10);
    const char *h = strstr(line, " heater ");
    if (h) heater = strtol(h + 8, 0, 10);

    rtc_time t;
    const char *err;
    long off = 0;
    bool known = now(&t, &err);
    if (known) {
        off = seconds(t) - seconds(then);
        if (off < 0) { known = false; err = "the clock is earlier than the last save"; }
    }
    if (!known) {
        snprintf(why, sizeof(why), "defaults: %s", err);
        if (heater >= 0) {             // as if the power had just gone off: the rod as it was
            char v[16];
            snprintf(v, sizeof(v), "%ld", heater);
            fs_put("/dev/heater/off", v);
        }
        if (blind >= 0) {              // the time off unknown: as if the power had just gone off
            char v[16];
            snprintf(v, sizeof(v), "%ld", blind);
            fs_put("/dev/guard/blind", v);
            size_t l = strlen(why);
            snprintf(why + l, sizeof(why) - l, "; the last boost or safe counted as just now");
        }
        return;
    }
    if (off >= RESUME_MAX_S) {
        snprintf(why, sizeof(why), "defaults: power was off %ld min (more than %d)", off / 60, RESUME_MAX_S / 60);
        return;
    }

    // The heater's off-time before the mode, so warmer's warm-up knows the
    // rod; then the setpoint (its range clamps), the mode (a switch to
    // manual resets the %), the %.
    char v[16];
    if (heater >= 0) {
        snprintf(v, sizeof(v), "%ld", heater + off);
        fs_put("/dev/heater/off", v);
    }
    snprintf(v, sizeof(v), "%.1f", s.setpoint);
    fs_put("/dev/setpoint", v);
    fs_put("/dev/heaterauto", s.autom ? "on" : "off");
    snprintf(v, sizeof(v), "%.0f", s.percent);
    fs_put("/dev/percent", v);
    if (blind >= 0) {                  // the last blind heat, seconds ago now
        snprintf(v, sizeof(v), "%ld", blind + off);
        fs_put("/dev/guard/blind", v);
    }

    settings now_s = current();
    snprintf(why, sizeof(why), "restored: %s, %.1f C, manual %.0f %%; power was off %ld min",
             now_s.autom ? "auto" : "manual", now_s.setpoint, now_s.percent, (off + 30) / 60);
}

// ---- save --------------------------------------------------------------------

static void save(const settings &s)
{
    rtc_time t;
    const char *err;
    if (!now(&t, &err)) return;        // no time: an old save, so a later boot takes the defaults
    char date[24], line[96], blind[16] = "", heater[20] = "";
    rtc_format(date, sizeof(date), &t);
    char b[16];
    if (fs_get("/dev/guard/blind", b, sizeof(b)) > 0 && b[0] >= '0' && b[0] <= '9')
        snprintf(blind, sizeof(blind), " blind %ld", strtol(b, 0, 10));
    if (fs_get("/dev/heater/off", b, sizeof(b)) > 0 && b[0] >= '0' && b[0] <= '9')
        snprintf(heater, sizeof(heater), " heater %ld", strtol(b, 0, 10));
    int n = snprintf(line, sizeof(line), "%s %.1f %.0f %s%s%s\n", s.autom ? "auto" : "manual", s.setpoint, s.percent, date, blind, heater);
    if (framfs_write(FILE_NAME, line, n, false) == n) { saved = s; since_save_s = 0; }
}

static void resume_task(void)
{
    if (!restored_once) {
        restored_once = true;
        restore();
        printf("resume: %s\n", why);
        save(current());
        return;
    }
    settings s = current();
    char g[8];
    if (fs_get("/dev/guard", g, sizeof(g)) > 0 && strncmp(g, "none", 4) == 0) {
        s.autom = saved.autom;         // the guard's manual, not the nurse's
        s.percent = saved.percent;
    }
    bool changed = s.autom != saved.autom || s.setpoint != saved.setpoint || s.percent != saved.percent;
    if (changed || ++since_save_s >= SAVE_EVERY_S) save(s);
}

// ---- /dev/resume -------------------------------------------------------------

static int resume_read(char *buf, int len) { return snprintf(buf, len, "%s\n", why); }

static const device_t dev_resume = { "/dev/resume", 0, 0, resume_read, 0 };

void dev_resume_register(void)
{
    fs_register(&dev_resume);
    task_register("resume", resume_task, 1000);
}
