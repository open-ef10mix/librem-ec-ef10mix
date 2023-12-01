// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/power.h>
#include <common/debug.h>
#include <board/gpio.h>

// Power-good from V3P3A_DSW
struct Gpio __code V3P3A_PGOOD =        GPIO(D, 5);
// RSMRST_PWRGD - aggregates V5A_PGOOD (+5V power good), PM_SLP_SUS#, and
// VCCIN_AUX_VR_PWRGD (enable signal for SoC's VCCIN_AUX regulator).
struct Gpio __code RSMRST_PWRGD =       GPIO(J, 5);

// Power on the DS5 plane - transition from default state to DS5
void board_power_on_ds5(void) {
    // Wait for V3P3A_DSW to be stable if it isn't already.  This rail powers
    // the EC so it is up, but ensure says it is good before powering anything
    // else.
    gpio_wait_indefinite(&V3P3A_PGOOD, true, "V3P3A_PGOOD");

    delay_ms(15);
    // Deep sleep well is up
    gpio_set(&PCH_DPWROK_EC, true);

    // Wait for the PCH to deassert SLP_SUS#, indicating that it is ready to
    // power up.  This also enables many power rails (in hardware).
    gpio_wait_indefinite(&SLP_SUS_N, true, "SLP_SUS_N");

    // Wait for RSMRST_PWRGD to assert - indicates that 5V is up and the SoC's
    // VCCIN_AUX regulator is enabled.
    gpio_wait_indefinite(&RSMRST_PWRGD, true, "RSMRST_PWRGD");

    // Wait to ensure the rails have been stable long enough before we could
    // release RSMRST#.
    delay_ms(50);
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
