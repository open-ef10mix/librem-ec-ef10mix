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
#include <librem_14/events.h>
#include <librem_14/gpio.h>

#include <charger/bq24715.h>

enum
{
    // From the 3S battery manufacturer specifications:
    Batt3SDesignVoltagemV = 11400,
    Batt3SChargeVoltagemV = 13050,
    Batt3SChargeMaxCurrentmA = 2200,
    Batt3SMinimumVoltagemV = 9000,
    // Minimum system voltage when charging 3-cell battery.  Lowest 8 bits are
    // unused by BQ24715, so 256 mV increments.  The system voltage won't go
    // below this value, but it may limit the battery charge rate if the battery
    // is very low.
    Batt3SMinimumSystemVoltagemV = 7680,
    // From the 2S2P battery manufacturer specifications:
    Batt2S2PDesignVoltagemV = 7600,
    Batt2S2PChargeVoltagemV = 8700,
    // The 2S2P battery is actually specified for 4.4 A max charge current, but
    // Librem EC historically used 4.0 A.  Preserve that value
    Batt2S2PChargeMaxCurrentmA = 4000,
    Batt2S2PMinVoltagemV = 6000,
    // Minimum system voltage when charging 2S2P battery
    Batt2S2PMinimumSystemVoltagemV = 5632,
};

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

    TRACE("cur raw: %d (0x%02x 0x%02x) ", adcval, VCH1DATM, VCH1DATL);

    // clear ADC to start new cycle
    VCH1CTL |= (1L << 7);

    adcval = adcval * (30000 / 0x3ff); // = sense voltage (3V ADC ref)
    adcval = adcval / (4);		   // primary current from charger

    DEBUG_STR("sys ");
    DEBUG_I16(adcval);
    DEBUG_STR("mA");
    DEBUG_ENDL();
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

    uint16_t charger_min_system_voltage = 0;

    if (sbs_battery_probe(&I2C_0)) {
        // min voltage is not reported by SBS
        if (battery_design_voltage == Batt3SDesignVoltagemV) {
            // 3-cell, 3S
            battery_charge_voltage = Batt3SChargeVoltagemV;
            battery_charge_max_current = Batt3SChargeMaxCurrentmA;
            battery_min_voltage = Batt3SMinimumVoltagemV;
            // BQ24715's default minimum system voltage for 3-cell is
            // 9.216 V.  Lowest 8 bits are unused, so 256 mV increments.
            charger_min_system_voltage = Batt3SMinimumSystemVoltagemV;
        } else if (battery_design_voltage == Batt2S2PDesignVoltagemV) {
            // 4-cell, 2S2P
            battery_charge_voltage = Batt2S2PChargeVoltagemV;
            battery_charge_max_current = Batt2S2PChargeMaxCurrentmA;
            battery_min_voltage = Batt2S2PMinVoltagemV;
            // BQ24715's default minimum system voltage for 2-cell is
            // 6.144 V.  Again, 256 mV increments.
            charger_min_system_voltage = Batt2S2PMinimumSystemVoltagemV;
        } else {
            ERROR_EVENT(L14EventWarningUnknownBattery,
                "Battery design voltage %d mV unknown, cannot enable charge\n",
                battery_design_voltage);
        }
        DEBUG(" min volt: %d mV\n", battery_min_voltage);
    }

    battery_charger_init(charger_min_system_voltage, battery_charge_voltage,
        4700 /* mA, max current of 90 W charger */);
}
