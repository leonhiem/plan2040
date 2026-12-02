/**
 * apps/babywarmer/prog/ledwire.cpp — ledwire: the seven front-panel LEDs and
 * the big display's blink, in one job
 *
 *   aut   auto mode (/dev/heaterauto on)     man   manual mode
 *   warm  boost (/dev/state)                 chk   /dev/alarm/sensor or room (warn or on)
 *   low   /dev/alarm/templow (warn or on)    high  /dev/alarm/temphigh (warn or on)
 *   fail  /dev/alarm/heater
 *
 * and the big display: blinking while the guard says safe (the reading is
 * shown but not trusted), and in auto while the skin reads 0.5 C or more
 * above the setpoint (users, 2026-12-01); it stops at 0.3 C or less, so a
 * reading on the border doesn't flicker. The readings come in tenths: the
 * thresholds lie between two (0.45, 0.35), as 36.4 - 36.0 isn't exactly
 * 0.4 in floating point;
 * blank in none (no reading). One job, not seven:
 * this is simply what the front panel means, nothing to rewire.
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

#define OVER_ON_C   0.45f  // auto: the big display blinks from +0.5 C (readings in tenths) ...
#define OVER_OFF_C  0.35f  // ... and stops at +0.3 C

static bool read_num(const char *path, float *v)
{
    char buf[16];
    int fd = fs_open(path);
    if (fd < 0) return false;
    int n = fs_read(fd, buf, sizeof(buf) - 1);
    fs_close(fd);
    if (n <= 0) return false;
    buf[n] = '\0';
    char *end;
    *v = strtof(buf, &end);
    return end != buf;
}

static bool dev_is(const char *path, const char *want)
{
    int fd = fs_open(path);
    if (fd < 0) return false;
    char buf[8];
    int n = fs_read(fd, buf, sizeof(buf) - 1);
    fs_close(fd);
    if (n < 0) return false;
    size_t wlen = strlen(want);
    return (size_t)n >= wlen && strncmp(buf, want, wlen) == 0;
}

static void set_led(const char *path, bool on)
{
    int fd = fs_open(path);
    if (fd < 0) return;
    const char *v = on ? "on" : "off";
    fs_write(fd, v, strlen(v));
    fs_close(fd);
}

static int ledwire_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in;
    (void)inlen;
    (void)argc;
    (void)argv;

    bool auto_mode = dev_is("/dev/heaterauto", "on");
    set_led("/dev/leds/aut", auto_mode);
    set_led("/dev/leds/man", !auto_mode);

    set_led("/dev/leds/warm", dev_is("/dev/state", "boost"));
    // CHK for any sensor alarm: the guard doesn't trust the skin reading
    // (in auto and manual), or the room sensor is faulty (auto). Only the
    // first touches the big display: blinking in safe (the reading may be
    // the room), blank in none (there is no reading).
    bool guard_ok   = dev_is("/dev/guard", "ok");
    bool guard_none = dev_is("/dev/guard", "none");
    set_led("/dev/leds/chk", !dev_is("/dev/alarm/sensor", "off") || !dev_is("/dev/alarm/room", "off"));
    static bool over;                                   // auto: the skin above the setpoint
    float skin, sp;
    if (auto_mode && guard_ok && read_num("/dev/skintemp", &skin) && read_num("/dev/setpoint", &sp))
        over = skin - sp > (over ? OVER_OFF_C : OVER_ON_C);
    else over = false;
    set_led("/dev/seg7big/blink", (!guard_ok && !guard_none) || over);
    if (guard_none) set_led("/dev/seg7big", false);      // "off": no digits = blank

    set_led("/dev/leds/low",  dev_is("/dev/alarm/templow",  "on") || dev_is("/dev/alarm/templow",  "warn"));
    set_led("/dev/leds/high", dev_is("/dev/alarm/temphigh", "on") || dev_is("/dev/alarm/temphigh", "warn"));
    set_led("/dev/leds/fail", dev_is("/dev/alarm/heater",   "on"));

    return snprintf(out, outlen, "ok\n");
}

static const program_t prog_ledwire = {"ledwire", ledwire_run};

void prog_ledwire_register(void)
{
    prog_register(&prog_ledwire);
}
