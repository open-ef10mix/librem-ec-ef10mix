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

// Set a GPIO, and print new state on debug output
#define GPIO_SET_DEBUG(G, V) { \
    DEBUG("%s = %s\n", #G, V ? "true" : "false"); \
    gpio_set(&G, V); \
}

// GPIOs needed by common code.  Some of these can be controlled with HAVE_
// macros optionally defined by the board.  The needed GPIOs must be defined by
// the board.
//
// GPIOs ending in _N are active-low.  Outputs are changed by seting the port
// data.  The board can configure this for either push-pull or open-drain by
// initializing the EC's output type registers.  (Common code never "simulates"
// open drain by manipulating the port direction or output type itself except
// where specifically noted.)

// AC present input signal
extern struct Gpio __code ACIN_N;
// AC present output signal to SoC
extern struct Gpio __code AC_PRESENT;
// Backlight enable output
extern struct Gpio __code BKL_EN;
// Buffered PLTRST# from SoC
extern struct Gpio __code BUF_PLT_RST_N;
// Webcam power enable output
extern struct Gpio __code CCD_EN;
#if HAVE_EC_EN
extern struct Gpio __code EC_EN;
#endif
// RSMRST# output to SoC
extern struct Gpio __code EC_RSMRST_N;
#if HAVE_LAN_WAKEUP_N
// LAN wakeup input
extern struct Gpio __code LAN_WAKEUP_N;
#endif
// Airplane mode LED output
extern struct Gpio __code LED_AIRPLANE;
// "Charging" battery LED output
extern struct Gpio __code LED_BAT_CHG;
// "Warning" battery LED output
extern struct Gpio __code LED_BAT_WARN;
// Power LED output
extern struct Gpio __code LED_PWR;
#if HAVE_LID_SW_N
// Lid switch input (active low).  Active low, active high, or neither can be
// present (but not both).
extern struct Gpio __code LID_SW_N;
#elif HAVE_LID_SW
// Lid switch input (active high)
extern struct Gpio __code LID_SW;
#endif
#if HAVE_PCH_DPWROK_EC
// Deep-sleep well power OK output to SoC DSW_PWROK
extern struct Gpio __code PCH_DPWROK_EC;
#endif
// Input of same signal given to PCH_PWROK on SoC, typically from the
// adjustable voltage regulator
extern struct Gpio __code PCH_PWROK_EC;
// SYS_PWROK output to SoC
extern struct Gpio __code PM_PWROK;
// PWRBTN# output to SoC
extern struct Gpio __code PWR_BTN_N;
// Power switch input from physical power switch
extern struct Gpio __code PWR_SW_N;
#if !EC_ESPI
// Output to trigger SCI, active-low.  Route to a GPIO on the SoC configured as
// active-low SCI.  Common code pulls low to trigger an SCI or tristates by
// configuring the pin as input.  EC_ESPI uses a virtual wire instead.
extern struct Gpio __code SCI_N;
#endif
#if HAVE_SLP_SUS_N
// SLP_SUS# input from SoC
extern struct Gpio __code SLP_SUS_N;
#endif
#if HAVE_SUSWARN_N
extern struct Gpio __code SUSWARN_N;
#endif
#if HAVE_SUS_PWR_ACK
extern struct Gpio __code SUS_PWR_ACK;
#endif
#if !EC_ESPI
// Output to trigger SMI, active-low.  EC_ESPI uses a virtual wire instead.
extern struct Gpio __code SWI_N;
#endif
#if HAVE_VA_EC_EN
extern struct Gpio __code VA_EC_EN;
#endif
// Output controlling power to Wi-Fi/BT card
extern struct Gpio __code WLAN_PWR_EN;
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
// SLP_S3# input from SoC
extern struct Gpio __code PM_SLP_S3_N;
// SLP_S4# input from SoC
extern struct Gpio __code PM_SLP_S4_N;
#if HAVE_POWER_ETH_ON
// Output controlling power to Ethernet interface
extern struct Gpio __code POWER_ETH_ON;
#endif
#if HAVE_POWER_TP_ON
// Output controlling power to touchpad
extern struct Gpio __code POWER_TP_ON;
#endif
// Output controlling keyboard backlight.  Only for KBLED==white_gpio in
// board.mk
extern struct Gpio __code KBD_BACKLIGHT_EN;
// Power latch shutoff output.  Set low to disable power to system when AC is
// disconnected.
extern struct Gpio __code SMC_SHUTDOWN_N;
#if HAVE_JACK_DETECT
// Mic select output to codec, when EC participates in jack detection.  This is
// briefly pushed high when a jack is inserted, then tristated (by changing the
// output type).  Pulls low when no jack is present.
extern struct Gpio __code MIC_SELECT;
#endif
// Output muting audio amplifier
extern struct Gpio __code EC_MUTE_N;

#endif // _BOARD_GPIO_H
