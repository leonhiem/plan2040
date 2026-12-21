/**
 * apps/babywarmer/heater.h — the heater output: time-proportional SSR
 * switching (TPO) and the PWM bargraph
 *
 * heater_set_power() takes 0-100 %; tpo_apply(), a kernel task every
 * TPO_INTERVAL_TIME ms (registered by dev/heater.cpp), turns it into SSR
 * on/off over a 15 s window and sets the bargraph, within the guard's say
 * (heater_guard()).
 */
#pragma once
#include <stdint.h>

#define TPO_PERIOD_MS     15000  // 15-second window
#define TICK_MS           100    // tick used by TPO_TICKS
#define TPO_TICKS         (TPO_PERIOD_MS / TICK_MS)   // = 150 ticks
#define TPO_INTERVAL_TIME 100    // 100 ms: how often tpo_apply() ticks

#define PWM_SLICE_NUM 0          // GPIO16 (PIN_SSR_BARGRPH) = PWM slice 0, channel A
#define PWM_WRAP_VAL  41666      // top; with clkdiv=1 -> 125e6/1/41667 = 3000.01 Hz (was 50Hz/0xFFFF)

void  heater_pwm_init(void);     // GPIO16 to PWM, level 0
void  tpo_apply(void);
void  heater_set_power(float pct); // what the jobs ask (/dev/heater), clamped to [0,100]
float heater_get_power(void);      // what's applied: within the guard's cap, or the guard's own

// The guard's say over the heater (dev/guard.cpp), applied by
// tpo_apply() at its next 100 ms tick, whatever any job writes:
#define HEATER_GUARD_CAP 0         // apply min(asked, value)
#define HEATER_GUARD_SET 1         // apply value itself (safe and none)
void  heater_guard(int how, float value);
bool  heater_guard_get(float *value);    // true = SET, false = CAP
float heater_asked(void);                // what the jobs last asked
uint32_t heater_ms_since_asked(void);    // ... how long ago (dead control: nobody asks)
// The SSR right now (on/off) and how long it has been so, in ms: the
// guard's current check judges only a settled state.
bool  heater_ssr(uint32_t *ms_in_state);
// Seconds since the heater last heated (the SSR on): false when it hasn't
// since boot and nobody said otherwise. The resume sets it after a power cut
// (/dev/heater/off). For the rod warm-up (warmup.h).
bool  heater_off_s(uint32_t *s);
void  heater_set_off_s(uint32_t s);
// The rod warm-up, one for whoever heats (warmer's "rod", the guard in
// safe): start true begins one if the rod is cold (heater_off_s, ROD_COLD_S)
// and none is running. True while one runs; *left_s the seconds to go.
bool  heater_rod(bool start, uint32_t *left_s);
