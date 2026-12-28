// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_GPIO_H
#define _BOARD_GPIO_H

#include <board/features.h>
#include <ec/gpio.h>
#include <ec/espi.h>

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
//
// GPIOs ending in _N are active-low.  Outputs are changed by seting the port
// data.  The board can configure this for either push-pull or open-drain by
// initializing the EC's output type registers.  (Common code never "simulates"
// open drain by manipulating the port direction or output type itself except
// where specifically noted.)
//
// The kbled and leds strategies may also require GPIOs, refer to the source
// in kbled/ and leds/.

// AC present input signal
#if HAVE_ACIN_ACTIVE_HIGH
extern struct Gpio __code ACIN;
inline bool acin_is_present(void) { return gpio_get(&ACIN); }
#else
extern struct Gpio __code ACIN_N;
inline bool acin_is_present(void) { return !gpio_get(&ACIN_N); }
#endif
// AC present output signal to SoC
#if HAVE_AC_PRESENT_N
extern struct Gpio __code AC_PRESENT_N;
#else
extern struct Gpio __code AC_PRESENT;
#endif
#if HAVE_BKL_EN
// Backlight enable output.  Common code toggles this if the K_DISPLAY_TOGGLE
// key is pressed (but does not enable it).
extern struct Gpio __code BKL_EN;
#endif
#if HAVE_CCD_EN
// Webcam power enable output
extern struct Gpio __code CCD_EN;
#endif
// RSMRST# output to SoC.  Common code tests this to see if the S5 plane is
// powered.  board_power_on_s5() enables it (with sequencing appropriate for the
// board's SoC), and board_power_off_s5() disables it.
extern struct Gpio __code EC_RSMRST_N;
#if HAVE_LAN_WAKEUP_N
// LAN wakeup input
extern struct Gpio __code LAN_WAKEUP_N;
#endif
#if HAVE_LED_WLAN
// WLAN enabled LED output, active high
extern struct Gpio __code LED_WLAN;
#elif HAVE_LED_WLAN_N
// WLAN enabled LED output, active low
extern struct Gpio __code LED_WLAN_N;
#endif
// Caps lock LED output.  Active low, active high, or neither can be present
// (but not both).
#if HAVE_LED_CAPS_LOCK_N
extern struct Gpio __code LED_CAPS_LOCK_N;
#elif HAVE_LED_CAPS_LOCK
extern struct Gpio __code LED_CAPS_LOCK;
#endif
#if HAVE_LED_NUM_LOCK_N
extern struct Gpio __code LED_NUM_LOCK_N;
#endif
#if HAVE_LID_SW_N
// Lid switch input (active low).  Active low, active high, or neither can be
// present (but not both).
extern struct Gpio __code LID_SW_N;
#elif HAVE_LID_SW
// Lid switch input (active high)
extern struct Gpio __code LID_SW;
#endif
#if HAVE_PCH_DPWROK_EC
// Deep-sleep well power OK output to SoC DSW_PWROK.  Common code tests this to
// see if we still need to initialize the DS5 power plane (at startup);
// board_power_on_ds5() should assert it.
extern struct Gpio __code PCH_DPWROK_EC;
#endif
// PWRBTN# output to SoC
extern struct Gpio __code PWR_BTN_N;
// Power switch input from physical power switch
#if HAVE_PWR_SW_ACTIVE_HIGH
extern struct Gpio __code PWR_SW;
inline bool pwr_sw_n_get(void) { return !gpio_get(&PWR_SW); }
#else
extern struct Gpio __code PWR_SW_N;
inline bool pwr_sw_n_get(void) { return gpio_get(&PWR_SW_N); }
#endif
#if !EC_ESPI
// Output to trigger SCI, active-low.  Route to a GPIO on the SoC configured as
// active-low SCI.  Common code pulls low to trigger an SCI or tristates by
// configuring the pin as input.  EC_ESPI uses a virtual wire instead.
extern struct Gpio __code SCI_N;
#endif
#if HAVE_SLP_SUS_N
// SLP_SUS# input from SoC.  This only produces debug output from common code
// when a transition is observed.
extern struct Gpio __code SLP_SUS_N;
#endif
#if HAVE_SUSWARN_N
extern struct Gpio __code SUSWARN_N;
#endif
#if !EC_ESPI
// Output to trigger SMI, active-low.  EC_ESPI uses a virtual wire instead.
extern struct Gpio __code SWI_N;
#endif
#if HAVE_WLAN_PWR_EN
// Output controlling power to Wi-Fi/BT card
extern struct Gpio __code WLAN_PWR_EN;
#endif
#if EC_MODERN_STANDBY
// Input indicating C10 modern standby, SoC's CPU_C10_GATE# or SLP_S0#.
extern struct Gpio __code CPU_C10_GATE_N;
#endif
#if HAVE_POWER_ETH_ON
// Output controlling power to Ethernet interface
extern struct Gpio __code POWER_ETH_ON;
#endif
#if HAVE_POWER_TP_ON
// Output controlling power to touchpad
extern struct Gpio __code POWER_TP_ON;
#endif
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
#if HAVE_BAT_DETECT_N
// Battery sense - connected directly to a grounded pin on the battery
// connector, pulled high if no battery is connected.
extern struct Gpio __code BAT_DETECT_N;
#endif

// Getters/setters for signals that are virtual wires for eSPI or GPIOs
// otherwise.  Invalid virtual wires are treated as their reset states (see
// eSPI specification).
#if EC_ESPI
// eSPI uses virtual wires for these signals, no GPIOs are needed.
// PLTRST# - reset state is asserted (low)
inline bool get_pltrst_n() {return vw_get(&VW_PLTRST_N) == VWS_HIGH;}
// SLP_Sn# - reset state is asserted (low)
inline bool get_slp_s4_n() {return vw_get(&VW_SLP_S4_N) == VWS_HIGH;}
inline bool get_slp_s3_n() {return vw_get(&VW_SLP_S3_N) == VWS_HIGH;}
#else
// Non-eSPI boards must provide GPIOs for these.
// Buffered PLTRST# from SoC.  EC_ESPI uses a virtual wire instead.
extern struct Gpio __code BUF_PLT_RST_N;
// SLP_S3# input from SoC
extern struct Gpio __code PM_SLP_S3_N;
// SLP_S4# input from SoC
extern struct Gpio __code PM_SLP_S4_N;

inline bool get_pltrst_n() {return gpio_get(&BUF_PLT_RST_N);}
inline bool get_slp_s4_n() {return gpio_get(&PM_SLP_S4_N);}
inline bool get_slp_s3_n() {return gpio_get(&PM_SLP_S3_N);}
#endif

#endif // _BOARD_GPIO_H
