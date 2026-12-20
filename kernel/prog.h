/**
 * kernel/prog.h — small named programs, parallel to kernel/fs.h's devices
 *
 * A program is a pure text-in/text-out filter: given whatever piped in
 * from the previous pipeline stage plus its own argv, produce output
 * text. No persistent state, no open/close -- unlike devices, programs
 * don't own hardware, they just transform text. Registered the same
 * way devices are, and listed alongside them by the "ls" program
 * itself (prog/ls.cpp) so the shell's `ls` shows both in one place.
 */
#pragma once

#ifndef PROG_MAX  // the config (configs/<name>.cmake) may set it
#define PROG_MAX 48 // 2026-11-12 (cpu_rp2040): bumped from 24 -- 20 used
                    // after the FRAM commands (rm/mkfs/df), and many
                    // more small programs are the plan. Headroom again.
                    // 2026-08-20: bumped from 12 -- phase/safelut/select
                    // would have pushed count to 13, past the old cap,
                    // through the exact same silent-drop TODO fs_register
                    // had before it got a loud warning (see prog.cpp).
                    // Given headroom this time rather than sized to match.
#endif

typedef struct {
    const char *name;
    // in/inlen: piped input from the previous stage (or a `<` redirect),
    //   empty if this is the first stage with neither.
    // argc/argv: words following the program name on the command line.
    // out/outlen: buffer for the result; return bytes written, or -1
    //   on error (bad args, device not found, etc).
    int (*run)(const char *in, int inlen, int argc, char **argv, char *out, int outlen);
    // `help <name>` (2026-12-05): the usage line, then lines saying what
    // it does, each under 76 columns: "wc [-l]\ncount the lines ...".
    // 0: no help text yet. The usage line is also what prog_usage() says.
    const char *help;
} program_t;

void prog_register(const program_t *prog);
const program_t *prog_find(const char *name);
int prog_count(void);
const char *prog_name(int index);

// A program that takes the console (2026-12-12, for vi): typed at the
// prompt only. From the next tick on the shell hands it every key typed,
// key(c), then key(-1) once a tick after them (the time to draw: all the
// keys that came are in). key() returns false when it is done: the
// console is the shell's again, and its prompt comes back. False if not
// taken (errstr says why: not typed at the prompt, not the last on its
// line, in a script, cron or from another board).
bool shell_take_console(bool (*key)(int c));

// A program used wrong: errstr says "usage: <its help's first line>"
// (help <name> for the rest). Returns -1, for `return prog_usage("cp");`.
int prog_usage(const char *name);
