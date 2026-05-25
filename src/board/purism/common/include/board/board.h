// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_BOARD_H
#define _BOARD_BOARD_H

#include <stdbool.h>
#include <stdint.h>

// Do board-specific initialization of the debug console.  This is called before
// any other init so that the console output is observable during later
// initialization.
void board_console_init(void);

// Initialize remaining board-specific functionality, invoked after all other
// init
void board_init(void);
// Board fast events
void board_event(void);
// Board 1-second events
void board_1s_event(void);

// Update battery state (1s event)
void board_battery_update_state(void);

#endif // _BOARD_BOARD_H
