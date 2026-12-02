// kernel/fsutil.cpp — see fsutil.h.
#include "kernel/fsutil.h"
#include "kernel/fs.h"
#include <cstdlib>
#include <cstring>

int fs_get(const char *path, char *buf, int len)
{
    buf[0] = '\0';
    int fd = fs_open(path);
    if (fd < 0) return -1;
    int n = fs_read(fd, buf, len - 1);
    fs_close(fd);
    if (n < 0) { buf[0] = '\0'; return -1; }
    // A device's read may return the length its whole text would have had
    // (snprintf's return), longer than what fit in len: cap it.
    if (n > len - 1) n = len - 1;
    buf[n] = '\0';
    return n;
}

// A number: false if unreadable or not a number (*v untouched).
bool fs_get_float(const char *path, float *v)
{
    char b[FS_UTIL_MAX];
    if (fs_get(path, b, sizeof(b)) <= 0) return false;
    char *end;
    float f = strtof(b, &end);
    if (end == b) return false;
    *v = f;
    return true;
}

// Whether the text starts with word ("on", "ok", "none", "not yet"...).
bool fs_is(const char *path, const char *word)
{
    char b[FS_UTIL_MAX];
    if (fs_get(path, b, sizeof(b)) < 0) return false;
    return strncmp(b, word, strlen(word)) == 0;
}

// Write text; a failure is skipped (the device's errstr says why).
void fs_put(const char *path, const char *text)
{
    int fd = fs_open(path);
    if (fd < 0) return;
    fs_write(fd, text, strlen(text));
    fs_close(fd);
}

void fs_put_on(const char *path, bool on)
{
    fs_put(path, on ? "on" : "off");
}
