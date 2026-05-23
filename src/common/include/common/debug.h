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

// Get the 16th macro parameter.
#define GET_16TH(p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16, ...) p16
// Select ONE if __VA_ARGS__ contains one parameter, or MANY if it contains more
// than one.  Works for __VA_ARGS__ containing 1-15 parameters.  (If it contains
// more, extend GET_16TH().)
//
// This works by putting ONE at the end of a long list of MANY and selecting
// whatever is in the 16th position.  If __VA_ARGS__ contains one thing, ONE
// lands there.  If it contains more, ONE is pushed to 17th or later and a MANY
// lands there.
#define SELECT_ONE_MANY(ONE, MANY, ...) \
    GET_16TH(__VA_ARGS__, MANY, MANY, MANY, MANY, MANY, MANY, MANY, \
        MANY, MANY, MANY, MANY, MANY, MANY, MANY, ONE)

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

// Output implementation - the level-specific macros use this when the level is
// high enough.
//
// DEBUG_OUTPUT_IMPL() automatically selects DEBUG_OUTPUT_FIXED() or
// DEBUG_OUTPUT_FORMAT() because it saves several bytes per call if the message
// string is fixed, and this occurs a lot, adding up to a significant amount of
// ROM space.
#define DEBUG_OUTPUT_FIXED(msg) debug_print_fixed(FILE_DBG_ID, __LINE__, msg)
#define DEBUG_OUTPUT_FORMAT(...) debug_print_format(FILE_DBG_ID, __LINE__, __VA_ARGS__)
#define DEBUG_OUTPUT_EVENT_FIXED(event, msg) \
    debug_print_event_fixed(event, FILE_DBG_ID, __LINE__, msg)
#define DEBUG_OUTPUT_EVENT_FORMAT(event, ...) \
    debug_print_event_format(event, FILE_DBG_ID, __LINE__, __VA_ARGS__)
#define DEBUG_OUTPUT_IMPL(...) \
    SELECT_ONE_MANY(DEBUG_OUTPUT_FIXED, DEBUG_OUTPUT_FORMAT, __VA_ARGS__)(__VA_ARGS__)
#define DEBUG_OUTPUT_IMPL_EVENT(event, ...) \
    SELECT_ONE_MANY(DEBUG_OUTPUT_EVENT_FIXED, DEBUG_OUTPUT_EVENT_FORMAT, __VA_ARGS__)(event, __VA_ARGS__)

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
    // printf() is pretty slow, and print_fast() is not suitable (lacks %X field
    // width, DA A bug on this CPU breaks decimal output).  For performance-
    // sensitive tracing, such as periodic 1-second traces, construct the trace
    // manually.  Keep these traces to a minimum, avoid spamming the console.
    extern char debug_integer_str[7];
    // puts() appends a newline we don't want (but it's just a putchar loop
    // anyway).  Explicit __code/__xdata versions rather than a generic pointer
    // are significant; saves 2 ms for the battery 1-second trace.
    void debug_puts_code(const __code char *s);
    void debug_puts_xdata(const __xdata char *s);
    // Log a file+line to the field log, then print to debug output.  Since this
    // is used in DEBUG(), etc., it's important to keep this down to a single
    // function call - adding a second costs 4+ KB of code space since these
    // are used so much.
    void debug_print_format(uint16_t file, uint16_t line, const char *fmt, ...);
    // Log a file+line, then print a fixed string to debug output.  This saves
    // some code space versus using the general debug_print() when formatting
    // isn't needed, and it happens a lot.
    void debug_print_fixed(uint16_t file, uint16_t line, const __code char *msg);
    // Log an event, file, and line to the field log, then print to debug
    // output.  Implements INFO_EVENT(), etc.
    void debug_print_event_format(uint8_t event, uint16_t file, uint16_t line,
        const char *fmt, ...);
    // Log an event, file, and line to the field log, then print a fixed message
    // to debug output.
    void debug_print_event_fixed(uint8_t event, uint16_t file, uint16_t line,
        const char __code *msg);
    // Fast integer rendering, decimal routines also compensate for broken DA A.
    // These save about 0.5 ms per integer versus __[u]itoa(), important in
    // periodic tracing.
    const char __xdata *uint16_decimal_fast(uint16_t value, char __xdata *buf);
    const char __xdata *int16_decimal_fast(int16_t value, char __xdata *buf);
    const char __xdata *uint16_hex_fast(uint16_t value, char __xdata *buf);
    #define DEBUG_CHR(v) putchar(v)
    #define DEBUG_STR(v) debug_puts_code(v)
    #define DEBUG_U16(v) debug_puts_xdata(uint16_decimal_fast(v, debug_integer_str))
    #define DEBUG_I16(v) debug_puts_xdata(int16_decimal_fast(v, debug_integer_str))
    // Although printf_fast does work for "%x" (and is fast), it costs a lot of
    // code space to link it in just for %x.
    #define DEBUG_H16(v) debug_puts_xdata(uint16_hex_fast(v, debug_integer_str))
    #define DEBUG_ENDL() do { DEBUG_SILENT_IMPL(); putchar('\n'); } while (0)
#else
    #define DEBUG(...) DEBUG_SILENT_IMPL()
    #define DEBUG_CHR(v)
    #define DEBUG_STR(v)
    #define DEBUG_U16(v)
    #define DEBUG_I16(v)
    #define DEBUG_H16(v)
    #define DEBUG_ENDL()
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

// Set a GPIO.  gpio_set() now prints a debug state, so there is no difference
// between this and gpio_set().
#define GPIO_SET_DEBUG(G, V) gpio_set(&G, V)

struct Gpio;

// Check if a GPIO assertion has changed, and trace changes.
// Parameters:
// * trace_name: Name used to trace assertion changes (name of the GPIO signal)
// * gpio: Input GPIO checked for the current assertion state
// * last_state: Holds the last state of the GPIO (to detect changes) and is
//   updated when it changes.  Typically this has static storage duration (file
//   scope static, or function local static).
// * sense: Whether the assertion is active-high or active-low (default
//   active-high).  Impacts the tracing, the last_state still reflects the GPIO
//   input level.
// * assert_event: Field log event when asserted
// * deassert_event: Field log event when deasserted
//
// The return value indicates whether the assertion has changed.  If it has,
// check the new value of last_state to see the current state, and take any
// needed actions.
bool has_gpio_assertion_changed(const char __code *trace_name,
    const struct Gpio __code *gpio, bool __xdata *last_state, bool sense,
    uint8_t assert_event, uint8_t deassert_event);

// Check if an assertion has changed.  The assertion input is given directly
// (bool) instead of checking a GPIO.  Use this if the assertion doesn't come
// from a GPIO (rare) or if there is particular time sensitivity checking
// several GPIOs (also rare, e.g. we must read all GPIOs quickly then trace
// later).
bool has_assertion_changed(const char __code *trace_name, bool input,
    bool __xdata *last_state, bool sense, uint8_t assert_event,
    uint8_t deassert_event);

bool debug_log_debug_cmd(uint8_t cmd);

#endif // _COMMON_DEBUG_H
