// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_POWER_H
#define _BOARD_POWER_H

#include <stdbool.h>

enum PowerState {
    POWER_STATE_DEFAULT,
    POWER_STATE_DS5,
    POWER_STATE_S5,
    POWER_STATE_DS3,
    POWER_STATE_S3,
    POWER_STATE_S0,
};

extern enum PowerState power_state;

void update_power_state(void);

void power_event(void);

void power_1s_event(void);

// Shut off the system by opening the power latch.
//
// This will _not_ shut the system off if AC power is plugged in, or the power
// button is held, etc.  The caller should be prepared for this.  It usually
// makes sense to check for these conditions, but they could change at any time,
// so you can never be sure that this will shut off.
//
// The caller should always trace why the system is shutting down, with a field
// log event.  If the shutdown is intentional, call field_log_shutdown() so the
// log can be distinguished from a failure log.
void power_shutdown(void);

// The board must decide the current PL4 limit based on the system state.  This
// is called in a fast event task, so it should be fast.
uint8_t board_pl4_watts(bool ac);

// Common code manages most of the power state transitions.  Board code must
// implement the appropriate SoC power sequencing for the transitions outlined
// below.
//
// Power state:
// Def. | DS5 | S5/S3 | S0 | Sequence             | When
//  :------>               | board_power_on_ds5() | Immediately after power on.
//         :------>        | board_power_on_s5()  | Power button pressed
//                :----->  | board_power_on_s0()  | PCH is in S0 and system power is good.
//                <-----:  | board_power_off_s0() | PCH has left S0.
//         <------:        | board_power_off_s5() | PCH has been in S5 for 7 seconds.
//
// The power button is asserted to the PCH after the S5 plane is powered on.
// S3 and S5 use the same sequencing.  Entering S3 disables the S0 plane but
// does not disable the S5 plane, since the system does not reach S5.
//
// board_power_on_{s5,s0}{} can potentially fail.  If a necessary signal isn't
// asserted within some (board-specified) time limit, return a failure (false),
// so we return to the prior state.  (Failure to power on is not ideal, but
// better than freezing the EC indefinitely or proceeding to attempt a power-on
// that will not work.)  An error sequence is shown on the RGB notification LED.
//
// If powering on a plane fails, the corresponding power-off is called to ensure
// the plane is fully off again.
//
// The "default" state only occurs at power on, the system never returns to this
// state.

// Power on the DS5 plane - transition from default state to DS5.  The DS5 plane
// is never powered off, instead the EC shuts off with SMC_SHUTDOWN_N.
// This cannot fail - initialization that could fail should be part of the S5
// plane instead.
void board_power_on_ds5(void);

// Power on the S5 plane - transition from DS5 to S5.  The power button signal
// will not be asserted until board_power_on_s5() returns.  If this fails,
// board_power_off_s5() is called to ensure the plane is fully off again.
bool board_power_on_s5(void);

// Power off the S5 plane - transition from S5 to DS5
void board_power_off_s5(void);

// Check if the system power rails are good.  This may consist of one or more
// GPIOs on various boards.  This is a requirement to power on the S0 plane -
// S0 will not be powered on until this is true, and it is powered of if it
// becomes false.  (SLP_S3# deasserted is also a requirement to power on S0.)
bool board_system_power_good(void);

// Power on the S0 plane.  This occurs when the SoC leaves S3 or deeper, _and_
// the power rails are all up.  The SoC may have previously been in S5 or S3.
// If this fails, board_power_off_s0() and board_power_off_s5() are called to
// return to DS5.
bool board_power_on_s0(void);

// Power off the S0 plane.  This occurs when the SoC enters S3 or deeper from
// S0, or if any power rail drops out.  The SoC may be entering S3 or S5.
void board_power_off_s0(void);

#endif // _BOARD_POWER_H
