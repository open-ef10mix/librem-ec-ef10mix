// SPDX-License-Identifier: GPL-3.0-only

#define BOARD_PWM_H_HIDE_DCR_DECLS
#include <board/pwm.h>

// Power LED - PWM0
volatile uint8_t __xdata __at(DCR_ADDR(0)) DCR_PWRLED;
volatile uint8_t __xdata __at(PWMNLHE_ADDR(0)) PWMLHE_PWRLED;
// Keyboard backlight - PWM1
volatile uint8_t __xdata __at(DCR_ADDR(1)) DCR_KBLED;
// OS RGB LED - PWM3-5
volatile uint8_t __xdata __at(DCR_ADDR(3)) DCR_OSNOT_R;
volatile uint8_t __xdata __at(DCR_ADDR(4)) DCR_OSNOT_G;
volatile uint8_t __xdata __at(DCR_ADDR(5)) DCR_OSNOT_B;
// Fan PWM output (both) - PWM7
volatile uint8_t __xdata __at(DCR_ADDR(7)) DCR_FAN0;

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

    // Power LED dimming control: max duty 0xFF, step size 1 (inc. and dec.)
    PWM0LCR1 = 0x30;
    // Power LED dimming delays: 1/4 sec at minimum and maximum duty
    PWM0LCR2 = 0x22;

    // Clear all outputs
    DCR_PWRLED = 0;
    DCR_KBLED = 0;
    DCR_OSNOT_R = 0;
    DCR_OSNOT_G = 0;
    DCR_OSNOT_B = 0;
    DCR_FAN0 = 0;

    // Enable PWM
    ZTIER = (1 << 1);
}
