// SPDX-License-Identifier: GPL-3.0-only

#include <board/pwm.h>
#include <arch/delay.h>

void pwm_blink_rgb_error(uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t old_r = DCR_OSNOT_R;
    uint8_t old_g = DCR_OSNOT_G;
    uint8_t old_b = DCR_OSNOT_B;

    for(uint8_t i=8; i>0; --i)
    {
        DCR_OSNOT_R = r;
        DCR_OSNOT_G = g;
        DCR_OSNOT_B = b;
        delay_ms(250);
        DCR_OSNOT_R = 0;
        DCR_OSNOT_G = 0;
        DCR_OSNOT_B = 0;
        delay_ms(250);
    }

    DCR_OSNOT_R = old_r;
    DCR_OSNOT_G = old_g;
    DCR_OSNOT_B = old_b;
}
