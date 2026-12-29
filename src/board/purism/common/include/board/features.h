// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_FEATURES_H
#define _BOARD_FEATURES_H

// Feature toggles.  This file defines the default state for each feature if the
// board does not define it.  Define the toggles that must be changed in
// board.mk on the compiler command line.

#ifndef DEEP_SX
    // Platform does not currently support Deep Sx
    #define DEEP_SX 0
#endif

// EC participates in headset jack detection
#ifndef HAVE_JACK_DETECT
    #define HAVE_JACK_DETECT 0
#endif

#ifndef HAVE_LAN_WAKEUP_N
    #define HAVE_LAN_WAKEUP_N 0
#endif

// Board has active-low lid switch GPIO
#ifndef HAVE_LID_SW_N
    #define HAVE_LID_SW_N 0
#endif

// Board has active-high lid switch GPIO
#ifndef HAVE_LID_SW
    #define HAVE_LID_SW 0
#endif

// Board has active-high WLAN GPIO
#ifndef HAVE_LED_WLAN
    #define HAVE_LED_WLAN 0
#endif

// Board has active-low WLAN GPIO
#ifndef HAVE_LED_WLAN_N
    #define HAVE_LED_WLAN_N 0
#endif

#ifndef HAVE_LED_NUM_LOCK_N
    #define HAVE_LED_NUM_LOCK_N 0
#endif

#ifndef HAVE_PCH_DPWROK_EC
    #define HAVE_PCH_DPWROK_EC 1
#endif

#ifndef HAVE_SUSWARN_N
    #define HAVE_SUSWARN_N 0
#endif

#ifndef HAVE_XLP_OUT
    #define HAVE_XLP_OUT 1
#endif

// Fan 1 PWM output is present (Fan 0 is always present)
#ifndef HAVE_PWM_FAN1
    #define HAVE_PWM_FAN1 0
#endif

#ifndef HAVE_PECI
    #define HAVE_PECI 1
#endif

// Board uses active-high AC_IN instead of active-low ACIN_N
#ifndef HAVE_ACIN_ACTIVE_HIGH
    #define HAVE_ACIN_ACTIVE_HIGH 0
#endif

// Board uses active-high PWR_SW instead of active-low PWR_SW_N
#ifndef HAVE_PWR_SW_ACTIVE_HIGH
    #define HAVE_PWR_SW_ACTIVE_HIGH 0
#endif

// EC-side forced power-off hold duration in ms (0 disables)
#ifndef HAVE_PWR_BTN_FORCE_OFF_MS
    #define HAVE_PWR_BTN_FORCE_OFF_MS 0
#endif

// Non-blocking power-button release debounce in ms (0 disables)
#ifndef HAVE_PWR_BTN_RELEASE_DEBOUNCE_MS
    #define HAVE_PWR_BTN_RELEASE_DEBOUNCE_MS 0
#endif

// Board uses active-low AC_PRESENT_N output instead of active-high AC_PRESENT
#ifndef HAVE_AC_PRESENT_N
    #define HAVE_AC_PRESENT_N 0
#endif

#ifndef HAVE_BKL_EN
    #define HAVE_BKL_EN 1
#endif

#ifndef HAVE_CCD_EN
    #define HAVE_CCD_EN 1
#endif

#ifndef HAVE_WLAN_PWR_EN
    #define HAVE_WLAN_PWR_EN 1
#endif

// Board has active-low battery detect GPIO
#ifndef HAVE_BAT_DETECT_N
    #define HAVE_BAT_DETECT_N 1
#endif

// Board lacks RTC well battery backup (BRAM will reset if system powers off)
#ifndef LACK_RTC_WELL_BATTERY
    #define LACK_RTC_WELL_BATTERY 0
#endif

#ifndef HAVE_PMC2_VERSION_SPOOF
    #define HAVE_PMC2_VERSION_SPOOF 0
#endif

#ifndef SCI_CODE_AC
    #define SCI_CODE_AC 0x16
#endif

#ifndef SCI_CODE_LID_OPEN
    #define SCI_CODE_LID_OPEN 0x1B
#endif

#ifndef SCI_CODE_LID_CLOSE
    #define SCI_CODE_LID_CLOSE 0x1B
#endif

#endif
