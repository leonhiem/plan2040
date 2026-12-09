/**
 * prog/cpu.cpp — cpu <board> <command line>: run it on another board
 *
 *   beta% cpu alpha cat /dev/sysname
 *   alpha
 *   beta% cpu alpha 'cat /dev/rtc | grep 2026'      the whole pipeline on alpha
 *   beta% cpu alpha cat /dev/rtc | grep 2026        grep here, on beta
 *   beta% cpu alpha 'toggle /dev/buttons/lamp /dev/lamp &'
 *   alpha: job 3                                    keeps running on alpha
 *   beta% cpu alpha jobs
 *   beta% cpu alpha kill 3
 *   beta% cpu alpha                                 typed alone (kernel/shell.cpp):
 *   (lines run on alpha; exit or Ctrl-D: back to beta)
 *   alpha% cat /dev/rtc | grep 2026                 each line, as typed, runs there
 *   alpha% exit
 *
 * Plan 9's cpu (Bell Labs) gives a shell on another machine. Here it is a
 * small program over files: the other board's job slots, served over 9P
 * as /n/<board>/proc (dev/proc.cpp, kernel/jobs.h). For one run it does
 * what can be typed by hand:
 *   1. read /n/alpha/proc/clone              a free slot, say 7
 *   2. write "run <line>" to .../7/ctl       (busy: retried for 1 s)
 *   3. read .../7/status until it's done     (at most 5 s)
 *   4. read .../7/out: that's cpu's output, so it can be piped
 *   5. write "kill" to .../7/ctl             the output buffer is free again
 * A failure says why, in words: `cpu: alpha: cat: /dev/nope: no such
 * device or file`. With a quoted `&` the line becomes a background job
 * there and cpu says its number; `jobs` and `kill` (shell builtins, which
 * /proc refuses) cpu does itself, over the same files.
 *
 * The words after the board are joined with spaces and parsed again on
 * the other board, as ssh does: quote what this board's shell would
 * take (|, >, &), and quote again inside for the other board:
 * cpu alpha 'echo "a  b"'.
 *
 * Not on its own board for a run-once job: cpu runs inside this shell's
 * pipeline and waits there, and the job would only run after it returns.
 * The other board's scheduler runs it while cpu waits. `&`, `jobs` and
 * `kill` work here too. While cpu waits, this board keeps answering 9P
 * (the other board may need our files), but its own jobs wait: see
 * plan2040_ideas/IDEAS.md, section 4.
 */
#include "prog/cpu.h"
#include "kernel/prog.h"
#include "kernel/fs.h"
#include "kernel/errstr.h"
#include "9p/p9.h"
#include "pico/time.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

#define CPU_WAIT_MS 5000   // a run-once job: done within this, or cpu says so
#define CPU_BUSY_MS 1000   // another board's run holds the output: retry this long
#define CPU_LINE    96     // the other shell's longest line (kernel/shell.cpp LINE_MAX)

static char board[16];
static char root[32];      // "/n/alpha/proc", or "/proc" for this board

// Wait, but keep answering 9P: the other board may be reading our files.
static void serve_for(uint32_t ms)
{
    absolute_time_t end = make_timeout_time_ms(ms);
    while (!time_reached(end))
        if (link_any_started()) link_poll();
}

// A short file, whole, without its last newline. -1: errstr says why.
static int get(const char *path, char *buf, int len)
{
    int fd = fs_open(path);
    if (fd < 0) return -1;
    int n = fs_read(fd, buf, len - 1);
    fs_close(fd);
    if (n < 0) return -1;
    while (n > 0 && buf[n - 1] == '\n') n--;
    buf[n] = '\0';
    return n;
}

static int put(const char *path, const char *text)
{
    int fd = fs_open(path, FS_CREATE);
    if (fd < 0) return -1;
    int n = fs_write(fd, text, strlen(text));
    fs_close(fd);
    return n < 0 ? -1 : 0;
}

// errstr as "alpha: <the other board's reason>": without the path the
// file layer put in front (/n/alpha/proc/7/ctl), which says nothing to
// someone who typed `cpu alpha ...`.
static void reason(void)
{
    char why[ERRMAX];
    const char *e = errstr();
    if (e[0] == '/') {
        const char *c = strstr(e, ": ");
        if (c) e = c + 2;
    }
    snprintf(why, sizeof(why), "%s", e[0] ? e : "failed");
    werrstr("%s: %s", board, why);
}

static void job_path(char *buf, int len, int id, const char *file)
{
    snprintf(buf, len, "%s/%d/%s", root, id, file);
}

static void kill_job(int id)
{
    char path[48];
    job_path(path, sizeof(path), id, "ctl");
    put(path, "kill\n");
}

// cpu <board> jobs: what `jobs` shows, for the other board's slots.
static int jobs(char *out, int outlen)
{
    int pos = 0;
    char name[FS_NAME_MAX], path[48], cmd[128], st[160];
    int size;
    for (int i = 0; fs_list(root, i, name, sizeof(name), &size) == 0; i++) {
        int id = atoi(name);
        if (id <= 0) continue;                               // clone
        job_path(path, sizeof(path), id, "cmd");
        if (get(path, cmd, sizeof(cmd)) < 0) continue;      // gone meanwhile
        job_path(path, sizeof(path), id, "status");
        if (get(path, st, sizeof(st)) < 0) continue;
        int avail = outlen - pos, n;
        if (!strcmp(st, "running"))
            n = snprintf(out + pos, avail, "[%d] %s\n", id, cmd);
        else if (!strncmp(st, "running, failing: ", 18))
            n = snprintf(out + pos, avail, "[%d] %s\n    failing: %s\n", id, cmd, st + 18);
        else
            n = snprintf(out + pos, avail, "[%d] %s%s(%s)\n", id, cmd, cmd[0] ? " " : "", st);
        if (n < 0 || n >= avail) break;
        pos += n;
    }
    if (pos == 0 && errstr()[0] && fs_list(root, 0, name, sizeof(name), &size) < 0) return -1;
    if (pos == 0) pos = snprintf(out, outlen, "no jobs on %s\n", board);
    return pos;
}

static int start(const char *line);
static int job(const char *line);

static int run(const char *line, bool here, char *out, int outlen)
{
    int len = strlen(line);
    while (len > 0 && line[len - 1] == ' ') len--;
    bool background = len > 0 && line[len - 1] == '&';
    if (here && !background) {
        werrstr("%s is this board: type it without cpu (cpu would wait for itself)", board);
        return -1;
    }

    if (background) {
        int id = start(line);
        return id < 0 ? -1 : snprintf(out, outlen, "%s: job %d\n", board, id);
    }
    int id = job(line);
    if (id < 0) return -1;

    // The output, 1 KB at a time (what one 9P read carries).
    char path[48];
    job_path(path, sizeof(path), id, "out");
    int fd = fs_open(path);
    if (fd < 0) return -1;
    int pos = 0;
    while (pos < outlen) {
        int want = outlen - pos < 1024 ? outlen - pos : 1024;
        int n = fs_pread(fd, out + pos, want, pos);
        if (n < 0) { fs_close(fd); return -1; }
        if (n == 0) break;
        pos += n;
    }
    fs_close(fd);
    kill_job(id);
    return pos;
}

// Steps 1 and 2: a slot, and the line sent to it. Its number, or -1.
static int start(const char *line)
{
    char path[48], buf[160];
    snprintf(path, sizeof(path), "%s/clone", root);
    if (get(path, buf, sizeof(buf)) < 0) return -1;
    int id = atoi(buf);
    if (id <= 0) { werrstr("%s: clone said '%s', not a job number", board, buf); return -1; }

    static char msg[CPU_LINE + 8];
    snprintf(msg, sizeof(msg), "run %s\n", line);
    job_path(path, sizeof(path), id, "ctl");
    absolute_time_t give_up = make_timeout_time_ms(CPU_BUSY_MS);
    while (put(path, msg) < 0) {
        // Busy: another board's run-once job holds the output (or ours,
        // a moment ago). Anything else won't get better by trying again.
        if (!strstr(errstr(), "busy:") || time_reached(give_up)) {
            reason();
            char why[ERRMAX];
            snprintf(why, sizeof(why), "%s", errstr());
            kill_job(id);
            werrstr("%s", why);
            return -1;
        }
        serve_for(20);
    }
    return id;
}

// Steps 1-3: a run-once job, started and waited for. Its number (the
// output in .../<n>/out), or -1.
static int job(const char *line)
{
    int id = start(line);
    if (id < 0) return -1;
    char path[48], buf[160];
    job_path(path, sizeof(path), id, "status");
    absolute_time_t give_up;
    give_up = make_timeout_time_ms(CPU_WAIT_MS);
    for (;;) {
        if (get(path, buf, sizeof(buf)) < 0) return -1;
        if (strcmp(buf, "starting") != 0) break;
        if (time_reached(give_up)) {
            werrstr("%s: job %d not done after %d s; see %s", board, id, CPU_WAIT_MS / 1000, path);
            return -1;               // left running there: /proc frees it
        }
        serve_for(2);
    }
    if (!strncmp(buf, "failed: ", 8)) {
        char why[ERRMAX];
        snprintf(why, sizeof(why), "%s: %s", board, buf + 8);
        kill_job(id);
        werrstr("%s", why);
        return -1;
    }
    if (strcmp(buf, "done") != 0) {
        werrstr("%s: job %d: unexpected status '%s'", board, id, buf);
        return -1;
    }
    return id;
}

// The board's /proc: "/n/alpha/proc" (imported), or "/proc" for this one.
static bool use_board(const char *b, bool *here)
{
    if (strlen(b) >= sizeof(board)) { werrstr("'%s': not a board name", b); return false; }
    strcpy(board, b);
    char me[16];
    sysname_get(me, sizeof(me));
    *here = strcmp(board, me) == 0;
    if (*here) {
        snprintf(root, sizeof(root), "/proc");
        return true;
    }
    char mnt[24];
    snprintf(mnt, sizeof(mnt), "/n/%s", board);
    for (int i = 0; i < fs_mount_count(); i++)
        if (!strcmp(fs_mount_name(i), mnt)) {
            snprintf(root, sizeof(root), "%s/proc", mnt);
            return true;
        }
    werrstr("%s: not imported (import %s %s)", mnt, strcmp(board, "pc") ? "/dev/eia0" : "/dev/usb9p", mnt);
    return false;
}

int cpu_job(const char *b, const char *line, char *outpath, int len)
{
    bool here;
    if (!use_board(b, &here)) return -1;
    if (here) { werrstr("%s is this board: cpu would wait for itself", board); return -1; }
    int id = job(line);
    if (id >= 0) job_path(outpath, len, id, "out");
    return id;
}

void cpu_done(int id)
{
    kill_job(id);
}

static int cpu_run(const char *in, int inlen, int argc, char **argv, char *out, int outlen)
{
    (void)in; (void)inlen;
    if (argc < 2) return prog_usage("cpu");

    bool here;
    if (!use_board(argv[0], &here)) return -1;

    if (argc == 2 && !strcmp(argv[1], "jobs")) return jobs(out, outlen);
    // "kill 3" as two words (cpu alpha kill 3), or as one (typed after
    // `cpu alpha`, where the whole line is one argument).
    const char *killarg = 0;
    if (!strcmp(argv[1], "kill")) {
        if (argc != 3) { werrstr("usage: cpu <board> kill <n>"); return -1; }
        killarg = argv[2];
    } else if (argc == 2 && !strncmp(argv[1], "kill ", 5)) {
        killarg = argv[1] + 5;
        while (*killarg == ' ') killarg++;
    }
    if (killarg) {
        const char *a = killarg[0] == '%' ? killarg + 1 : killarg;
        int id = atoi(a);
        if (id <= 0) { werrstr("'%s': not a job number", killarg); return -1; }
        char path[48], st[8];
        job_path(path, sizeof(path), id, "status");
        if (get(path, st, sizeof(st)) < 0) { werrstr("%s: no job %d", board, id); return -1; }
        job_path(path, sizeof(path), id, "ctl");
        if (put(path, "kill\n") < 0) { reason(); return -1; }
        return 0;
    }

    // The words, joined: parsed again on the other board (as ssh).
    static char line[CPU_LINE];
    int pos = 0;
    for (int i = 1; i < argc; i++) {
        int n = snprintf(line + pos, sizeof(line) - pos, "%s%s", i > 1 ? " " : "", argv[i]);
        if (n < 0 || n >= (int)sizeof(line) - pos) {
            werrstr("command line too long for the other board (max %d characters)", CPU_LINE - 1);
            return -1;
        }
        pos += n;
    }
    return run(line, here, out, outlen);
}

static const program_t prog_cpu = {"cpu", cpu_run, "cpu <board> <command line>      cpu <board>\nrun a command line on another board: cpu alpha 'cat /dev/rtc | grep 2026'.\ncpu <board> alone: each line typed runs there (exit or Ctrl-D: back here).\ncpu <board> jobs, cpu <board> kill <n>: its jobs. cpu pc <cmd>: on the PC"};

void prog_cpu_register(void)
{
    prog_register(&prog_cpu);
}
