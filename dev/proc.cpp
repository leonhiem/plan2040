/**
 * dev/proc.cpp — /proc: the job slots as files (Plan 9's /proc)
 *
 *   /proc/clone        read: a free job slot, reserved for you: "7"
 *   /proc/7/ctl        write "run <command line>" (as typed at the prompt;
 *                      a trailing & makes it a background job), or "kill"
 *   /proc/7/cmd        the command line
 *   /proc/7/status     reserved | starting | running | running, failing:
 *                      <why> | done | failed: <why>
 *   /proc/7/out        a run-once job's output
 *
 *   alpha% cat /proc/clone
 *   7
 *   alpha% echo run cat /dev/sysname > /proc/7/ctl
 *   alpha% cat /proc/7/status
 *   done
 *   alpha% cat /proc/7/out
 *   alpha
 *   alpha% echo kill > /proc/7/ctl
 *
 * The same slots and numbers as the shell's jobs: [3] is /proc/3, `kill
 * %3` and `echo kill > /proc/3/ctl` are the same. The rules (one run-once
 * job at a time, freed after a while, nothing runs on the spot) are in
 * kernel/jobs.h. Served over 9P like every other file, it is how `cpu`
 * runs work on another board (plan2040_ideas/IDEAS.md, section 3).
 *
 * /proc/clone is Plan 9's /net/tcp/clone idea: reading it hands out a
 * fresh slot. Every read at offset 0 reserves one, so read it once: the
 * 9P server reads a short value once and answers further reads with the
 * end of the file (9p/srv.cpp). A probe (a read of 0 bytes, fs_open
 * checking that the file exists) reserves nothing.
 *
 * A mount (kernel/fs.h), not devices: its files come and go with the
 * jobs. Directories end in '/' in a listing, as over 9P.
 */
#include "kernel/fs.h"
#include "kernel/jobs.h"
#include "kernel/errstr.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

enum { F_NONE, F_DIR, F_CTL, F_CMD, F_STATUS, F_OUT };

static const char *const files[] = { "ctl", "cmd", "status", "out" };

// "7/status" -> id 7, F_STATUS; "7" or "7/" -> F_DIR. False: not a job's.
static bool parse(const char *name, int *id, int *f)
{
    char *end;
    long n = strtol(name, &end, 10);
    if (end == name || n < 1 || n > MAX_JOBS) return false;
    *id = (int)n;
    if (*end == '\0' || (end[0] == '/' && end[1] == '\0')) { *f = F_DIR; return true; }
    if (*end != '/') return false;
    for (int i = 0; i < 4; i++)
        if (strcmp(end + 1, files[i]) == 0) { *f = F_CTL + i; return true; }
    return false;
}

static int proc_pread(const char *name, char *buf, int len, uint32_t offset)
{
    if (strcmp(name, "clone") == 0) {
        if (len == 0 || offset > 0) return 0;          // a probe, or past "7\n"
        int id = job_reserve();
        return id < 0 ? -1 : snprintf(buf, len, "%d\n", id);
    }
    int id, f;
    if (!parse(name, &id, &f)) { werrstr("no such file"); return -1; }
    if (job_missing(id)) return -1;
    if (f == F_DIR) { werrstr("is a directory"); return -1; }
    if (len == 0) return 0;                            // fs_open's probe
    if (f == F_OUT) return job_out(id, buf, len, offset);

    static char v[PIPE_TEXT_MAX + JOB_ERR_MAX];        // a short value, whole
    int n;
    if (f == F_CTL) n = snprintf(v, sizeof(v), "%d\n", id);
    else if (f == F_CMD) n = job_cmd(id, v, sizeof(v));
    else n = job_status(id, v, sizeof(v));
    if (n < 0) return -1;
    if (offset >= (uint32_t)n) return 0;
    int m = n - (int)offset < len ? n - (int)offset : len;
    memcpy(buf, v + offset, m);
    return m;
}

static int proc_read(const char *name, char *buf, int len)
{
    return proc_pread(name, buf, len, 0);
}

static int proc_write(const char *name, const char *buf, int len, bool append)
{
    (void)append;
    int id, f;
    if (strcmp(name, "clone") == 0) { werrstr("read it to get a job slot; write to /proc/N/ctl"); return -1; }
    if (!parse(name, &id, &f) || f == F_DIR) { werrstr("no such file"); return -1; }
    if (f != F_CTL) { werrstr("read-only (commands go to /proc/%d/ctl)", id); return -1; }
    return job_ctl(id, buf, len);
}

static int proc_remove(const char *name)
{
    (void)name;
    werrstr("to end a job: echo kill > /proc/N/ctl");
    return -1;
}

// /proc itself: clone, then a directory per job ("7/").
static int proc_list(int index, char *name, int namelen, int *size)
{
    *size = 0;
    if (index == 0) { snprintf(name, namelen, "clone"); return 0; }
    for (int id = 1; id <= MAX_JOBS; id++)
        if (job_exists(id) && --index == 0) { snprintf(name, namelen, "%d/", id); return 0; }
    return -1;
}

// A job's directory: its four files.
static int proc_listdir(const char *dir, int index, char *name, int namelen, int *size)
{
    int id, f;
    if (!parse(dir, &id, &f) || f != F_DIR) { werrstr("not a directory"); return -1; }
    if (job_missing(id)) return -1;
    if (index < 0 || index >= 4) return -1;
    snprintf(name, namelen, "%s", files[index]);
    *size = (index == 3) ? job_out_size(id) : 0;
    return 0;
}

static int proc_format(void) { werrstr("job slots, not a disk"); return -1; }

static int proc_df(int *free_bytes, int *total_bytes)
{
    (void)free_bytes; (void)total_bytes;
    werrstr("job slots, not a disk");
    return -1;
}

static int proc_rename(const char *from, const char *to)
{
    (void)from; (void)to;
    werrstr("jobs can't be renamed");
    return -1;
}

static const mount_t proc = {
    "/proc", proc_read, proc_write, proc_remove, proc_list, proc_format,
    proc_df, proc_rename, 0, proc_listdir, proc_pread,
    "the job slots as files: cat /proc/clone gives a free slot N; echo run <cmd>\n> /proc/N/ctl; then /proc/N/status, out, cmd. As cpu uses them"
};

void dev_proc_register(void)
{
    fs_mount(&proc);
}
