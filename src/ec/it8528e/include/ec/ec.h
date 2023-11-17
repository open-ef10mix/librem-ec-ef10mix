// SPDX-License-Identifier: GPL-3.0-only

#ifndef _EC_EC_H
#define _EC_EC_H

void ec_init(void);

// This EC has wdt.h and a watchdog timer implementation
#define EC_HAS_WDT

#endif // _EC_EC_H
