/**
 * apps/babywarmer/warmup.h — the warm-up's numbers, shared by the control
 * (prog/warmer.cpp) and the guard (dev/guard.cpp)
 *
 * The guard keeps its own idea of the warm-up on purpose: it must not
 * trust what a job says (/dev/state), and warmer is a job. Both read
 * these numbers from here, so the two can't drift apart.
 */
#pragma once

#define WARMUP_POWER   80.0f   // boost: 40 % was too little, 100 % overshot (the field
                               // warmer); 100 % is still to try, from a logged warm-up
#define WARMUP_EXIT_C  3.0f    // boost until the skin is within this of the setpoint
#define WARMUP_COAST_S 45      // then 0 % this long, so the heat stored in the mattress
                               // shows; the guard judges no drop meanwhile (as the field
                               // warmer: its drop checks ran in the PID phase only)

// The rod warm-up (Leon, 2026-12-21): a heater that hasn't heated for
// ROD_COLD_S (the SSR not on; /dev/heater/off, kept across a power cut by
// the resume) has a cold rod. When heating starts in auto (warmer's "rod"
// state, before boost or the PID) or in safe (the guard's own power), it
// first gets WARMUP_POWER for ROD_S: just to warm the rod itself.
#define ROD_COLD_S     300
#define ROD_S          60
