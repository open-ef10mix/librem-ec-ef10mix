// SPDX-License-Identifier: GPL-3.0-only

#include <8051.h>
#include <stdio.h>

#include <arch/arch.h>
#include <arch/delay.h>
#include <arch/time.h>
#include <board/battery.h>
#include <board/board.h>
#include <board/bram.h>
#include <board/ecpm.h>
#include <board/espi.h>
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
#include <board/rgb.h>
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

    // GPIOs must be before remaining init.  Avoid tracing here, as it will
    // confusingly appear before the startup trace (would look like the end of
    // the prior log).
    gpio_init();

    // Console should be up now if enabled and connected.  Remaining init might
    // trace, we want the board init trace first.
    INFO("\n\nPurism EC board '%s', version '%s'\n", board(), version());
    INFO("2025-09-23 04:27 PM\n");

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
#if HAVE_PECI
    peci_init();
#endif
    pmc_init();
    pwm_init();
    smbus_init();
    smfi_init();
#ifdef EC_HAS_WDT
    wdt_start();
#endif
    bram_init();

    //TODO: INTC

#if HAVE_JACK_DETECT
    jack_detect_trace_initial_state();
#endif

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
        // I2C console adds about 11 ms due to battery status tracing.  This
        // mostly only occurs when the I2C console is _connected_ (not if it is
        // enabled but not connected), but we can't detect that here easily.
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

// Track checkpoint times in an array of timestamps (like "laps" on a
// stopwatch).  Used to measure each part of the 1s events, so we can identify
// delays.
static void stopwatch_checkpoint(uint16_t __xdata *checkpoints, uint8_t __idata *next_idx)
{
    checkpoints[*next_idx] = time16_get();
    ++*next_idx;
}

// Check if the 1s event took too long, and if so, trace the checkpoint data.
static void trace_long_1s(uint16_t start_time, uint16_t __xdata *checkpoints,
    const char __code * const __code *labels, uint8_t count)
{
    if (checkpoints[count-1] - start_time <= Event1sLimitMs)
        return; // Below limit, do nothing

    // This tracing should be as fast as possible too so we don't make a slow 1s
    // event much worse.  WARN_EVENT has no formatting parameters since they are
    // slow in printf(), the rest is manually constructed.
    WARN_EVENT(EventWarning1sEventSlow, "1s event exceeded limit\n");
    DEBUG_U16(checkpoints[count-1] - start_time);
    DEBUG_STR(" ms elapsed, exceeds limit of ");
    DEBUG_U16(Event1sLimitMs);
    DEBUG_STR(" ms\n");
    for(uint8_t i=0; i<count; ++i) {
        DEBUG_STR(labels[i]);
        DEBUG_STR(": ");
        DEBUG_U16(checkpoints[i] - start_time);
        DEBUG_CHR(' ');
        start_time = checkpoints[i];
    }
    DEBUG_ENDL();
}

const char __code * const __code label_1s_checkpoints_phase1[] = {
    "peci", "power", "leds", "batt"
};
const char __code * const __code label_1s_checkpoints_phase2[] = {
    "log", "chg", "jack", "board"
};
// Size this for the longest phase
uint16_t __xdata checkpoint_times[ARRAY_SIZE(label_1s_checkpoints_phase1)];

static void check_1s_event(void)
{
    static uint16_t last_time = 0;
    static bool next_phase = false;  // Which staggered phase to execute next (there are only 2)

    uint16_t time = time16_get();
    if (time - last_time < 500)
        return; // Not ready yet

    last_time = time;

    uint8_t next_idx = 0;
    const char __code * const __code *labels;
    if (!next_phase) {
        labels = label_1s_checkpoints_phase1;

        // Updates fan status and temps
#if HAVE_PECI
        peci_1s_event();
#endif
        stopwatch_checkpoint(checkpoint_times, &next_idx);

        power_1s_event();
        stopwatch_checkpoint(checkpoint_times, &next_idx);

        // Update LED blinking.  Do this before battery_event() - if we
        // enter a blinking state now, it sets the initial state and we
        // don't want to 'blink' to the next state immediately.
        leds_1s_event();
        stopwatch_checkpoint(checkpoint_times, &next_idx);

        // Updates battery status
        battery_1s_event();
        stopwatch_checkpoint(checkpoint_times, &next_idx);
    } else {
        labels = label_1s_checkpoints_phase2;

        field_log_1s_event();
        stopwatch_checkpoint(checkpoint_times, &next_idx);

        // Update battery charger
        battery_charger_1s_event();
        stopwatch_checkpoint(checkpoint_times, &next_idx);

#if HAVE_JACK_DETECT
        // Update jack detect
        jack_detect_1s_event();
#endif
        stopwatch_checkpoint(checkpoint_times, &next_idx);

        // Board 1s event
        board_1s_event();
        stopwatch_checkpoint(checkpoint_times, &next_idx);
    }

    next_phase = !next_phase;

    trace_long_1s(time, checkpoint_times, labels, next_idx);
}

void main(void) {
    init();

#if GPIO_DEBUG
    gpio_debug();
#endif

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
            check_1s_event();
        }

        // Board-specific events
        board_event();

        // Checks for keyboard/mouse packets from host
        kbc_event(&KBC);
        // Handles ACPI communication
        pmc_event(&PMC_1);
#if HAVE_PMC2
        pmc_event(&PMC_2);
#endif
        // AP/EC communication over SMFI
        smfi_event();

#if EC_ESPI
        // eSPI state transitions / handshaking
        espi_event();
#endif

#if HAVE_JACK_DETECT
        // Jack detect fast event
        jack_detect_event();
#endif

        rgb_event();

        // Idle until next timer interrupt
        //Disabled until interrupts used: PCON |= 1;

#ifdef EC_HAS_WDT
        wdt_trigger();
#endif
    }
}
