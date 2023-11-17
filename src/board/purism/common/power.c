// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <arch/time.h>
#include <board/acpi.h>
#include <board/battery.h>
#include <board/board.h>
#include <board/config.h>
#include <board/fan.h>
#include <board/features.h>
#include <board/gpio.h>
#include <board/kbled.h>
#include <board/lid.h>
#include <board/peci.h>
#include <board/power.h>
#include <board/pmc.h>
#include <board/pnp.h>
#include <common/debug.h>
#include <ec/pwm.h>

#include <ec/espi.h>
#if EC_ESPI
    #include <board/espi.h>
#endif

extern uint8_t main_cycle;

enum PowerState power_state = POWER_STATE_DEFAULT;

enum PowerState calculate_power_state(void) {

    if (gpio_get(&PM_SLP_S3_N)) {
        // S3, S4, and S5 planes powered
        return POWER_STATE_S0;
    }

    if (gpio_get(&PM_SLP_S4_N)) {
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

    #if LEVEL >= LEVEL_DEBUG
        switch (power_state) {
            case POWER_STATE_DEFAULT:
                DEBUG("POWER_STATE_DEFAULT\n");
                break;
            case POWER_STATE_DS5:
                DEBUG("POWER_STATE_DS5\n");
                break;
            case POWER_STATE_S5:
                DEBUG("POWER_STATE_S5\n");
                break;
            case POWER_STATE_DS3:
                DEBUG("POWER_STATE_DS3\n");
                break;
            case POWER_STATE_S3:
                DEBUG("POWER_STATE_S3\n");
                break;
            case POWER_STATE_S0:
                DEBUG("POWER_STATE_S0\n");
                break;
        }
    #endif
    }
}

// Enable deep sleep well power
static void power_on_ds5(void) {
    DEBUG("%02X: power_on_ds5\n", main_cycle);

    board_power_on_ds5();

    update_power_state();
}

// Enable S5 power
static void power_on_s5(void) {
    DEBUG("%02X: power_on_s5\n", main_cycle);

    board_power_on_s5();

    for (int i = 0; i < 1000; i++) {
        // If we reached S0, exit this loop
        update_power_state();
        if (power_state == POWER_STATE_S0) {
            break;
        }

        // Check for VW changes
        #if EC_ESPI
            espi_event();
        #endif // EC_ESPI

        // Extra wait until SUSPWRDNACK is valid
        delay_ms(1);
    }

    update_power_state();
}

static void power_off_s5(void) {
    DEBUG("%02X: power_off_s5\n", main_cycle);

    GPIO_SET_DEBUG(EC_MUTE_N, false);
#if HAVE_POWER_TP_ON
    GPIO_SET_DEBUG(POWER_TP_ON, false);		// no need for TP in S5
#endif
    GPIO_SET_DEBUG(CCD_EN, false);		// no need for camera in S5
#if HAVE_POWER_ETH_ON
    GPIO_SET_DEBUG(POWER_ETH_ON, false);	// power off ethernet
#endif
    GPIO_SET_DEBUG(WLAN_PWR_EN, false);		// power down WiFi/BT
    GPIO_SET_DEBUG(LED_AIRPLANE, false);

    board_power_off_s5();

    update_power_state();
}

static void power_on_s0(void) {
    board_power_on_s0();

    // Power on touchpad, camera, wifi/BT, ethernet, killswitch LEDs,
    // mute the audio class-D amp
#if HAVE_POWER_TP_ON
    GPIO_SET_DEBUG(POWER_TP_ON, true);
#endif
    GPIO_SET_DEBUG(CCD_EN, true);
#if HAVE_POWER_ETH_ON
    GPIO_SET_DEBUG(POWER_ETH_ON, true);
#endif
    GPIO_SET_DEBUG(WLAN_PWR_EN, true);
    GPIO_SET_DEBUG(LED_AIRPLANE, true);
    GPIO_SET_DEBUG(EC_MUTE_N, true);
}

static void power_off_s0(void) {
    board_power_off_s0();

    // Power down touchpad, camera, wifi/BT, ethernet, killswitch LEDs,
    // unmute the audio class-D amp
    GPIO_SET_DEBUG(EC_MUTE_N, false);
#if HAVE_POWER_TP_ON
    GPIO_SET_DEBUG(POWER_TP_ON, false);
#endif
    GPIO_SET_DEBUG(CCD_EN, false);
#if HAVE_POWER_ETH_ON
    GPIO_SET_DEBUG(POWER_ETH_ON, false);
#endif
    GPIO_SET_DEBUG(WLAN_PWR_EN, false);
    GPIO_SET_DEBUG(LED_AIRPLANE, false);
}

static void power_peci_limit(void) {
    bool ac;
    uint8_t watts;
    static uint8_t last_watts = 0;
    int res;

    // If not in S0, forget last_watts, because the SoC
    // does not retain PL4 in any sleep state.
    if (power_state != POWER_STATE_S0) {
        if (last_watts) {
            DEBUG("Not in S0, forget last PL4 of %d W\n", last_watts);
            last_watts = 0;
        }
        return;
    }

    ac = !gpio_get(&ACIN_N);
    if (ac) {
        if (battery_charger_is_enabled())
            watts = POWER_LIMIT_DC;
        else
            watts = POWER_LIMIT_AC;
    } else {
        if (battery_charge > 20) {
            watts = POWER_LIMIT_DC;
        } else {
            watts = POWER_LIMIT_DC_LOW;
        }
    }

    if (watts == last_watts) {
        return;
    }
    res = peci_update_PL4(watts);
    if (res < 0) {
        ERROR("power_peci_limit failed: 0x%02X\n", -res);
    } else if (res != 0x40) {
        ERROR("power_peci_limit unknown response: 0x%02X\n", res);
    } else {
        last_watts = watts;
        DEBUG("PL4 set to %d W\n", watts);
    }
}

// This function is run when the CPU is reset
static void power_cpu_reset(void) {
    // LPC was just reset, enable PNP devices
    pnp_enable();
    // Reset ACPI registers
    acpi_reset();
    // Reset fans
    fan_reset();
    //TODO: reset KBC and touchpad states
    kbled_reset();
}

static bool power_button_disabled(void) {
    // Disable power button if lid is closed and AC is disconnected
#if HAVE_LID_SW_N
    return !gpio_get(&LID_SW_N) && gpio_get(&ACIN_N);
#elif HAVE_LID_SW
    return gpio_get(&LID_SW) && gpio_get(&ACIN_N);
#else
    return false;
#endif
}

void power_event(void) {
    // Always switch to ds5 if EC is running
    if (power_state == POWER_STATE_DEFAULT) {
        power_on_ds5();
    }

    // Check if the adapter line goes low
    static bool ac_send_sci = true;
    static bool ac_last = true;
    bool ac_new = gpio_get(&ACIN_N);
    if (ac_new != ac_last) {
        DEBUG("Power adapter ");
        if (ac_new) {
            DEBUG("unplugged\n");
        } else {
            DEBUG("plugged in\n");
        }

        // Reset main loop cycle to force reading PECI and battery
        main_cycle = 0;

        // Send SCI to update AC and battery information
        ac_send_sci = true;

        power_peci_limit();
    }
    if (ac_send_sci) {
        // Send SCI 0x16 for AC detect event if ACPI OS is loaded
        if (acpi_ecos != EC_OS_NONE) {
            if (pmc_sci(&PMC_1, 0x16)) {
                ac_send_sci = false;
            }
        }
    }
    ac_last = ac_new;

    gpio_set(&AC_PRESENT, !ac_new);

    // Read power switch state
    static bool ps_last = true;
    bool ps_new = gpio_get(&PWR_SW_N);
    if (!ps_new && ps_last) {
        // Ensure press is not spurious
        for (int i = 0; i < 10/*100*/; i++) {
            delay_ms(1);
            if (gpio_get(&PWR_SW_N) != ps_new) {
                DEBUG("%02X: Spurious press\n", main_cycle);
                ps_new = ps_last;
                break;
            } else if (power_button_disabled()) {
                // Ignore press when power button disabled
                ps_new = ps_last;
                break;
            }
        }

        if (ps_new != ps_last) {
            DEBUG("%02X: Power switch press\n", main_cycle);

            // Enable S5 power if necessary, before sending PWR_BTN
            update_power_state();
            if (power_state == POWER_STATE_DS5) {
                if (config_should_reset())
                    config_reset();
                power_on_s5();
            }
        }
    }
    #if LEVEL >= LEVEL_DEBUG
        else if (ps_new && !ps_last) {
            DEBUG("%02X: Power switch release\n", main_cycle);
        }
    #endif
    if (ps_last != ps_new) {
        // Send power signal to PCH
        //gpio_set(&PWR_BTN_N, ps_new);
        GPIO_SET_DEBUG(PWR_BTN_N, ps_new);
        ps_last = ps_new;
        delay_ms(1);
    }

    // Update power state before determining actions
    update_power_state();

    static bool pg_last = false;
    // No ALL_SYS_PWRGD available, so derive best we can
	// Use same GPIOs to detect as ITE fw
    bool pg_new = gpio_get(&DDR3VR_PWRGD) && gpio_get(&V105A_PWRGD)
            && gpio_get(&PM_SLP_S3_N);

    // If system power is good, has changed
    if (pg_new && !pg_last) {
        DEBUG("%02X: ALL_SYS_PWRGD asserted\n", main_cycle);

        power_on_s0();

        // Set PL4 as soon as possible after transitioning to S0
        delay_ms(200);
        power_peci_limit();
    } else if(!pg_new && pg_last) {
        DEBUG("%02X: ALL_SYS_PWRGD de-asserted\n", main_cycle);

        power_off_s0();
    }
    pg_last = pg_new;

    static bool rst_last = false;
    bool rst_new = gpio_get(&BUF_PLT_RST_N);
    #if LEVEL >= LEVEL_DEBUG
        if (!rst_new && rst_last) {
            DEBUG("%02X: PLT_RST# asserted\n", main_cycle);
        } else
    #endif
    if(rst_new && !rst_last) {
        DEBUG("%02X: PLT_RST# de-asserted\n", main_cycle);
#if EC_ESPI
        espi_reset();
#else // EC_ESPI
        power_cpu_reset();
#endif // EC_ESPI
    }
    rst_last = rst_new;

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

#if EC_ESPI
    // Disable S5 power plane if not needed
    if (vw_get(&VW_SUS_PWRDN_ACK) == VWS_HIGH && power_state == POWER_STATE_S5) {
        power_off_s5();
    }
#elif HAVE_SUSWARN_N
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
    // Disable S5 power plane if not needed.  If CPU is in S5 for 7 seconds,
    // it is not restarting.  (During hard reset, the CPU enters S5 briefly
    // but PCH restarts it after a few seconds, do not cut power then.)
    static uint16_t power_off_s5_start_time = 0;
    uint16_t now = time16_get();
    if (power_state == POWER_STATE_S5) {
        if (power_off_s5_start_time == 0) {
            power_off_s5_start_time = now ? now : 1;    // In case 'now' is 0
            DEBUG("Power off to DS5 in 7 sec\n");
        } else if (now - power_off_s5_start_time >= 7000) {
            DEBUG("Power off to DS5 now\n");
            power_off_s5();
            power_off_s5_start_time = 0;
        }
    } else if (power_off_s5_start_time != 0) {
        DEBUG("Cancel power off to DS5 after %d ms\n",
            now - power_off_s5_start_time);
        power_off_s5_start_time = 0;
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

    static uint32_t last_time = 0;
    static bool dimdir=true;
    uint32_t time = time_get();
    power_peci_limit();
    if (power_state == POWER_STATE_S0) {
#if EC_ESPI
        if (!gpio_get(&CPU_C10_GATE_N)) {
            // Modern suspend, flashing green light
            if (
                (time < last_time) // overflow
                ||
                (time >= (last_time + 1000)) // timeout
            ) {
                gpio_set(&LED_PWR, !gpio_get(&LED_PWR));
                last_time = time;
            }
            //gpio_set(&LED_ACIN, false);
        } else
#endif
        {
            // CPU on, white LED on, full brightness
            if (!gpio_get(&LED_BAT_CHG) || !gpio_get(&LED_BAT_WARN))
                gpio_set(&LED_PWR, true);
            else
                gpio_set(&LED_PWR, false);
            DCR5 = 0xff;
            //gpio_set(&LED_ACIN, false);
        }
    } else if (power_state == POWER_STATE_S3 || power_state == POWER_STATE_DS3) {
        // Suspended, flashing green light
        DCR5 += dimdir ? 1 : -1;
        if (DCR5 == 0xff)
            dimdir = false;
        if (DCR5 == 0x00)
            dimdir = true;
    } else if (!ac_new) {
        // AC plugged in, but in < S3, white LED off
        gpio_set(&LED_PWR, true);
    } else {
        // CPU off and AC adapter unplugged, flashing orange light
        gpio_set(&LED_PWR, true);
        if (
            (time < last_time) // overflow
            ||
            (time >= (last_time + 1000)) // timeout
        ) {
            last_time = time;
        }

        if (power_state == POWER_STATE_DS5)
            GPIO_SET_DEBUG(SMC_SHUTDOWN_N, false); // XXX
#if HAVE_XLP_OUT
        // Power off VDD3 if system should be off
        gpio_set(&XLP_OUT, 0);
#endif // HAVE_XLP_OUT
    }
}
