// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/power.h>
#include <ef10mix/gpio.h>

void board_power_on_ds5(void)
{
    delay_ms(10);
}

bool board_power_on_s5(void)
{
    gpio_set(&PWR_KEEP, true);
    gpio_set(&V5_ON, true);
    delay_ms(5);
    gpio_set(&V1P0_ON, true);
    delay_ms(5);
    gpio_set(&V1P8_ON, true);
    delay_ms(5);
    gpio_set(&V3P3_ON, true);
    gpio_set(&LAN_PWR_ON, true);
    delay_ms(5);
    gpio_set(&V1P35_ON, true);
    gpio_set(&PMU_BATLOW_N_EC, true);
    delay_ms(5);
    gpio_set(&EC_RSMRST_N, true);
    delay_ms(20);
    return true;
}

void board_power_off_s5(void)
{
    gpio_set(&CORE_PWROK, false);
    gpio_set(&EC_RSMRST_N, false);
    gpio_set(&PMU_BATLOW_N_EC, false);
    gpio_set(&V1P35_ON, false);
    gpio_set(&LAN_PWR_ON, false);
    gpio_set(&V3P3_ON, false);
    gpio_set(&V1P8_ON, false);
    gpio_set(&V1P0_ON, false);
    gpio_set(&V5_ON, false);
    delay_ms(10);
}

bool board_system_power_good(void)
{
    return gpio_get(&PM_SLP_S4_N) && gpio_get(&PM_SLP_S3_N);
}

bool board_power_on_s0(void)
{
    gpio_set(&V5S_ON, true);
    delay_ms(5);
    gpio_set(&V3P3S_ON, true);
    delay_ms(5);
    gpio_set(&CORE_VCC_VNN_ON, true);
    delay_ms(5);
    gpio_set(&V1P0S_ON, true);
    delay_ms(5);
    gpio_set(&V1P05S_ON, true);
    delay_ms(5);
    gpio_set(&V1P35S_ON, true);
    gpio_set(&V1P5S_ON, true);
    delay_ms(5);
    gpio_set(&V1P8S_ON, true);
    // EF10MIX schematics require >=100 ms before CORE_PWROK; stock waits ~150 ms.
    delay_ms(150);
    gpio_set(&CORE_PWROK, true);
    return true;
}

void board_power_off_s0(void)
{
    gpio_set(&CORE_PWROK, false);
    gpio_set(&CORE_VCC_VNN_ON, false);
    gpio_set(&V1P0S_ON, false);
    gpio_set(&V1P05S_ON, false);
    gpio_set(&V1P35S_ON, false);
    gpio_set(&V1P5S_ON, false);
    gpio_set(&V1P8S_ON, false);
    gpio_set(&V3P3S_ON, false);
    gpio_set(&V5S_ON, false);
}
