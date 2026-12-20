/**
 * dev/history.cpp — /dev/history: the lines typed at the prompt, read-only
 *
 * The oldest first, about the last 1 KB of them. The shell keeps them (in
 * RAM: gone at a reboot) and its Up and Down keys bring them back; as a
 * file they can be searched and kept:
 *
 *   cat /dev/history | grep calc
 *   cp /dev/history /fram/h
 */
#include "kernel/fs.h"

int shell_history(char *buf, int len);   // kernel/shell.cpp

static const device_t dev_history = {"/dev/history", 0, 0, shell_history, 0, 0,
    "read: the lines typed at the prompt, oldest first (about 1 KB, in RAM).\n"
    "Up and Down at the prompt bring them back. cat /dev/history | grep calc"};

void dev_history_register(void)
{
    fs_register(&dev_history);
}
