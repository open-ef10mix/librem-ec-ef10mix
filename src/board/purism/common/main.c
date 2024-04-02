// SPDX-License-Identifier: GPL-3.0-only

#include <8051.h>
#include <stdio.h>

#include <arch/arch.h>
#include <arch/delay.h>
#include <arch/time.h>
#include <board/battery.h>
#include <board/board.h>
#include <board/ecpm.h>
#include <board/gpio.h>
#include <board/gctrl.h>
#include <board/jack_detect.h>
#include <board/kbc.h>
#include <board/kbled.h>
#include <board/kbscan.h>
#include <board/keymap.h>
#include <board/lid.h>
#include <board/peci.h>
#include <board/pmc.h>
#include <board/power.h>
#include <board/leds.h>
#include <board/ps2.h>
#include <board/pwm.h>
#include <board/smbus.h>
#include <board/smfi.h>
#include <common/debug.h>
#include <common/field_log.h>
#include <common/macro.h>
#include <common/version.h>
#include <ec/ec.h>
#ifdef EC_HAS_WDT
    #include <ec/wdt.h>
#endif

#ifdef PARALLEL_DEBUG
    #include <board/parallel.h>
#endif // PARALLEL_DEBUG

void external_0(void) __interrupt(0) {}
// timer_0 is in time.c
void timer_0(void) __interrupt(1);
void external_1(void) __interrupt(2) {}
void timer_1(void) __interrupt(3) {}
void serial(void) __interrupt(4) {}
void timer_2(void) __interrupt(5) {}

uint8_t main_cycle = 0;

void init(void) {
    // Must happen first
    arch_init();
    ec_init();
    gctrl_init();
    field_log_init(); // No logging can occur before this point
    board_console_init();
    gpio_init();

    // Can happen in any order
    ecpm_init();
    kbc_init();
    kbled_init();
    leds_init();
#ifdef PARALLEL_DEBUG
    parallel_debug = false;
    if (parallel_init()) {
        parallel_debug = true;
    } else
#endif // PARALLEL_DEBUG
    {
        kbscan_init();
    }
    keymap_init();
    peci_init();
    pmc_init();
    pwm_init();
    smbus_init();
    smfi_init();
#ifdef EC_HAS_WDT
    wdt_init(WDT_TMO_26B);
    wdt_enable();
#endif

    //TODO: INTC

    INFO("\n\nPurism EC board '%s', version '%s'\n", board(), version());

    // Must happen last
    board_init();
}

// The 1-second event tends to collect a lot of slow work, but it is important
// that it doesn't take too long, since it impacts keystroke latency (or could
// miss keystrokes entirely).  If it exceeds this threshold, we trace a warning
// and log an event.
//
// It's OK if the 1-second even exceeds this amount in exceptional circumstances
// (problems, during power sequencing, etc.) when it is unlikely to impact
// keyboard usage.
enum {
    Event1sLimitMs =
#if !defined(I2C_DEBUGGER)
        // 30 ms is OK for production (no I2C console), this is fast enough
        // that keystrokes shouldn't be dropped even for fast typists.  This
        // much latency shouldn't have much impact outside of highly sensitive
        // applications like rhythm games.
        //
        // Avoid raising this limit, instead consider whether a task can be
        // broken up, staggered, optimized, etc.  Avoid tracing every 1 second
        // (this takes significant time even without I2C console), consider
        // constructing the trace manually with DEBUG_STR() (much faster
        // than printf formatted traces), consider raising to TRACE level, etc.
        30,
#elif LEVEL < LEVEL_TRACE
        // The I2C debug console adds a significant amount of time, and it isn't
        // enabled in production, so the threshold is increased a little.  The
        // I2C console adds about 13 ms due to battery status tracing.
        //
        // It would be ideal to bring this down, but it's not essential since it
        // is limited to debug builds, and the keyboard is still usable at this
        // level.  Avoid raising this.  Consider whether specific tracing should
        // instead occur at TRACE level, or if it is not really needed to spam
        // the console every 1 second.
        30 + 15,
#else
        // At TRACE level there is too much output for this measurement to be
        // very meaningful, and the keyboard will likely not be very usable.
        // But it still should not exceed 250 ms for the system to be operable.
        250,
#endif
};

void main(void) {
    init();

#if GPIO_DEBUG
    gpio_debug();
#endif

    uint16_t last_time = 0;
    for(main_cycle = 0; ; main_cycle++) {
        switch (main_cycle % 3) {
            case 0:
                // Handle power states
                power_event();
                leds_event();
                break;
            case 1:
#if PARALLEL_DEBUG
                if (!parallel_debug)
#endif // PARALLEL_DEBUG
                {
                    // Scans keyboard and sends keyboard packets
                    kbscan_event();
                }
                break;
            case 2:
                // Handle lid close/open
                lid_event();
                break;
        }

        if (main_cycle == 0) {
            uint16_t time = time16_get();
            // Measure each function, so if the event takes too long we can see
            // what caused it
            uint16_t time_peci, time_power, time_leds, time_battery,
                time_charger, time_jack, time_board;
            // Only run the following once a second
            if (time - last_time >= 1000) {
                last_time = time;

                // Updates fan status and temps
                peci_1s_event();
                time_peci = time16_get();

                power_1s_event();
                time_power = time16_get();

                // Update LED blinking.  Do this before battery_event() - if we
                // enter a blinking state now, it sets the initial state and we
                // don't want to 'blink' to the next state immediately.
                leds_1s_event();
                time_leds = time16_get();

                // Updates battery status
                battery_1s_event();
                time_battery = time16_get();

                battery_charger_1s_event();
                time_charger = time16_get();

#if HAVE_JACK_DETECT
                jack_detect_1s_event();
#endif
                time_jack = time16_get();

                board_1s_event();
                time_board = time16_get();

                // If the event took too long, warn and trace the function times
                if (time_board - time > Event1sLimitMs) {
                    WARN_EVENT(EventWarning1sEventSlow, "1s event took %u ms, over limit of %u ms\n",
                        time_board - time, Event1sLimitMs);
                    DEBUG("1s event: %u ms [peci:%u, power:%u, leds:%u, batt:%u, chg: %u, jack:%u, board:%u]\n",
                        time_board-time, time_peci-time, time_power-time_peci,
                        time_leds-time_power, time_battery-time_leds,
                        time_charger-time_battery, time_jack-time_charger,
                        time_board-time_jack);
                }
            }
        }

        // Board-specific events
        board_event();

        // Checks for keyboard/mouse packets from host
        kbc_event(&KBC);
        // Handles ACPI communication
        pmc_event(&PMC_1);
        // AP/EC communication over SMFI
        smfi_event();

#if HAVE_JACK_DETECT
        // Jack detect fast event
        jack_detect_event();
#endif

        // Idle until next timer interrupt
        //Disabled until interrupts used: PCON |= 1;

#ifdef EC_HAS_WDT
        wdt_trigger();
#endif
    }
}
