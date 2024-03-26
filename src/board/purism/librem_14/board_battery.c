// SPDX-License-Identifier: GPL-3.0-only

#include <stdbool.h>
#include <arch/delay.h>
#include <board/battery.h>
#include <board/board.h>
#include <board/sbs_battery.h>
#include <board/smbus.h>
#include <common/debug.h>
#include <ec/adc.h>
#include <ec/i2c.h>
#include <librem_14/gpio.h>

#include <charger/bq24715.h>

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

void board_battery_update_state(void)
{
    sbs_battery_update(&I2C_0);
    board_trace_sys_current();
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
        if (sbs_battery_probe(&I2C_0)) {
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

            battery_charger_enable(); // enable briefly to program the settings
            battery_charger_disable();
        } else {
            DEBUG("E: unknown bat, keeping charger off!\n");
        }
    }
}
