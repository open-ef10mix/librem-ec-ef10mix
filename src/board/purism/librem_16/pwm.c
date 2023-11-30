// SPDX-License-Identifier: GPL-3.0-only

#include <board/pwm.h>

void pwm_init(void) {
    // Set T0CHSEL to TACH0A and T1CHSEL to TACH1A
    TSWCTLR = 0;

    // Disable PWM
    ZTIER = 0;

    // Set prescalar clock frequency to 32768 Hz for all channels
    // Each of the 4 channels uses one bit from CLK6MSEL.G6MSEL[0-3] and one bit
    // from PCFSR.PCFS[0-3].  Set all to 0b00 = 32768 Hz.
    CLK6MSEL = 0b0000;
    PCFSR = 0b0000;

    // Use C0CPRS and CTR0 for all channels
    PCSSGL = 0;
    PCSSGH = 0;

    // Set clock prescaler to 0 + 1
    C0CPRS = 0;

    // Set cycle time to 255 + 1
    CTR0 = 255;

    // disable open drain for all channels
    PWMODENR = 0x00;

    PWMPOL = 0b00111000;    // Invert PWM3-5

    // Clear all outputs
    DCR0 = 0;   // PWR_LED
    DCR3 = 0;   // OS_RLED#
    DCR4 = 0;   // OS_GLED#
    DCR5 = 0;   // OS_BLED#

    // Enable PWM
    ZTIER = (1 << 1);
}
