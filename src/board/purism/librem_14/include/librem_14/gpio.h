// SPDX-License-Identifier: GPL-3.0-only

#ifndef _LIBREM_14_GPIO_H
#define _LIBREM_14_GPIO_H

#include <board/gpio.h>

// GPIOs only used internally in Librem 14 implementation.

extern struct Gpio __code BT_EN;
// Caps Lock LED output
extern struct Gpio __code LED_CAPS_LOCK;
// Input of same signal given to PCH_PWROK on SoC, typically from the
// adjustable voltage regulator
extern struct Gpio __code PCH_PWROK_EC;
// SYS_PWROK output to SoC
extern struct Gpio __code PM_PWROK;
// RCIN# output to SoC
extern struct Gpio __code SB_KBCRST_N;
extern struct Gpio __code USB_PWR_EN_N;
extern struct Gpio __code WLAN_EN;
// Output controlling V095A rail
extern struct Gpio __code V095A_EN;
// Power-good input from V095A rail
extern struct Gpio __code V095A_PWRGD;
// Output controlling V105A rail
extern struct Gpio __code V105A_EN;
// Power-good input from V105A rail
extern struct Gpio __code V105A_PWRGD;
// Enable signal to adjustable voltage regulator, enabled when all rails are up
extern struct Gpio __code ALL_SYS_PWRGD_VRON;
// VCCST_PWRGD output to SoC
extern struct Gpio __code ROP_VCCST_PWRGD;
// Power-good input from memory power rail
extern struct Gpio __code DDR3VR_PWRGD;
extern struct Gpio __code PM_SLP_S0_N;
extern struct Gpio __code BAT_DETECT_N;
extern struct Gpio __code CHG_CELL_CFG;
extern struct Gpio __code BAT_CELL_SEL;

#endif
