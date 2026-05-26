// SPDX-License-Identifier: GPL-3.0-only

// Uses timer 0 to keep track of global time

#include <8051.h>

#include <arch/time.h>

static volatile uint32_t time_overflows = 0;

void timer_0(void) __interrupt(1) {
    // Stop timer
    TR0 = 0;

    time_overflows++;

    // Start timer
    TH0 = 0xFD;
    TL0 = 0x01;
    TR0 = 1;
}

void time_init(void) __critical {
    // Stop the timer
    TR0 = 0;
    TF0 = 0;

    time_overflows = 0;

    // Enable timer interrupts
    ET0 = 1;

    // Start timer in mode 1
    // (65536 - 64769) / (9.2 MHz / 12) = ~1 ms interval
    TMOD = (TMOD & 0xF0) | 0x01;
    TH0 = 0xFD;
    TL0 = 0x01;
    TR0 = 1;
}

uint32_t time_get(void) __critical {
    return time_overflows;
}

uint16_t elapsed_time_saturating_elapsed(uint16_t __xdata *start)
{
    static const uint16_t saturate = 32768;

    // If we previously saturated, we're at the maximum.  0 is used for the
    // saturation indicator since it's the fastest to test against, and this may
    // be used during fast events.
    if(!*start)
        return saturate;

    // If the elapsed time exceeds the limit, saturate so we don't have to deal
    // with wraparound.
    uint16_t elapsed = elapsed_time_saturating_start() - *start;
    if(elapsed >= saturate) {
        *start = 0;
        return saturate;
    }

    return elapsed;
}
