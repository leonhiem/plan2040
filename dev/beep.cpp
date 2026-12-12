/**
 * dev/beep.cpp — /dev/beep: the buzzer (GPIO0), 2026-12-12
 *
 *   echo 2 > /dev/beep      two short beeps (1-9), then quiet
 *   echo on > /dev/beep     sounding until
 *   echo off > /dev/beep    quiet
 *   cat /dev/beep           on, off, or "beeping" while the beeps last
 *
 * The buzzer is an active one (one fixed tone): the pin switches it on
 * and off, that's all. A beep is 150 ms on, 150 ms off, timed by a
 * small task every 50 ms, so the write returns at once and nothing
 * waits on it (cal -r beeps from cron: Leon's rule 1).
 */
#include "board.h"
#include "kernel/fs.h"
#include "kernel/task.h"
#include "kernel/errstr.h"
#include "hardware/gpio.h"
#include <cstdio>
#include <cstring>

#define STEP_MS 50
#define ON_STEPS 3          // 150 ms on, then 150 ms off

static int steps, step;     // the beeps' steps (beeps x 2 x ON_STEPS), and how far: 0 while none

static void beep_task(void)
{
    if (!steps) return;
    if (++step >= steps) { steps = 0; gpio_put(PIN_BUZZER, 0); return; }
    gpio_put(PIN_BUZZER, (step / ON_STEPS) % 2 == 0);   // on, off, on, off...
}

static int beep_read(char *buf, int len)
{
    if (steps > 0) return snprintf(buf, len, "beeping\n");
    return snprintf(buf, len, gpio_get(PIN_BUZZER) ? "on\n" : "off\n");
}

static int beep_write(const char *buf, int len)
{
    char w[8];
    int n = len < (int)sizeof(w) - 1 ? len : (int)sizeof(w) - 1;
    memcpy(w, buf, n);
    while (n > 0 && (w[n - 1] == '\n' || w[n - 1] == ' ')) n--;
    w[n] = '\0';
    if (!strcmp(w, "on")) { steps = 0; gpio_put(PIN_BUZZER, 1); return len; }
    if (!strcmp(w, "off")) { steps = 0; gpio_put(PIN_BUZZER, 0); return len; }
    if (n == 1 && w[0] >= '1' && w[0] <= '9') {
        steps = (w[0] - '0') * 2 * ON_STEPS;
        step = 0;
        gpio_put(PIN_BUZZER, 1);                   // the first beep starts now
        return len;
    }
    werrstr("'%s': on, off, or a number of beeps (1-9)", w);
    return -1;
}

static const device_t dev_beep = {
    "/dev/beep", 0, 0, beep_read, beep_write, 0,
    "read: on, off or beeping; write: on, off, or 1-9 (that many short\nbeeps). The buzzer (GPIO0)",
};

void dev_beep_register(void)
{
    gpio_init(PIN_BUZZER);
    gpio_set_dir(PIN_BUZZER, GPIO_OUT);
    gpio_put(PIN_BUZZER, 0);
    fs_register(&dev_beep);
    task_register("beep", beep_task, STEP_MS);
}
