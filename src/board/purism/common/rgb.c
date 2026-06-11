// SPDX-License-Identifier: GPL-3.0-only

#include <board/rgb.h>
#include <board/pwm.h>
#include <arch/delay.h>

enum
{
    WhiteR = (BOARD_RGB_WHITE >> 16) & 0xFF,
    WhiteG = (BOARD_RGB_WHITE >> 8) & 0xFF,
    WhiteB = BOARD_RGB_WHITE & 0xFF,
};

// These are the RGB values actually specified with rgb_set_*(), so we can
// return the same values from rgb_get_*() even though the actual PWM values
// lose precision in calibration.
uint8_t __xdata rgb_r = 0, rgb_g = 0, rgb_b = 0;

void rgb_off(void)
{
    rgb_r = rgb_g = rgb_b = 0;
    DCR_OSNOT_R = DCR_OSNOT_G = DCR_OSNOT_B = 0;
}

uint8_t rgb_get_r(void)
{
    return rgb_r;
}

uint8_t rgb_get_b(void)
{
    return rgb_b;
}

uint8_t rgb_get_g(void)
{
    return rgb_g;
}

static uint8_t rgb_cal(uint8_t configured, uint8_t white)
{
    // The white point value is the result we should get for a configured value
    // of 0xFF = 255.
    //
    // The perfect calculation would be:
    //   actual = configured * white / 255
    //
    // But division by 255 in the EC is painful.  Division by 256 is trivial, so
    // approximate with:
    //   actual = configured * (white+1) / 256
    uint16_t cal = white;
    cal += 1;
    cal *= configured;
    cal >>= 8;
    return (uint8_t)cal;
}

void rgb_set_r(uint8_t r)
{
    rgb_r = r;
    DCR_OSNOT_R = rgb_cal(r, WhiteR);
}

void rgb_set_g(uint8_t g)
{
    rgb_g = g;
    DCR_OSNOT_G = rgb_cal(g, WhiteG);
}

void rgb_set_b(uint8_t b)
{
    rgb_b = b;
    DCR_OSNOT_B = rgb_cal(b, WhiteB);
}

void rgb_blink_rgb_error(uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t old_r = rgb_get_r();
    uint8_t old_g = rgb_get_g();
    uint8_t old_b = rgb_get_b();

    for(uint8_t i=8; i>0; --i)
    {
        rgb_set_r(r);
        rgb_set_g(g);
        rgb_set_b(b);
        delay_ms(250);
        rgb_off();
        delay_ms(250);
    }

    rgb_set_r(old_r);
    rgb_set_g(old_g);
    rgb_set_b(old_b);
}
