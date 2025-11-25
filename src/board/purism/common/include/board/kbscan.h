// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_KBSCAN_H
#define _BOARD_KBSCAN_H

#include <stdbool.h>

#include <board/keymap.h>
#include <ec/kbscan.h>

extern bool kbscan_enabled;

// ms between repeating key
extern uint16_t kbscan_repeat_period;
// ms between pressing key and repeating
extern uint16_t kbscan_repeat_delay;

// Debounced kbscan matrix
extern uint8_t kbscan_matrix[KM_OUT];

void kbscan_init(void);
void kbscan_event(void);

bool kbscan_get_function_toggle_enabled(void);
void kbscan_set_function_toggle_enabled(bool value);

// Check if Fn+Esc is held using the realtime key state.  This bypasses all
// logical state used for keyboard events, including debouncing, rejected
// keypresses, ghosts, etc.  It works even when keyboard scanning is not active,
// and it is only intended for use to check if the EC should reset its config
// during boot.
bool kbscan_realtime_fn_esc_state(void);

#endif // _BOARD_KBSCAN_H
