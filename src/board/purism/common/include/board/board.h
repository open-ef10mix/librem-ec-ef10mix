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

// persistent settings stored in BRAM bank#1 @ 0x80..0xbf (not including 0xbf
// itself)
#define BRAM_OFFSET 0x80
#define BRAM_CHARGE_START_THRES         (BRAM_OFFSET + 0)
#define BRAM_CHARGE_END_THRES           (BRAM_OFFSET + 1)
#define BRAM_FUNCTION_TOGGLE            (BRAM_OFFSET + 2)
#define BRAM_OFFSET_MAX 0xbf

// Set a value used by common code in the EC BRAM.  Offsets from BRAM_OFFSET up
// to BRAM_OFFSET_MAX can be set this way.  The board should implement a
// checksum over this range and zero the range if any corruption occurs.
void bram_set_value(uint8_t offset, uint8_t value);

#endif // _BOARD_BOARD_H
