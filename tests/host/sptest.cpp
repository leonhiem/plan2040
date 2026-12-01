// sptest: /dev/setpoint's range, 30.0-37.0 C (the minimum 30.0 since
// 2026-11-26; the maximum 37.0 since 2026-12-01, users: the 3 s hold of
// UP that allowed up to 39.0 is gone). UP as `adjust` does it, repeating
// every 150 ms while held. Then the real `adjust` with the boot script's
// stops (0,.2,.4,.5,.6,.8: at most 0.2 C a step, 36.5 reachable), UP and
// DOWN, also from a value between stops. The real dev/setpoint.cpp,
// prog/adjust.cpp and the kernel's files, a fake clock.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <stdint.h>
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include "kernel/prog.h"
#include "drivers/buttons.h"

uint64_t fake_now;
int fake_gpio[30];
void (*fake_gpio_hook)(unsigned, int);
void dev_setpoint_register(void);
void prog_adjust_register(void);
volatile bool button[BUTTON_COUNT];
volatile uint32_t button_presses[BUTTON_COUNT];
static int gate_read(char *b, int len) { return snprintf(b, len, "on\n"); }   // auto: the setpoint
static const device_t dev_gate = { "/dev/gate", 0, 0, gate_read, 0 };
// One UP or DOWN as the button does it, through adjust as the boot script runs it.
static void adjust(int button_idx)
{
    static char a0[] = "/dev/gate", a1[] = "/dev/setpoint", a2[] = "/dev/percent", a3[] = "0,.2,.4,.5,.6,.8", a4[] = "5";
    char *argv[] = { a0, a1, a2, a3, a4 };
    char out[64];
    button[button_idx] = true;
    prog_find("adjust")->run("", 0, 5, argv, out, sizeof(out));
    fake_now += 6000000;                       // presses 6 s apart: each its own edit
}

static float get(const char *p) { char b[16]; int fd = fs_open(p); int n = fs_read(fd, b, 15); fs_close(fd); b[n < 0 ? 0 : n] = 0; return strtof(b, 0); }
static void put(const char *p, const char *v) { int fd = fs_open(p); fs_write(fd, v, strlen(v)); fs_close(fd); }
// UP as adjust does it: read, add 0.1, write, every `ms` milliseconds.
static void up(int times, int ms)
{
    for (int i = 0; i < times; i++) {
        char b[16]; snprintf(b, sizeof b, "%.2f", get("/dev/setpoint") + 0.1f);
        put("/dev/setpoint", b);
        fake_now += (uint64_t)ms * 1000;
    }
}
static void show(const char *what) { printf("%-48s setpoint %.1f\n", what, get("/dev/setpoint")); }

int main()
{
    dev_setpoint_register();
    show("power-up");
    put("/dev/setpoint", "25"); show("echo 25 > /dev/setpoint");
    put("/dev/setpoint", "36"); show("echo 36 > /dev/setpoint");
    up(5, 1000);  show("UP pressed 5 times, 1 s apart");
    up(10, 1000); show("UP pressed 10 more times: stops at the maximum");
    up(40, 150);  show("UP held 6 s at the maximum");
    put("/dev/setpoint", "38.5"); show("echo 38.5 > /dev/setpoint");
    put("/dev/setpoint", "36.9"); show("echo 36.9 > /dev/setpoint");

    prog_adjust_register();
    fs_register(&dev_gate);
    printf("\nadjust ... 0,.2,.4,.5,.6,.8 5 (the boot script's setpoint stops)\n");
    put("/dev/setpoint", "35"); show("echo 35 > /dev/setpoint");
    for (int i = 0; i < 7; i++) { adjust(BUTTON_UP); show("UP"); }
    for (int i = 0; i < 3; i++) { adjust(BUTTON_DOWN); show("DOWN"); }
    put("/dev/setpoint", "36.3"); show("echo 36.3 > /dev/setpoint (between stops)");
    adjust(BUTTON_UP); show("UP");
    put("/dev/setpoint", "36.3");
    adjust(BUTTON_DOWN); show("DOWN from 36.3");
    put("/dev/setpoint", "36.8");
    for (int i = 0; i < 3; i++) { adjust(BUTTON_UP); show("UP from 36.8, to the maximum"); }
    return 0;
}
