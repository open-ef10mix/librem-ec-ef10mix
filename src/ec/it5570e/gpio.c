// SPDX-License-Identifier: GPL-3.0-only

#include <ec/gpio.h>
#include <arch/delay.h>
#include <common/debug.h>

bool gpio_get(struct Gpio * gpio) {
    if (*(gpio->data) & gpio->value) {
        return true;
    } else {
        return false;
    }
}

void gpio_set(struct Gpio * gpio, bool value) {
    if (value) {
        *(gpio->data) |= gpio->value;
    } else {
        *(gpio->data) &= ~(gpio->value);
    }
}


void gpio_wait_indefinite(struct Gpio *gpio, bool polarity,
    const char __code *name)
{
    uint16_t waited_time = 0;
    while(gpio_get(gpio) != polarity)
    {
        delay_ms(1);
        // If we're stuck here, we cannot do anything else, indicate why we're
        // stuck.  waited_time wraps after roughly a minute, that's fine.  This
        // time count is approximate, but it's just for diagnostics.
        if(++waited_time % 1000 == 0) {
            WARN("Waiting for %s == %u, stuck for approximately %u ms\n",
                 name, polarity, waited_time);
        }
    }

    TRACE("%s: up after %u ms\n", name, waited_time);
}
