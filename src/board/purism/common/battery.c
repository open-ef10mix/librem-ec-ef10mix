// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/battery.h>
#include <board/smbus.h>
#include <board/gpio.h>
#include <board/board.h>
#include <board/power.h>
#include <board/leds.h>
#include <board/peci.h>
#include <common/debug.h>

// Default values to disable battery charging thresholds
#define BATTERY_START_DEFAULT   90
#define BATTERY_START_MIN	20
#define BATTERY_END_DEFAULT     100

// Represents a battery percentage level, below which charging will begin.
// Valid values are [0, 100]
// A value of 0 turns off the start threshold control.
static uint8_t battery_start_threshold = BATTERY_START_DEFAULT;

// Represents a battery percentage level, above which charging will stop.
// Valid values are [0, 100]
// A value of 100 turns off the stop threshold control.
static uint8_t battery_end_threshold = BATTERY_END_DEFAULT;

uint8_t battery_get_start_threshold(void) {
    if (battery_start_threshold > 100)
        return BATTERY_START_DEFAULT;
    if (battery_start_threshold < BATTERY_START_MIN)
        return BATTERY_START_MIN;

    return battery_start_threshold;
}

bool battery_set_start_threshold(uint8_t value) {
    if (value < BATTERY_START_MIN || value > 100 || value >= battery_end_threshold)
        return false;

    battery_start_threshold = value;
    bram_set_value(BRAM_CHARGE_START_THRES, battery_start_threshold);
    return true;
}

uint8_t battery_get_end_threshold(void) {
    if (battery_end_threshold > 100)
        return BATTERY_END_DEFAULT;
    return battery_end_threshold;
}

bool battery_set_end_threshold(uint8_t value) {
    if (value > 100 || value <= battery_start_threshold)
        return false;

    battery_end_threshold = value;
    bram_set_value(BRAM_CHARGE_END_THRES, battery_end_threshold);
    return true;
}

/**
 * Configure the charger based on charging threshold values.
 */
static void battery_charger_configure(void) {
    static bool should_charge = false;
    bool charger_present = !gpio_get(&ACIN_N);

    // Stop threshold configured: Stop charging at threshold or
    // if battery reports it is still full
    if ((battery_charge >= battery_get_end_threshold()) ||
        (battery_status & BATTERY_FULLY_CHARGED)) {
        should_charge = false;
    } // Start threshold configured and battery not full: Start charging at threshold
    else if ((battery_charge <= battery_get_start_threshold()) &&
            !(battery_status & BATTERY_FULLY_CHARGED)) {
        should_charge = true;
    }

    if (battery_present && should_charge && charger_present) {
        leds_set_charge_state(ChargeLedCharge);

        uint16_t battery_charge_current;
        if (battery_charge < 10)
            battery_charge_current = (battery_charge_max_current / 8);
        else if (battery_charge < 20)
            battery_charge_current = (battery_charge_max_current / 6);
        else if (battery_charge < 40)
            battery_charge_current = (battery_charge_max_current / 4);
        else if (battery_charge < 80)
            battery_charge_current = (battery_charge_max_current / 2);
        else if (battery_charge < 90)
            battery_charge_current = (battery_charge_max_current / 4);
        else if (battery_charge < 95)
            battery_charge_current = (battery_charge_max_current / 6);
        else
            battery_charge_current = (battery_charge_max_current / 8);

        battery_charger_enable(battery_charge_current);
    } else {
        battery_charger_disable();

        // Not charging (for any reason - charger not plugged, or battery full,
        // or battery not detected, etc.)  Set the correct LED indicators.

        // Discharging indicators apply if the host system is in DS3, S3 or S0.
        bool host_on = (power_state == POWER_STATE_DS3 ||
            power_state == POWER_STATE_S3 ||
            power_state == POWER_STATE_S0);

        // Battery is critical if the battery SOC is below 10% or the capacity
        // alarm is set.
        //
        // On Librem 14, the BATTERY_REMAINING_CAPACITY_ALARM is typically set
        // <10%, but it varies.
        bool battery_critical = (battery_charge < 10) ||
            (battery_status & BATTERY_REMAINING_CAPACITY_ALARM);

        // Battery is low if the battery SOC is below 20% or the terminate
        // discharge alarm is set.
        //
        // On Librem 14, the BATTERY_TERMINATE_DISCHARGE_ALARM is typically
        // set around 10%, but it varies.  There is also
        // BATTERY_FULLY_DISCHARGED which is typically set around 7%, we
        // don't use that flag.
        bool battery_low = (battery_charge < 20) ||
            (battery_status & BATTERY_TERMINATE_DISCHARGE_ALARM);

        // If the host is on, and the battery is critical, show the critical
        // indicator.  (This doesn't apply if there is no battery or we could
        // not detect the battery, because we assume 100% capacity then.)
        if (host_on && battery_critical)
            leds_set_charge_state(ChargeLedRuntimeCritical);
        // If the host is on, and the battery is low, show the low indicator.
        else if (host_on && battery_low)
            leds_set_charge_state(ChargeLedRuntimeLow);
        // Otherwise, if the charger is plugged in, the battery is neither
        // charging nor discharging.  This is typically because the battery is
        // full (based on the charge thresholds), but could also be due to a
        // battery error.
        //
        // It's important to have a clear indicator that the charger is
        // recognized, because this is a common troubleshooting step.
        else if (charger_present)
            leds_set_charge_state(ChargeLedFull);
        // Otherwise, if the host is on, we are discharging the battery
        // normally.
        else if (host_on)
            leds_set_charge_state(ChargeLedDischarge);
        // Otherwise, the battery is not charging or discharging.
        else
            leds_set_charge_state(ChargeLedIdle);

        // charging has been stopped or interrupted (e.g. charger removed) -> clear flag
        should_charge = false;
    }
}

// set up defaults
uint16_t battery_design_capacity = 0;
uint16_t battery_design_voltage = 0;
uint16_t battery_charge_voltage = 0;
uint16_t battery_charge_max_current = 0;
uint16_t battery_min_voltage = 0;
uint16_t battery_manufacturing_date = 0;
uint16_t battery_serial = 0;
uint16_t battery_temp = 0;
uint16_t battery_voltage = 0;
uint16_t battery_current = 0;
// Assume 100% if we cannot detect the battery.  We won't charge an unknown
// battery, but we don't want to light the capacity alarms indicators either.
uint16_t battery_charge = 100;
uint16_t battery_remaining_capacity = 0;
uint16_t battery_full_capacity = 0;
uint16_t battery_status = 0;
uint16_t battery_cycle_count = 0;

// default to false, will be updated when GPIO state checked in board_battery.c
bool battery_present = false;

void battery_1s_event(void) {
    if (battery_present) {
        board_battery_update_state(); // this will update all available runtime values
        DEBUG_STR("BAT ");
        DEBUG_H16(battery_status);
        DEBUG_CHR(' ');
        DEBUG_I16(battery_voltage);
        DEBUG_STR("mV ");
        DEBUG_I16(battery_current);
        DEBUG_STR("mA ");
        DEBUG_I16(battery_charge);
        DEBUG_CHR('%');
        DEBUG_ENDL();
    }

    if (battery_status & 0x9000) {
        // battery reports an error or problem
        // disable charger by all means and
        // blink warning LED
        field_log_update_battery(FieldLogBatteryError);
        battery_charger_disable();
        leds_set_charge_state(ChargeLedRuntimeCritical);
    } else {
        field_log_update_battery(
            battery_present ? battery_charge : FieldLogBatteryNotPresent);
        battery_charger_configure();
    }
}

void battery_reset(void) {
    DEBUG("battery_reset()\n");
    battery_set_start_threshold(BATTERY_START_DEFAULT);
    battery_set_end_threshold(BATTERY_END_DEFAULT);
}

void battery_print_batinfo(void)
{
    // The battery reports temperature in 1/10 K
    int16_t temp_celsius = (int16_t)battery_temp - 2732;

    DEBUG(" man date    : 0x%04x\n", battery_manufacturing_date);
    DEBUG(" serial      : %u\n", battery_serial);
    DEBUG(" cycle#      : %u\n", battery_cycle_count);
    DEBUG(" voltage     : %u mV\n", battery_voltage);
    DEBUG(" temp        : %u.%u °C\n", (temp_celsius/10), (temp_celsius%10));
    DEBUG(" current     : %u mA\n", battery_current);
    DEBUG(" charge      : %u%%\n", battery_charge);
    DEBUG(" rem cap     : %u mAh\n", battery_remaining_capacity);
    DEBUG(" full cap    : %u mAh\n", battery_full_capacity);
    DEBUG(" chg volt    : %u mV\n", battery_charge_voltage);
    DEBUG(" chg max cur : %u mA\n", battery_charge_max_current);
    DEBUG(" des-volt    : %u mV\n", battery_design_voltage);
    DEBUG(" des-cap     : %u mAh\n", battery_design_capacity);
}
