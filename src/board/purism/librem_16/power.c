// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/power.h>
#include <board/gpio.h>
#include <common/debug.h>
#include <ec/adc.h>
#include <ec/ec.h>

// Power-good from V3P3A_DSW
struct Gpio __code V3P3A_PGOOD =        GPIO(D, 5);
// RSMRST_PWRGD - aggregates V5A_PGOOD (+5V power good), PM_SLP_SUS#, and
// VCCIN_AUX_VR_PWRGD (enable signal for SoC's VCCIN_AUX regulator).
struct Gpio __code RSMRST_PWRGD =       GPIO(J, 5);
// VCC1P05_CPU power-good indicator to SoC
struct Gpio __code VCCST_PWRGD_OUT_EC = GPIO(A, 2);
// ALL_SYS_PWRGD, enables VCCCORE and VCCGT
struct Gpio __code ALL_SYS_PWRGD =      GPIO(C, 5);
// Ready signal from VCCORE/VCCGT regulator
struct Gpio __code IMVP9_VR_READY =     GPIO(H, 7);
struct Gpio __code PCH_PWROK =          GPIO(E, 5);
// Enable low strapping on PCH GPP_R2 (normal flash descriptor security).  There
// is no way to strap GPP_R2 high, this either straps it low or tristates.
struct Gpio __code EC_ME_LOCK =         GPIO(E, 0);
struct Gpio __code SYS_PWROK =          GPIO(B, 5);
// Power gate to USB-A ports
struct Gpio __code EC_USBPWR_EN =       GPIO(E, 1);

// Power on the DS5 plane - transition from default state to DS5
void board_power_on_ds5(void) {
    // Wait for V3P3A_DSW to be stable if it isn't already.  This rail powers
    // the EC so it is up, but ensure says it is good before powering anything
    // else.
    gpio_wait_indefinite(&V3P3A_PGOOD, true, "V3P3A_PGOOD");

    // Wait at least 20 ms before we could start powering on the S5 plane
    delay_ms(20);
}

// Power on the S5 plane - transition from DS5 to S5
bool board_power_on_s5(void) {
    // Deep sleep well is up
    gpio_set(&PCH_DPWROK_EC, true);

    // Wait for the PCH to deassert SLP_SUS#, indicating that it is ready to
    // power up.  This also enables many power rails (in hardware).
    if(!gpio_wait(&SLP_SUS_N, true, 10, "SLP_SUS_N"))
        return false;   // Traced by gpio_wait() and power logic

    // Wait for RSMRST_PWRGD to assert - indicates that 5V is up and the SoC's
    // VCCIN_AUX regulator is enabled.
    if(!gpio_wait(&RSMRST_PWRGD, true, 10, "RSMRST_PWRGD"))
        return false;

    // Wait to ensure the rails have been stable long enough before we could
    // release RSMRST#.
    delay_ms(50);

    // Tell the EC that VCC is up, we're about to release RSMRST#, enable eSPI.
    ec_vcc_power_status(true);
    // Deassert RSMRST#.  This SoC has a fully integrated voltage regular, there
    // are no other power rails to enable.
    gpio_set(&EC_RSMRST_N, true);
    // Wait at least 200 ms before we could assert the power button signal.
    delay_ms(200);

    return true;
}

// Power off the S5 plane - transition from S5 to DS5
void board_power_off_s5(void) {
    // This is not really implemented, but assert RSMRST# so power_event() does
    // not call this constantly when it wants to power off
    // We're asserting RSMRST#; tell the EC that VCC is down.  That resets the
    // enabled channels in the eSPI module, which is necessary for another boot;
    // the SoC must enable them again during S5 exit.
    ec_vcc_power_status(false);
    gpio_set(&EC_RSMRST_N, false);
    gpio_set(&PCH_DPWROK_EC, false);
}

bool board_system_power_good(void) {
    // Check if V1P05S_VCCST_PWRGD is above 0.89 V; monitored by voltage
    // comparator 1
    return (VCMPSTS & 0x20) ? true : false;
}

// Power on the S0 plane.  This occurs when the SoC leaves S3 or deeper, _and_
// the power rails are all up.  The SoC may have previously been in S5 or S3.
bool board_power_on_s0(void) {
    // Must wait 10 ms after V1P05S_VCCST_PWRGD comes up before proceeding
    delay_ms(10);

    // Tell SoC that V1P05CPU is up
    gpio_set(&VCCST_PWRGD_OUT_EC, true);
    delay_ms(10);

    // Enable VCCCORE and VCCGT
    gpio_set(&ALL_SYS_PWRGD, true);
    delay_ms(20);

    // Wait for the ready signal from the VCCCORE/VCCGT regulator.
    if(!gpio_wait(&IMVP9_VR_READY, true, 10, "IMVP9_VR_READY"))
        return false;

    // EC_ME_LOCK, when high, straps the PCH's GPP_R2 low.
    gpio_set(&EC_ME_LOCK, true);
    delay_ms(1);
    gpio_set(&PCH_PWROK, true);
    delay_ms(1);
    // We must release the strap on GPP_R2 after straps are sampled so this pin
    // can be used for the audio codec.  GPP_R2 has an internal pull-down of 20K
    // already during strap sampling, maybe it is not 100% reliable?
    gpio_set(&EC_ME_LOCK, false);
    delay_ms(99);

    gpio_set(&SYS_PWROK, true);
    gpio_set(&BKL_EN, true);
    gpio_set(&EC_USBPWR_EN, true);

    return true;
}

// Power off the S0 plane.  This occurs when the SoC enters S3 or deeper from
// S0, or if any power rail drops out.  The SoC may be entering S3 or S5.
void board_power_off_s0(void) {
    gpio_set(&SYS_PWROK, false);
    gpio_set(&ALL_SYS_PWRGD, false);
    delay_ms(5);

    gpio_set(&PCH_PWROK, false);
    gpio_set(&VCCST_PWRGD_OUT_EC, false);
    gpio_set(&BKL_EN, false);
}
