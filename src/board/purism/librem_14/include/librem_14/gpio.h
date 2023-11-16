// SPDX-License-Identifier: GPL-3.0-only

#ifndef _LIBREM_14_GPIO_H
#define _LIBREM_14_GPIO_H

#include <board/gpio.h>

// GPIOs only used internally in Librem 14 implementation.

extern struct Gpio __code BT_EN;
// Caps Lock LED output
extern struct Gpio __code LED_CAPS_LOCK;
// RCIN# output to SoC
extern struct Gpio __code SB_KBCRST_N;
extern struct Gpio __code USB_PWR_EN_N;
extern struct Gpio __code WLAN_EN;
extern struct Gpio __code PM_SLP_S0_N;
extern struct Gpio __code BAT_DETECT_N;
extern struct Gpio __code CHG_CELL_CFG;
extern struct Gpio __code BAT_CELL_SEL;

#endif
