// SPDX-License-Identifier: GPL-3.0-only

#ifndef _COMMON_BRAM_H
#define _COMMON_BRAM_H

#include <stdbool.h>
#include <stdint.h>

// Initialize BRAM.  If the checksum is invalid, BRAM settings are reset to
// defaults.
void bram_init(void);

// Reset BRAM to defaults.
void bram_reset(void);

// Save BRAM.  (On boards lacking RTC well battery backup, this writes BRAM back
// to flash.)
void bram_save(void);

// Default settings.  bram_*() doesn't implement any settings business logic, so
// these are used elsewhere as defaults also if the setting values don't make
// sense.
#define BRAM_BATTERY_START_THRESHOLD_DEFAULT 90
#define BRAM_BATTERY_END_THRESHOLD_DEFAULT 100

// Get/set the battery start threshold setting.
uint8_t bram_get_battery_start_threshold(void);
void bram_set_battery_start_threshold(uint8_t value);

// Get/set the battery end threshold setting.
uint8_t bram_get_battery_end_threshold(void);
void bram_set_battery_end_threshold(uint8_t value);

// Get/set the Fn Tg enable setting.
uint8_t bram_get_fn_tg_enabled(void);
void bram_set_fn_tg_enabled(uint8_t value);

// Get/set the EC jack detect disable setting.
uint8_t bram_get_ec_jack_detect_disabled(void);
void bram_set_ec_jack_detect_disabled(uint8_t value);

#endif // _COMMON_BRAM_H
