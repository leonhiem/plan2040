/**
 * dev/version.cpp — /dev/version: the firmware version, read-only
 *
 *   cat /dev/version          LH20261130-c574748
 *   cat /dev/version/release  v1.0+3
 *
 * LH + the date of the last commit + its short hash, "+" when built with
 * uncommitted changes (cmake/version.cmake, at every build). The boot
 * banner says it too; this file is for when the boot messages were missed.
 * The release: the last release tag, "+n" commits after it, "*" changed,
 * "dev" before the first tag (cmake/version.cmake): readable at a glance.
 */
#include "kernel/fs.h"
#include "plan2040_version.h"
#include <cstdio>

static int version_read(char *buf, int len)
{
    return snprintf(buf, len, "%s\n", PLAN2040_VERSION);
}

static const device_t dev_version = {"/dev/version", 0, 0, version_read, 0, 0, "read: the firmware: LH + the date of its commit + the commit (+: changed)"};

static int release_read(char *buf, int len)
{
    return snprintf(buf, len, "%s\n", PLAN2040_RELEASE);
}

static const device_t dev_version_release = {"/dev/version/release", 0, 0, release_read, 0, 0, "read: the release: its tag (v1.0), +n commits after it, * changed; dev before the first tag"};

void dev_version_register(void)
{
    fs_register(&dev_version);
    fs_register(&dev_version_release);
}
