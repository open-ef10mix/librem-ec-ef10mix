// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_BOARD_BATTERY_H
#define _BOARD_BOARD_BATTERY_H

// Librem 14 supports multiple batteries:
// * non-smart 3-cell battery (no gas gauge)
// * 3-cell (3S) SBS battery
// * 4-cell (2S2P) SBS battery
//
// Librem 14's board_battery_update_state() is implemented in board_battery.c
// to support all these batteries.  board_battery_init() is called by
// board_init().

// Initialize battery state, called by board_init() for this board
void board_battery_init(void);

#endif
