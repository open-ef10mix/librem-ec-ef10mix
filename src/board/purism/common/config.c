// SPDX-License-Identifier: GPL-3.0-only

#include <board/config.h>

#include <board/battery.h>
#include <board/keymap.h>
#include <common/debug.h>

/**
 * Reset the EC configuration data.
 */
void config_reset(void) {
    INFO_EVENT(EventInfoConfigReset, "Reset configuration\n");
    battery_reset();
    keymap_erase_config();
    keymap_load_default();
}
