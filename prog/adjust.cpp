/**
 * prog/adjust.cpp — adjust <gate-device> <target-if-on> <target-if-off> <step> [<step-if-off>]
 *
 * Reads UP/DOWN; if either was pressed since the last check, reads
 * <gate-device>'s on/off state to pick a target (on -> target-if-on,
 * off -> target-if-off), reads that target's current numeric value,
 * adds or subtracts <step>, writes the result back. Clamping is left
 * entirely to the target device's own write() (/dev/setpoint and
 * /dev/percent both already clamp themselves) -- adjust doesn't know
 * or care what range is valid for whatever it's pointed at.
 *
 * A step can also be a list of stops within each whole number, with
 * commas: `0,.2,.4,.5,.6,.8` moves 35.0 -> 35.2 -> 35.4 -> 35.5 -> 35.6
 * -> 35.8 -> 36.0 (the babywarmer's setpoint: at most 0.2 C a step, as
 * IEC 60601-2-21 wants, with 36.5 reachable). UP goes to the
 * next stop above the current value, DOWN to the next below, so a value
 * between stops (set from the shell) lands on the nearest one that way.
 *
 * This is what "disconnects" UP/DOWN from any one target: which
 * device gets adjusted, and under what condition, is now a pipeline
 * you choose to run from the command line, not a fact hardcoded into
 * a device file. Meant to run as a background job:
 *
 *   adjust /dev/heaterauto /dev/setpoint /dev/percent 0.5 &
 *
 * Reads button[BUTTON_UP]/button[BUTTON_DOWN] directly rather than
 * through /dev/buttons, same reasoning as the old task_setpoint_buttons
 * this replaces: /dev/buttons's read-and-clear is all-or-nothing and
 * would steal every other pending button's event too.
 *
 * If both UP and DOWN happen to be pressed at once, UP wins this tick
 * and DOWN's flag is left set for the next one, rather than either
 * cancelling out or getting silently dropped.
 */
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "drivers/buttons.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

// The next stop above (dir > 0) or below val, for a list of stops within
// each whole number ("0,.2,.4,.5,.6,.8"). 0.01 of slack, so 36.50 read
// back as 36.4999 is still on its stop.
static float next_stop(float val, const char *list, float dir)
{
    float stops[16];
    int n = 0;
    for (const char *p = list; *p && n < 16; ) {
        char *end;
        float f = strtof(p, &end);
        if (end == p) break;
        stops[n++] = f;
        p = *end == ',' ? end + 1 : end;
    }
    float base = (float)(int)val - (val < 0.0f ? 1.0f : 0.0f);   // floor
    float best = val;
    bool found = false;
    for (int w = -1; w <= 1; w++)
        for (int i = 0; i < n; i++) {
            float c = base + (float)w + stops[i];
            bool beyond = dir > 0.0f ? c > val + 0.01f : c < val - 0.01f;
            if (beyond && (!found || (dir > 0.0f ? c < best : c > best))) { best = c; found = true; }
        }
    return best;
}

static int adjust_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in;
    (void)inlen;
    if (argc < 4) return -1;

    bool up = button[BUTTON_UP];
    bool down = button[BUTTON_DOWN];
    if (!up && !down) {
        return snprintf(out, outlen, "idle\n");
    }
    float direction;
    if (up) { button[BUTTON_UP] = false;   direction = 1.0f; }
    else    { button[BUTTON_DOWN] = false; direction = -1.0f; }

    int gfd = fs_open(argv[0]);
    if (gfd < 0) return -1;
    char gbuf[4];
    int gn = fs_read(gfd, gbuf, sizeof(gbuf) - 1);
    fs_close(gfd);
    bool gate_on = (gn >= 2 && strncmp(gbuf, "on", 2) == 0);
    const char *target = gate_on ? argv[1] : argv[2];

    // A step of its own for the off-target: the babywarmer's
    // setpoint goes by its stops, its manual power by 5 %.
    const char *step = argv[(!gate_on && argc >= 5) ? 4 : 3];

    int tfd = fs_open(target);
    if (tfd < 0) return -1;
    char tbuf[16];
    int tn = fs_read(tfd, tbuf, sizeof(tbuf) - 1);
    if (tn < 0) { fs_close(tfd); return -1; }
    tbuf[tn] = '\0';
    float val = strtof(tbuf, 0);
    val = strchr(step, ',') ? next_stop(val, step, direction) : val + direction * strtof(step, 0);

    char wbuf[16];
    int wn = snprintf(wbuf, sizeof(wbuf), "%.2f", val);
    fs_write(tfd, wbuf, wn);
    fs_close(tfd);

    return snprintf(out, outlen, "%s -> %.2f\n", target, val);
}

static const program_t prog_adjust = {"adjust", adjust_run, "adjust <gate> <target-if-on> <target-if-off> <step> [<step-if-off>]\nthe UP/DOWN buttons change a value by <step>; the gate (on/off) picks the\ntarget. Runs as a job (&). A step can be a list of stops: 0,.2,.4,.5,.6,.8"};

void prog_adjust_register(void)
{
    prog_register(&prog_adjust);
}
