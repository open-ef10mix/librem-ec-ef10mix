// SPDX-License-Identifier: GPL-3.0-only

#include <board/pwm.h>

void pwm_init(void) {
    // Set T0CHSEL to TACH0A and T1CHSEL to TACH1A
    TSWCTLR = 0;

    // Disable PWM
    ZTIER = 0;

    // Use 32768 Hz clock for all clock groups except group 0.  Group 0 uses
    // the EC clock.
    PCFSR = 0b0001;

    // Use C0CPRS and CTR0 for all channels except PWM6.  PWM6 uses
    // C6MCPRS:C6CPRS.  All channels still use CTR0 since we never enable 4-CTR
    // mode.
    PCSSGL = 0;
    PCSSGH = 0x20;

    // Set clock prescaler to 0 + 1
    C0CPRS = 0;

    // Set channel 6 prescaler to divide by 2 (1+1)
    C6CPRS = 0x01;
    C6MCPRS = 0x00;

    // Set cycle time to 255 + 1
    CTR0 = 255;

    // disable open drain for all channels
    PWMODENR = 0x00;

    // Enable PWM
    ZTIER = (1 << 1);
}
