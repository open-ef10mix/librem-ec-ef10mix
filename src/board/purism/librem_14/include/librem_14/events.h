// SPDX-License-Identifier: GPL-3.0-only

#ifndef _LIBREM_14_EVENTS_H
#define _LIBREM_14_EVENTS_H

#include <common/field_log.h>

// Board-specific events for Librem 14
enum L14Event {
    L14EventInfoDdr3vrPgAsserted = EventInfoBoard,  // DDR3VR_PWRGD asserted
    L14EventInfoDdr3vrPgDeasserted,                 // DDR3VR_PWRGD deasserted
    L14EventInfoV105aPgAsserted,                    // V105A_PWRGD asserted
    L14EventInfoV105aPgDeasserted,                  // V105A_PWRGD deasserted
    L14EventInfoV095aPgAsserted,                    // V095A_PWRGD asserted
    L14EventInfoV095aPgDeasserted,                  // V095A_PWRGD deasserted
    L14EventInfoBramOk,                             // BRAM OK at POR
    L14EventInfoBramReset,                          // BRAM checksum invalid; resetting BRAM
    L14EventWarningUnknownBattery = EventWarningBoard, // Battery detected but design voltage unknown
};

#endif // _LIBREM_14_EVENTS_H
