// SPDX-License-Identifier: GPL-3.0-only

#ifndef _COMMON_DEBUG_H
#define _COMMON_DEBUG_H

#ifndef __SCRATCH__
    #include <common/field_log.h>
#endif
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

#ifndef __SCRATCH__
    // Silent implementation - when level is not high enough, the trace doesn't
    // occur.  The field log event/location still occur, as that doesn't depend on
    // the debug tracing level.
    #define DEBUG_SILENT_IMPL() field_log_location(FILE_DBG_ID, __LINE__)
    #define DEBUG_SILENT_IMPL_EVENT(event) field_log_event(event, FILE_DBG_ID, __LINE__)
#else
    // Field log support isn't included in the scratch ROM, instead we shut down
    // the field log before entering scratch.  Stub these.
    #define DEBUG_SILENT_IMPL()
    #define DEBUG_SILENT_IMPL_EVENT(event)
#endif

// Output implementation - when level is high enough, the trace is written too.
#define DEBUG_OUTPUT_IMPL(...) do { DEBUG_SILENT_IMPL(); printf(__VA_ARGS__); } while(0)
#define DEBUG_OUTPUT_IMPL_EVENT(event, ...) do { DEBUG_SILENT_IMPL_EVENT(event); printf(__VA_ARGS__); } while (0)

#if LEVEL >= LEVEL_TRACE
    // Trace level statements don't log locations to the field log, they only
    // go to the console when enabled (tracking a location deep in the
    // implementation of some protocol is usually less informative than the
    // call site, etc.).
    #define TRACE(...) printf(__VA_ARGS__)
#else
    #define TRACE(...)
#endif

#if LEVEL >= LEVEL_DEBUG
    #define DEBUG(...) DEBUG_OUTPUT_IMPL(__VA_ARGS__)
#else
    #define DEBUG(...) DEBUG_SILENT_IMPL()
#endif

#if LEVEL >= LEVEL_INFO
    #define INFO(...) DEBUG_OUTPUT_IMPL(__VA_ARGS__)
    // At 'info' level or below, the event can appear in the field debug log
    // by including an event ID (enum Event value, see field_log.h).
    #define INFO_EVENT(event, ...) DEBUG_OUTPUT_IMPL_EVENT(event, __VA_ARGS__)
#else
    #define INFO(...) DEBUG_SILENT_IMPL()
    #define INFO_EVENT(event, ...) DEBUG_SILENT_IMPL_EVENT(event)
#endif

#if LEVEL >= LEVEL_WARN
    #define WARN(...) DEBUG_OUTPUT_IMPL(__VA_ARGS__)
    #define WARN_EVENT(event, ...) DEBUG_OUTPUT_IMPL_EVENT(event, __VA_ARGS__)
#else
    #define WARN(...) DEBUG_SILENT_IMPL()
    #define WARN_EVENT(event, ...) DEBUG_SILENT_IMPL_EVENT(event)
#endif

#if LEVEL >= LEVEL_ERROR
    #define ERROR(...) DEBUG_OUTPUT_IMPL(__VA_ARGS__)
    #define ERROR_EVENT(event, ...) DEBUG_OUTPUT_IMPL_EVENT(event, __VA_ARGS__)
#else
    #define ERROR(...) DEBUG_SILENT_IMPL()
    #define ERROR_EVENT(event, ...) DEBUG_SILENT_IMPL_EVENT(event)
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
