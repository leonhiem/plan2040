/**
 * kernel/fsutil.h — read and write a device's (or file's) short text in one
 * call: what jobs and kernel tasks do all the time with the devices
 *
 *   float v; if (fs_get_float("/dev/skintemp", &v)) ...   a number
 *   if (fs_is("/dev/guard", "ok")) ...                     starts with a word
 *   fs_put("/dev/relay", "off");                           write a word
 *   fs_put_on("/dev/leds/chk", on);                        "on" or "off"
 *
 * Open, read or write, close: a failure (no such device, a read error) is
 * a false or a skipped write, and errstr() says why. For values up to
 * FS_UTIL_MAX bytes: numbers, on/off and short words.
 */
#pragma once

#define FS_UTIL_MAX 32

// The text into buf (at most len-1 bytes, nul-terminated): its length, or
// -1 (buf then "").
int  fs_get(const char *path, char *buf, int len);
// A number: false if unreadable or not a number (*v untouched).
bool fs_get_float(const char *path, float *v);
// Whether the text starts with word ("on", "ok", "none", "not yet"...).
bool fs_is(const char *path, const char *word);
// Write text; a failure is skipped (the device's errstr says why).
void fs_put(const char *path, const char *text);
void fs_put_on(const char *path, bool on);          // "on" or "off"
