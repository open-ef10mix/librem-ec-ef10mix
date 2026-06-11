// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_RGB_H
#define _BOARD_RGB_H

#include <stdint.h>

// Boards must assign the PWM outputs for each channel; see pwm.h.  Also
// define the RGB LED white point in board.mk, e.g.:
//     CFLAGS+=-DBOARD_RGB_WHITE=0xC040A0
// where the value is RRGGBB in hexadecimal.  This level should match the other
// white indicator LEDs as closely as possible.  The configured level is
// calibrated to this range, so FFFFFF becomes the white point and matches the
// white indicator LEDs.

// Turn off the RGB notification LED.  Equivalent to setting all components to 0.
void rgb_off(void);

// Get the RGB notification LED component levels
uint8_t rgb_get_r(void);
uint8_t rgb_get_g(void);
uint8_t rgb_get_b(void);

// Set the RGB notification LED component levels.
void rgb_set_r(uint8_t r);
void rgb_set_g(uint8_t g);
void rgb_set_b(uint8_t b);

// Blink the RGB notification LED with the specified color to show a critical
// error, such as failure to power on.  Using colors to indicate these errors is
// not ideal (poor accessibility), but outside of the debugger, we have few ways
// to indicate errors if the system won't power on.
void rgb_blink_rgb_error(uint8_t r, uint8_t g, uint8_t b);

#endif
