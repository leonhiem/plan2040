/**
 * apps/babywarmer/hot.h — when a skin above the setpoint is "hot", shared
 * by the guard (dev/guard.cpp, the HIGH alarm) and tftwire (prog/tftwire.cpp,
 * the HOT picture), so the two can't drift apart
 *
 * Above the setpoint but at or below HOT_MIN_C isn't dangerous (Leon,
 * 2026-12-09): no HIGH alarm (no beeps, no HIGH LED) and no HOT picture,
 * however far above a low setpoint. The big display still blinks from
 * 0.5 C above the setpoint (ledwire). Back below HOT_MIN_C - HOT_HYST_C
 * the two clear, so a reading on the border doesn't flicker.
 */
#pragma once

#define HOT_MIN_C   35.5f   // the skin must be above this for HIGH and HOT
#define HOT_HYST_C  0.2f    // ... and they clear below HOT_MIN_C - this

// Hot enough, given whether it was already (the hysteresis).
static inline bool skin_hot_enough(float skin, bool was)
{
    return skin > HOT_MIN_C || (was && skin > HOT_MIN_C - HOT_HYST_C);
}
