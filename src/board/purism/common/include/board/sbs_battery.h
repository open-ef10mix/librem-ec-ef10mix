// SPDX-License-Identifier: GPL-3.0-only

#ifndef _COMMON_SBS_BATTERY_H
#define _COMMON_SBS_BATTERY_H

#include <stdint.h>
#include <stdbool.h>
#include <ec/i2c.h>

// Define I2C_BATTERY in board.mk to configure the I2C interface connected to
// the battery, e.g.: CFLAGS+=-DI2C_BATTERY=I2C_0

// Check for an SBS battery, and if found, read all of its parameters.
// battery_present is sensed from BAT_DETECT_N, and the battery is probed if one
// is sensed.  If the probe succeeds, this initializes all the battery
// parameters in battery.h and sets the BATTERY_INITIALIZED bit.  Otherwise, the
// BATTERY_INITIALIZED bit is cleared.
bool sbs_battery_probe(void);
// Update the battery parameters that must be updated periodically, if the
// battery was initialized.  (If not, does nothing.)
void sbs_battery_update(void);

bool sbs_battery_debug_cmd(uint8_t cmd);

#endif // _COMMON_SBS_BATTERY_H
