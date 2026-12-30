// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/power.h>
#include <ec/gctrl.h>
#include <ec/smbus.h>
#include <ef10mix/gpio.h>

static void oz8296_write_byte(uint8_t cmd, uint8_t val)
{
    uint16_t timeout;

    SCLKTSB = 0x12;
    HOCTL2B = 0x01;
    HOSTAB = 0xFF;
    TRASLAB = 0x20;
    HOCMDB = cmd;
    D0REGB = val;
    D1REGB = val;
    HOCTLB = 0x48;
    for (timeout = 10000; timeout > 0; timeout--) {
        if (HOSTAB & (HOSTA_FINISH | HOSTA_ERR))
            break;
    }
    HOSTAB = 0xFF;
}

void board_power_on_ds5(void)
{
    delay_ms(10);
}

bool board_power_on_s5(void)
{
    gpio_set(&PWR_KEEP, true);
    gpio_set(&V5_ON, true);
    delay_ms(5);
    gpio_set(&V3P3_ON, true);
    delay_ms(5);
    gpio_set(&V1P8_ON, true);
    delay_ms(5);
    gpio_set(&V1P0_ON, true);
    delay_ms(5);
    gpio_set(&LAN_PWR_ON, true);
    GPDRJ |= (1 << 5);
    delay_ms(5);
    gpio_set(&PMU_BATLOW_N_EC, true);
    gpio_set(&EC_RSMRST_N, true);
    delay_ms(5);
    gpio_set(&V1P35_ON, true);
    // Allow RSMRST# and V1P35 to settle before PWR_BTN_N falls.
    delay_ms(100);
    return true;
}

void board_power_off_s5(void)
{
    gpio_set(&CORE_PWROK, false);
    GPDRE &= ~(1 << 0);
    GPDRJ &= ~((1 << 7) | (1 << 5));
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
    oz8296_write_byte(0xE6, 0x97);
    oz8296_write_byte(0xA6, 0x97);
    gpio_set(&V1P0S_ON, true);
    delay_ms(5);
    gpio_set(&V1P05S_ON, true);
    delay_ms(5);
    gpio_set(&V1P35S_ON, true);
    gpio_set(&V1P5S_ON, true);
    delay_ms(5);
    gpio_set(&V1P8S_ON, true);
    GPDRJ |= (1 << 7);
    GPDRD |= (1 << 4) | (1 << 3);
    // EF10MIX schematics require >=100 ms before CORE_PWROK; stock waits ~150 ms.
    delay_ms(150);
    gpio_set(&CORE_PWROK, true);
    GPDRE |= (1 << 0);
    SPCTRL1 = 0x80;
    return true;
}

void board_power_off_s0(void)
{
    gpio_set(&CORE_PWROK, false);
    GPDRE &= ~(1 << 0);
    GPDRJ &= ~(1 << 7);
    gpio_set(&CORE_VCC_VNN_ON, false);
    gpio_set(&V1P0S_ON, false);
    gpio_set(&V1P05S_ON, false);
    gpio_set(&V1P35S_ON, false);
    gpio_set(&V1P5S_ON, false);
    gpio_set(&V1P8S_ON, false);
    gpio_set(&V3P3S_ON, false);
    gpio_set(&V5S_ON, false);
}
