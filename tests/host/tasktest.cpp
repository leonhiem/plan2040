// tests/host/tasktest.cpp — the scheduler's timing (kernel/task.cpp) and
// /dev/sysstat, /dev/tasks (dev/sysstat.cpp), 2026-12-03. Tasks whose calls
// take a known time on the fake clock.
#include <stdint.h>
uint64_t fake_now = 0;
#include "kernel/task.h"
#include "kernel/fs.h"
#include "9p/p9.h"
#include <cstdio>
#include <cstring>

static int fails = 0;
#define CHECK(c) do{ if(!(c)){ printf("FAIL line %d: %s\n",__LINE__,#c); fails++; } }while(0)

// What /dev/sysstat asks the rest of the system, faked.
bool job_exists(int id) { return id == 1 || id == 3; }
bool link_started(int l) { return l == LINK_EIA; }
const char *link_name(int l) { return l == LINK_EIA ? "/dev/eia0" : "/dev/usb9p"; }
int srv_serving(int l) { return l == LINK_EIA ? SRV_RW : SRV_OFF; }
bool mnt_import_state(int l, const char **p, bool *up) { if (l != LINK_EIA) return false; *p = "/n/beta"; *up = true; return true; }
void dev_sysstat_register(void);

static uint32_t slow_cost = 300;                 // us per call of "slow"
static void quick(void) { fake_now += 50; }
static void slow(void)  { fake_now += slow_cost; }
static void shell(void) { fake_now += 100; }

static void run_for(uint32_t ms) { uint64_t end = fake_now + (uint64_t)ms * 1000; while (fake_now < end) { task_run(); fake_now += 100; } }
static char got[600];
static void cat(const char *p) { int fd = fs_open(p); int n = fs_read(fd, got, sizeof got - 1); fs_close(fd); got[n > 0 ? n : 0] = 0; }

int main()
{
    task_register("quick", quick, 1);
    task_register("slow", slow, 10);
    task_register("shell", shell, 30);
    dev_sysstat_register();
    run_for(3000);
    task_info_t ti;
    for (int i = 0; task_stat(i, &ti); i++) printf("%s: period %lu runs %lu max %lu\n", ti.name, (unsigned long)ti.period_ms, (unsigned long)ti.runs, (unsigned long)ti.max_us);
    CHECK(task_stat(1, &ti) && ti.max_us == 300 && ti.runs > 250);
    CHECK(!task_stat(3, &ti));
    printf("busy %d%%\n", task_busy_percent());
    CHECK(task_busy_percent() > 5 && task_busy_percent() < 60);
    const char *who; uint32_t us = task_slowest(&who);
    printf("slowest %lu us %s\n", (unsigned long)us, who); CHECK(us == 300 && !strcmp(who, "slow"));

    printf("-- one slow call of 4 ms: seen, then forgotten after 10-20 s\n");
    slow_cost = 4000; run_for(10); slow_cost = 300;
    us = task_slowest(&who); printf("slowest %lu us %s\n", (unsigned long)us, who); CHECK(us == 4000);
    run_for(12000);
    us = task_slowest(&who); printf("after 12 s: slowest %lu us\n", (unsigned long)us); CHECK(us == 4000);   // the last window still has it
    run_for(10000);
    us = task_slowest(&who); printf("after 22 s: slowest %lu us\n", (unsigned long)us); CHECK(us == 300);
    CHECK(task_stat(1, &ti) && ti.max_us == 4000);   // /dev/tasks keeps it since boot

    printf("-- the files\n");
    cat("/dev/sysstat"); printf("%s", got);
    CHECK(strstr(got, "jobs 2 20\n") && strstr(got, "slowest 300 slow\n") && strstr(got, "links eia0\n") && strstr(got, "import /n/beta up\n"));
    cat("/dev/tasks"); printf("%s", got);
    CHECK(strstr(got, "slow       10 ms") && strstr(got, "max 4000 us"));

    printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
