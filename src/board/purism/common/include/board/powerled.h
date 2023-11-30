// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_POWERLED_H
#define _BOARD_POWERLED_H

#include <ec/espi.h>
#include <stdint.h>
#include <stdbool.h>

// Power LED functionality, provided by the selected powerled strategy.  Set
// POWERLED in board.mk to a strategy name (basename of a file in
// common/powerled/).  Some strategies require the board to define GPIOs/PWMs,
// refer to the strategy source.

void powerled_init(void);

// Turn the power LED on at 100% duty.
void powerled_on();

// Turn the power LED off, and forget the last duty (will be 100% if enabled).
void powerled_off();

// Enable or disable the power LED.  It is implementation-defined whether this
// affects the duty.  (Historically, this did not affect the duty in the
// "twosided" strategy.  This doesn't appear to be intentional, generally
// powerled_on/off() should be used instead, and newer strategies implement
// this with powerled_on/off().)
void powerled_enable(bool enable);

#if EC_MODERN_STANDBY
// Event task when in C10 (modern standby), implements a 1-second blink of power
// LED.  Call this as long as the CPU remains in this state (blink may or may
// not continue if not called, implementation detail of strategy).    Call
// powerled_enable/on/off() to stop the blink.
void powerled_event_c10();
#endif

// Event task when in S3, implements a slow dim cycle of the LED.  Call this as
// long as the CPU remains in this state (blink may or may not continue if not
// called, implementation detail of strategy).  Call powerled_enable/on/off() to
// stop the blink.
void powerled_event_s3();

#endif // _BOARD_POWERLED_H
