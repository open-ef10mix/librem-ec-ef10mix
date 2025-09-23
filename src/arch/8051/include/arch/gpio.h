// SPDX-License-Identifier: GPL-3.0-only

#ifndef _ARCH_GPIO_H
#define _ARCH_GPIO_H

#include <stdbool.h>
#include <stdint.h>

struct Gpio {
    volatile uint8_t __xdata * data;
    volatile uint8_t __xdata * mirror;
    volatile uint8_t __xdata * control;
    uint8_t value;
};

#define GPIO(BLOCK, NUMBER) { \
    .data = &GPDR ## BLOCK, \
    .mirror = &GPDMR ## BLOCK, \
    .control = &GPCR ## BLOCK ## NUMBER, \
    .value = (1 << NUMBER), \
}

bool gpio_get(const struct Gpio * gpio);
void gpio_set(struct Gpio * gpio, bool value);

// Wait for a GPIO to assert (with value 'polarity') for up to 'timeout'
// seconds.  'timeout' is approximate and is normally a generous value like 10
// seconds.  These failures should not normally occur, but this avoids totally
// freezing the EC if they do.  If the wait takes longer than 1 second, this
// will start to print debug messages indicating it is stuck.  The maximum
// timeout is 60 seconds.
bool gpio_wait(const struct Gpio __code *gpio, bool polarity, uint8_t timeout,
    const char __code *name);

// Wait indefinitely for a GPIO to assert (input == 'polarity').  For example,
// this is used for DS5 power-good signals that prevent us from doing anything
// else if they do not assert.  If the wait takes longer than 1 second, this
// will start to print debug messages indicating it is stuck.  For other signals
// that are non-critical or recoverable, a wait with a maximum timeout may be
// better.
void gpio_wait_indefinite(const struct Gpio __code *gpio, bool polarity,
    const char __code *name);

#endif // _ARCH_GPIO_H
