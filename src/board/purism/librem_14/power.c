// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/power.h>
#include <board/pwm.h>
#include <common/debug.h>
#include <librem_14/gpio.h>
#include <librem_14/events.h>

// VccRTC stable (55%) to RTCRST# high
#define tPCH01 delay_ms(9)
// VccDSW stable (95%) to RSMRST# high
#define tPCH02 delay_ms(10)
// VccPrimary stable (95%) to RSMRST# high
#define tPCH03 delay_ms(10)
// VccRTC stable (90%) to start of VccDSW voltage ramp
#define tPCH04 delay_ms(9)
// RTCRST# high to DSW_PWROK
#define tPCH05 delay_us(1)
// VccDSW 3.3 stable to VccPrimary 1.05V
#define tPCH06 delay_us(200)
// DSW_PWROK high to RSMRST# high
#define tPCH07 delay_ms(0)
// SLP_S3# de-assertion to PCH_PWROK assertion
#define tPCH08 delay_ms(1)
// SLP_A# high when ASW rails are stable (95%)
#define tPCH09 delay_ms(2, 4, 8, 16) //TODO
// PCH_PWROK low to VCCIO dropping 5%
#define tPCH10 delay_ns(400)
// SLP_SUS# asserting to VccPRIM dropping 5%
#define tPCH11 delay_ns(100)
// RSMRST# asserting to VccPRIM dropping 5%
#define tPCH12 delay_ns(400)
// DSW_PWROK falling to any of VccDSW, VccPRIM dropping 5%
#define tPCH14 delay_ns(400)
// De-assertion of RSMRST# to de-assertion of ESPI_RESET#
#if DEEP_SX
    #define tPCH18 delay_us(90)
#else
    #define tPCH18 delay_ms(95)
#endif
// DSW_PWROK assertion to SLP_SUS# de-assertion
#define tPCH32 delay_ms(95)
// RSMRST# de-assertion to SUSPWRDNACK valid
#define tPLT01 delay_ms(200)

// Power on the DS5 plane - transition from default state to DS5
void board_power_on_ds5(void) {
#if DEEP_SX
    // See Figure 12-18 in Whiskey Lake Platform Design Guide
    // | VCCRTC | RTCRST# | VCCDSW_3P3 | DSW_PWROK |
    // | tPCH01---------- |            |           |
    // | tPCH04----------------------- |           |
    // |        | tPCH05-------------------------- |
    // |        |         | tPCH02---------------- |

    // tPCH01 and tPCH02 combined make the longest delay
    tPCH01;
    tPCH02;

#if HAVE_PCH_DPWROK_EC
    // Deep sleep well is a-ok
    GPIO_SET_DEBUG(PCH_DPWROK_EC, true);
#endif // HAVE_PCH_DPWROK_EC
    // Wait for deep sleep well to propogate
    tPCH32;
#else // DEEP_SX
    // See Figure 12-19 in Whiskey Lake Platform Design Guide
    // | VCCRTC | RTCRST# | VccPRIM |
    // | tPCH01---------- |         |
    // | tPCH04-------------------- |

    // tPCH04 is the ideal delay
    tPCH04;
#endif // DEEP_SX
}

// Power on the S5 plane - transition from DS5 to S5
bool board_power_on_s5(void) {
    // See Figure 12-19 in Whiskey Lake Platform Design Guide
    // TODO - signal timing graph
    // See Figure 12-25 in Whiskey Lake Platform Design Guide
    // TODO - rail timing graph

    GPIO_SET_DEBUG(V105A_EN, true);
    GPIO_SET_DEBUG(V095A_EN, true);

    tPCH06;

    tPCH03;

#if HAVE_PCH_DPWROK_EC
    // Assert DSW_PWROK
    GPIO_SET_DEBUG(PCH_DPWROK_EC, true);
#endif // HAVE_PCH_DPWROK_EC

    // De-assert RSMRST#
    GPIO_SET_DEBUG(EC_RSMRST_N, true);

    // Wait for PCH stability
    tPCH18;

    // Wait for SUSPWRDNACK validity
    tPLT01;

    // Wait here for up to ~1 second until reaching S0.
    //
    // This doesn't really make sense - we're not powering up to S0 at this
    // point, that doesn't happen until the power button assertion is forwarded
    // to the PCH, which only happens once board_power_on_s5() returns.
    //
    // However, power sequencing is very sensitive and difficult to validate -
    // many devices may tolerate a sequence out of spec, but some will not.  So
    // the logic remains to avoid causing bricks in the field.
    for (int i = 0; i < 1000; i++) {
        // If we reached S0, exit this loop
        update_power_state();
        if (power_state == POWER_STATE_S0) {
            break;
        }

        // Check for VW changes
        #if EC_ESPI
            espi_event();
        #endif // EC_ESPI

        // Extra wait until SUSPWRDNACK is valid
        delay_ms(1);
    }

    return true;
}

// Power off the S5 plane - transition from S5 to DS5
void board_power_off_s5(void) {
    // turn off notification LED RGB
    DCR_OSNOT_B = 0x00; // B
    DCR_OSNOT_G = 0x00; // G
    DCR_OSNOT_R = 0x00; // R

#if DEEP_SX
    // TODO
#else // DEEP_SX
    // De-assert PM_PWROK
    GPIO_SET_DEBUG(PM_PWROK, false);

    // De-assert RSMRST#
    GPIO_SET_DEBUG(EC_RSMRST_N, false);

    tPCH12;

    GPIO_SET_DEBUG(ALL_SYS_PWRGD_VRON, false);
    GPIO_SET_DEBUG(V095A_EN, false);
    GPIO_SET_DEBUG(V105A_EN, false);

#if HAVE_PCH_DPWROK_EC
    // De-assert DSW_PWROK
    GPIO_SET_DEBUG(PCH_DPWROK_EC, false);
#endif // HAVE_PCH_DPWROK_EC
    tPCH14;
#endif // DEEP_SX
}

bool board_system_power_good(void) {
    // Keep track of the last state just so we can indicate events when they
    // change.
    static bool ddr3vr_pwrgd = false;
    static bool v105a_pwrgd = false;
    static bool v095a_pwrgd = false;

    // We don't need to know when these assertions change, we just want the
    // debug tracing for changes, ignore the results.
    has_gpio_assertion_changed("DDR3VR_PWRGD", &DDR3VR_PWRGD,
        &ddr3vr_pwrgd, true, L14EventInfoDdr3vrPgAsserted,
        L14EventInfoDdr3vrPgDeasserted);
    has_gpio_assertion_changed("V105A_PWRGD", &V105A_PWRGD,
        &v105a_pwrgd, true, L14EventInfoV105aPgAsserted,
        L14EventInfoV105aPgDeasserted);
    // V095A_PWRGD isn't actually checked, for historical reasons.  But we still
    // want to trace its changes.
    has_gpio_assertion_changed("V095A_PWRGD", &V095A_PWRGD,
        &v095a_pwrgd, true, L14EventInfoV095aPgAsserted,
        L14EventInfoV095aPgDeasserted);

    // No ALL_SYS_PWRGD available, so derive best we can
    // Use same GPIOs to detect as ITE fw
    return ddr3vr_pwrgd && v105a_pwrgd;
}

// Power on the S0 plane.  This occurs when the SoC leaves S3 or deeper, _and_
// the power rails are all up.  The SoC may have previously been in S5 or S3.
bool board_power_on_s0(void) {
    // 1ms delay before bringing up VCCST_PWRGD, per ITE fw
    delay_ms(1);

    // ROP_VCCST_PWRGD_ON (GPIO F2)
    GPIO_SET_DEBUG(ROP_VCCST_PWRGD, true);

    // 3ms delay before bringing up ALL_SYS_PWRGD_VRON, per ITE fw
    delay_ms(3);

    // Set VR enable line (GPIO B5)
    GPIO_SET_DEBUG(ALL_SYS_PWRGD_VRON, true);

    // Wait for VR_READY / PCH_PWROK_EC to be asserted.
    while (!gpio_get(&PCH_PWROK_EC)) {
        delay_ms(1);
        DEBUG("Waiting on PCH_PWROK to assert\n");
    }

    // 100ms delay between PCH_PWROK and SYS_PWROK assertion
    delay_ms(100);

    // Assert SYS_PWROK (GPIO E5); PCH will de-assert PLT_RST#
    GPIO_SET_DEBUG(PM_PWROK, true);

    return true;
}

// Power off the S0 plane.  This occurs when the SoC enters S3 or deeper from
// S0, or if any power rail drops out.  The SoC may be entering S3 or S5.
void board_power_off_s0(void) {
    // Clear GPIOs in reverse order as set above

    // De-assert SYS_PWROK (GPIO E5)
    GPIO_SET_DEBUG(PM_PWROK, false);

    // Clear GPIO B5
    GPIO_SET_DEBUG(ALL_SYS_PWRGD_VRON, false);

    // Clear GPIO F2
    GPIO_SET_DEBUG(ROP_VCCST_PWRGD, false);
}
