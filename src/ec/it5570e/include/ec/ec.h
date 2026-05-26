// SPDX-License-Identifier: GPL-3.0-only

#ifndef _EC_EC_H
#define _EC_EC_H

#include <stdbool.h>

void ec_init(void);

// IT5570E doesn't have a VCC detection circuit, or at least it is not
// documented.  VCC is initially off, board must control it in power sequencing.
// In particular, this resets the eSPI module's enabled channels (necessary to
// boot again after asserting RSMRST#).
void ec_vcc_power_status(bool on);

// This EC has wdt.h and a watchdog timer implementation
#define EC_HAS_WDT

#endif // _EC_EC_H
