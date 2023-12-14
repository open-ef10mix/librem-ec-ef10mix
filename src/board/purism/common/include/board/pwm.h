// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_PWM_H
#define _BOARD_PWM_H

#include <ec/pwm.h>
#include <stdint.h>

// Initialize PWM for this board, occurs earlier during init than board_init()
void pwm_init(void);

// Assign PWM outputs on a per-board basis by defining these names aliasing
// the DCR registers in the board's pwm.c, e.g.:
//   volatile uint8_t __xdata __at(DCR_ADDR(0)) DRC_FAN0; // Fan 0 is on PWM0
//
// Initialize the PWM counters, prescalers, polarity, etc. in pwm_init().
//
// Due to an SDCC bug, define BOARD_PWM_H_HIDE_DCR_DECLS before including this
// header in the file that defines the DCR aliases.  This method is documented
// in the SDCC manual (section 3.5.7), but the compiler frontend rejects the
// declaration and definition as mismatched.  It compiles correctly if the
// declaration is hidden when the definition is present.

#ifndef BOARD_PWM_H_HIDE_DCR_DECLS

// Fan 0 PWM output
extern volatile uint8_t __xdata DCR_FAN0;
// Optional, fan 1 PWM output, define HAVE_PWM_FAN1=1 in board.mk if present
#if HAVE_PWM_FAN1
extern volatile uint8_t __xdata DCR_FAN1;
#endif
// OS notification LED R/G/B channels
extern volatile uint8_t __xdata DCR_OSNOT_R;
extern volatile uint8_t __xdata DCR_OSNOT_G;
extern volatile uint8_t __xdata DCR_OSNOT_B;

#endif  // BOARD_PWM_H_HIDE_DCR_DECLS

// The selected keyboard/power LED strategies may also require PWMs defined the
// same way, check the selected strategy's source in kbled/ or leds/.

// Blink the RGB notification LED with the specified color to show a critical
// error, such as failure to power on.  Using colors to indicate these errors is
// not ideal (poor accessibility), but outside of the debugger, we have few ways
// to indicate errors if the system won't power on.
void pwm_blink_rgb_error(uint8_t r, uint8_t g, uint8_t b);

#endif // _BOARD_PWM_H
