/**
 * jobs.h — pipeline execution + background job control
 *
 * A pipeline is a chain of program stages (kernel/prog.h) with optional
 * `<`/`>` device redirects. pipeline_run_once() runs it synchronously
 * once, either printing the result to the terminal or writing it to a
 * `>` device -- except backgrounded jobs with no `>` redirect, which
 * print nothing: a job like `toggle ... &` normally has nothing to say
 * ("idle") on most ticks, and printing that to the terminal every
 * JOB_POLL_MS would spam it badly. Foreground commands always print
 * (there's no other way to see the result); a background job with a
 * `>` still writes there every tick same as always.
 *
 * Backgrounding (`&`) doesn't fork -- there's no process model here,
 * just kernel/task.h's cooperative scheduler. A fixed pool of MAX_JOBS
 * slots is registered as real tasks once, at boot (jobs_init()), each
 * normally a no-op; starting a job fills a slot and it starts running
 * on its own schedule, "killing" it just flips the slot back to
 * inactive. kernel/task.h itself is untouched -- no task_unregister()
 * needed, and no way to pass a slot index through its plain function
 * pointer, so each slot still needs its own distinct trampoline
 * function. jobs.cpp generates them via an X-macro now (was hand-
 * duplicated one-by-one through MAX_JOBS=4 -- fine at 4, not at the
 * 8+ concurrent jobs the phase-machine wiring plus UI jobs actually
 * need) -- growing MAX_JOBS is a one-line list edit in jobs.cpp now,
 * not retyping N near-identical functions.
 *
 * All jobs share one fixed poll interval (JOB_POLL_MS) -- not
 * independently tunable per job yet. 150ms was chosen for button-press
 * responsiveness (toggle); still plenty slow enough for a thermostat.
 */
#pragma once

#include <stdint.h>

#define JOB_MAX_STAGES 4
#define JOB_MAX_ARGS   16 // per stage, slot 0 is the program name itself.
                          // 2026-11-16 (cpu_rp2040): 6 -> 16. Words are no
                          // longer fixed 24-byte slots but positions in the
                          // pipeline's text (below), so an extra argument
                          // costs 1 byte, not 24.
#define PIPE_TEXT_MAX  192 // all words of one pipeline, each nul-terminated,
                           // back to back. A typed line is at most 95
                           // characters; even "a|a|a|..." (a word per
                           // character) fits.
#define JOB_TOK_MAX    64 // longest path the shell keeps elsewhere (cat >
                          // target, script name); was also the per-word slot
                          // size (24) until 2026-11-16
#ifndef MAX_JOBS  // the config (configs/<name>.cmake) may set it
#define MAX_JOBS       20 // at most 32, the length of jobs.cpp's JOB_SLOTS list.
                          // Bumped from 12 -- the boot script alone is about to
                          // reach 11 jobs, and LED wiring (the next piece) will
                          // add more; given real headroom this time, same lesson
                          // as every other capacity bump this session.
#endif
#ifndef STAGE_BUF  // the config (configs/<name>.cmake) may set it
#define STAGE_BUF     4096 // 2026-11-13 (cpu_rp2040): 1024 -> 4096 for hexdump,
                            // whose 79-char lines per 16 bytes fit only ~192
                            // bytes of dump in 1 KB (~800 in 4 KB). Costs 6 KB
                            // RAM (two static buffers in jobs.cpp). Files stay
                            // at most 1 KB (fs/framfs.h), independently.
                            // ls's own listing grows with every device/program
                            // added -- 256 silently truncated it once (the bug
                            // that surfaced the whole snprintf-overcounting
                            // class of fix), then 512 hit the same wall again,
                            // cleanly this time (the fixed ls just stops rather
                            // than corrupt anything), once dev/pid.cpp's six
                            // devices pushed the real listing to 538 bytes.
                            // Sized with real headroom this time instead of
                            // matching the count exactly.
#endif
#define JOB_POLL_MS    150
#define JOB_ERR_MAX    120 // a failing job's reason, kept for `jobs`: "<prog>: " + errstr (ERRMAX 96)

// A parsed pipeline keeps the line's words once, in text[], and refers
// to them by position (offset into text[]). Until 2026-11-16 every word
// had its own fixed 24-byte slot: a quoted word longer than 23 characters
// would have been cut off, and 20 job slots x 4 stages x 6 slots cost
// 13 KB. Now a word can be as long as the line, a stage can have 16
// words, and a pipeline is ~270 bytes.
typedef struct {
    uint8_t argv[JOB_MAX_ARGS];    // offsets into the pipeline's text[]
    uint8_t argc;
} pipeline_stage_t;

typedef struct {
    char    text[PIPE_TEXT_MAX];
    uint8_t text_len;
    uint8_t nstages;
    pipeline_stage_t stages[JOB_MAX_STAGES];
    bool    has_redirect_out;
    bool    redirect_append;       // `>>` instead of `>`
    uint8_t redirect_out;          // offset into text[]
    bool    has_redirect_in;
    uint8_t redirect_in;           // offset into text[]
} pipeline_t;

static inline const char *pipeline_word(const pipeline_t *p, uint8_t off) { return p->text + off; }
static inline const char *pipeline_arg(const pipeline_t *p, int stage, int i) { return p->text + p->stages[stage].argv[i]; }

// Is the program running now the last of its pipeline? (For programs
// that take the console: shell_take_console().)
bool pipeline_at_end(void);

// Runs a pipeline once. False if it failed; then pipeline_error() says
// why, in words ("cat: /dev/skintemp: ..."), and in the foreground it has
// been printed already. keep (STAGE_BUF bytes): the output goes there
// instead of the terminal, its length in *keep_len (a /proc run-once job).
bool pipeline_run_once(pipeline_t *p, bool print_if_no_redirect,
                       char *keep = 0, int *keep_len = 0);
const char *pipeline_error(void);

// A line as typed, parsed into a job without running it (kernel/shell.cpp):
// programs only, no builtins. False: errstr says why.
bool shell_parse_job(const char *line, pipeline_t *p, bool *background);

void jobs_init(void);
int  job_start(const pipeline_t *p);  // returns job id (1..MAX_JOBS), or -1 if all slots busy
void job_list(void);
bool job_kill(int id);                // ends a job in any state; false: no such job

/* ── /proc (dev/proc.cpp, 2026-12-01) ─────────────────────────────────
 * The job slots as files, Plan 9's /proc. The same slots and numbers as
 * the shell's: job [3] is /proc/3. A slot is free, or:
 *   reserved  read from /proc/clone, waiting for a `run` on its ctl;
 *             freed after JOB_RESERVE_MS if none comes
 *   starting  a run-once job, run by the slot's own task at its next tick
 *   done / failed: <why>   a run-once job finished; its output is in out
 *             until `kill`, or JOB_KEEP_MS after it finished
 *   running   a background job (`&`), as typed at the prompt
 * Only one run-once job at a time holds the output buffer (STAGE_BUF);
 * a second one is refused with "busy", in words. Writing ctl never runs
 * anything on the spot (it may arrive over 9P while the shell is inside
 * a pipeline): the slot's task runs it at its next tick.
 * All return -1 with errstr set on failure. */
#define JOB_RESERVE_MS 60000   // 10 s was too short for typing the ctl line by hand
#define JOB_KEEP_MS    60000
int  job_reserve(void);                                // a free slot's id
bool job_exists(int id);                               // not free
bool job_missing(int id);   // true if no such job, errstr says why ("no job 7", or that its reservation ran out)
int  job_ctl(int id, const char *msg, int len);        // "run <line>" | "kill": len
int  job_cmd(int id, char *buf, int len);              // the command line
int  job_status(int id, char *buf, int len);
int  job_out(int id, char *buf, int len, uint32_t offset);   // 0 past the end
int  job_out_size(int id);
