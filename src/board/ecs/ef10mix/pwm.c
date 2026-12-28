// SPDX-License-Identifier: GPL-3.0-only

#define BOARD_PWM_H_HIDE_DCR_DECLS
#include <board/pwm.h>

volatile uint8_t __xdata __at(DCR_ADDR(0)) DCR_FAN0;
volatile uint8_t __xdata __at(DCR_ADDR(2)) DCR_OSNOT_B;
volatile uint8_t __xdata __at(DCR_ADDR(3)) DCR_OSNOT_G;
volatile uint8_t __xdata __at(DCR_ADDR(4)) DCR_OSNOT_R;

void pwm_init(void)
{
    ZTIER = 0;
    DCR_FAN0 = 0;
    DCR_OSNOT_R = 0;
    DCR_OSNOT_G = 0;
    DCR_OSNOT_B = 0;
}
