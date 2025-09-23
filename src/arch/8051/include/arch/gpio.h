// SPDX-License-Identifier: GPL-3.0-only

#ifndef _ARCH_GPIO_H
#define _ARCH_GPIO_H

#include <stdbool.h>
#include <stdint.h>

// Declare GPIO symbolic names with:
//   extern struct Gpio __code NAME;
// e.g.:
//   extern struct Gpio __code BT_EN;
//   extern struct Gpio __code LED_CAPS_LOCK;
//
// Implement them with:
//   GPIO(NAME, BLOCK, NUMBER);
// e.g.:
//   GPIO(BT_EN, C, 7);
//   GPIO(LED_CAPS_LOCK, B, 1);
//
// Include _N suffix in the name if the GPIO has inverted sense, such as
// 'PWR_BTN_N'.
//
// Common code declares some needed GPIOs that the board must implement
// (sometimes guarded by a HAVE_*).  In that case, just implement the GPIO in
// the board source.  There's no need to redeclare the GPIO.

struct Gpio {
    const char __code * name;
    volatile uint8_t __xdata * data;
    volatile uint8_t __xdata * mirror;
    volatile uint8_t __xdata * control;
    uint8_t value;
};

#define GPIO(NAME, BLOCK, NUMBER) struct Gpio __code NAME = { \
    .name = #NAME, \
    .data = &GPDR ## BLOCK, \
    .mirror = &GPDMR ## BLOCK, \
    .control = &GPCR ## BLOCK ## NUMBER, \
    .value = (1 << NUMBER), \
}

// Get the current GPIO value.
bool gpio_get(const struct Gpio __code *gpio);
// Set the GPIO.  This prints debug output, which is usually desired.  (It does
// not check the existing GPIO value.)
void gpio_set(const struct Gpio __code *gpio, bool value);

// Set the GPIO only if the new value differs.  This reads back the GPIO to
// check it.  If the GPIO is unchanged, there's no output.
//
// This is usually only necessary for GPIOs that we set frequently in every EC
// iteration.  It will still print output if the GPIO changed, but it silences
// that output if there's no change.
//
// Prefer gpio_set() for GPIOs that are changed infrequently, even if they might
// not have actually changed, as it's generally more useful to see the debug
// output when troubleshooting a failure.
void gpio_set_if_changed(const struct Gpio __code *gpio, bool value);

// Wait for a GPIO to assert (with value 'polarity') for up to 'timeout'
// seconds.  'timeout' is approximate and is normally a generous value like 10
// seconds.  These failures should not normally occur, but this avoids totally
// freezing the EC if they do.  If the wait takes longer than 1 second, this
// will start to print debug messages indicating it is stuck.  The maximum
// timeout is 60 seconds.
bool gpio_wait(const struct Gpio __code *gpio, bool polarity, uint8_t timeout);

// Wait indefinitely for a GPIO to assert (input == 'polarity').  For example,
// this is used for DS5 power-good signals that prevent us from doing anything
// else if they do not assert.  If the wait takes longer than 1 second, this
// will start to print debug messages indicating it is stuck.  For other signals
// that are non-critical or recoverable, a wait with a maximum timeout may be
// better.
void gpio_wait_indefinite(const struct Gpio __code *gpio, bool polarity);

#endif // _ARCH_GPIO_H
