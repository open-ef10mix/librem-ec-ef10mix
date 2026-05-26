// SPDX-License-Identifier: GPL-3.0-only

#ifndef _LIBREM_16_EVENTS_H
#define _LIBREM_16_EVENTS_H

#include <common/field_log.h>

// Board-specific events for Librem 16
enum L16Event {
    L16EventShutdownNoBattery = EventInfoBoard,     // Hard cutoff due to unknown battery
    L16EventShutdownBatteryDischarged,              // Hard cutoff due to discharged battery
    L16EventWarningUnknownBattery, // Battery detected but design voltage unknown
};

#endif // _LIBREM_16_EVENTS_H
