#include "kernel/jobs.h"
#include "kernel/task.h"
#include "kernel/fs.h"
#include "kernel/prog.h"
#include "kernel/errstr.h"
#include "pico/time.h"
#include <cstdio>
#include <cstring>

// Why the last pipeline_run_once() failed, in words: "<who>: <why>",
// e.g. "cat: /dev/skintemp: ADS1115 (0x48, header bus) not answering".
static char pipe_err[JOB_ERR_MAX];

const char *pipeline_error(void)
{
    return pipe_err;
}

// Records the failure (and prints it in the foreground). Always false.
// who = 0: why already says what failed (fs errors start with the path).
static bool fail(bool foreground, const char *who, const char *why)
{
    if (!why || !why[0]) why = "failed";
    if (who) snprintf(pipe_err, sizeof(pipe_err), "%s: %s", who, why);
    else     snprintf(pipe_err, sizeof(pipe_err), "%s", why);
    if (foreground) printf("%s\n", pipe_err);
    return false;
}

static bool at_end;
bool pipeline_at_end(void) { return at_end; }

bool pipeline_run_once(pipeline_t *p, bool print_if_no_redirect, char *keep, int *keep_len)
{
    bool fg = print_if_no_redirect;   // foreground: the shell, watch
    // static, not on the stack: 2 KB here made the deepest call path
    // (shell -> dispatch -> this -> a program -> printf) ~4 KB, double the
    // 2 KB stack the SDK reserves; it only worked by spilling into core 1's
    // stack area (unused so far). Safe as static: one core, cooperative
    // tasks, and nothing calls pipeline_run_once() from inside a pipeline.
    static char buf_a[STAGE_BUF];
    static char buf_b[STAGE_BUF];
    char *cur = buf_a, *other = buf_b;
    int cur_len = 0;

    if (p->has_redirect_in) {
        const char *in_path = pipeline_word(p, p->redirect_in);
        int fd = fs_open(in_path);
        if (fd < 0) return fail(fg, 0, errstr());
        int n = fs_read(fd, cur, STAGE_BUF);
        fs_close(fd);
        if (n < 0) return fail(fg, 0, errstr());
        cur_len = n;
    }

    for (int i = 0; i < p->nstages; i++) {
        pipeline_stage_t *st = &p->stages[i];
        if (st->argc == 0) return fail(fg, "pipeline", "empty stage");

        const char *name = pipeline_arg(p, i, 0);
        const program_t *prog = prog_find(name);
        if (!prog) return fail(fg, name, "not found (try 'ls')");

        char *argv_rest[JOB_MAX_ARGS];
        // Programs only read their arguments (none writes into them), so
        // they can point straight into the pipeline's text.
        for (int a = 1; a < st->argc; a++) argv_rest[a - 1] = (char *)pipeline_arg(p, i, a);

        errstr_clear();
        at_end = i == p->nstages - 1;
        int n = prog->run(cur, cur_len, st->argc - 1, argv_rest, other, STAGE_BUF);
        if (n < 0) return fail(fg, name, errstr());

        char *tmp = cur; cur = other; other = tmp;
        cur_len = n;
    }

    if (p->has_redirect_out) {
        const char *out_path = pipeline_word(p, p->redirect_out);
        int fd = fs_open(out_path, p->redirect_append ? FS_APPEND : FS_CREATE);
        if (fd < 0) return fail(fg, 0, errstr());
        int n = fs_write(fd, cur, cur_len);
        fs_close(fd);
        // E.g. a full file, a bad value for a device. A background job
        // gets it back and reports it once (run_slot()), so a job retrying
        // every JOB_POLL_MS can't flood the terminal.
        if (n < 0) return fail(fg, 0, errstr());
    } else if (keep) {
        memcpy(keep, cur, cur_len);
        *keep_len = cur_len;
    } else if (print_if_no_redirect) {
        for (int i = 0; i < cur_len; i++) putchar(cur[i]);
        // No output, no line: `rm`, a `grep` without matches, `cat` of an
        // empty file print nothing, as in Unix. (picoos printed an empty
        // line for those.) Output without a final '\n' still gets one.
        if (cur_len > 0 && cur[cur_len - 1] != '\n') putchar('\n');
    }
    return true;
}

enum { J_FREE, J_RESERVED, J_ONCE, J_DONE, J_FAILED, J_BG };

typedef struct {
    uint8_t state;              // J_*: see jobs.h, "/proc"
    pipeline_t p;
    bool failing;               // a background job's last run failed ...
    char err[JOB_ERR_MAX];      // ... and why (pipeline_error()), for `jobs`;
                                // a failed run-once job's reason
    uint32_t since;             // ms: reserved at, or a run-once job done at
    bool expired;               // freed because its reservation ran out:
                                // said so, until the slot is used again
} job_slot_t;

static job_slot_t slots[MAX_JOBS];

// The output of the one run-once job that holds it (/proc/N/out).
static char once_out[STAGE_BUF];
static int  once_len;
static int  once_slot = -1;     // slot index, or -1

static uint32_t now_ms(void) { return to_ms_since_boot(get_absolute_time()); }

static void free_slot(int i)
{
    slots[i].state = J_FREE;
    if (once_slot == i) { once_slot = -1; once_len = 0; }
}

// A background job runs every JOB_POLL_MS. When it starts failing, it
// says why once ("[7] cat: /dev/skintemp: ..."), again only if the reason
// changes, and once when it works again ("[7] ok again"); `jobs` shows
// the reason meanwhile. Leon's rule (2026-11-23): clear errors, and no
// flood that makes the console unusable exactly when something's wrong.
//
// A run-once job (/proc) runs at its slot's next tick, quietly: its
// output and its status are files. A slot nobody uses is freed in time
// (rule 2): a reservation without a `run`, a finished job nobody reads
// (the board that asked may have lost its link).
// noinline: each of the MAX_JOBS trampolines below calls it; inlined, the
// compiler copied it into every one of them (~7 KB of flash for 20 slots).
__attribute__((noinline)) static void run_slot(int i)
{
    job_slot_t *j = &slots[i];
    switch (j->state) {
    case J_FREE:
        return;
    case J_RESERVED:
        if (now_ms() - j->since >= JOB_RESERVE_MS) { free_slot(i); j->expired = true; }
        return;
    case J_DONE:
    case J_FAILED:
        if (now_ms() - j->since >= JOB_KEEP_MS) free_slot(i);
        return;
    case J_ONCE: {
        once_len = 0;
        if (pipeline_run_once(&j->p, false, once_out, &once_len)) {
            j->state = J_DONE;
        } else {
            j->state = J_FAILED;
            snprintf(j->err, sizeof(j->err), "%s", pipeline_error());
        }
        j->since = now_ms();
        return;
    }
    default:
        break;
    }
    bool ok = pipeline_run_once(&j->p, false); // background: no output without a > redirect
    if (!ok) {
        if (!j->failing || strcmp(j->err, pipeline_error()) != 0) {
            snprintf(j->err, sizeof(j->err), "%s", pipeline_error());
            printf("[%d] %s\n", i + 1, j->err);
        }
        j->failing = true;
    } else if (j->failing) {
        j->failing = false;
        printf("[%d] ok again\n", i + 1);
    }
}

// One trampoline per job slot, generated mechanically -- see jobs.h's
// header comment for why each slot still needs its own distinct
// function. JOB_SLOTS lists 32 of them; only the first MAX_JOBS (set
// by the config) get registered as tasks, the rest are never called.
// Each registered slot is a task, so TASK_MAX (kernel/task.cpp) must
// hold MAX_JOBS + the other tasks (cpu_rp2040: shell, hours, cron).
#define JOB_SLOTS \
    X(0)  X(1)  X(2)  X(3)  X(4)  X(5)  X(6)  X(7)  X(8)  X(9) \
    X(10) X(11) X(12) X(13) X(14) X(15) X(16) X(17) X(18) X(19) \
    X(20) X(21) X(22) X(23) X(24) X(25) X(26) X(27) X(28) X(29) \
    X(30) X(31)
static_assert(MAX_JOBS >= 1 && MAX_JOBS <= 32, "MAX_JOBS: 1..32 (JOB_SLOTS)");

#define X(n) static void job_task_##n(void) { run_slot(n); }
JOB_SLOTS
#undef X

void jobs_init(void)
{
    for (int i = 0; i < MAX_JOBS; i++) { slots[i].state = J_FREE; slots[i].expired = false; }
#define X(n) if (n < MAX_JOBS) task_register("job" #n, job_task_##n, JOB_POLL_MS);
    JOB_SLOTS
#undef X
}

int job_start(const pipeline_t *p)
{
    for (int i = 0; i < MAX_JOBS; i++) {
        if (slots[i].state == J_FREE) {
            slots[i].p = *p;
            slots[i].expired = false;
            slots[i].state = J_BG;
            slots[i].failing = false;
            return i + 1;
        }
    }
    return -1;
}

// Appends printf-style to buf at *pos, never past len (snprintf's return
// is what it *would* write: see prog/ls.cpp).
static void add(char *buf, int len, int *pos, const char *fmt, const char *a, const char *b = "")
{
    if (*pos >= len) return;
    int n = snprintf(buf + *pos, len - *pos, fmt, a, b);
    if (n > 0) *pos += (n < len - *pos) ? n : len - *pos - 1;
}

// The command line of slot i, as it can be typed again: words with spaces
// or shell characters quoted, `&` for a background job. No newline.
static int cmdline(int i, char *buf, int len)
{
    const pipeline_t *p = &slots[i].p;
    int pos = 0;
    buf[0] = '\0';
    for (int s = 0; s < p->nstages; s++) {
        if (s > 0) add(buf, len, &pos, "| ", "");
        for (int a = 0; a < p->stages[s].argc; a++) {
            const char *w = pipeline_arg(p, s, a);
            bool q = !*w || strpbrk(w, " \t|<>&#'\"");
            add(buf, len, &pos, q ? (strchr(w, '"') ? "'%s' " : "\"%s\" ") : "%s ", w);
        }
    }
    if (p->has_redirect_in) add(buf, len, &pos, "< %s ", pipeline_word(p, p->redirect_in));
    if (p->has_redirect_out)
        add(buf, len, &pos, "%s %s ", p->redirect_append ? ">>" : ">", pipeline_word(p, p->redirect_out));
    if (slots[i].state == J_BG) add(buf, len, &pos, "&", "");
    else if (pos > 0) buf[--pos] = '\0';          // no trailing space
    return pos;
}

static int status(int i, char *buf, int len)
{
    const job_slot_t *j = &slots[i];
    switch (j->state) {
    case J_RESERVED: return snprintf(buf, len, "reserved");
    case J_ONCE:     return snprintf(buf, len, "starting");
    case J_DONE:     return snprintf(buf, len, "done");
    case J_FAILED:   return snprintf(buf, len, "failed: %s", j->err);
    case J_BG:       return j->failing ? snprintf(buf, len, "running, failing: %s", j->err)
                                       : snprintf(buf, len, "running");
    default:         return snprintf(buf, len, "free");
    }
}

void job_list(void)
{
    bool any = false;
    char line[PIPE_TEXT_MAX + 32];
    for (int i = 0; i < MAX_JOBS; i++) {
        if (slots[i].state == J_FREE) continue;
        any = true;
        cmdline(i, line, sizeof(line));
        if (slots[i].state == J_BG) {
            printf("[%d] %s\n", i + 1, line);
            if (slots[i].failing) printf("    failing: %s\n", slots[i].err);
        } else {
            char st[JOB_ERR_MAX + 16];
            status(i, st, sizeof(st));
            printf("[%d] %s%s(%s, /proc)\n", i + 1, line, line[0] ? " " : "", st);
        }
    }
    if (!any) printf("no background jobs\n");
}

bool job_kill(int id)
{
    if (!job_exists(id)) return false;
    free_slot(id - 1);
    return true;
}

/* ── /proc ─────────────────────────────────────────────────────────── */

bool job_exists(int id)
{
    return id >= 1 && id <= MAX_JOBS && slots[id - 1].state != J_FREE;
}

bool job_missing(int id)
{
    if (job_exists(id)) return false;
    if (id >= 1 && id <= MAX_JOBS && slots[id - 1].expired)
        werrstr("job %d: reserved, but no run came within %d s; read /proc/clone again",
                id, JOB_RESERVE_MS / 1000);
    else
        werrstr("no job %d", id);
    return true;
}

int job_reserve(void)
{
    for (int i = 0; i < MAX_JOBS; i++) {
        if (slots[i].state == J_FREE) {
            slots[i].state = J_RESERVED;
            slots[i].expired = false;
            slots[i].since = now_ms();
            slots[i].p.nstages = 0;
            slots[i].p.has_redirect_in = slots[i].p.has_redirect_out = false;
            return i + 1;
        }
    }
    werrstr("no free job slots (max %d)", MAX_JOBS);
    return -1;
}

// The slot's task is due at the scheduler's next pass (its name is
// "job<index>", jobs_init()): a job started through ctl runs within a
// pass, not up to JOB_POLL_MS later, so `cpu` on another board waits
// milliseconds. Still never on the spot (see jobs.h).
static void wake(int i)
{
    char name[8];
    snprintf(name, sizeof(name), "job%d", i);
    task_wake(name);
}

int job_ctl(int id, const char *msg, int len)
{
    if (job_missing(id)) return -1;
    job_slot_t *j = &slots[id - 1];
    static char line[PIPE_TEXT_MAX];
    int n = len;
    while (n > 0 && (msg[n - 1] == '\n' || msg[n - 1] == '\r' || msg[n - 1] == ' ')) n--;
    if (n >= (int)sizeof(line)) { werrstr("ctl message too long"); return -1; }
    memcpy(line, msg, n);
    line[n] = '\0';

    if (strcmp(line, "kill") == 0) {
        free_slot(id - 1);
        return len;
    }
    if (strncmp(line, "run ", 4) == 0) {
        if (j->state != J_RESERVED) {
            werrstr("job %d is already in use (read /proc/clone for a new one)", id);
            return -1;
        }
        bool background;
        // Parsed straight into the slot: still reserved, so it won't run.
        if (!shell_parse_job(line + 4, &j->p, &background)) {
            j->p.nstages = 0;
            return -1;
        }
        if (background) {
            j->state = J_BG;
            j->failing = false;
            wake(id - 1);
            return len;
        }
        if (once_slot >= 0 && once_slot != id - 1) {
            werrstr("busy: one run at a time (job %d), try again", once_slot + 1);
            j->p.nstages = 0;
            return -1;
        }
        once_slot = id - 1;
        once_len = 0;
        j->state = J_ONCE;
        wake(id - 1);
        return len;
    }
    werrstr("'%s': not a ctl message (run <command line>, kill)", line);
    return -1;
}

int job_cmd(int id, char *buf, int len)
{
    if (job_missing(id)) return -1;
    int n = cmdline(id - 1, buf, len - 1);
    if (n > 0) buf[n++] = '\n';
    return n;
}

int job_status(int id, char *buf, int len)
{
    if (job_missing(id)) return -1;
    int n = status(id - 1, buf, len - 1);
    if (n > len - 2) n = len - 2;
    buf[n++] = '\n';
    return n;
}

int job_out_size(int id)
{
    return (job_exists(id) && once_slot == id - 1 && slots[id - 1].state != J_ONCE) ? once_len : 0;
}

int job_out(int id, char *buf, int len, uint32_t offset)
{
    if (job_missing(id)) return -1;
    int size = job_out_size(id);
    if (offset >= (uint32_t)size) return 0;
    int n = size - (int)offset < len ? size - (int)offset : len;
    memcpy(buf, once_out + offset, n);
    return n;
}
