/**
 * apps/babywarmer/prog/ledwire.cpp — ledwire: the seven front-panel LEDs and
 * the big display's blink, in one job
 *
 *   aut   auto mode (/dev/heaterauto on)     man   manual mode
 *   warm  rod or boost (/dev/state)          chk   /dev/alarm/sensor or room (warn or on)
 *   low   /dev/alarm/templow (warn or on)    high  /dev/alarm/temphigh (warn or on)
 *   fail  /dev/alarm/heater
 *
 * and the big display: "SEn", blinking, while the skin sensor can't be
 * read (unplugged, open or shorted; Leon, 2026-12-11), in any mode;
 * blinking while the guard says safe (the reading is
 * shown but not trusted), and in auto while the skin reads 0.5 C or more
 * above the setpoint; it stops at 0.3 C or less, so a
 * reading on the border doesn't flicker. The readings come in tenths: the
 * thresholds lie between two (0.45, 0.35), as 36.4 - 36.0 isn't exactly
 * 0.4 in floating point;
 * One job, not seven:
 * this is simply what the front panel means, nothing to rewire.
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/fsutil.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

#define OVER_ON_C   0.45f  // auto: the big display blinks from +0.5 C (readings in tenths) ...
#define OVER_OFF_C  0.35f  // ... and stops at +0.3 C

static int ledwire_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in;
    (void)inlen;
    (void)argc;
    (void)argv;

    bool auto_mode = fs_is("/dev/heaterauto", "on");
    fs_put_on("/dev/leds/aut", auto_mode);
    fs_put_on("/dev/leds/man", !auto_mode);

    fs_put_on("/dev/leds/warm", fs_is("/dev/state", "boost") || fs_is("/dev/state", "rod"));
    // CHK for any sensor alarm: the guard doesn't trust the skin reading
    // (in auto and manual), or the room sensor is faulty (auto). Only the
    // first touches the big display: blinking in safe (the reading may be
    // the room); "SEn" with no skin reading (also the guard's none).
    bool guard_ok   = fs_is("/dev/guard", "ok");
    bool guard_none = fs_is("/dev/guard", "none");
    fs_put_on("/dev/leds/chk", !fs_is("/dev/alarm/sensor", "off") || !fs_is("/dev/alarm/room", "off"));
    static bool over;                                   // auto: the skin above the setpoint
    float skin, sp;
    bool skin_read = fs_get_float("/dev/skintemp", &skin);
    if (!skin_read) fs_put("/dev/seg7big", "SEn");      // the boot script's cat writes nothing then
    if (auto_mode && guard_ok && skin_read && fs_get_float("/dev/setpoint", &sp))
        over = skin - sp > (over ? OVER_OFF_C : OVER_ON_C);
    else over = false;
    // ... and 0.5 C under (the guard's /dev/guard/under: after the warm-up)
    fs_put_on("/dev/seg7big/blink", (!guard_ok && !guard_none) || !skin_read || over || fs_is("/dev/guard/under", "on"));

    fs_put_on("/dev/leds/low",  fs_is("/dev/alarm/templow",  "on") || fs_is("/dev/alarm/templow",  "warn"));
    fs_put_on("/dev/leds/high", fs_is("/dev/alarm/temphigh", "on") || fs_is("/dev/alarm/temphigh", "warn"));
    fs_put_on("/dev/leds/fail", fs_is("/dev/alarm/heater",   "on"));

    return snprintf(out, outlen, "ok\n");
}

static const program_t prog_ledwire = {"ledwire", ledwire_run};

void prog_ledwire_register(void)
{
    prog_register(&prog_ledwire);
}
