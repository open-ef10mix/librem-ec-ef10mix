// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_PWM_H
#define _BOARD_PWM_H

#include <ec/pwm.h>

// Initialize PWM for this board, occurs earlier during init than board_init()
void pwm_init(void);

#endif // _BOARD_PWM_H
