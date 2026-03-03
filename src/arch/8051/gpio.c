// SPDX-License-Identifier: GPL-3.0-only

#include <arch/gpio.h>
#include <arch/delay.h>
#include <common/debug.h>

bool gpio_get(struct Gpio __code *gpio) {
    if (*(gpio->data) & gpio->value) {
        return true;
    } else {
        return false;
    }
}

void gpio_set(struct Gpio __code *gpio, bool value) {
    if (value) {
        DEBUG("GPIO %s = 1\n", gpio->name);
        *(gpio->data) |= gpio->value;
    } else {
        DEBUG("GPIO %s = 0\n", gpio->name);
        *(gpio->data) &= ~(gpio->value);
    }
}

void gpio_set_if_changed(struct Gpio __code *gpio, bool value) {
    if (value != gpio_get(gpio))
        gpio_set(gpio, value);
}

bool gpio_wait(const struct Gpio __code *gpio, bool polarity, uint8_t timeout)
{
    // Values >64 would not work due to 16-bit time, limit to 60 seconds
    if(timeout > 60)
    {
        WARN("%s: timeout %u exceeds maximum of 60 seconds\n", __func__,
            timeout);
        timeout = 60;
    }

    uint16_t waited_time = 0;
    while(gpio_get(gpio) != polarity)
    {
        delay_ms(1);
        if(waited_time / 1000 >= timeout)
        {
            WARN("Wait for %s == %u timed out after ~%u ms\n",
                gpio->name, polarity, waited_time);
            return false;
        }
        if(++waited_time % 1000 == 0)
        {
            WARN("Waiting for %s == %u, stuck for %u ms, timeout at %u s\n",
                 gpio->name, polarity, waited_time, timeout);
        }
    }

    DEBUG("%s: reached %u after %u ms\n", gpio->name, polarity, waited_time);
    return true;
}

void gpio_wait_indefinite(const struct Gpio __code *gpio, bool polarity)
{
    uint16_t waited_time = 0;
    while(gpio_get(gpio) != polarity)
    {
        delay_ms(1);
        // If we're stuck here, we cannot do anything else, indicate why we're
        // stuck.  waited_time wraps after roughly a minute, that's fine.  This
        // time count is approximate, but it's just for diagnostics.
        if(++waited_time % 1000 == 0)
        {
            WARN("Waiting for %s == %u, stuck for %u ms\n",
                 gpio->name, polarity, waited_time);
        }
    }

    DEBUG("%s: reached %u after %u ms\n", gpio->name, polarity, waited_time);
}
