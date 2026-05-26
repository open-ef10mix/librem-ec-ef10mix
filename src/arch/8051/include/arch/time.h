// SPDX-License-Identifier: GPL-3.0-only

#ifndef _ARCH_TIME_H
#define _ARCH_TIME_H

#include <stdint.h>

void time_init(void);
uint32_t time_get(void);

// For measuring intervals much smaller than 1 minute, 16-bit time can save some
// bytes of RAM.
inline uint16_t time16_get(void) { return (uint16_t)time_get(); }

// Measure elapsed time from some point in time, saturating at 32.768 seconds,
// with 2-ms precision (low bit used to indicate saturation).
//
// This gives the RAM savings of a 16-bit time while not having to deal with
// overflow or reset of the timer if you do not care about times >32.768
// seconds.
//
// Call this at least once per 30 seconds, or the time could wrap around without
// triggering saturation.
inline uint16_t elapsed_time_saturating_start(void) {return time16_get() | 0x01;}
uint16_t elapsed_time_saturating_elapsed(uint16_t __xdata *start);

#endif // _ARCH_TIME_H
