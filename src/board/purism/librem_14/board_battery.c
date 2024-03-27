// SPDX-License-Identifier: GPL-3.0-only

#include <stdbool.h>
#include <arch/delay.h>
#include <board/battery.h>
#include <board/board.h>
#include <board/smbus.h>
#include <common/debug.h>
#include <ec/adc.h>
#include <ec/i2c.h>
#include <librem_14/gpio.h>

#include <charger/bq24715.h>

#define BAT_GAS_GAUGE_ADDR (0x16 >> 1)

// Trace the system current indicated by the BQ24715 while on AC power.  It's
// measured with an ADC input.
void board_trace_sys_current(void)
{
    if (gpio_get(&ACIN_N))
        return; // AC isn't present, do nothing

    uint8_t to=0;
    uint16_t adcval;

    // we may have to wait for ADC to finish
    while (to++ < 100 && !(VCH1CTL & (1L << 7)))
        delay_us(100);

    if (!(VCH1CTL & (1L << 7)))
        DEBUG("CUR !adc sts=0x%02x ctl=0x%02x\n", ADCSTS, VCH1CTL);

    adcval = (((uint16_t)VCH1DATM & 0x03) << 8) | VCH1DATL;

    DEBUG("cur raw: %d (0x%02x 0x%02x) ", adcval, VCH1DATM, VCH1DATL);

    // clear ADC to start new cycle
    VCH1CTL |= (1L << 7);

    adcval = adcval * (30000 / 0x3ff); // = sense voltage (3V ADC ref)
    adcval = adcval / (4);		   // primary current from charger

    DEBUG("sys %dmA\n", adcval);
}

// Read a 16-bit battery parameter from I2C addr BAT_GAS_GAUGE_ADDR into *value,
// with retries and an expected value range.  *value is not modified if the
// value can't be read or is invalid.
static bool i2c_get_safe(uint8_t index, int16_t *value, int16_t min, int16_t max, uint8_t tries)
{
    int res;
    int16_t tval;

    tval = -1;
    res=-1;

    while (tries--) {
        res = i2c_get(&I2C_0, BAT_GAS_GAUGE_ADDR, index, &tval, 2);
        if (res < 0)
            WARN("sbs bat get 0x%02x unexpected result %d\n", index, res);
        else if (res != 2)
            WARN("sbs bat get 0x%02x incorrect length %d\n", index, res);
        else if (tval < min || tval > max)
            WARN("sbs bat get 0x%02x value %d out of range [%d, %d]\n", index,
                tval, min, max);
        else {
            *value = tval;
            return true;
        }
        delay_ms(1);
    }

    ERROR("sbs bat get %02x giving up, result %d\n", index, res);
    return false;
}


//
// according to datasheets:
//
// 3 cell:
// nominal volt: 11.55V
// max. volt: 13.2V
// min. volt: 9V
// nominal capacity: 6200mAh
// standard charge: 0.2C (1240mA)
// max. charge:
// standard discharge: 0.5C (3100mA)
// max. discharge: 1.0C (6200mA)
//
// 4 cell:
// nominal volt: 7.6V
// charge volt: 8.7V
// max. volt: 8.75V
// min. volt: 6.0V
// nominal capacity: 8800mAh
// standard charge: 0.2C (1760mA)
// max. charge: 0.5C (4400mA)
// standard discharge: 0.2C (1760mA)
// max. discharge:

static void update_gas_gauge(void)
{
    i2c_get_safe(0x16, &battery_status, 0xffff, 0x7fff, 3);

    i2c_get_safe(0x09, &battery_voltage, 5500, 14000, 3);

    i2c_get_safe(0x0a, &battery_current, -15000, 15000, 3);

    i2c_get_safe(0x0d, &battery_charge, 0, 100, 3);

    i2c_get_safe(0x0f, &battery_remaining_capacity, 0, 12000, 3);

    i2c_get_safe(0x10, &battery_full_capacity, 0, 12000, 3);

    i2c_get_safe(0x17, &battery_cycle_count, 0x000, 0x7fff, 3);

    i2c_get_safe(0x08, &battery_temp, 0x0000, 0x7fff, 3);
}

static bool probe_gas_gauge(void)
{
    int16_t battery_mode = 0, serial = 0;

    if (!i2c_get_safe(0x03, &battery_mode, 0xffff, 0x7fff, 3)) {
        ERROR("bat probe - failure\n");
        return false;
    }

    DEBUG("bat probe - is SBS\n");
    if (battery_mode & 0x0001)
        DEBUG("  has internal chg-ctl sup\n");
    if (battery_mode & 0x0100)
        DEBUG("  internal chg-ctl en\n");
    if (battery_mode & 0x0002)
        DEBUG("  primary bat sup\n");
    if (battery_mode & 0x0200)
        DEBUG("  bat is primary\n");
    if (battery_mode & 0x0080)
        DEBUG("  cond req\n");
    else
        DEBUG("  bat OK\n");

    i2c_get_safe(0x18, &battery_design_capacity, 0x0000, 0x7fff, 3);

    i2c_get_safe(0x19, &battery_design_voltage, 0x0000, 0x7fff, 3);

    i2c_get_safe(0x1b, &battery_manufacturing_date, 0xffff, 0x7fff, 3);

    i2c_get_safe(0x1c, &serial, 0xffff, 0x7fff, 3);

    i2c_get_safe(0x15, &battery_charge_voltage, 7000, 14000, 3);

    i2c_get_safe(0x14, &battery_charge_max_current, 1000, 5000, 3);

    // If the SBS didn't report a maximum current for some reason, but the
    // voltage was given, use a default value.  If the voltage wasn't given
    // or isn't reasonable for a 3S or 2S2P battery, the battery probe fails.
    if (battery_charge_max_current == 0) {
        // 3-cell
        if ((battery_charge_voltage > 11000) && (battery_charge_voltage < 14000)) {
            battery_charge_max_current = 3000;
            WARN("Invalid charge current, use 3S default %d mA for %d mV\n",
                battery_charge_max_current, battery_charge_voltage);
        // 4-cell
        } else if ((battery_charge_voltage > 7000) && (battery_charge_voltage < 9000)) {
            battery_charge_max_current = 4000;
            WARN("Invalid charge current, use 2S2P default %d mA for %d mV\n",
                battery_charge_max_current, battery_charge_voltage);
        } else {
            ERROR("Can't enable charger, battery reported max current %d mA and voltage %d mV\n",
                battery_charge_max_current, battery_charge_voltage);

            return false;
        }
    }
    // 50% of max. current is a good start,
    // it will get fine tuned in common/battery.c
    battery_charge_current = battery_charge_max_current / 2;

    return true;
}

void board_battery_update_state(void)
{
    if (battery_status & BATTERY_INITIALIZED) {
        update_gas_gauge();
    }
    board_trace_sys_current();
}

void board_battery_print_batinfo(void)
{
   DEBUG(" man date    : 0x%04x\n", battery_manufacturing_date);
   DEBUG(" cycle#      : %d\n", battery_cycle_count);
   DEBUG(" voltage     : %d mV\n", battery_voltage);
   DEBUG(" temp        : %d.%d °C\n", (battery_temp/10), (battery_temp%10));
   DEBUG(" current     : %d mA\n", battery_current);
   DEBUG(" charge      : %d%%\n", battery_charge);
   DEBUG(" rem cap     : %d mAh\n", battery_remaining_capacity);
   DEBUG(" full cap    : %d mAh\n", battery_full_capacity);
   DEBUG(" chg volt    : %d mV\n", battery_charge_voltage);
   DEBUG(" chg max cur : %d mA\n", battery_charge_max_current);
   DEBUG(" chg cur     : %d mA\n", battery_charge_current);
   DEBUG(" des-volt    : %d mV\n", battery_design_voltage);
   DEBUG(" des-cap     : %d mAh\n", battery_design_capacity);
}

// try to figure out which battery we have
void board_battery_init(void)
{
    int res=0;

    battery_voltage = 0;
    battery_temp = 0;
    battery_current = 0;
    // battery_charge = 100;
    battery_remaining_capacity = 0;
    battery_full_capacity = 0;
    battery_design_capacity = 0;
    battery_design_voltage = 0;
    battery_min_voltage = 0;
    battery_status &= ~BATTERY_INITIALIZED;

    battery_charger_disable();

    // charger voltage
    // 19V for barrel connector,
    // 20V for type-C PD
    // charger_input_current = 3420; // max current of 65W charger
    charger_input_current = 4700; // max current of 90W charger

    battery_present = !gpio_get(&BAT_DETECT_N);

    if (battery_present) {
        if (probe_gas_gauge()) {
            DEBUG("I: SBS bat found\n");
            update_gas_gauge();

            board_battery_print_batinfo();

            // min voltage is not reported by SBS
            if (battery_design_voltage > 9000) {
                // 3-cell, 3S
                battery_min_voltage = 9000;
                // BQ24715's default minimum system voltage for 3-cell is
                // 9.216 V.  Lowest 8 bits are unused, so 256 mV increments.
                charger_min_system_voltage = 7680;
            } else {
                // 4-cell, 2S2P
                battery_min_voltage = 6000;
                // BQ24715's default minimum system voltage for 2-cell is
                // 6.144 V.  Again, 256 mV increments.
                charger_min_system_voltage = 5632;
            }
            DEBUG(" min volt: %d mV\n", battery_min_voltage);

            battery_status |= BATTERY_INITIALIZED;
            battery_charger_enable(); // enable briefly to program the settings
            battery_charger_disable();
        } else {
            DEBUG("E: unknown bat, keeping charger off!\n");
            battery_status &= ~BATTERY_INITIALIZED;
        }
    }
}
