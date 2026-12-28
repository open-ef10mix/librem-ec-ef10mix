// SPDX-License-Identifier: GPL-3.0-only

#include <board/battery.h>
#include <board/sbs_battery.h>
#include <ef10mix/gpio.h>

enum {
    Batt3SDesignVoltagemV = 11100,
    Batt3SChargeVoltagemV = 12608,
    Batt3SChargeMaxCurrentmA = 2048,
    Batt3SMinimumVoltagemV = 8960,
    Batt3SInputCurrentmA = 2048,
};

void board_battery_init(void)
{
    battery_voltage = 0;
    battery_temp = 0;
    battery_current = 0;
    battery_remaining_capacity = 0;
    battery_full_capacity = 0;
    battery_design_capacity = 0;
    battery_design_voltage = 0;
    battery_min_voltage = 0;
    battery_status &= ~BATTERY_INITIALIZED;

    if (sbs_battery_probe()) {
        battery_charge_voltage = Batt3SChargeVoltagemV;
        battery_charge_max_current = Batt3SChargeMaxCurrentmA;
        battery_min_voltage = Batt3SMinimumVoltagemV;
    }

    battery_charger_init(Batt3SMinimumVoltagemV, Batt3SChargeVoltagemV,
        Batt3SInputCurrentmA);
}

void board_battery_update_state(void)
{
    sbs_battery_update();
    if (battery_status & BATTERY_INITIALIZED) {
        int16_t temp_c = ((int16_t)battery_temp - 2730) / 10;
        if (temp_c >= 44) {
            battery_status |= BATTERY_OVER_TEMP_ALARM;
        } else if (temp_c <= 5) {
            battery_charge_max_current = 256;
        } else {
            battery_charge_max_current = Batt3SChargeMaxCurrentmA;
        }
    }
}
