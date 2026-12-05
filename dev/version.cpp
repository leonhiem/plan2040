/**
 * dev/version.cpp — /dev/version: the firmware version, read-only
 *
 *   cat /dev/version          LH20261130-c574748
 *
 * LH + the date of the last commit + its short hash, "+" when built with
 * uncommitted changes (cmake/version.cmake, at every build). The boot
 * banner says it too; this file is for when the boot messages were missed.
 */
#include "kernel/fs.h"
#include "plan2040_version.h"
#include <cstdio>

static int version_read(char *buf, int len)
{
    return snprintf(buf, len, "%s\n", PLAN2040_VERSION);
}

static const device_t dev_version = {"/dev/version", 0, 0, version_read, 0, 0, "read: the firmware: LH + the date of its commit + the commit (+: changed)"};

void dev_version_register(void)
{
    fs_register(&dev_version);
}
