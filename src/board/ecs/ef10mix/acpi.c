// SPDX-License-Identifier: GPL-3.0-only

#include <board/acpi.h>
#include <board/battery.h>
#include <board/gpio.h>
#include <board/lid.h>
#include <board/peci.h>
#include <common/debug.h>

enum EcOs acpi_ecos = EC_OS_NONE;

void board_accel_reset(void);
bool board_accel_present(void);
bool board_accel_read(uint8_t addr, uint8_t *data);
bool board_accel_write(uint8_t addr, uint8_t data);

static uint8_t __xdata ec_ram[256];

void acpi_reset(void)
{
    lid_wake = false;
    acpi_ecos = EC_OS_NONE;
    board_accel_reset();
    ec_ram[0x40] = 0;
    ec_ram[0x50] = 0x28;
    ec_ram[0x51] = 0x85;
    ec_ram[0x53] = 0x49;
    ec_ram[0x54] = 0x46;
    ec_ram[0x72] = 0x01;
    ec_ram[0x74] = 0;
    ec_ram[0x7D] = 0;
    ec_ram[0x7E] = 0xEC;
    ec_ram[0x80] = 0;
    ec_ram[0xD1] = 0x0D;
}

static uint16_t bst_state(void)
{
    uint16_t st = 0;
    int16_t cur = (int16_t)battery_current;

    if (battery_status & BATTERY_INITIALIZED) {
        if (!acin_is_present() && cur < 0)
            st |= 0x01;
        else if (acin_is_present() && battery_charger_is_enabled() && cur > 0)
            st |= 0x02;
        if (battery_charge < 10)
            st |= 0x04;
    }
    return st;
}

static uint16_t bst_rate(void)
{
    int16_t cur = (int16_t)battery_current;
    return cur < 0 ? (uint16_t)(-cur) : (uint16_t)cur;
}

uint8_t acpi_read(uint8_t addr)
{
    uint8_t data = 0;

    #define ACPI_8(K, V) \
    case (K): \
        data = (uint8_t)(V); \
        break

    #define ACPI_16(K, V) \
        ACPI_8(K, V); \
        ACPI_8((K) + 1, (uint16_t)(V) >> 8)

    switch (addr) {
        ACPI_16(0x00, 1);
        ACPI_16(0x02, battery_design_capacity);
        ACPI_16(0x04, battery_full_capacity);
        ACPI_16(0x06, 1);
        ACPI_16(0x08, battery_design_voltage);
        ACPI_16(0x0A, battery_design_capacity / 10);

        ACPI_16(0x32, bst_state());
        ACPI_16(0x34, bst_rate());
        ACPI_16(0x36, battery_remaining_capacity);
        ACPI_16(0x38, battery_voltage);
        ACPI_16(0x3A, battery_temp);

        case 0x3C:
            if (acin_is_present())
                data |= 1 << 0;
            if (battery_status & BATTERY_INITIALIZED)
                data |= 1 << 2;
            break;

#if HAVE_PECI
        ACPI_8(0x3F, peci_temp >> 6);
#endif

        case 0x71:
            if (gpio_get(&LID_SW_N))
                data |= 1 << 0;
            break;

        ACPI_8(0x7E, 0xEC);

        case 0xD0:
            data = (ec_ram[0xD0] & ~(1 << 3)) | (board_accel_present() ? (1 << 3) : 0);
            break;

        default:
            if (!board_accel_read(addr, &data))
                data = ec_ram[addr];
            break;
    }

    TRACE("acpi_read %02X = %02X\n", addr, data);
    return data;
}

void acpi_write(uint8_t addr, uint8_t data)
{
    TRACE("acpi_write %02X = %02X\n", addr, data);

    if (board_accel_write(addr, data))
        return;

    ec_ram[addr] = data;
    if (addr == 0x40) {
        acpi_ecos = data ? EC_OS_ACPI : EC_OS_NONE;
    }
}
