/**
 * dev/sysstat.cpp — /dev/sysstat and /dev/tasks: how busy this board is
 * (2026-12-03)
 *
 *   alpha% cat /dev/sysstat
 *   jobs 3 20            job slots in use, of (kernel/jobs.h)
 *   uptime 3605          seconds
 *   busy 12              % of the last second spent in tasks
 *   slowest 4100 9p      us, the longest single task call in the last
 *                        10-20 s, and which task (us, not ms: most
 *                        calls take well under a millisecond)
 *   links eia0 usb9p     9P links being served
 *   import /n/beta up    each import, up or down
 *   fram 6656 7104       bytes free, of
 *
 *   alpha% cat /dev/tasks
 *   shell     30 ms  runs 120034  max 2100 us
 *   ...                  every scheduler task since boot: its period, how
 *                        often it ran, its longest call
 *
 * Plan 9's /dev/sysstat is a row of numbers per CPU for its stats program;
 * this one is one item per line, the name first, so `grep busy` picks a
 * line and a person reads it as it is. A supervisor reads it from every
 * board (/n/<board>/dev/sysstat, plan2040_ideas IDEAS.md section 3), the
 * PC serves its own (tools/p9pc). busy, slowest and /dev/tasks are the
 * measurement the scheduler note asked for before any thread work
 * (IDEAS.md section 4): which task holds the board up, and how long.
 */
#include "kernel/fs.h"
#include "kernel/task.h"
#include "kernel/jobs.h"
#include "9p/p9.h"
#include "pico/time.h"
#include <cstdio>

static int add(char *buf, int len, int n, int m)
{
    if (m < 0) return n;
    n += m;
    return n < len ? n : len;
}

static int sysstat_read(char *buf, int len)
{
    int used = 0;
    for (int id = 1; id <= MAX_JOBS; id++) used += job_exists(id);
    int n = 0;
    n = add(buf, len, n, snprintf(buf + n, len - n, "jobs %d %d\n", used, MAX_JOBS));
    n = add(buf, len, n, snprintf(buf + n, len - n, "uptime %lu\n",
                                  (unsigned long)(to_ms_since_boot(get_absolute_time()) / 1000)));
    n = add(buf, len, n, snprintf(buf + n, len - n, "busy %d\n", task_busy_percent()));
    const char *who = 0;
    uint32_t us = task_slowest(&who);
    n = add(buf, len, n, snprintf(buf + n, len - n, "slowest %lu %s\n",
                                  (unsigned long)us, who ? who : "-"));
    n = add(buf, len, n, snprintf(buf + n, len - n, "links"));
    bool any = false;
    for (int l = 0; l < NLINK; l++)
        if (link_started(l) && srv_serving(l) != SRV_OFF) {
            n = add(buf, len, n, snprintf(buf + n, len - n, " %s", link_name(l) + 5));   // "eia0"
            any = true;
        }
    n = add(buf, len, n, snprintf(buf + n, len - n, any ? "\n" : " none\n"));
    for (int l = 0; l < NLINK; l++) {
        const char *prefix;
        bool up;
        if (mnt_import_state(l, &prefix, &up))
            n = add(buf, len, n, snprintf(buf + n, len - n, "import %s %s\n", prefix, up ? "up" : "down"));
    }
    int f, t;
    if (fs_df("/fram", &f, &t) == 0)
        n = add(buf, len, n, snprintf(buf + n, len - n, "fram %d %d\n", f, t));
    return n;
}

static int tasks_read(char *buf, int len)
{
    int n = 0;
    task_info_t ti;
    for (int i = 0; task_stat(i, &ti) && n < len; i++)
        n = add(buf, len, n, snprintf(buf + n, len - n, "%-8s %4lu ms  runs %lu  max %lu us\n",
                                      ti.name, (unsigned long)ti.period_ms,
                                      (unsigned long)ti.runs, (unsigned long)ti.max_us));
    return n;
}

static const device_t dev_sysstat = {"/dev/sysstat", 0, 0, sysstat_read, 0, 0, "read: how busy the board is: jobs, uptime, busy %, the slowest task call,\n9P links and imports, FRAM space. Per task: /dev/tasks"};
static const device_t dev_tasks   = {"/dev/tasks", 0, 0, tasks_read, 0, 0, "read: each task: its interval, how often it ran, its longest call (us)"};

void dev_sysstat_register(void)
{
    fs_register(&dev_sysstat);
    fs_register(&dev_tasks);
}
