// SPDX-License-Identifier: GPL-3.0-only

#ifndef _COMMON_DEBUG_H
#define _COMMON_DEBUG_H

#include <stdio.h>
#include <stdint.h>

#define LEVEL_TRACE 5
#define LEVEL_DEBUG 4
#define LEVEL_INFO 3
#define LEVEL_WARN 2
#define LEVEL_ERROR 1
#define LEVEL_NONE 0

// This is the user-configurable log level
#ifndef LEVEL
    #define LEVEL LEVEL_INFO
#endif

#if LEVEL >= LEVEL_TRACE
    #define TRACE(...) printf(__VA_ARGS__)
#else
    #define TRACE(...)
#endif

#if LEVEL >= LEVEL_DEBUG
    #define DEBUG(...) printf(__VA_ARGS__)
#else
    #define DEBUG(...)
#endif

#if LEVEL >= LEVEL_INFO
    #define INFO(...) printf(__VA_ARGS__)
#else
    #define INFO(...)
#endif

#if LEVEL >= LEVEL_WARN
    #define WARN(...) printf(__VA_ARGS__)
#else
    #define WARN(...)
#endif

#if LEVEL >= LEVEL_ERROR
    #define ERROR(...) printf(__VA_ARGS__)
#else
    #define ERROR(...)
#endif

// Dump a range of xdata at DEBUG level.  'end' is exclusive.
void debug_hexdump_xdata(const uint8_t __xdata *start,
    const uint8_t __xdata *end);

// Emit "true"/"false" literals once, works around an apparent SDCC bug.
// (printf("%s = %s\n", "name", false ? "true" : "false") actually emits
// printf("false", "name", "false"), where params 1/3 are the same string data,
// seems to lose track of the string literals).
extern const char *true_str;
extern const char *false_str;
// Might as well emit this just once too.
extern const char *gpio_set_debug_format;

// Set a GPIO, and print new state on debug output
#define GPIO_SET_DEBUG(G, V) { \
    DEBUG(gpio_set_debug_format, #G, (V ? true_str : false_str)); \
    gpio_set(&G, V); \
}

#endif // _COMMON_DEBUG_H
