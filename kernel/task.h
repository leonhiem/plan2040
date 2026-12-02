/**
 * kernel/task.h — plan2040 minimal cooperative task scheduler
 *
 * This is the seed of the reusable "OS" part of plan2040 (picoos then): a fixed table of
 * named, periodic, run-to-completion tasks, dispatched from a single loop
 * on one core. No preemption, no per-task stacks, no blocking — a task
 * function must do its work and return quickly, same discipline as the
 * hand-rolled scheduling loop this replaces.
 *
 * Deliberately tiny. The intent is to grow this file (or add siblings next
 * to it, e.g. a future chan.h) as plan2040 grows toward real processes and
 * message passing — not to design that in up front.
 */
#pragma once

#include <stdint.h>

typedef void (*task_fn_t)(void);

/* Register a periodic task. fn is called by task_run() once every
 * period_ms, best-effort (no guarantee of exact timing — this is
 * cooperative, not real-time). Safe to call only before the scheduler
 * loop starts; there is no task_unregister() yet. */
void task_register(const char *name, task_fn_t fn, uint32_t period_ms);

/* Call repeatedly from main()'s loop. Runs any task whose period has
 * elapsed since its last run, then returns — never blocks. */
void task_run(void);

/* Reset a named task's deadline, as if it had just run. Lets one task
 * explicitly postpone another — e.g. suppressing a check right after a
 * state transition it knows would otherwise trigger a false positive.
 * Returns false if no task with that name is registered. */
bool task_postpone(const char *name, uint32_t period_ms);

/* Make a named task due now: it runs at the scheduler's next pass, not
 * in the middle of whatever called this. (2026-12-02, for /proc: a
 * job started over 9P by `cpu` runs within a pass instead of waiting
 * up to its period.) False if no task with that name is registered. */
bool task_wake(const char *name);

/* How busy the board is (2026-12-03, /dev/sysstat, /dev/tasks): every
 * task call is timed. */
typedef struct {
    const char *name;
    uint32_t period_ms;
    uint32_t runs;      // calls since boot
    uint32_t max_us;    // its longest call since boot
} task_info_t;
bool task_stat(int i, task_info_t *info);      // the i-th task, false past the end
int  task_busy_percent(void);                  // % of the last second spent in tasks
uint32_t task_slowest(const char **name);      // the longest call in the last 10-20 s (us), and whose
