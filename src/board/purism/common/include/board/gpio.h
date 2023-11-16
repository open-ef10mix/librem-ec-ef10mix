// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_GPIO_H
#define _BOARD_GPIO_H

#include <board/features.h>
#include <ec/gpio.h>

#define GPIO_ALT 0x00
#define GPIO_IN 0x80
#define GPIO_OUT 0x40
#define GPIO_UP 0x04
#define GPIO_DOWN 0x02

// Initialize GPIOs for the board
void gpio_init(void);
// Print GPIO debug state if enabled
void gpio_debug(void);

// GPIOs needed by common code.  Some of these can be controlled with HAVE_
// macros optionally defined by the board.  The needed GPIOs must be defined by
// the board.
extern struct Gpio __code ACIN_N;
extern struct Gpio __code AC_PRESENT;
extern struct Gpio __code BKL_EN;
extern struct Gpio __code BUF_PLT_RST_N;
extern struct Gpio __code CCD_EN;
extern struct Gpio __code DD_ON;
#if HAVE_EC_EN
extern struct Gpio __code EC_EN;
#endif
extern struct Gpio __code EC_RSMRST_N;
#if HAVE_LAN_WAKEUP_N
extern struct Gpio __code LAN_WAKEUP_N;
#endif
extern struct Gpio __code LED_AIRPLANE;
extern struct Gpio __code LED_BAT_CHG;
extern struct Gpio __code LED_BAT_WARN;
extern struct Gpio __code LED_PWR;
extern struct Gpio __code LED_CAPS_LOCK;
#if HAVE_LID_SW_N
extern struct Gpio __code LID_SW_N;
#elif HAVE_LID_SW
extern struct Gpio __code LID_SW;
#endif
#if HAVE_PCH_DPWROK_EC
extern struct Gpio __code PCH_DPWROK_EC;
#endif
extern struct Gpio __code PCH_PWROK_EC;
extern struct Gpio __code PM_PWROK;
extern struct Gpio __code PWR_BTN_N;
extern struct Gpio __code PWR_SW_N;
extern struct Gpio __code SB_KBCRST_N;
extern struct Gpio __code SCI_N;
#if HAVE_SLP_SUS_N
extern struct Gpio __code SLP_SUS_N;
#endif
#if HAVE_SUSWARN_N
extern struct Gpio __code SUSWARN_N;
#endif
#if HAVE_SUS_PWR_ACK
extern struct Gpio __code SUS_PWR_ACK;
#endif
extern struct Gpio __code SWI_N;
#if HAVE_VA_EC_EN
extern struct Gpio __code VA_EC_EN;
#endif
extern struct Gpio __code WLAN_PWR_EN;
extern struct Gpio __code V095A_EN;
extern struct Gpio __code V095A_PWRGD;
extern struct Gpio __code V105A_EN;
extern struct Gpio __code V105A_PWRGD;
extern struct Gpio __code ALL_SYS_PWRGD_VRON;
extern struct Gpio __code ROP_VCCST_PWRGD;
extern struct Gpio __code DDR3VR_PWRGD;
extern struct Gpio __code PM_SLP_S3_N;
extern struct Gpio __code PM_SLP_S4_N;
extern struct Gpio __code POWER_ETH_ON;
extern struct Gpio __code POWER_TP_ON;
// Only for KBLED==white_gpio in board.mk
extern struct Gpio __code KBD_BACKLIGHT_EN;
extern struct Gpio __code SMC_SHUTDOWN_N;
#if HAVE_JACK_DETECT
extern struct Gpio __code MIC_SELECT;
#endif
extern struct Gpio __code EC_MUTE_N;

#endif // _BOARD_GPIO_H
