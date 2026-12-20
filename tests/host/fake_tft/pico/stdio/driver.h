// the SDK's stdio driver, as far as dev/screen.cpp uses it
#pragma once
typedef struct stdio_driver { void (*out_chars)(const char *, int); void (*out_flush)(void); int (*in_chars)(char *, int); } stdio_driver_t;
void stdio_set_driver_enabled(stdio_driver_t *d, bool on);
#define PICO_ERROR_NO_DATA -3
