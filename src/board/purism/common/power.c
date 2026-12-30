// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <arch/time.h>
#include <board/acpi.h>
#include <board/battery.h>
#include <board/board.h>
#include <board/bram.h>
#include <board/config.h>
#include <board/fan.h>
#include <board/features.h>
#include <board/gpio.h>
#include <board/kbled.h>
#include <board/kbscan.h>
#include <board/lid.h>
#include <board/peci.h>
#include <board/power.h>
#include <board/pwm.h>
#include <board/leds.h>
#include <board/pmc.h>
#include <board/pnp.h>
#include <board/rgb.h>
#include <common/debug.h>
#include <common/field_log.h>
#include <ec/pwm.h>

#include <ec/espi.h>
#if EC_ESPI
    #include <board/espi.h>
#endif

extern uint8_t main_cycle;

enum PowerState power_state = POWER_STATE_DEFAULT;
// Elapsed timer started when we enter the current power state.
static uint16_t power_state_elapsed_start = 0;

// PECI result codes documented in Intel 326199-004 section 7.1.2
enum PeciResult
{
    PeciResultOk = 0x40,
    // Processor could not generate the response, try again
    PeciResultTimeoutNoResponse = 0x80,
    // Processor could not service the command, try again
    PeciResultTimeoutNoResources = 0x81,
    // Unknown or invalid request, do not retry
    PeciResultInvalidRequest = 0x90,
    // Internal logic error, do not retry
    PeciResultLogicError = 0x91,
};

#if HAVE_PECI
// Last PL4 setting we sent, in watts.  It is updated after the CPU responds
// successfully, so this should always match the CPU's PL4 setting.  The CPU
// does not retain this setting in any sleep state, so power_event() resets it
// to 0 if we are not in S0.
uint8_t last_pl4_watts = 0;
#endif

enum PowerState calculate_power_state(void) {

    if (get_slp_s3_n()) {
        // S3, S4, and S5 planes powered
        return POWER_STATE_S0;
    }

    if (get_slp_s4_n()) {
        // S4 and S5 planes powered
        return POWER_STATE_S3;
    }

    if (gpio_get(&EC_RSMRST_N)) {
        // S5 plane powered
        return POWER_STATE_S5;
    }
#if HAVE_PCH_DPWROK_EC && DEEP_SX
    if (!gpio_get(&PCH_DPWROK_EC)) {
        return POWER_STATE_DEFAULT;
    }
#endif // HAVE_PCH_DPWROK_EC && DEEP_SX

    return POWER_STATE_DS5;
}

void update_power_state(void) {
    enum PowerState new_power_state = calculate_power_state();
    if (power_state != new_power_state) {
        power_state = new_power_state;
        power_state_elapsed_start = elapsed_time_saturating_start();

    #if LEVEL >= LEVEL_DEBUG
        switch (power_state) {
            case POWER_STATE_DEFAULT:
                INFO_EVENT(EventInfoPowerStateDefault, "POWER_STATE_DEFAULT\n");
                break;
            case POWER_STATE_DS5:
                INFO_EVENT(EventInfoPowerStateDs5, "POWER_STATE_DS5\n");
                break;
            case POWER_STATE_S5:
                INFO_EVENT(EventInfoPowerStateS5, "POWER_STATE_S5\n");
                break;
            case POWER_STATE_DS3:
                INFO_EVENT(EventInfoPowerStateDs3, "POWER_STATE_DS3\n");
                break;
            case POWER_STATE_S3:
                INFO_EVENT(EventInfoPowerStateS3, "POWER_STATE_S3\n");
                break;
            case POWER_STATE_S0:
                INFO_EVENT(EventInfoPowerStateS0, "POWER_STATE_S0\n");
                break;
        }
    #endif
    }
}

// Get the amount of time elapsed since we entered the current power state (in
// ms), saturating at 32.768 seconds.
static uint16_t power_state_elapsed(void) {
    return elapsed_time_saturating_elapsed(&power_state_elapsed_start);
}

// Enable deep sleep well power
static void power_on_ds5(void) {
    INFO_EVENT(EventInfoPowerOnDs5, "%02X: power_on_ds5\n", main_cycle);

    board_power_on_ds5();

    update_power_state();
}

// Enable S5 power
static void power_on_s5(void) {
    INFO_EVENT(EventInfoPowerOnS5, "%02X: power_on_s5\n", main_cycle);

    if(!board_power_on_s5())
    {
        WARN_EVENT(EventWarningPowerOnS5Failed,
            "%02X: board_power_on_s5() failed, powering off again\n",
            main_cycle);
        board_power_off_s5();
        // Blink red, failed to power on S5 plane
        rgb_blink_rgb_error(0xFF, 0, 0);
        return;
    }

    update_power_state();
}

static void power_off_s5(void) {
    INFO_EVENT(EventInfoPowerOffS5, "%02X: power_off_s5\n", main_cycle);

    GPIO_SET_DEBUG(EC_MUTE_N, false);
#if HAVE_POWER_TP_ON
    GPIO_SET_DEBUG(POWER_TP_ON, false);		// no need for TP in S5
#endif
#if HAVE_CCD_EN
    GPIO_SET_DEBUG(CCD_EN, false);		// no need for camera in S5
#endif
#if HAVE_POWER_ETH_ON
    GPIO_SET_DEBUG(POWER_ETH_ON, false);	// power off ethernet
#endif
#if HAVE_WLAN_PWR_EN
    GPIO_SET_DEBUG(WLAN_PWR_EN, false);		// power down WiFi/BT
#endif
#if HAVE_LED_WLAN
    GPIO_SET_DEBUG(LED_WLAN, false);
#elif HAVE_LED_WLAN_N
    GPIO_SET_DEBUG(LED_WLAN_N, true);
#endif

    board_power_off_s5();

    update_power_state();

    bram_save();
}

static void power_on_s0(void) {
    INFO_EVENT(EventInfoPowerOnS0, "%02X: power_on_s0\n", main_cycle);
    if(!board_power_on_s0())
    {
        WARN_EVENT(EventWarningPowerOnS0Failed,
            "%02X: board_power_on_s0() failed, powering off again\n",
            main_cycle);
        // Power off to DS5.  Just disabling the S0 plane may not be sufficient.
        // If PCH_PWROK, etc. were never asserted, they won't drop out by
        // powering off S0, and we'll sit in S0 with the PCH waiting for us to
        // assert them.
        board_power_off_s0();
        board_power_off_s5();
        // Blink yellow, failed to power on S0 plane
        rgb_blink_rgb_error(0xFF, 0xFF, 0);
        return;
    }

    // Power on touchpad, camera, wifi/BT, ethernet, killswitch LEDs,
    // LCD backlight.  Unmute the audio class-D amp.
#if HAVE_POWER_TP_ON
    GPIO_SET_DEBUG(POWER_TP_ON, true);
#endif
#if HAVE_CCD_EN
    GPIO_SET_DEBUG(CCD_EN, true);
#endif
#if HAVE_POWER_ETH_ON
    GPIO_SET_DEBUG(POWER_ETH_ON, true);
#endif
#if HAVE_WLAN_PWR_EN
    GPIO_SET_DEBUG(WLAN_PWR_EN, true);
#endif
#if HAVE_LED_WLAN
    GPIO_SET_DEBUG(LED_WLAN, true);
#elif HAVE_LED_WLAN_N
    GPIO_SET_DEBUG(LED_WLAN_N, false);
#endif
#if HAVE_BKL_EN
    GPIO_SET_DEBUG(BKL_EN, true);
#endif
    GPIO_SET_DEBUG(EC_MUTE_N, true);
    kbled_reset();
}

static void power_off_s0(void) {
    INFO_EVENT(EventInfoPowerOffS0, "%02X: power_off_s0\n", main_cycle);
    board_power_off_s0();

    // Power down touchpad, camera, wifi/BT, ethernet, killswitch LEDs,
    // LCD backlight.  Mute the audio class-D amp
    GPIO_SET_DEBUG(EC_MUTE_N, false);
#if HAVE_POWER_TP_ON
    GPIO_SET_DEBUG(POWER_TP_ON, false);
#endif
#if HAVE_CCD_EN
    GPIO_SET_DEBUG(CCD_EN, false);
#endif
#if HAVE_POWER_ETH_ON
    GPIO_SET_DEBUG(POWER_ETH_ON, false);
#endif
#if HAVE_WLAN_PWR_EN
    GPIO_SET_DEBUG(WLAN_PWR_EN, false);
#endif
#if HAVE_LED_WLAN
    GPIO_SET_DEBUG(LED_WLAN, false);
#elif HAVE_LED_WLAN_N
    GPIO_SET_DEBUG(LED_WLAN_N, true);
#endif
#if HAVE_BKL_EN
    GPIO_SET_DEBUG(BKL_EN, false);
#endif
    rgb_off();
    kbled_off();
}

#if HAVE_PECI
// Write PL4 with a specific value.  Used by power_peci_limit() and also used
// just after powering on S0 to set the initial PL4 limit (which is critical to
// set before the CPU starts to boot or resume).
//
// Use with care, as the board's PL4 calculation is not applied and we do not
// check the current power state.
//
// If successful, updates last_pl4_watts.  Returns true if successful or false
// otherwise.
static bool power_write_pl4(uint8_t watts) {
    int res = peci_update_PL4(watts);
    if (res == -PeciResultTimeoutNoResponse || res == -PeciResultTimeoutNoResources) {
        // This happens normally sometimes, the CPU cannot always accept a PECI
        // command.  We will try again, this only indicates a problem if it
        // happens constantly.
        INFO_EVENT(EventInfoPeciPl4Retry,
            "power_peci_limit retry later: 0x%02X\n", -res);
    } else if (res < 0) {
        ERROR_EVENT(EventWarningPeciPl4Error,
            "power_peci_limit failed: 0x%02X\n", -res);
    } else if (res != PeciResultOk) {
        ERROR_EVENT(EventWarningPeciPl4Unknown,
            "power_peci_limit unknown response: 0x%02X\n", res);
    } else {
        last_pl4_watts = watts;
        INFO_EVENT(EventInfoPeciPl4Set, "PL4 set to %d W\n", watts);
        return true;
    }

    return false;
}

// Calculate the current PL4 power limit (using board logic) and update PL4 if
// it has changed.
static void power_peci_limit(bool ac) {
    uint8_t watts;

    // If not in S0, forget last_pl4_watts, because the SoC
    // does not retain PL4 in any sleep state.
    if (power_state != POWER_STATE_S0) {
        if (last_pl4_watts) {
            DEBUG("Not in S0, forget last PL4 of %d W\n", last_pl4_watts);
            last_pl4_watts = 0;
        }
        return;
    }

    watts = board_pl4_watts(ac);

    if (watts == last_pl4_watts) {
        return;
    }
    power_write_pl4(watts);
}

// Check that the CPU's PL4 has the value we expect.  This should never fail,
// but since PL4 is critical for system stability, some resiliency is warranted.
// This is performed every 1 second, so a failure could mean that we run with an
// incorrect PL4 for 1 second (or longer if the CPU can't accept a PECI request
// right now).  However, correcting it after few seconds is much better than
// running with an incorrect PL4 indefinitely.
static void power_check_pl4() {
    if (power_state != POWER_STATE_S0)
        return; // Not in S0

    if (last_pl4_watts == 0) {
        ERROR_EVENT(EventWarningPeciPl4CheckUnset, "PL4 is not set yet in S0\n");
        return;
    }

    uint16_t watts;
    int res;

    res = peci_read_PL4(&watts);
    if (res == -PeciResultTimeoutNoResponse || res == -PeciResultTimeoutNoResources) {
        // Don't trace these when checking PL4, they're retriable
    } else if (res < 0) {
        ERROR_EVENT(EventWarningPeciPl4CheckError,
            "power_check_pl4 failed: 0x%02X\n", -res);
    } else if (res != PeciResultOk) {
        ERROR_EVENT(EventWarningPeciPl4CheckUnknown,
            "power_check_pl4 unknown response: 0x%02X\n", res);
    } else if (last_pl4_watts != watts) {
        ERROR_EVENT(EventWarningPeciPl4CheckIncorrect,
            "power_check_pl4: Expected CPU PL4 of %u W but got %u W\n",
            last_pl4_watts, watts);
        // Try to set PL4 again by forgetting last_pl4_watts.  The next
        // loop will send it again.
        last_pl4_watts = 0;
    }
}
#endif // HAVE_PECI

// This function is run when the CPU is reset
static void power_cpu_reset(void) {
    // LPC was just reset, enable PNP devices
    pnp_enable();
    // Reset ACPI registers
    acpi_reset();
    // Reset fans
    fan_reset();
}

static bool power_button_disabled(void) {
    // Disable power button if lid is closed and AC is disconnected
#if HAVE_LID_SW_N
    return !gpio_get(&LID_SW_N) && !acin_is_present();
#elif HAVE_LID_SW
    return gpio_get(&LID_SW) && !acin_is_present();
#else
    return false;
#endif
}

static void invoke_ac_events(bool ac) {
    battery_charger_ac_event(ac);
}

void power_event(void) {
    // Always switch to ds5 if EC is running
    if (power_state == POWER_STATE_DEFAULT) {
        power_on_ds5();
    }

    // Check if the adapter line goes low
    static bool ac_send_sci = true;
    static bool ac_last = true;
    bool ac_new = !acin_is_present();
    if (ac_new != ac_last) {
        DEBUG("Power adapter ");
        if (ac_new) {
            INFO_EVENT(EventInfoAcUnplugged, "unplugged\n");
        } else {
            INFO_EVENT(EventInfoAcPlugged, "plugged in\n");
        }

        // Reset main loop cycle to force reading PECI and battery
        main_cycle = 0;

        // Send SCI to update AC and battery information
        ac_send_sci = true;

#if HAVE_PECI
        // Update PL4 ASAP even though we will do it below
        power_peci_limit(!ac_new);
#endif

        // Invoke AC events for components that need to know when AC changes.
        invoke_ac_events(!ac_new);
    }
    if (ac_send_sci) {
        // Send SCI 0x16 for AC detect event if ACPI OS is loaded
        if (acpi_ecos != EC_OS_NONE) {
            if (pmc_sci(&PMC_1, SCI_CODE_AC)) {
                ac_send_sci = false;
            }
        }
    }
    ac_last = ac_new;

#if HAVE_AC_PRESENT_N
    gpio_set_if_changed(&AC_PRESENT_N, ac_new);
#else
    gpio_set_if_changed(&AC_PRESENT, !ac_new);
#endif

    // Read power switch state
    static bool ps_last = true;
#if HAVE_PWR_BTN_FORCE_OFF_MS
    static uint16_t ps_hold_start = 0;
    static bool ps_force_off = false;
#endif
#if HAVE_PWR_BTN_RELEASE_DEBOUNCE_MS
    static uint16_t ps_rel_start = 0;
    static bool ps_rel_pending = false;
#endif
    bool ps_new = pwr_sw_n_get();
#if HAVE_PWR_BTN_RELEASE_DEBOUNCE_MS
    if (!ps_last) {
        if (!ps_new) {
            ps_rel_pending = false;
        } else if (!ps_rel_pending) {
            ps_rel_pending = true;
            ps_rel_start = elapsed_time_saturating_start();
            ps_new = false;
        } else if (elapsed_time_saturating_elapsed(&ps_rel_start) <
            HAVE_PWR_BTN_RELEASE_DEBOUNCE_MS) {
            ps_new = false;
        } else {
            ps_rel_pending = false;
        }
    }
#endif
    if (!ps_new && ps_last) {
        // Ensure press is not spurious
        for (int i = 0; i < 10/*100*/; i++) {
            delay_ms(1);
            if (pwr_sw_n_get() != ps_new) {
                INFO_EVENT(EventInfoPowerButtonSpurious,
                    "%02X: Spurious press\n", main_cycle);
                ps_new = ps_last;
                break;
            } else if (power_button_disabled()) {
                // Ignore press when power button disabled
                ps_new = ps_last;
                break;
            }
        }

        if (ps_new != ps_last) {
            INFO_EVENT(EventInfoPowerButtonPress, "%02X: Power switch press\n",
                main_cycle);
#if HAVE_PWR_BTN_FORCE_OFF_MS
            ps_hold_start = elapsed_time_saturating_start();
#endif

            // Enable S5 power if necessary, before sending PWR_BTN
            update_power_state();
            if (power_state == POWER_STATE_DS5) {
                if (kbscan_realtime_fn_esc_state())
                    config_reset();
                power_on_s5();
            }
        }
    }
    else if (ps_new && !ps_last) {
        INFO_EVENT(EventInfoPowerButtonRelease, "%02X: Power switch release\n",
            main_cycle);
#if HAVE_PWR_BTN_FORCE_OFF_MS
        ps_force_off = false;
#endif
    }
    if (ps_last != ps_new) {
        // Send power signal to PCH
        //gpio_set(&PWR_BTN_N, ps_new);
        GPIO_SET_DEBUG(PWR_BTN_N, ps_new);
        ps_last = ps_new;
        delay_ms(1);
    }
#if HAVE_PWR_BTN_FORCE_OFF_MS
    else if (!ps_new && !ps_force_off && power_state != POWER_STATE_DS5 &&
        elapsed_time_saturating_elapsed(&ps_hold_start) >= HAVE_PWR_BTN_FORCE_OFF_MS) {
        ps_force_off = true;
        GPIO_SET_DEBUG(PWR_BTN_N, true);
        power_off_s0();
        power_off_s5();
        if (ac_new) {
            power_shutdown();
        }
    }
#endif

    // Update power state before determining actions
    update_power_state();

    static bool pg_board = false, slp_s3 = false;
    // Check these for debug tracing only, ignore result
    has_assertion_changed("board_system_power_good", board_system_power_good(),
        &pg_board, true, EventInfoBoardPgAsserted,
        EventInfoBoardPgDeasserted);
    has_assertion_changed("SLP_S3#", get_slp_s3_n(),
        &slp_s3, false, EventInfoSlpS3NAsserted,
        EventInfoSlpS3NDeasserted);
    static bool all_sys_pwrgd = false;

    // If system power is good, has changed
    if (has_assertion_changed("ALL_SYS_PWRGD", pg_board && slp_s3,
        &all_sys_pwrgd, true, EventInfoPowerGoodAsserted,
        EventInfoPowerGoodDeasserted)) {
        if (all_sys_pwrgd) {
            power_on_s0();

#if HAVE_PECI
            // Set PL4 as soon as possible after PLTRST# deasserts.  It is
            // critical that a PL4 limit is applied as soon as possible.  If the
            // CPU starts to boot or resume without PL4 applied, and we are on
            // battery, it could cause a brownout of one or more power rails.
            // (This could cause a shutoff, but it can also continue to resume
            // with memory corruption, etc.)
            //
            // Set a very low (10 W) limit initially so we don't invoke the
            // board logic yet, which might be slow if it needs to initially
            // find AC limits, etc.  Keep trying until it succeeds since this is
            // critical.  Once PL4 is set, we will update it later normally if a
            // higher value is allowed by the board.
            //
            // Wait for PLTRST# to deassert because we know we can't set PL4
            // before that; otherwise we'll spam the event log with unknown
            // responses before that.
            INFO_EVENT(EventInfoWaitingPltrstNDeassert,
                "Waiting for PLTRST# to deassert to set PL4...\n");
            uint16_t start_time = time16_get();
            while (true) {
                if (get_pltrst_n() && power_write_pl4(10)) {
                    INFO_EVENT(EventInfoInitialPl4Done,
                        "Done setting initial PL4 after %u ms\n",
                        time16_get() - start_time);
                    break;
                }
                // Abort after 1 second, in case PLTRST# never deasserts, or we
                // are never able to set PL4 for some reason.  Prior versions of
                // the EC firmware continued even if PL4 was not set, ensure we
                // do not introduce an EC lockup if it does not work for some
                // reason.
                if (time16_get() - start_time >= 1000) {
                    WARN_EVENT(EventWarningInitialPl4Failed,
                        "Failed to set initial PL4 limit\n");
                    break;
                }
            }
#endif // HAVE_PECI
        } else {
            // If the power button is held, and we are in S5, assume this is a
            // force-off and capture a failure log.  This is a bit imprecise,
            // but it is pretty close.  For example, if the OS is shutting down
            // normally, and the OS starts pressing power just as it's shutting
            // off, we'd still trigger this failure.  But for diagnostic
            // purposes, it's close enough.
            if (!ps_new && power_state == POWER_STATE_S5) {
                ERROR_EVENT(EventFailureForceOff,
                    "Power button pressed, appears to be a forced S5 transition\n");
                field_log_failure();
            }
            power_off_s0();
        }
    }

    static bool pltrst_n = false;
    if (has_assertion_changed("PLT_RST#", get_pltrst_n(), &pltrst_n, false,
        EventInfoPltrstNAsserted, EventInfoPltrstNDeasserted) && pltrst_n) {
        power_cpu_reset();
    }

#if HAVE_SLP_SUS_N
    #if LEVEL >= LEVEL_DEBUG
        static bool sus_last = true;
        bool sus_new = gpio_get(&SLP_SUS_N);
        if (!sus_new && sus_last) {
            DEBUG("%02X: SLP_SUS# asserted\n", main_cycle);
        } else if (sus_new && !sus_last) {
            DEBUG("%02X: SLP_SUS# de-asserted\n", main_cycle);
        }
        sus_last = sus_new;
    #endif
#endif // HAVE_SLP_SUS_N

#if HAVE_SUSWARN_N
    // EC must keep VccPRIM powered if SUSPWRDNACK is de-asserted low or system
    // state is S3
    static bool ack_last = false;
    bool ack_new = gpio_get(&SUSWARN_N);
    #if LEVEL >= LEVEL_DEBUG
        if (ack_new && !ack_last) {
            DEBUG("%02X: SUSPWRDNACK asserted\n", main_cycle);
        } else if (!ack_new && ack_last) {
            DEBUG("%02X: SUSPWRDNACK de-asserted\n", main_cycle);
        }
    #endif
    ack_last = ack_new;

    // Disable S5 power plane if not needed
    if (ack_new && power_state == POWER_STATE_S5) {
        power_off_s5();
    }
#else
    // Disable S5 power plane if not needed.  If CPU is in S5 long enough,
    // it is not restarting.  (During hard reset, the CPU enters S5 briefly
    // but PCH restarts it after a short delay, do not cut power then.)
#ifndef POWER_S5_TO_DS5_MS
#define POWER_S5_TO_DS5_MS 7000
#endif
#if HAVE_PWR_BTN_FORCE_OFF_MS
    bool pwr_btn_boot_hold = !ps_new && !ps_force_off;
#else
    bool pwr_btn_boot_hold = !ps_new;
#endif
    uint16_t now = time16_get();
    if (power_state == POWER_STATE_S5 && !pwr_btn_boot_hold &&
        power_state_elapsed() >= POWER_S5_TO_DS5_MS) {
        INFO_EVENT(EventInfoPowerOffToDs5Now,
            "Power off to DS5 now\n");
        power_off_s5();
    }
#endif

#if HAVE_LAN_WAKEUP_N
    static bool wake_last = true;
    bool wake_new = gpio_get(&LAN_WAKEUP_N);
    if (!wake_new && wake_last) {
        update_power_state();
        DEBUG("%02X: LAN_WAKEUP# asserted\n", main_cycle);
        if (power_state == POWER_STATE_DS5) {
            power_on_s5();
        }
    }
    #if LEVEL >= LEVEL_DEBUG
        else if (wake_new && !wake_last) {
            DEBUG("%02X: LAN_WAKEUP# de-asserted\n", main_cycle);
        }
    #endif
    wake_last = wake_new;
#endif // HAVE_LAN_WAKEUP_N

#if HAVE_PECI
    power_peci_limit(!ac_new);
#endif
    if (power_state == POWER_STATE_S0) {
#if EC_MODERN_STANDBY
        if (!gpio_get(&CPU_C10_GATE_N)) {
            leds_set_power_state(PowerLedSuspend);
        } else
#endif
        {
            // CPU on, white LED on, full brightness
            leds_set_power_state(PowerLedOn);
        }
    } else if (power_state == POWER_STATE_S3 || power_state == POWER_STATE_DS3) {
        // Suspended, breathing light
        leds_set_power_state(PowerLedSuspend);
    } else if (!ac_new) {
        // AC plugged in, but in < S3, white LED off
        leds_set_power_state(PowerLedOff);
    } else {
        // CPU off and AC adapter unplugged
        leds_set_power_state(PowerLedOff);

        // When we first reach DS5, allow 2 seconds before shutting off.  If the
        // AC adapter is plugged in with the system off, and if the charger is
        // only powered by AC on this board, then both the EC and charger are
        // starting up at the same time.  AC might actually be plugged, but we
        // don't know it yet because the charger is still initializing.  Allow
        // 2 seconds for it to start up.
        //
        // We don't need to wait any other time - if the AC adapter is unplugged
        // when we are already in DS5, we can shut down immediately.  (If this
        // is a transient reset, the system will come back up to DS5 again when
        // the PD controller negotiates a new contract.)
        //
        // This adds a 2 second delay when we first reach DS5 following a host
        // transition to S5 as well.  We don't really need the delay here
        // either, but handling the delay this way allows us to share the power
        // state timer with other states, and there's no need to use additional
        // RAM to differentiate this state.
#ifndef POWER_DS5_SHUTDOWN_MS
#define POWER_DS5_SHUTDOWN_MS 2000
#endif
        if (power_state == POWER_STATE_DS5 && power_state_elapsed() >= POWER_DS5_SHUTDOWN_MS) {
            INFO_EVENT(EventInfoShutdown, "Power off system from DS5\n");
            field_log_shutdown();
            power_shutdown();
        }
#if HAVE_XLP_OUT
        // Power off VDD3 if system should be off
        gpio_set(&XLP_OUT, 0);
#endif // HAVE_XLP_OUT
    }
}

void power_1s_event(void) {
#if HAVE_PECI
    power_check_pl4();
#endif
}

void power_shutdown(void) {
    INFO_EVENT(EventInfoShutdown, "Shut down now\n");
    gpio_set(&SMC_SHUTDOWN_N, false);
    // That kills power to the system, but not instantly.  Wait here,
    // mainly to avoid shutting down in the middle of an I2C console
    // transaction, which can hang the I2C console device.  This often takes
    // 80-100 ms to shut down the system.
    delay_ms(200);

    // If we didn't shut down, something is causing the system to stay on that
    // we probably didn't expect.  Close the power latch again.  Otherwise, if
    // the system is booted again, it would shut off suddenly when that
    // condition ends, like if AC is unplugged again.
    //
    // For example, if AC is plugged in just as we thought we were shutting
    // down, we won't shut down and the user could boot again.  But then if we
    // left the power latch open, the system would shut off suddenly when AC was
    // unplugged.
    WARN_EVENT(EventWarningShutdownFailed, "System did not shut off, continue running\n");
    gpio_set(&SMC_SHUTDOWN_N, true);
}
