// tests/pc/fakeboard.cpp — a board "alpha" on the PC, for the PC-side tests
// (2026-12-04). The real link loop (9p/link.cpp), server, client and cpu
// program; its two ports are file descriptors (pseudo-terminals): USB to
// tools/p9pc, the UART to a fake beta (or none).
//
//   fakeboard <seconds> <usb fd> <uart fd or -1> [action ...]
//
// Actions, done in order before it serves for the rest of the time:
//   serve-usb  serve-eia             serve /dev/usb9p, /dev/eia0
//   import-eia                       import /dev/eia0 (named by the other side)
//   import-usb                       import /dev/usb9p /n/pc
//   cat:<path>                       print a file
//   cpu:<words>                      run the cpu program (cpu:pc date)
//   bible:<words>                    run the bible program (bible:-s liefde)
//   cp:<from>:<to>                   copy a file
//   ls:<dir>                         list a directory
// Every result is a line on stdout: "<action> -> <result>".
#include <stdint.h>
uint64_t fake_now = 0;
#include "9p/p9.h"
#include "kernel/fs.h"
#include "kernel/prog.h"
#include "kernel/task.h"
#include "kernel/errstr.h"
#include "fs/framfs.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>

static int usbfd = -1, eiafd = -1;
static void clock_now() { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); fake_now = (uint64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000; }

// The ports, as drivers/eia and drivers/usbdev offer them to 9p/link.cpp.
int eia_read(char *b, int n) { clock_now(); if (eiafd < 0) return 0; int r = read(eiafd, b, n); return r < 0 ? 0 : r; }
int eia_write(const char *b, int n) { return eiafd < 0 ? -1 : (int)write(eiafd, b, n); }
void eia_claim(const char *) {}
extern "C" int usbdev_9p_read(char *b, int n) { clock_now(); int r = read(usbfd, b, n); return r < 0 ? 0 : r; }
extern "C" int usbdev_9p_write(const char *b, int n, int *sent) { *sent = (int)write(usbfd, b, n); return *sent; }

void task_register(const char *, task_fn_t, uint32_t) {}
int sysname_get(char *b, int n) { return snprintf(b, n, "alpha"); }
static int name_read(char *b, int n) { return snprintf(b, n, "alpha\n"); }
static char lamp[8] = "off\n";
static int lamp_read(char *b, int n) { return snprintf(b, n, "%s", lamp); }
static int lamp_write(const char *b, int n) { snprintf(lamp, sizeof lamp, "%.*s", n, b); return n; }
static const device_t d_name = {"/dev/sysname", 0, 0, name_read, 0};
static const device_t d_lamp = {"/dev/lamp", 0, 0, lamp_read, lamp_write};
void dev_fram_register(void);
void prog_cpu_register(void);
void prog_bible_register(void);

static void act(const char *a)
{
    char msg[300];
    if (!strcmp(a, "serve-usb")) { printf("%s -> %d\n", a, srv_serve(LINK_USB, SRV_RW)); return; }
    if (!strcmp(a, "serve-eia")) { printf("%s -> %d\n", a, srv_serve(LINK_EIA, SRV_RW)); return; }
    if (!strcmp(a, "import-eia")) { int r = mnt_import(LINK_EIA, 0, msg, sizeof msg); printf("%s -> %d %s", a, r, msg); if (r < 0) printf("\n"); return; }
    if (!strcmp(a, "import-usb")) { int r = mnt_import(LINK_USB, "/n/pc", msg, sizeof msg); printf("%s -> %d %s", a, r, msg); if (r < 0) printf("\n"); return; }
    if (!strncmp(a, "cat:", 4)) {
        char b[1100]; int fd = fs_open(a + 4); int n = fd < 0 ? -1 : fs_read(fd, b, sizeof b - 1); if (fd >= 0) fs_close(fd);
        if (n < 0) printf("%s -> error: %s\n", a, errstr()); else { b[n] = 0; printf("%s -> %s%s", a, b, n && b[n - 1] == '\n' ? "" : "\n"); }
        return;
    }
    if (!strncmp(a, "cpu:", 4) || !strncmp(a, "bible:", 6)) {
        bool cpu = a[0] == 'c';
        static char buf[200]; snprintf(buf, sizeof buf, "%s", a + (cpu ? 4 : 6));
        char *argv[16]; int argc = 0;
        for (char *p = strtok(buf, " "); p && argc < 16; p = strtok(0, " ")) argv[argc++] = p;
        static char out[4096];
        int n = prog_find(cpu ? "cpu" : "bible")->run("", 0, argc, argv, out, sizeof out);
        if (n < 0) printf("%s -> error: %s\n", a, errstr()); else printf("%s -> %.*s%s", a, n, out, n && out[n - 1] == '\n' ? "" : "\n");
        return;
    }
    if (!strncmp(a, "cp:", 3)) {
        char from[64], *to; snprintf(from, sizeof from, "%s", a + 3); to = strchr(from, ':'); *to++ = 0;
        char b[1100]; int fd = fs_open(from); int n = fd < 0 ? -1 : fs_read(fd, b, sizeof b); if (fd >= 0) fs_close(fd);
        int w = -1; if (n >= 0) { fd = fs_open(to, FS_CREATE); w = fd < 0 ? -1 : fs_write(fd, b, n); if (fd >= 0) fs_close(fd); }
        if (w < 0) printf("%s -> error: %s\n", a, errstr()); else printf("%s -> %d\n", a, w);
        return;
    }
    if (!strncmp(a, "ls:", 3)) {
        char name[40]; int size; printf("%s ->", a);
        for (int i = 0; fs_list(a + 3, i, name, sizeof name, &size) == 0; i++) printf(" %s", name);
        printf("\n");
        return;
    }
    printf("%s -> unknown action\n", a);
}

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: fakeboard <seconds> <usb fd> <uart fd or -1> [action ...]\n"); return 2; }
    int seconds = atoi(argv[1]);
    usbfd = atoi(argv[2]);
    eiafd = atoi(argv[3]);
    fcntl(usbfd, F_SETFL, O_NONBLOCK);
    if (eiafd >= 0) fcntl(eiafd, F_SETFL, O_NONBLOCK);
    clock_now();
    fs_register(&d_name); fs_register(&d_lamp);
    dev_fram_register(); framfs_mkfs(); framfs_mount();
    int fd = fs_open("/fram/boot", FS_CREATE); fs_write(fd, "date\nserve\n", 11); fs_close(fd);
    prog_cpu_register();
    prog_bible_register();
    if (!link_start(LINK_USB)) { printf("no USB link\n"); return 1; }
    for (int i = 4; i < argc; i++) { act(argv[i]); fflush(stdout); }
    uint64_t end = fake_now + (uint64_t)seconds * 1000000;
    while (fake_now < end) { link_poll(); mnt_tick(); usleep(500); clock_now(); }
    char s[400]; mnt_status(s, sizeof s); printf("status -> %s", s);
    printf("dropped -> eia %lu usb %lu\n", (unsigned long)link_dropped(LINK_EIA), (unsigned long)link_dropped(LINK_USB));
    return 0;
}
