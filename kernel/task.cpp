#include "task.h"
#include "pico/time.h"
#include <cstdio>
#include <cstring>

#ifndef TASK_MAX  // the config (configs/<name>.cmake) may set it
#define TASK_MAX 32 // 2026-08-21: bumped from 8 -- shell+tpo (2) plus
                    // MAX_JOBS job slots (kernel/jobs.h, then 12) already needs
                    // 14; given real headroom rather than sized to
                    // match, same lesson as fs.h/prog.h's caps this
                    // session.
                    // 2026-08-21: bumped again, 24 -> 32, alongside
                    // MAX_JOBS growing to 20 (shell+tpo+20 = 22, too
                    // close to 24 for comfort).
#endif

typedef struct {
    const char *name;
    task_fn_t   fn;
    uint32_t    period_ms;
    absolute_time_t next_run;
    uint32_t    runs;          // calls since boot
    uint32_t    max_us;        // its longest call since boot
} task_t;

static task_t tasks[TASK_MAX];
static int task_count = 0;

// How busy (2026-12-03, /dev/sysstat and /dev/tasks): every call is timed
// (two clock reads, about a microsecond). Once a second the share of it
// spent in tasks is kept as busy_pct; the longest single call is kept per
// 10 s window, the last finished window and the current one.
#define SLOW_WINDOW_US 10000000ull
static uint64_t sec_start, busy_us;
static int      busy_pct;
static uint64_t win_start;
static uint32_t slow_now_us, slow_last_us;
static const char *slow_now_name, *slow_last_name;

void task_register(const char *name, task_fn_t fn, uint32_t period_ms)
{
    if (task_count >= TASK_MAX) {
        // Loud on purpose -- kernel/fs.h's fs_register() and
        // kernel/prog.h's prog_register() both had this exact silent-
        // return TODO before being fixed the same way; this is that
        // same fix applied here before it caused the same bug a third
        // time (it was about to: MAX_JOBS's growth would have silently
        // dropped job slots past the old TASK_MAX=8 with zero trace).
        printf("task_register: table full (%d), dropped %s\n", TASK_MAX, name);
        return;
    }

    tasks[task_count].name      = name;
    tasks[task_count].fn        = fn;
    tasks[task_count].period_ms = period_ms;
    tasks[task_count].next_run  = make_timeout_time_ms(period_ms);
    task_count++;
}

void task_run(void)
{
    for (int i = 0; i < task_count; i++) {
        if (absolute_time_diff_us(get_absolute_time(), tasks[i].next_run) < 0) {
            tasks[i].next_run = make_timeout_time_ms(tasks[i].period_ms);
            uint64_t t0 = to_us_since_boot(get_absolute_time());
            tasks[i].fn();
            uint32_t d = (uint32_t)(to_us_since_boot(get_absolute_time()) - t0);
            tasks[i].runs++;
            if (d > tasks[i].max_us) tasks[i].max_us = d;
            if (d > slow_now_us) { slow_now_us = d; slow_now_name = tasks[i].name; }
            busy_us += d;
        }
    }
    uint64_t now = to_us_since_boot(get_absolute_time());
    if (now - sec_start >= 1000000ull) {
        busy_pct = (int)(busy_us * 100 / (now - sec_start));
        if (busy_pct > 100) busy_pct = 100;
        busy_us = 0;
        sec_start = now;
    }
    if (now - win_start >= SLOW_WINDOW_US) {
        slow_last_us = slow_now_us;
        slow_last_name = slow_now_name;
        slow_now_us = 0;
        slow_now_name = 0;
        win_start = now;
    }
}

int task_busy_percent(void)
{
    return busy_pct;
}

uint32_t task_slowest(const char **name)
{
    bool now = slow_now_us >= slow_last_us;
    if (name) *name = now ? slow_now_name : slow_last_name;
    return now ? slow_now_us : slow_last_us;
}

bool task_stat(int i, task_info_t *info)
{
    if (i < 0 || i >= task_count) return false;
    info->name = tasks[i].name;
    info->period_ms = tasks[i].period_ms;
    info->runs = tasks[i].runs;
    info->max_us = tasks[i].max_us;
    return true;
}

bool task_wake(const char *name)
{
    for (int i = 0; i < task_count; i++) {
        if (strcmp(tasks[i].name, name) == 0) {
            tasks[i].next_run = get_absolute_time();
            return true;
        }
    }
    return false;
}

bool task_postpone(const char *name, uint32_t period_ms)
{
    for (int i = 0; i < task_count; i++) {
        if (strcmp(tasks[i].name, name) == 0) {
            tasks[i].next_run = make_timeout_time_ms(period_ms);
            return true;
        }
    }
    return false;
}
