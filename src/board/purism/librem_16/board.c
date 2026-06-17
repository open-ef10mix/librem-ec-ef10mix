// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/battery.h>
#include <board/board.h>
#include <board/cyp_bcrhpi.h>
#include <board/power.h>
#include <board/sbs_battery.h>
#include <common/debug.h>
#include <ec/adc.h>
#include <ec/espi.h>
#include <ec/gpio.h>
#include <ec/i2c.h>
#include <ec/pwm.h>
#include <ec/smbus.h>
#include <librem_16/events.h>
#include <librem_16/gpio.h>

// Battery thresholds for "low" and "high" power available from battery.  In
// between, the battery power limit is interpolated in 1% increments, to avoid
// a situtation where the battery could oscillate between charging/discharging
// around a threshold.
#define BATTERY_LOW_POWER_THRESHOLD 10
#define BATTERY_HIGH_POWER_THRESHOLD 30
// Minimum PL4 value in watts, applies if the PD power limit is low.  This might
// mean the battery must supplement to cover peaks, but it is still better than
// nothing when only a low-wattage adapter is available.
#define PL4_MINIMUM_WATTS 10
// Maximum PL4 value in watts, applies for large PD power limits.  The SoC's
// limit is 55 W.
#define PL4_MAXIMUM_WATTS 45
// Default input current limit in mA when the adapter is not plugged or the
// power is not known for any reason.  Set for 30 W default input power at 20 V.
#define DEFAULT_INPUT_CURRENT_LIMIT_mA 1500

static int8_t ac_pd_watts = 0;

void board_console_init(void) {
    // 100 kHz on SMbus design B - maximum for battery and charger, and highest
    // debug speed with long traces/wires to the I2C debugger
    SCLKTSB = 0b10;
}

void board_init(void) {
    // Use eSPI RESET# to as the DSW reset for virtual wires in the deep sleep
    // well.  (The default is to use a scratch bit that the firmware would
    // update as the deep sleep well goes up/down.)
    VWCTRL2 |= 0x80;

    adc_init();
    adc_enable(true);

    // V1P05S_VCCST_PWRGD is sensed with the ADC because it is tied to the CPU
    // 1.05V power rail, digital I/O does not have the right thresholds to sense
    // it.  board_system_power_good() is called every iteration by
    // power_event(), so use a voltage comparator to sense it every 1 ms.
    // Use voltage comparator 1, as GPJ4 is unused.
    VCH3CTL = 0x03; // VCH3 = ADC3 (GPI3)
    ADCIVMFSCS1 &= ~0x08; // 3V (AVCC/1.1) limit for VCH3
    VCMPSCP = 0x60; // 1 ms scan period
    // CMP1 threshold 0x12F = 0.89 V (0x12F / 0x3FF * 3V = 0.89 V)
    VCMP1DATM = 0x01;
    VCMP1DATL = 0x2F;
    // CMP1:     .-enable comparator
    //           |.-disable interrupt
    //           ||.-greater-than threshold
    //           |||.-level-sensed
    //           ||||.-GPIO active-high (unused, default)
    //           |||||...-ADC channel 3
    VCMP1CTL = 0b10100011;
    // Enable VCMP1 output to GPJ4.  We don't actually use GPJ4, but VCMPSTS is
    // only updated if the GPIO output is enabled.
    GCR15 |= 0x02;

    i2c_reset(&I2C_0, true);
    cyp_bcrhpi_init(&I2C_0);

    i2c_reset(&I2C_1, true);

    if (sbs_battery_probe()) {
        // Librem 16 only has one battery option.  Check for its design voltage.
        if (battery_design_voltage == 11550) {
            battery_charge_voltage = 13050;
            battery_charge_max_current = 2350;
            // Battery minimum voltage - reported over ACPI.  The battery
            // doesn't provide this.
            battery_min_voltage = 9000;
        } else if (battery_design_voltage == 11580) {
            // This is the production sample battery, none of these were
            // shipped but some production samples are still in use for now.
            battery_charge_voltage = 13290;
            battery_charge_max_current = 2350;
            battery_min_voltage = 9000;
        } else {
            ERROR_EVENT(L16EventWarningUnknownBattery,
                "Battery design voltage %d mV unknown, cannot enable charge\n",
                battery_design_voltage);
        }
    }

    battery_charger_init(9216 /* mV, minimum system voltage */,
        battery_charge_voltage, DEFAULT_INPUT_CURRENT_LIMIT_mA);
}

static int8_t get_ac_pd_watts() {
    // Check which ports have a PD sink contract and the available power
    int8_t p1_watts = -1, p2_watts = -1;
    cyp_bcrhpi_current_port_sink_watts(&p1_watts, &p2_watts);

    // If only one port is a sink, use its available power.
    if (p1_watts >= 0 && p2_watts < 0) {
        DEBUG("PD sink port 1: %d W\n", p1_watts);
        return p1_watts;
    }
    if (p1_watts < 0 && p2_watts >= 0) {
        DEBUG("PD sink port 2: %d W\n", p2_watts);
        return p2_watts;
    }

    // If both ports are sinks, use the smaller power.  In practice the PD
    // controller won't do this on its own.  If a second PD supply is plugged
    // while one is active, it will not negotiate a contract with the second
    // (even if the first is later removed).
    //
    // If it does happen, there is no way to control which adapter we draw
    // power from.  We would need to tell the smaller port to change roles or
    // stop sinking, then only the larger power would be available.
    //
    // This is correct even if one of the ports returns a PD power of 0 (it is a
    // sink, but it can't determine the available power).  In that case we don't
    // know how much power we can draw, because we could be drawing from the
    // unknown PD supply.
    if(p1_watts >= 0 && p2_watts >= 0) {
        int8_t power_min = (p1_watts < p2_watts) ? p1_watts : p2_watts;
        DEBUG("Both ports are PD sinks (p1: %d W, p2: %d W), use %d W\n",
            p1_watts, p2_watts, power_min);
        return power_min;
    }

    // Neither port is a sink
    DEBUG("Neither port is a PD sink, 0 W\n");
    return 0;
}

// Calculate a battery power limit - 'low' is the limit at or below the low
// threshold, 'high' is the limit at or above the high threshold, and levels in
// between are interpolated at 5% increments.
static uint8_t battery_power_threshold(uint8_t low, uint8_t high) {
    if(battery_charge <= BATTERY_LOW_POWER_THRESHOLD)
        return low;
    if(battery_charge >= BATTERY_HIGH_POWER_THRESHOLD)
        return high;

    static const int threshold_difference =
        BATTERY_HIGH_POWER_THRESHOLD - BATTERY_LOW_POWER_THRESHOLD;
    int charge_above_low = battery_charge - BATTERY_LOW_POWER_THRESHOLD;
    int value_difference = (int)high - (int)low;

    // Since low and high are both 8 bits, value_difference is at most 255.
    // charge_above_low is at most 99 even if low and high are 0/100, so this
    // does not overflow in a signed 16-bit integer.
    return low + (value_difference*charge_above_low) / threshold_difference;
}

uint8_t board_pl4_watts(bool ac) {
    // Power budget:
    // * System power (non-CPU) on  - typ. 20 W, normal peaks 40 W
    // * Battery source - 25 W at "low" threshold, 45 W at "high" threshold

    int8_t pl4_watts = 0;
    // If AC is plugged in, but we don't know the power yet, continue using the
    // battery PL4 until the available AC power is known.
    if(ac && ac_pd_watts > 0) {
        // On AC, system power normally peaks to 40 W, but is typically below
        // 20 W.
        int8_t system_power_watts = 40;
        // If the battery can supplement to cover peaks, we can allow PL4 to
        // increase.  The battery can supplement if it is sufficiently charged,
        // so ramp the supplement power down to 0 if the battery charge is low.
        // Budget for the battery to supplement up to 20 W normally when
        // charged.
        system_power_watts -= battery_power_threshold(0, 20);
        pl4_watts = ac_pd_watts - system_power_watts;
    }
    else {
        // On battery, system power is typically below 20 W.
        uint8_t battery_watts = battery_power_threshold(30, 45);
        pl4_watts = battery_watts - 20;
    }

    // Limit to the allowed range
    if (pl4_watts < PL4_MINIMUM_WATTS)
        pl4_watts = PL4_MINIMUM_WATTS;
    if (pl4_watts > PL4_MAXIMUM_WATTS)
        pl4_watts = PL4_MAXIMUM_WATTS;
    return pl4_watts;
}

void board_event(void) {
    if (cyp_bcrhpi_event(&I2C_0)) {
        ac_pd_watts = get_ac_pd_watts();
        if (ac_pd_watts) {
            // Input current limit is in mA, multiply by 1000 mA/A and divide by
            // 20 V input
            battery_charger_set_input_current_mA(ac_pd_watts * (1000 / 20));
        } else {
            // When AC isn't plugged or the power isn't known, set a default
            // input current limit.  If AC becomes plugged, we want to keep the
            // low default limit until we actually know the allowed input power.
            battery_charger_set_input_current_mA(DEFAULT_INPUT_CURRENT_LIMIT_mA);
        }
    }
}

void board_1s_event(void) {
    // Perform a hard shutoff if AC is not connected, and the battery is fully
    // discharged for 5 consecutive seconds (which allows surviving a transient
    // where the USB-C adapter resets, etc.)
    //
    // Use the charge percentage to detect this, the flags are not suitable:
    // * REMAINING_TIME_ALARM, REMAINING_CAPACITY_ALARM - Spec says only to
    //   notify the host for these (we don't, but the host probably has a much
    //   better estimate of this than the battery itself anyway).  These are set
    //   around 9-10% to give the user some time to react.
    // * TERMINATE_DISCHARGE_ALARM: Set around 6%.  Spec says "System should
    //   stop charging as soon as possible" - not that we MUST stop charging,
    //   seems to be intended as a "last warning".  Typically the OS will shut
    //   off around 5%.
    // * FULLY_DISCHARGED: Set at 0%.  This is actually the point where we need
    //   to shut off, but when charging, this flag isn't cleared again until the
    //   battery reaches 20%, so it's not a reliable indicator if we discharge
    //   again before reaching 20%.
    //
    // So check for 0% state of charge instead.  If we could not initialize the
    // battery at all, we don't know its state, so shut off if AC is not present
    // to avoid damaging an unknown battery.
    static uint8_t hard_shutoff_count = 0;
    uint8_t next_hard_shutoff_count = hard_shutoff_count + 1;
    hard_shutoff_count = 0;
    if (gpio_get(&ACIN_N)) {
        if (!(battery_status & BATTERY_INITIALIZED)) {
            WARN_EVENT(L16EventShutdownNoBattery,
                "AC unplugged and battery state is unknown, will shut off if it persists\n");
            hard_shutoff_count = next_hard_shutoff_count;
        } else if (battery_charge == 0) {
            WARN_EVENT(L16EventShutdownBatteryDischarged,
                "AC unplugged and battery is discharged, will shut off if it persists\n");
            hard_shutoff_count = next_hard_shutoff_count;
        }
    }

    if (hard_shutoff_count >= 5) {
        power_shutdown();
    }
}

void board_battery_update_state(void) {
    sbs_battery_update();
}
