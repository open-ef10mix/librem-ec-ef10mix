// SPDX-License-Identifier: GPL-3.0-only

#include <board/gpio.h>
#include <common/debug.h>

struct Gpio __code ACIN_N =             GPIO(I, 1);
struct Gpio __code AC_PRESENT =         GPIO(C, 0);
struct Gpio __code BKL_EN =             GPIO(F, 5);
struct Gpio __code BUF_PLT_RST_N =      GPIO(J, 7);
struct Gpio __code CCD_EN =             GPIO(G, 1);
struct Gpio __code EC_RSMRST_N =        GPIO(H, 0);
// TODO: active low
// TODO: M.2 socket is also connected to this, probably can work as open-drain
// (either can light LED), is that OK?
struct Gpio __code LED_AIRPLANE =       GPIO(H, 3);   // Open-drain
// TODO - LED_BAT_FULL, GPC6, active low
// TODO - active low
struct Gpio __code LED_BAT_CHG =        GPIO(A, 6);
// TODO - active low
struct Gpio __code LED_BAT_WARN =       GPIO(C, 6);
// TODO - active low
struct Gpio __code LED_PWR =            GPIO(A, 0);
struct Gpio __code PCH_DPWROK_EC =      GPIO(C, 4);
//struct Gpio __code PCH_PWROK_EC =       GPIO(E, 5);
//struct Gpio __code PM_PWROK =           GPIO(B, 5);
struct Gpio __code PWR_BTN_N =          GPIO(F, 4);
struct Gpio __code PWR_SW_N =           GPIO(B, 3);
struct Gpio __code SCI_N =              GPIO(D, 3);
struct Gpio __code SWI_N =              GPIO(D, 4);
struct Gpio __code WLAN_PWR_EN =        GPIO(E, 3);
//struct Gpio __code ROP_VCCST_PWRGD =    GPIO(A, 2); // Open-drain
//struct Gpio __code DDR3VR_PWRGD =       GPIO(J, 2);
struct Gpio __code PM_SLP_S3_N =        GPIO(I, 7);
struct Gpio __code PM_SLP_S4_N =        GPIO(I, 6);
struct Gpio __code KBD_BACKLIGHT_EN =   GPIO(A, 1);
struct Gpio __code SMC_SHUTDOWN_N =     GPIO(H, 5);
struct Gpio __code EC_MUTE_N =          GPIO(D, 7);
struct Gpio __code BAT_DETECT_N =       GPIO(H, 6);

void gpio_init(void) {
    DEBUG("STUB: gpio_init\n");
}

void gpio_debug(void) {
    DEBUG("STUB: gpio_debug\n");
}
