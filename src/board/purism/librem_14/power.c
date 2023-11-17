// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/power.h>
#include <common/debug.h>
#include <ec/pwm.h>
#include <librem_14/gpio.h>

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
void board_power_on_s5(void) {
    // See Figure 12-19 in Whiskey Lake Platform Design Guide
    // TODO - signal timing graph
    // See Figure 12-25 in Whiskey Lake Platform Design Guide
    // TODO - rail timing graph

#if HAVE_VA_EC_EN
    // Enable VCCPRIM_* planes - must be enabled prior to USB power in order to
    // avoid leakage
    GPIO_SET_DEBUG(VA_EC_EN, true);
    delay_ms(1);
#endif // HAVE_VA_EC_EN
    GPIO_SET_DEBUG(V105A_EN, true);
    GPIO_SET_DEBUG(V095A_EN, true);

    tPCH06;

#if HAVE_SUS_PWR_ACK
    // De-assert SUS_ACK# - TODO is this needed on non-dsx?
    GPIO_SET_DEBUG(SUS_PWR_ACK, true);
#endif // HAVE_SUS_PWR_ACK
    tPCH03;

#if HAVE_PCH_DPWROK_EC
    // Assert DSW_PWROK
    GPIO_SET_DEBUG(PCH_DPWROK_EC, true);
#endif // HAVE_PCH_DPWROK_EC

    // De-assert RSMRST#
    GPIO_SET_DEBUG(EC_RSMRST_N, true);

    // Wait for PCH stability
    tPCH18;

#if HAVE_EC_EN
    // Allow processor to control SUSB# and SUSC#
    GPIO_SET_DEBUG(EC_EN, true);
#endif // HAVE_EC_EN

    // Wait for SUSPWRDNACK validity
    tPLT01;
}

// Power off the S5 plane - transition from S5 to DS5
void board_power_off_s5(void) {
    // turn off notification LED RGB
    DCR2 = 0x00; // B
    DCR3 = 0x00; // G
    DCR4 = 0x00; // R

#if DEEP_SX
    // TODO
#else // DEEP_SX
    // De-assert PM_PWROK
    GPIO_SET_DEBUG(PM_PWROK, false);

#if HAVE_EC_EN
    // Block processor from controlling SUSB# and SUSC#
    GPIO_SET_DEBUG(EC_EN, false);
#endif // HAVE_EC_EN

    // De-assert RSMRST#
    GPIO_SET_DEBUG(EC_RSMRST_N, false);

    tPCH12;

    GPIO_SET_DEBUG(ALL_SYS_PWRGD_VRON, false);
    GPIO_SET_DEBUG(V095A_EN, false);
    GPIO_SET_DEBUG(V105A_EN, false);

#if HAVE_VA_EC_EN
    // Disable VCCPRIM_* planes
    GPIO_SET_DEBUG(VA_EC_EN, false);
#endif // HAVE_VA_EC_EN

#if HAVE_PCH_DPWROK_EC
    // De-assert DSW_PWROK
    GPIO_SET_DEBUG(PCH_DPWROK_EC, false);
#endif // HAVE_PCH_DPWROK_EC
    tPCH14;
#endif // DEEP_SX
}

bool board_system_power_good(void) {
    return gpio_get(&DDR3VR_PWRGD) && gpio_get(&V105A_PWRGD);
}

// Power on the S0 plane.  This occurs when the SoC leaves S3 or deeper, _and_
// the power rails are all up.  The SoC may have previously been in S5 or S3.
void board_power_on_s0(void) {
    // 1ms delay before bringing up VCCST_PWRGD, per ITE fw
    delay_ms(1);

    // ROP_VCCST_PWRGD_ON (GPIO F2)
    GPIO_SET_DEBUG(ROP_VCCST_PWRGD, true);

    // 3ms delay before bringing up ALL_SYS_PWRGD_VRON, per ITE fw
    delay_ms(3);

    // Set VR enable line (GPIO B5)
    GPIO_SET_DEBUG(ALL_SYS_PWRGD_VRON, true);

    // Wait for VR_READY / PCH_PWROK_EC to be asserted
    while (!gpio_get(&PCH_PWROK_EC)) {
        delay_ms(1);
        DEBUG("Waiting on PCH_PWROK to assert\n");
    }

    // 100ms delay between PCH_PWROK and SYS_PWROK assertion
    delay_ms(100);

    // Assert SYS_PWROK (GPIO E5); PCH will de-assert PLT_RST#
    GPIO_SET_DEBUG(PM_PWROK, true);
}

// Power off the S0 plane.  This occurs when the SoC enters S3 or deeper from
// S0, or if any power rail drops out.  The SoC may be entering S3 or S5.
void board_power_off_s0(void) {
    // Clear GPIOs in reverse order as set above

    // PCH_PWROK (GPIO G1) is not cleared by ITE fw; must stay high

    // De-assert SYS_PWROK (GPIO E5)
    GPIO_SET_DEBUG(PM_PWROK, false);

    // Clear GPIO B5
    GPIO_SET_DEBUG(ALL_SYS_PWRGD_VRON, false);

    // Clear GPIO F2
    GPIO_SET_DEBUG(ROP_VCCST_PWRGD, false);
}
