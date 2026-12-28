// SPDX-License-Identifier: GPL-3.0-only

#include <board/bram.h>
#include <board/features.h>
#include <board/flash.h>
#include <board/flash_layout.h>
#include <common/debug.h>
#include <ec/bram.h>
#include <assert.h>
#include <string.h>

// The top 64 bytes of BRAM are used for persistent settings.  (The bottom 128
// bytes are for the field log.)
struct bram_settings
{
    // Battery charge thresholds
    uint8_t battery_start_threshold;
    uint8_t battery_end_threshold;
    // Fn Tg enable state
    uint8_t fn_tg_enabled;
    // Whether EC jack detect is disabled.  This is only used by boards with EC
    // jack detect.  This has opposite sense so it defaults to 'on' when
    // updating from older EC firmware.
    uint8_t ec_jack_detect_disabled;
    // Reserved - initialized to 0 if we reset BRAM, preserved if BRAM is valid
    uint8_t reserved[59];
    // Parity check to determine if BRAM is valid.  This must remain at the last
    // byte, so it stays at the same location even if we add settings.
    uint8_t parity_check;
};

#define BRAM_SETTINGS_OFFSET 0x80

// The struct size must remain constant so the parity check is always in the
// same location, even if we add more settings
static_assert(sizeof(struct bram_settings) == EC_BRAM_SIZE - BRAM_SETTINGS_OFFSET,
    "struct bram_settings must fit top 64 bytes of BRAM exactly");

struct bram_settings __xdata * const persistent_settings = (struct bram_settings __xdata *)(&BRAM[BRAM_SETTINGS_OFFSET]);

// Calculate the parity of the BRAM persistent settings
static uint8_t bram_calculate_parity(void) {
    uint8_t i;
    uint8_t parity = 42;
    uint8_t parity_bram_offset = (uint8_t)(BRAM_SETTINGS_OFFSET +
        sizeof(*persistent_settings) - sizeof(persistent_settings->parity_check));

    for (i=BRAM_SETTINGS_OFFSET; i<parity_bram_offset; ++i)
        parity ^= BRAM[i];

    return parity;
}

static void bram_update_parity(void) {
    persistent_settings->parity_check = bram_calculate_parity();
}

void bram_init(void) {
#if LACK_RTC_WELL_BATTERY
    flash_read(BRAM_FLASH_ADDRESS, (uint8_t*)persistent_settings,
        sizeof(*persistent_settings));
#endif

    if (bram_calculate_parity() == persistent_settings->parity_check) {
        DEBUG("BRAM OK, start %d end %d\n", bram_get_battery_start_threshold(),
            bram_get_battery_end_threshold());
    } else {
        DEBUG("BRAM invalid, clearing\n");
        bram_reset();
    }
}

void bram_reset(void) {
    // Initialize defaults
    persistent_settings->battery_start_threshold = BRAM_BATTERY_START_THRESHOLD_DEFAULT;
    persistent_settings->battery_end_threshold = BRAM_BATTERY_END_THRESHOLD_DEFAULT;
    persistent_settings->fn_tg_enabled = 0;
    persistent_settings->ec_jack_detect_disabled = 0;
    memset(persistent_settings->reserved, 0, sizeof(persistent_settings->reserved));

    // Set default parity
    bram_update_parity();
}

void bram_save(void) {
#if LACK_RTC_WELL_BATTERY
    if(flash_compare(BRAM_FLASH_ADDRESS, (uint8_t*)persistent_settings,
        sizeof(*persistent_settings))) {
        INFO_EVENT(EventInfoBramNotChanged, "BRAM has not changed\n");
    } else {
        INFO_EVENT(EventInfoBramSave, "Save BRAM to flash now\n");
        flash_erase(BRAM_FLASH_ADDRESS);
        flash_write(BRAM_FLASH_ADDRESS, (uint8_t*)persistent_settings,
            sizeof(*persistent_settings));
    }
#endif
}

uint8_t bram_get_battery_start_threshold(void) {
    return persistent_settings->battery_start_threshold;
}

void bram_set_battery_start_threshold(uint8_t value) {
    persistent_settings->battery_start_threshold = value;
    bram_update_parity();
}

uint8_t bram_get_battery_end_threshold(void) {
    return persistent_settings->battery_end_threshold;
}
void bram_set_battery_end_threshold(uint8_t value) {
    persistent_settings->battery_end_threshold = value;
    bram_update_parity();
}

uint8_t bram_get_fn_tg_enabled(void) {
    return persistent_settings->fn_tg_enabled;
}
void bram_set_fn_tg_enabled(uint8_t value) {
    persistent_settings->fn_tg_enabled = value;
    bram_update_parity();
}

uint8_t bram_get_ec_jack_detect_disabled(void) {
    return persistent_settings->ec_jack_detect_disabled;
}
void bram_set_ec_jack_detect_disabled(uint8_t value) {
    persistent_settings->ec_jack_detect_disabled = value;
    bram_update_parity();
}
