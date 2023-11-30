// SPDX-License-Identifier: GPL-3.0-only

#define BOARD_PWM_H_HIDE_DCR_DECLS
#include <board/pwm.h>

// PWM0 - Fan 0
volatile uint8_t __xdata __at(DCR_ADDR(0)) DCR_FAN0;
// PWM0 - Fan 1
volatile uint8_t __xdata __at(DCR_ADDR(1)) DCR_FAN1;
// PWM2-4 OS notification LED B/G/R
volatile uint8_t __xdata __at(DCR_ADDR(2)) DCR_OSNOT_B;
volatile uint8_t __xdata __at(DCR_ADDR(3)) DCR_OSNOT_G;
volatile uint8_t __xdata __at(DCR_ADDR(4)) DCR_OSNOT_R;
// PWM5 - Power LED duty cycle
volatile uint8_t __xdata __at(DCR_ADDR(5)) DCR_PWRLED;
// PWM6 - Keyboard backlight LED (using white_pwm strategy)
volatile uint8_t __xdata __at(DCR_ADDR(6)) DCR_KBLED;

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

    // Turn off fans, get controlled by PECI
    DCR_FAN0 = 0x00;
    DCR_FAN1 = 0x00;

    // turn off notification LED RGB
    DCR_OSNOT_B = 0x00; // B
    DCR_OSNOT_G = 0x00; // G
    DCR_OSNOT_R = 0x00; // R

    // enable power LED control full brightness
    DCR_PWRLED = 0xff;

    // keyboard backlight PWM, zero at init
    DCR_KBLED = 0x00;

    // Enable PWM
    ZTIER = (1 << 1);
}
