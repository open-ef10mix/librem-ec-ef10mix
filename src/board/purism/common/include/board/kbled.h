// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_KBLED_H
#define _BOARD_KBLED_H

#include <stdint.h>

// Keyboard LED functionality, provided by the selected kbled strategy.  Set
// KBLED in board.mk to a strategy name (basename of a file in common/kbled/).
// Some strategies require the board to define GPIOs/PWMs, refer to the strategy
// source.
uint8_t kbled_get(void);
uint8_t kbled_max(void);
void kbled_set(uint8_t level);
uint32_t kbled_get_color(void);
void kbled_set_color(uint32_t color);

// Provided by common code
void kbled_init(void);
void kbled_reset(void);
void kbled_off(void);
void kbled_hotkey_color(void);
void kbled_hotkey_down(void);
void kbled_hotkey_up(void);
void kbled_hotkey_toggle(void);

#endif // _BOARD_KBLED_H
