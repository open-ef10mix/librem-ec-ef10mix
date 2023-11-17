// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/power.h>
#include <common/debug.h>

// Power on the DS5 plane - transition from default state to DS5
void board_power_on_ds5(void) {
    DEBUG("STUB: board_power_on_ds5\n");
}

// Power on the S5 plane - transition from DS5 to S5
void board_power_on_s5(void) {
    DEBUG("STUB: board_power_on_s5\n");
}

// Power off the S5 plane - transition from S5 to DS5
void board_power_off_s5(void) {
    DEBUG("STUB: board_power_off_s5\n");
}

bool board_system_power_good(void) {
    DEBUG("STUB: board_power_good\n");
    return false;
}

// Power on the S0 plane.  This occurs when the SoC leaves S3 or deeper, _and_
// the power rails are all up.  The SoC may have previously been in S5 or S3.
void board_power_on_s0(void) {
    DEBUG("STUB: board_power_on_s0\n");
}

// Power off the S0 plane.  This occurs when the SoC enters S3 or deeper from
// S0, or if any power rail drops out.  The SoC may be entering S3 or S5.
void board_power_off_s0(void) {
    DEBUG("STUB: board_power_off_s0\n");
}
