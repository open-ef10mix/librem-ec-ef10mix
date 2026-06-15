// SPDX-License-Identifier: GPL-3.0-only

#define BOARD_PWM_H_HIDE_DCR_DECLS
#include <board/pwm.h>
#include <board/rgb.h>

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

    // Each of the 8 PWMs is assigned a prescaler (PCSSGL/PCSSGH).  Each of the
    // 4 prescalers (clock groups) is assigned a clock source (CLK5MSEL/PCFSR).
    //
    // Use channel 0 for the power LED and keyboard backlight:
    // * 32768 Hz clock, no prescale, cycle time 256 = 128 Hz PWM
    // * The power LED's breathing animation uses the hardware dimmer, which
    //   creates a smooth animation even with a low PWM frequency.
    // Use channel 1 for fans and the RGB LED channels:
    // * 6.14 MHz clock, no prescale, cycle time 256 = 23.98 kHz PWM
    // * Animations on the RGB LED are done by the EC firmware, and each change
    //   to the duty causes a discontinuity.  A high PWM frequency hides this
    //   discontinuity.
    //
    // Fans must target 21-28 kHz (target 25 kHz), 23.98 kHz is fine.

    // Assign clock sources - FreqEC*2/3 (6.14 MHz) for channel 1,
    // 32768 Hz elsewhere.
    // Each of the 4 channels uses one bit from CLK6MSEL.G6MSEL[0-3] and one bit
    // from PCFSR.PCFS[0-3].  0b00 = 32768 Hz, 0b01 = FreqEC, 0b10 = FreqEC*2/3.
    CLK6MSEL = 0b0010;
    PCFSR = 0b0000;

    // PWM 3-5 (RGB) and 7 (fans) use prescaler 1.  All others use
    // prescaler 0.
    PCSSGL = 0b01000000;
    //  PWM:--^ 3 2 1 0
    PCSSGH = 0b01000101;
    //  PWM:--^ 7 6 5 4

    // Set prescaler 0 (channel 0) to 0 + 1
    C0CPRS = 0;
    // Set prescaler 1 (channel 4) to 0 + 1
    C4MCPRS = 0;
    C4CPRS = 0;

    // In 1-CTR mode (the default), all groups use the cycle time from CTR0
    // (cycle time register 0).  In 4-CTR mode, each group has its own cycle
    // time.  For simplicity, we use cycle time 256 everywhere, in 1-CTR mode.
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
    rgb_off();
    DCR_FAN0 = 0;

    // Enable PWM
    ZTIER = (1 << 1);
}
