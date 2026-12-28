// SPDX-License-Identifier: GPL-3.0-only

#include <board/acpi.h>
#include <board/battery.h>
#include <board/board.h>
#include <board/power.h>
#include <ef10mix/gpio.h>

void board_battery_init(void);
void board_thermal_1s_event(void);
void board_accel_event(void);

void board_console_init(void)
{
}

void board_init(void)
{
    gpio_set(&SCI_N, true);
    gpio_set(&SWI_N, true);
    gpio_set(&PWR_KEEP, true);
    acpi_reset();
    board_battery_init();
}

void board_event(void)
{
    board_accel_event();
}

uint8_t board_pl4_watts(bool ac)
{
    return ac ? POWER_LIMIT_AC : POWER_LIMIT_DC;
}

void board_1s_event(void)
{
    board_thermal_1s_event();
    if ((battery_status & BATTERY_INITIALIZED) &&
        battery_voltage > 1000 &&
        battery_voltage <= battery_min_voltage) {
        power_shutdown();
    }
}
