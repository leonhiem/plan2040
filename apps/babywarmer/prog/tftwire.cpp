/**
 * apps/babywarmer/prog/tftwire.cpp — tftwire: the TFT's fields from the
 * warmer's devices, in one job (as ledwire does for the LEDs)
 *
 *   aut, man   /dev/heaterauto              chk   /dev/alarm/sensor or room (warn or on)
 *   low, high  /dev/alarm/templow, temphigh fail  /dev/alarm/heater
 *   heater     /dev/heater (0-100)
 *   setpoint   /dev/setpoint (the ST7796 shows it in auto mode; none if
 *              unreadable)
 *   face       the skin vs the setpoint (how warm the baby is, not
 *              whether an alarm is on): cold more than 1 C
 *              below, hot more than 1 C above and the skin above 35.5 C
 *              (HOT_MIN_C, hot.h: not dangerous below; ok instead), 0.2 C
 *              hysteresis. In the warm-up's rod and boost (/dev/state): warming
 *              (the ST7796: the neutral baby, WARMING UP); in its coast
 *              (heater 0 %): none, the neutral baby without the text, as
 *              WARMING UP next to 0 % looked confusing (Leon, 2026-12-10). No face (none) in manual (the sensor is often
 *              not on a baby) and while the guard doesn't trust the
 *              reading (safe, none).
 *   apgar      START, a short press (on release): the display's APGAR
 *              clock starts, pauses or continues
 *   apgarreset START held APGAR_RESET_MS (2 s): back to 00:00, stopped (the
 *              release after it does nothing)
 *
 * (No warm: the heater bar's colour shows it.) The redrawing is the
 * "tftflush" kernel task's (dev/tft.cpp), not this job's.
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/fsutil.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "drivers/buttons.h"
#include "pico/stdlib.h"
#include "hot.h"

#define APGAR_RESET_MS 2000   // START held this long resets the APGAR clock

#define FACE_C      1.0f   // the face: cold/hot this far off the setpoint ...
#define FACE_HYST_C 0.2f   // ... and back this far inside, so it doesn't flicker

static int tftwire_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in;
    (void)inlen;
    (void)argc;
    (void)argv;

    bool auto_mode = fs_is("/dev/heaterauto", "on");
    fs_put_on("/dev/tft/aut", auto_mode);
    fs_put_on("/dev/tft/man", !auto_mode);

    fs_put_on("/dev/tft/chk", !fs_is("/dev/alarm/sensor", "off") || !fs_is("/dev/alarm/room", "off"));

    fs_put_on("/dev/tft/low",  fs_is("/dev/alarm/templow",  "on") || fs_is("/dev/alarm/templow",  "warn"));
    fs_put_on("/dev/tft/high", fs_is("/dev/alarm/temphigh", "on") || fs_is("/dev/alarm/temphigh", "warn"));
    fs_put_on("/dev/tft/fail", fs_is("/dev/alarm/heater",   "on"));

    static int face;                                 // -1 cold, 0 ok, 1 hot
    float skin, sp;
    if (!auto_mode || !fs_is("/dev/guard", "ok")) fs_put("/dev/tft/face", "none");
    else if (fs_get_float("/dev/skintemp", &skin) && fs_get_float("/dev/setpoint", &sp)) {
        float d = skin - sp;
        if (d < -FACE_C || (face < 0 && d < -(FACE_C - FACE_HYST_C)))     face = -1;
        else if ((d > FACE_C || (face > 0 && d > FACE_C - FACE_HYST_C))
                 && skin_hot_enough(skin, face > 0))                     face = 1;
        else                                                             face = 0;
        if (fs_is("/dev/state", "boost") || fs_is("/dev/state", "rod")) fs_put("/dev/tft/face", "warming");
        else if (fs_is("/dev/state", "coast")) fs_put("/dev/tft/face", "none");
        else fs_put("/dev/tft/face", face < 0 ? "cold" : face > 0 ? "hot" : "ok");
    }

    if (fs_get_float("/dev/setpoint", &sp)) {
        char num[12];
        snprintf(num, sizeof(num), "%.1f", sp);
        fs_put("/dev/tft/setpoint", num);
    } else fs_put("/dev/tft/setpoint", "none");

    float heater;
    if (fs_get_float("/dev/heater", &heater)) {
        char num[8];
        snprintf(num, sizeof(num), "%d", (int)heater);
        fs_put("/dev/tft/heater", num);
    }

    // START: counted presses catch even a tap between two ticks; a press
    // acts when it's over (released), unless it was held long enough to
    // reset. One pulse per tick at most; display.c edge-detects.
    static uint32_t start_seen;
    static bool held_reset;
    static absolute_time_t down_since;
    static bool was_down;
    bool down = button_down(BUTTON_START);
    bool press = false, reset = false;
    if (down) {
        if (!was_down) down_since = get_absolute_time();
        if (!held_reset && absolute_time_diff_us(down_since, get_absolute_time()) >= (int64_t)APGAR_RESET_MS * 1000) {
            reset = held_reset = true;
        }
    } else {
        if (button_presses[BUTTON_START] != start_seen && !held_reset) press = true;
        start_seen = button_presses[BUTTON_START];
        held_reset = false;
    }
    was_down = down;
    button[BUTTON_START] = false;                    // no one else waits for it
    fs_put_on("/dev/tft/apgar", press);
    fs_put_on("/dev/tft/apgarreset", reset);

    return snprintf(out, outlen, "ok\n");
}

static const program_t prog_tftwire = {"tftwire", tftwire_run};

void prog_tftwire_register(void)
{
    prog_register(&prog_tftwire);
}
