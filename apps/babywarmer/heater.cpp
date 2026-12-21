/**
 * apps/babywarmer/heater.cpp — the heater output (heater.h): the power asked,
 * the guard's say over it, and tpo_apply() switching the SSR
 */
#include "heater.h"
#include "warmup.h"
#include "board.h"
#include "hardware/pwm.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"

static bool ssr_on = false;                 // what tpo_apply() last drove
static absolute_time_t ssr_since;           // ... since when

bool heater_ssr(uint32_t *ms_in_state)
{
    if (ms_in_state) *ms_in_state = (uint32_t)(absolute_time_diff_us(ssr_since, get_absolute_time()) / 1000);
    return ssr_on;
}

static bool     heated;                     // the SSR was on since boot (or the resume said when)
static uint64_t heated_ms;                  // ... last, ms since boot (may lie before boot)

bool heater_off_s(uint32_t *s)
{
    if (!heated) return false;
    if (s) *s = (uint32_t)((to_ms_since_boot(get_absolute_time()) - heated_ms) / 1000);
    return true;
}

static bool     rod_on;                     // a rod warm-up started ...
static uint64_t rod_until_ms;               // ... and runs until then

bool heater_rod(bool start, uint32_t *left_s)
{
    uint64_t now = to_ms_since_boot(get_absolute_time());
    if (rod_on && now >= rod_until_ms) rod_on = false;
    if (!rod_on && start) {
        uint32_t off;
        if (!heater_off_s(&off) || off >= ROD_COLD_S) {
            rod_on = true;
            rod_until_ms = now + ROD_S * 1000;
        }
    }
    if (rod_on && left_s) *left_s = (uint32_t)((rod_until_ms - now + 999) / 1000);
    return rod_on;
}

void heater_set_off_s(uint32_t s)
{
    heated_ms = to_ms_since_boot(get_absolute_time()) - (uint64_t)s * 1000;   // unsigned wrap is fine:
    heated = true;                                                            // only differences are used
}

void heater_pwm_init(void)
{
    // board_pins_init() held the pin low as a plain output until now.
    gpio_set_function(PIN_SSR_BARGRPH, GPIO_FUNC_PWM);

    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv_int(&config, 1); // fastest divider available
    pwm_config_set_wrap(&config, PWM_WRAP_VAL); // ~3kHz
    pwm_init(PWM_SLICE_NUM, &config, true);

    pwm_set_chan_level(PWM_SLICE_NUM, PWM_CHAN_A, 0);
    pwm_set_enabled(PWM_SLICE_NUM, true);
}

static float heaterpower = 0.0f; // 0-100; set via heater_set_power(): what the jobs ask
static absolute_time_t asked_at; // when it was last set

// The guard's say (dev/guard.cpp): a cap on what the jobs ask, or a power
// of its own. Starts as "no cap".
static int   guard_how   = HEATER_GUARD_CAP;
static float guard_value = 100.0f;

void heater_set_power(float pct)
{
    if (pct < 0.0f)   pct = 0.0f;
    if (pct > 100.0f) pct = 100.0f;
    heaterpower = pct;
    asked_at = get_absolute_time();
}

void heater_guard(int how, float value)
{
    if (value < 0.0f)   value = 0.0f;
    if (value > 100.0f) value = 100.0f;
    guard_how = how;
    guard_value = value;
}

bool heater_guard_get(float *value)
{
    if (value) *value = guard_value;
    return guard_how == HEATER_GUARD_SET;
}

float heater_asked(void)
{
    return heaterpower;
}

uint32_t heater_ms_since_asked(void)
{
    return (uint32_t)(absolute_time_diff_us(asked_at, get_absolute_time()) / 1000);
}

// What reaches the SSR: the jobs' power within the guard's cap, or the
// guard's own power.
float heater_get_power(void)
{
    if (guard_how == HEATER_GUARD_SET) return guard_value;
    return heaterpower < guard_value ? heaterpower : guard_value;
}

/* ═══════════════════════════════════════════════════
   tpo_apply()
   Time-Proportional Output — call once per TICK_MS.
   Converts heaterpower (0–100) to SSR on/off pattern
   over a TPO_PERIOD_MS window.
   ═══════════════════════════════════════════════════ */
void tpo_apply(void)
{
    static int tick = 0;

    float power = heater_get_power();     // plan2040: the guard's decision applied
    int on_ticks = (int)((power / 100.0f) * TPO_TICKS + 0.5f);
    bool on = tick < on_ticks;
    if (on != ssr_on) { ssr_on = on; ssr_since = get_absolute_time(); }
    if (on) { heated = true; heated_ms = to_ms_since_boot(get_absolute_time()); }
    gpio_put(PIN_SSR, on ? 1 : 0);
    if (++tick >= TPO_TICKS) tick = 0;

    // update PWM bargraph display
    float hp = power * (float)PWM_WRAP_VAL / 100.0;
    pwm_set_chan_level(PWM_SLICE_NUM, PWM_CHAN_A, (uint16_t)(hp));
}
