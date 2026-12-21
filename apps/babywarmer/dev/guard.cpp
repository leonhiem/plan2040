/**
 * apps/babywarmer/dev/guard.cpp — the guard: all of the heater's safety in
 * one kernel task, and /dev/guard, /dev/guard/blind
 *
 * The control (warmer, follow: phases, PID, which power) is jobs: visible,
 * adjustable, replaceable. The safety is this kernel task, once a second,
 * registered by the device itself: `kill` can't stop it and no boot script
 * can leave it out. It goes by hardware facts and the user's intent only
 * (/dev/skintemp, ambient, current, heater/ssr, relay, setpoint,
 * heaterauto, percent), never by what a job computed (/dev/state,
 * /dev/autopower): that is what it guards.
 *
 * The level, /dev/guard: how far the skin reading can be trusted.
 *
 *   ok           the jobs' power goes to the heater
 *   safe: <why>  auto, the reading not usable: the guard heats by itself,
 *                SAFE_FRACTION of the feed-forward for the setpoint and
 *                the last room seen (feedforward.h), at most SAFE_CAP: a
 *                little under what holds the setpoint. A cold rod (the
 *                heater off ROD_COLD_S, warmup.h) first gets WARMUP_POWER
 *                for ROD_S, as warmer's "rod" state in auto
 *   none: <why>  skin and room unreadable: manual at that power (else 10 %),
 *                UP/DOWN adjust it; back to auto when the sensors answer
 *
 * Safe when, in auto:
 *   - the sensor falls off a warm baby: the skin falls faster than
 *     DROP_RATE for DROP_S while more than DROP_DELTA below the setpoint,
 *     or stays more than LOW_MARGIN below it for LOW_S (not in the boost
 *     and the coast after it, and not while the setpoint is being changed);
 *   - the sensor is off from the start: less than NO_RISE_MIN_DELTA rise in
 *     NO_RISE_S of warm-up (auto on, or a setpoint raise with the skin more
 *     than 3 C below);
 *   - the skin reading fails (ADS1115 or NTC);
 *   - the control jobs are gone: nothing wrote /dev/heater for CONTROL_DEAD_S;
 *   - auto starts again (a power cycle, MANUAL twice) within NO_REBOOST_S of
 *     blind heat (a boost, or safe, that lasted BLIND_MIN_S): no new boost,
 *     or a nurse switching off and on with the sensor out of the bed would
 *     pile one boost on another. The resume keeps the time across a power
 *     cut (/dev/guard/blind).
 * No cleverer plausibility checks: they false-alarm (a ceiling fan makes
 * the heater work harder). Known limit: a sensor on the mattress under the
 * heater warms up, and one only 1-2 C off the baby isn't caught.
 * Back to ok: RECOVER_S with the skin within RECOVER_MARGIN of the setpoint
 * (sensor causes), HW_RECOVER_S after the reading or the control is back
 * (others); then a new warm-up, so LOW stays quiet until near again.
 *
 * The alarm files, shown by the jobs alarm, ledwire and tftwire:
 *   temphigh, templow  auto with a trusted reading: "warn" at DEV_WARN_C off
 *                      the setpoint, "on" at DEV_ALARM_C. HIGH only with the
 *                      skin above HOT_MIN_C (35.5 C, hot.h): below that it
 *                      isn't dangerous, however low the setpoint. LOW is quiet in a
 *                      warm-up (until the skin is within 0.8 C), in the
 *                      coast, and for LOW_QUIET_S after a setpoint change.
 *                      LOW doesn't sound (the boot script's alarm job
 *                      leaves templow out, users 2026-12-10): its LED and
 *                      the TFT only; /dev/guard/under blinks the big
 *                      display from 0.5 C under, with the same quiet rules
 *   sensor             "warn" in safe, "on" in none, with the reason
 *   room               the room sensor down in auto: "warn" (the PID runs
 *                      on the last room seen)
 *   heater             no current while switched on; current while switched
 *                      off (a stuck SSR: the relay held off until `echo off
 *                      > /dev/alarm/heater` or a reboot)
 *   check              manual above CHECK_POWER for CHECK_S: "check the
 *                      baby"; unanswered CHECK_OFF_S more, the heater off
 *                      until MUTE (MUTE answers; so do 25 % or less, or auto)
 *
 * The relay: off when the skin is more than OVERTEMP_MARGIN above the
 * setpoint (auto), on when heating. In manual (the nurse's choice; the
 * sensor is often elsewhere and the setpoint means nothing) the skin
 * reading alarms nothing and cuts nothing: manual's safety is the check
 * timer and the heater current. The decision acts at the heater:
 * heater_guard() (heater.h), applied by tpo_apply() within 100 ms.
 *
 * Each change of level is said once on the console:
 *   guard: safe: skin fell to 34.6 C in 3 s (sensor off the baby?), heating 41 % from the room (24.8 C)
 *   guard: ok: skin 35.2 C, plausible for 2 minutes
 */
#include "board.h"
#include "kernel/fs.h"
#include "kernel/fsutil.h"
#include "kernel/task.h"
#include "kernel/errstr.h"
#include "heater.h"
#include "feedforward.h"
#include "warmup.h"
#include "hot.h"
#include "drivers/buttons.h"
#include "pico/stdlib.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define GUARD_MS              1000
#define BOOT_WAIT_S           3      // at boot: wait this long for the first readings
#define NO_REBOOST_S          300    // no new warm-up within this of the last blind heat ...
#define BLIND_MIN_S           60     // ... that lasted at least this long

// The watchdogs (the field warmer's numbers).
#define NO_RISE_S             300    // 5 minutes of warm-up ...
#define NO_RISE_MIN_DELTA     0.3f   // ... must raise the skin at least this
#define DROP_RATE             0.08f  // C per second
#define DROP_DELTA            2.0f   // ... and this far below the setpoint
#define DROP_S                3
#define LOW_MARGIN            3.0f   // more than this below the setpoint ...
#define LOW_S                 20     // ... for this long, the setpoint unchanged for
#define SP_SETTLE_S           6      // this long (a raise counts 5 s after the last press)
#define RECOVER_MARGIN        3.0f   // back: within this of the setpoint ... (blind heating at
                                     // SAFE_FRACTION settles 1-3 C under: 2 never recovered)
#define RECOVER_S             120    // ... for 2 minutes
#define HW_RECOVER_S          5      // a reading or the control back this long
#define CONTROL_DEAD_S        10     // auto mode, nobody writes /dev/heater
#define NONE_DEFAULT_PERCENT  10.0f  // no room temperature ever seen
#define SAFE_FRACTION         0.9f   // safe: this much of the feed-forward ...
#define SAFE_CAP              55.0f  // ... at most this (the field warmer's DUTY_SAFE_CAP)
#define AUTO_CAP              100.0f // the backstop in auto: the most auto asks

// Manual mode's check timer.
#define CHECK_POWER           25.0f  // manual above this ...
#define CHECK_S               720    // ... for 12 minutes: "check the baby"
#define CHECK_OFF_S           180    // unanswered 3 more minutes: heater off

// The hardware safety.
#define OVERTEMP_MARGIN       3.0f   // skin > setpoint + this -> relay off
#define DEV_WARN_C            1.0f   // skin this far off the setpoint: LOW/HIGH LED
#define DEV_ALARM_C           2.0f   // ... this far: the buzzer too
#define LOW_QUIET_S           600    // no LOW for 10 min after a setpoint change
#define DEV_HYST_C            0.2f   // a level clears this much inside its threshold
#define UNDER_ON_C            0.45f  // /dev/guard/under: from 0.5 C under (readings in tenths) ...
#define UNDER_OFF_C           0.35f  // ... until 0.3 C (as ledwire's over, the other way)
#define CURRENT_FAIL_THRESHOLD 50    // raw ADC counts
#define SETTLE_MS             500    // SSR state settled this long before judging
#define CONFIRM_S             3      // seconds in a row before a current verdict

enum { G_OK, G_SAFE, G_NONE };
enum { C_SENSOR, C_HARDWARE, C_CONTROL };  // why safe

static int   level = G_OK, cause;
static char  why[96];
static bool  forced_manual;                // none: the guard switched to manual
static float last_room;
static bool  have_room;

static bool  warming;                      // the warm-up since auto went on
static bool  blind_on, have_blind;         // blind heat: the boost, or safe/none in auto
static uint64_t blind_start_ms, last_blind_ms;
static int   warm_s;
static float warm_start_skin;
static float prev_skin;
static bool  have_prev;
static int   drop_s, low_s, recover_s, back_s;
static int   coast_left;                   // after the boost: the coast, no drop checks
static bool  last_auto;
static int   raised_seen = -1;             // /dev/setpoint/raised
static bool  reached;                      // the skin came within 0.8 C since the warm-up began
static float last_sp;
static int   high_lv, low_lv;              // 0 off, 1 warn, 2 on (with hysteresis)
static bool  under;                        // /dev/guard/under: 0.5 C under, LOW's quiet rules
static int   sp_same_s;                    // seconds since the setpoint changed

static int   check_s;                      // manual above CHECK_POWER this long
static bool  check_off;                    // unanswered: the heater off
static float check_power;
static uint32_t mute_seen;

static int   nocurrent_s, stuck_s;
static bool  nocurrent, stuck;

static bool  self_heating;                 // safe in auto: the guard's own power
static bool  rod_said;                     // ... a cold rod's warm-up said on the console

// ---- files ------------------------------------------------------------

// Writes an alarm file only when its text changes (cheap, and no churn).
static void alarm_set(const char *path, char *last, int lastlen, const char *text)
{
    if (strcmp(last, text) == 0) return;
    snprintf(last, lastlen, "%s", text);
    fs_put(path, text);
}

// ---- the level --------------------------------------------------------

// The guard's own heating without a trusted skin reading (safe, none).
static float safe_power(void)
{
    if (!have_room) return NONE_DEFAULT_PERCENT;
    float sp = 35.0f;
    fs_get_float("/dev/setpoint", &sp);
    float p = SAFE_FRACTION * feedforward_power(sp, last_room);
    return p > SAFE_CAP ? SAFE_CAP : p;
}

// The rod warm-up (heater.cpp, one for warmer and the guard): begun here
// for a cold rod, or carried on from warmer's "rod".
static bool rod_warming(uint32_t *left_s = 0)
{
    return self_heating && heater_rod(false, left_s);
}

static void say_level(void)
{
    float v;
    heater_guard_get(&v);
    if (level == G_OK)        printf("guard: ok: %s\n", why);
    else if (level == G_SAFE && !last_auto)          // manual: the guard doesn't heat, the nurse's power
        printf("guard: safe: %s (manual: the heater as set)\n", why);
    else if (level == G_SAFE) {
        if (rod_warming()) v = safe_power();         // after the rod's warm-up (said by guard_task)
        if (have_room) printf("guard: safe: %s, heating %.0f %% from the room (%.1f C)\n", why, v, last_room);
        else           printf("guard: safe: %s, heating %.0f %%\n", why, v);
    }
    else                      printf("guard: none: %s, manual at %.0f %%\n", why, v);
}

static void start_warmup(float skin)
{
    warming = true;
    reached = false;
    warm_s = 0;
    warm_start_skin = skin;
    drop_s = low_s = 0;
}

static void power(void);

static void set_level(int lv, int c, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
static void set_level(int lv, int c, const char *fmt, ...)
{
    char text[sizeof(why)];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    bool changed = lv != level || c != cause;
    level = lv;
    cause = c;
    snprintf(why, sizeof(why), "%s", text);
    recover_s = back_s = 0;
    if (changed) { power(); say_level(); }
}

// ---- the power: the guard's say over the heater -----------------------

static void power(void)
{
    float pct;
    if (!(level == G_SAFE && last_auto) || check_off) self_heating = false;
    if (check_off) {
        heater_guard(HEATER_GUARD_SET, 0.0f);
    } else if (level == G_NONE && forced_manual) {
        if (!fs_get_float("/dev/percent", &pct)) pct = NONE_DEFAULT_PERCENT;
        heater_guard(HEATER_GUARD_SET, pct);
    } else if (level == G_SAFE && last_auto) {
        if (!self_heating) {                         // the guard starts heating: a cold rod first
            heater_rod(true, 0);
            rod_said = false;
            self_heating = true;
        }
        heater_guard(HEATER_GUARD_SET, rod_warming() ? WARMUP_POWER : safe_power());
    } else {
        heater_guard(HEATER_GUARD_CAP, last_auto ? AUTO_CAP : 100.0f);
    }
}

// ---- manual mode's check timer -----------------------------------------

static void manual_check(bool manual)
{
    uint32_t mutes = button_presses[BUTTON_MUTE];
    bool answered = mutes != mute_seen;
    mute_seen = mutes;
    check_power = heater_asked();
    if (!manual || check_power <= CHECK_POWER || answered) {
        if (check_off) printf("guard: check answered, heater back on\n");
        check_s = 0;
        check_off = false;
        return;
    }
    if (++check_s == CHECK_S)
        printf("guard: manual %.0f %% for 12 min: check the baby, then press MUTE\n", check_power);
    if (check_s >= CHECK_S + CHECK_OFF_S && !check_off) {
        check_off = true;
        printf("guard: check not answered for 3 min: heater off until MUTE\n");
    }
}

// ---- the deviation from the setpoint ------------------------------------

// The level for being `over` beyond the setpoint, from the level before.
static int dev_level(float over, int was)
{
    if (over > DEV_ALARM_C || (was == 2 && over > DEV_ALARM_C - DEV_HYST_C)) return 2;
    if (over > DEV_WARN_C  || (was >= 1 && over > DEV_WARN_C - DEV_HYST_C))  return 1;
    return 0;
}

static void deviation(bool watch, bool skin_ok, float skin, float sp)
{
    if (sp != last_sp) { last_sp = sp; sp_same_s = 0; }
    else if (sp_same_s < LOW_QUIET_S) sp_same_s++;
    float d = skin - sp;
    // Reached: well inside the LOW threshold (by its hysteresis), so the
    // noise of a skin just arriving at 1 C below can't blip LOW on and off.
    if (skin_ok && d >= -(DEV_WARN_C - DEV_HYST_C)) reached = true;

    // HIGH: auto with a trusted reading. LOW: the same, once the skin was
    // within 0.8 C since the warm-up began (the boost ends 3 C below; the
    // last degrees take minutes), not in the coast (0 % on purpose), the
    // setpoint steady for LOW_QUIET_S. A level clears DEV_HYST_C inside its
    // threshold, so a reading on the border doesn't flicker.
    // HIGH also needs the skin above HOT_MIN_C (hot.h): not dangerous below.
    bool trusted = watch && level == G_OK && skin_ok;
    high_lv = trusted && skin_hot_enough(skin, high_lv > 0) ? dev_level(d, high_lv) : 0;
    bool quiet = !trusted || !reached || coast_left > 0 || sp_same_s < LOW_QUIET_S;
    low_lv = quiet ? 0 : dev_level(-d, low_lv);
    under  = !quiet && -d > (under ? UNDER_OFF_C : UNDER_ON_C);

    static char a_high[100] = "off", a_low[100] = "off";
    char s[100];
    if (high_lv) snprintf(s, sizeof(s), "%s: skin %.1f C, %.1f C above the setpoint", high_lv == 2 ? "on" : "warn", skin, d);
    else         snprintf(s, sizeof(s), "off");
    alarm_set("/dev/alarm/temphigh", a_high, sizeof(a_high), s);
    if (low_lv)  snprintf(s, sizeof(s), "%s: skin %.1f C, %.1f C below the setpoint", low_lv == 2 ? "on" : "warn", skin, -d);
    else         snprintf(s, sizeof(s), "off");
    alarm_set("/dev/alarm/templow", a_low, sizeof(a_low), s);
}

// ---- the heater current ------------------------------------------------

static void current_check(bool overtemp)
{
    if (stuck) {
        // Latched; `echo off > /dev/alarm/heater` releases it (to try again).
        if (!fs_is("/dev/alarm/heater", "on")) { stuck = false; stuck_s = 0; }
        else { fs_put("/dev/relay", "off"); return; }
    }
    char ssr[16];
    fs_get("/dev/heater/ssr", ssr, sizeof(ssr));
    bool on = strncmp(ssr, "on ", 3) == 0;
    long ms = strtol(ssr + (on ? 3 : 4), 0, 10);
    bool relay = fs_is("/dev/relay", "on");
    float curr = 0.0f;
    bool have_curr = fs_get_float("/dev/current", &curr);

    if (!ssr[0] || !have_curr || !relay || overtemp || ms < SETTLE_MS) {
        // nothing to judge right now
    } else if (on) {
        if (curr < CURRENT_FAIL_THRESHOLD) { if (++nocurrent_s >= CONFIRM_S) nocurrent = true; }
        else { nocurrent_s = 0; nocurrent = false; }
        stuck_s = 0;
    } else {
        if (curr > CURRENT_FAIL_THRESHOLD) {
            if (++stuck_s >= CONFIRM_S) { stuck = true; fs_put("/dev/relay", "off"); }
        } else stuck_s = 0;
    }
}

// ---- once a second ----------------------------------------------------

// What the guard goes by this second (hardware facts and the user's intent).
struct reading {
    float skin, room, sp;
    bool  skin_ok, room_ok, autom, reboost;
    char  skin_err[ERRMAX], room_err[ERRMAX];
    uint64_t now_ms;
};

// Reads everything; false while the guard should still wait: at boot for
// the first readings (the lamp test blocks: judged too early, auto at
// power-up would look like "no sensors"; the relay stays off meanwhile),
// and for the resume's first run (after a power cut it restores
// /dev/guard/blind before auto starts).
static bool read_all(reading &r)
{
    r.skin = r.room = 0.0f;
    r.sp = 35.0f;
    r.skin_err[0] = r.room_err[0] = '\0';
    r.skin_ok = fs_get_float("/dev/skintemp", &r.skin);
    if (!r.skin_ok) snprintf(r.skin_err, sizeof(r.skin_err), "%s", errstr()[0] ? errstr() : "/dev/skintemp: no reading");
    r.room_ok = fs_get_float("/dev/ambient", &r.room);

    static int boot_s;
    if (boot_s < BOOT_WAIT_S && (!r.skin_ok || !r.room_ok)) { boot_s++; return false; }
    boot_s = BOOT_WAIT_S;
    static bool resumed;
    if (!resumed) {
        if (fs_is("/dev/resume", "not yet")) return false;
        resumed = true;
    }

    r.now_ms = to_ms_since_boot(get_absolute_time());
    if (r.room_ok) { last_room = r.room; have_room = true; }
    else snprintf(r.room_err, sizeof(r.room_err), "%s", errstr()[0] ? errstr() : "/dev/ambient: no reading");
    fs_get_float("/dev/setpoint", &r.sp);
    r.autom = fs_is("/dev/heaterauto", "on");
    float raised_f;
    int raised = fs_get_float("/dev/setpoint/raised", &raised_f) ? (int)raised_f : 0;
    r.reboost = raised_seen >= 0 && raised != raised_seen;
    raised_seen = raised;
    return true;
}

// Auto just switched on: a warm-up, unless blind heat (a boost, or safe)
// lasting BLIND_MIN_S ended less than NO_REBOOST_S ago: then safe at once.
static void auto_switched_on(const reading &r)
{
    if (r.autom && !last_auto && !forced_manual) {
        last_auto = true;
        if (have_blind && r.now_ms - last_blind_ms < (uint64_t)NO_REBOOST_S * 1000) {
            warming = false;
            set_level(G_SAFE, C_SENSOR, "auto again %lu s after a boost or safe (no new boost within 5 min)",
                      (unsigned long)((r.now_ms - last_blind_ms) / 1000));
        } else {
            start_warmup(r.skin);
            if (level != G_OK && r.skin_ok) set_level(G_OK, C_SENSOR, "auto mode on");
        }
    }
    last_auto = r.autom;
}

// Auto, the reading trusted: the warm-up's no-rise watch, the coast, then
// the fall and stays-low watchdogs (a sensor off the baby).
static void watch_trusted(const reading &r)
{
    float skin = r.skin, sp = r.sp;
    if (r.reboost && !warming && skin < sp - WARMUP_EXIT_C) start_warmup(skin);   // warmer boosts again
    if (warming) {
        warm_s++;
        if (skin >= sp - WARMUP_EXIT_C) { warming = false; coast_left = WARMUP_COAST_S; }
        else if (warm_s >= NO_RISE_S) {
            float d = skin - warm_start_skin;
            if (d < NO_RISE_MIN_DELTA) {
                if (d < 0.0f) set_level(G_SAFE, C_SENSOR, "skin fell %.1f C in 5 min of warm-up (sensor off the baby?)", -d);
                else set_level(G_SAFE, C_SENSOR, "skin rose only %.1f C in 5 min of warm-up (sensor off the baby?)", d);
            } else { warm_start_skin = skin; warm_s = 0; }
        }
    } else if (coast_left > 0) {
        coast_left--;                                // 0 % on purpose: the skin may fall
        drop_s = low_s = 0;
    } else {
        if (have_prev && prev_skin - skin > DROP_RATE && skin < sp - DROP_DELTA) {
            if (++drop_s >= DROP_S)
                set_level(G_SAFE, C_SENSOR, "skin fell to %.1f C in %d s (sensor off the baby?)", skin, DROP_S);
        } else drop_s = 0;
        if (level == G_OK && skin < sp - LOW_MARGIN && sp_same_s >= SP_SETTLE_S) {
            if (++low_s >= LOW_S)
                set_level(G_SAFE, C_SENSOR, "skin %.1f C, more than 3 C below the setpoint for 20 s (sensor off the baby?)", skin);
        } else low_s = 0;
    }
}

// How far the skin reading can be trusted: the level (ok, safe, none) and
// the way back.
static void judge(const reading &r)
{
    if (forced_manual) {                             // none: back to auto when both sensors answer
        if (r.skin_ok && r.room_ok) {
            if (++back_s >= HW_RECOVER_S) {
                forced_manual = false;
                fs_put("/dev/heaterauto", "on");
                last_auto = true;
                start_warmup(r.skin);
                set_level(G_OK, C_SENSOR, "sensors answer again, back to auto");
            }
        } else back_s = 0;
    } else if (r.autom) {
        if (!r.skin_ok && !r.room_ok) {
            char pct[16];
            snprintf(pct, sizeof(pct), "%.0f", safe_power());
            fs_put("/dev/heaterauto", "off");     // first: switching to manual resets /dev/percent to 10
            fs_put("/dev/percent", pct);
            forced_manual = true;
            set_level(G_NONE, C_HARDWARE, "no temperature sensors (%s)", r.skin_err);
        } else if (!r.skin_ok) {
            if (level != G_SAFE || cause != C_HARDWARE) set_level(G_SAFE, C_HARDWARE, "%s", r.skin_err);
        } else if (level == G_SAFE && cause == C_HARDWARE) {
            if (++back_s >= HW_RECOVER_S) { start_warmup(r.skin); set_level(G_OK, C_SENSOR, "skin sensor answers again"); }
        } else if (heater_ms_since_asked() > CONTROL_DEAD_S * 1000) {
            if (level != G_SAFE || cause != C_CONTROL)
                set_level(G_SAFE, C_CONTROL, "control jobs not running (nothing writes /dev/heater)");
        } else if (level == G_SAFE && cause == C_CONTROL) {
            if (++back_s >= HW_RECOVER_S) set_level(G_OK, C_SENSOR, "control jobs running again");
        } else if (level == G_OK) {
            watch_trusted(r);
        } else if (level == G_SAFE && cause == C_SENSOR) {
            if (r.skin >= r.sp - RECOVER_MARGIN) {
                if (++recover_s >= RECOVER_S) {
                    start_warmup(r.skin);                // a new warm-up: LOW quiet until near again
                    set_level(G_OK, C_SENSOR, "skin %.1f C, plausible for 2 minutes", r.skin);
                }
            } else recover_s = 0;
        }
    } else {
        // Manual, the nurse's choice: the level only says what's readable.
        if (!r.skin_ok && !r.room_ok) { if (level != G_NONE) set_level(G_NONE, C_HARDWARE, "no temperature sensors (%s)", r.skin_err); }
        else if (!r.skin_ok)        { if (level != G_SAFE) set_level(G_SAFE, C_HARDWARE, "%s", r.skin_err); }
        else if (level != G_OK)     set_level(G_OK, C_SENSOR, "manual mode");
    }
}

// Blind heat (the boost, or safe/none in auto): its last moment, once it
// has lasted BLIND_MIN_S, for auto_switched_on().
static void track_blind(const reading &r)
{
    if (r.autom && (warming || level != G_OK)) {
        if (!blind_on) { blind_on = true; blind_start_ms = r.now_ms; }
        if (r.now_ms - blind_start_ms >= (uint64_t)BLIND_MIN_S * 1000) { last_blind_ms = r.now_ms; have_blind = true; }
    } else blind_on = false;
}

// The relay (off when the skin is far above the setpoint, in auto; on when
// heating) and the heater current against the SSR's real state.
static void hardware_safety(const reading &r)
{
    bool overtemp = r.autom && r.skin_ok && r.skin > r.sp + OVERTEMP_MARGIN;
    if (overtemp) fs_put("/dev/relay", "off");
    else if (heater_get_power() > 0.0f && !stuck) fs_put("/dev/relay", "on");
    current_check(overtemp);
}

// The alarm files the jobs alarm, ledwire and tftwire show.
static void publish_alarms(const reading &r)
{
    static char a_heater[100] = "off", a_sensor[128] = "off", a_room[128] = "off", a_check[100] = "off";
    char s[128];
    alarm_set("/dev/alarm/heater", a_heater, sizeof(a_heater),
              stuck ? "on: current while switched off (SSR stuck on?), relay held off"
              : nocurrent ? "on: no current while switched on (element, fuse or SSR?)" : "off");
    deviation(r.autom && !forced_manual, r.skin_ok, r.skin, r.sp);
    if (level == G_SAFE)      snprintf(s, sizeof(s), "warn: %s", why);   // the guard heats by itself
    else if (level == G_NONE) snprintf(s, sizeof(s), "on: %s", why);     // no sensors at all
    else                      snprintf(s, sizeof(s), "off");
    alarm_set("/dev/alarm/sensor", a_sensor, sizeof(a_sensor), s);
    if (!r.room_ok && r.autom && level != G_NONE) snprintf(s, sizeof(s), "warn: %.100s", r.room_err);
    else snprintf(s, sizeof(s), "off");
    alarm_set("/dev/alarm/room", a_room, sizeof(a_room), s);
    if (check_off)               snprintf(s, sizeof(s), "on: manual %.0f %%, not answered: heater off, check the baby, press MUTE", check_power);
    else if (check_s >= CHECK_S) snprintf(s, sizeof(s), "on: manual %.0f %% for 12 min: check the baby, press MUTE", check_power);
    else                         snprintf(s, sizeof(s), "off");
    alarm_set("/dev/alarm/check", a_check, sizeof(a_check), s);
}

static void guard_task(void)
{
    reading r;
    if (!read_all(r)) return;
    auto_switched_on(r);
    judge(r);
    prev_skin = r.skin;
    have_prev = r.skin_ok;
    manual_check(!r.autom);
    power();                                     // e.g. /dev/percent changed in none
    uint32_t rod_left;
    if (rod_warming(&rod_left) && !rod_said) {
        printf("guard: the heater rod is cold: %.0f %% for %lu s first\n", WARMUP_POWER, (unsigned long)rod_left);
        rod_said = true;
    }
    track_blind(r);
    hardware_safety(r);
    publish_alarms(r);
}

// ---- /dev/guard ---------------------------------------------------------

static int guard_read(char *buf, int len)
{
    if (level == G_OK) return snprintf(buf, len, "ok\n");
    return snprintf(buf, len, "%s: %s\n", level == G_SAFE ? "safe" : "none", why);
}

static const device_t dev_guard = { "/dev/guard", 0, 0, guard_read, 0 };

// /dev/guard/blind: seconds since the last blind heat ("none": none yet);
// the resume writes it back after a power cut (dev/resume.cpp).
static int blind_read(char *buf, int len)
{
    if (!have_blind) return snprintf(buf, len, "none\n");
    return snprintf(buf, len, "%lu\n", (unsigned long)((to_ms_since_boot(get_absolute_time()) - last_blind_ms) / 1000));
}
static int blind_write(const char *buf, int len)
{
    char tmp[16];
    int n = len < (int)sizeof(tmp) - 1 ? len : (int)sizeof(tmp) - 1;
    memcpy(tmp, buf, n);
    tmp[n] = '\0';
    char *end;
    long s = strtol(tmp, &end, 10);
    if (end == tmp || s < 0) return -1;
    uint64_t now = to_ms_since_boot(get_absolute_time());
    last_blind_ms = now - (uint64_t)s * 1000;   // may lie before boot: unsigned wrap, the
    have_blind = true;                           // differences above still come out right
    return len;
}
static const device_t dev_guard_blind = { "/dev/guard/blind", 0, 0, blind_read, blind_write };

// /dev/guard/under: "on" while the skin is 0.5 C or more under the setpoint
// (until 0.3 C), with LOW's quiet rules: auto with a trusted reading, the
// warm-up reached, not in the coast, the setpoint steady 10 min. ledwire
// blinks the big display on it; LOW itself no longer sounds (2026-12-10).
static int under_read(char *buf, int len) { return snprintf(buf, len, under ? "on\n" : "off\n"); }
static const device_t dev_guard_under = { "/dev/guard/under", 0, 0, under_read, 0 };

void dev_guard_register(void)
{
    snprintf(why, sizeof(why), "starting");
    fs_register(&dev_guard);
    fs_register(&dev_guard_blind);
    fs_register(&dev_guard_under);
    task_register("guard", guard_task, GUARD_MS);
}
