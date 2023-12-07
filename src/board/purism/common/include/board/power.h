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

// The board must implement these power sequencing transitions:

// Power on the DS5 plane - transition from default state to DS5.  The DS5 plane
// is never powered off, instead the EC shuts off with SMC_SHUTDOWN_N.
void board_power_on_ds5(void);

// Power on the S5 plane - transition from DS5 to S5
void board_power_on_s5(void);

// Power off the S5 plane - transition from S5 to DS5
void board_power_off_s5(void);

// Check if the system power rails are good.  This may consist of one or more
// GPIOs on various boards.  This is a requirement to power on the S0 plane -
// S0 will not be powered on until this is true, and it is powered of if it
// becomes false.  (SLP_S3# deasserted is also a requirement to power on S0.)
bool board_system_power_good(void);

// Power on the S0 plane.  This occurs when the SoC leaves S3 or deeper, _and_
// the power rails are all up.  The SoC may have previously been in S5 or S3.
void board_power_on_s0(void);

// Power off the S0 plane.  This occurs when the SoC enters S3 or deeper from
// S0, or if any power rail drops out.  The SoC may be entering S3 or S5.
void board_power_off_s0(void);

#endif // _BOARD_POWER_H
