// SPDX-License-Identifier: GPL-3.0-only

#include <board/acpi.h>
#include <board/battery.h>
#include <board/gpio.h>
#include <board/lid.h>
#include <board/peci.h>
#include <common/debug.h>

enum EcOs acpi_ecos = EC_OS_NONE;

static uint8_t ec_xsec = 0;
static uint8_t ec_bklg = 0;
static uint8_t ec_flags74 = 0;
static uint8_t ec_ecmx = 0;
static uint8_t ec_bios_sig = 0;
static uint8_t ec_flags80 = 0;

void acpi_reset(void)
{
    lid_wake = false;
    acpi_ecos = EC_OS_NONE;
    ec_xsec = 0;
    ec_flags74 = 0;
    ec_flags80 = 0;
}

static uint16_t bst_state(void)
{
    uint16_t st = 0;
    int16_t cur = (int16_t)battery_current;

    if (battery_status & BATTERY_INITIALIZED) {
        if (!acin_is_present() && cur < 0)
            st |= 0x01;
        else if (acin_is_present() && cur > 0)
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
        ACPI_8(0x40, ec_xsec);
        ACPI_8(0x43, ec_bklg);

        case 0x71:
            if (gpio_get(&LID_SW_N))
                data |= 1 << 0;
            break;

        ACPI_8(0x74, ec_flags74);
        ACPI_8(0x75, ec_ecmx);
        ACPI_8(0x76, ec_bios_sig);
        ACPI_8(0x7E, 0xEC);
        ACPI_8(0x80, ec_flags80);
    }

    TRACE("acpi_read %02X = %02X\n", addr, data);
    return data;
}

void acpi_write(uint8_t addr, uint8_t data)
{
    TRACE("acpi_write %02X = %02X\n", addr, data);

    switch (addr) {
        case 0x40:
            ec_xsec = data;
            acpi_ecos = data ? EC_OS_ACPI : EC_OS_NONE;
            break;
        case 0x43:
            ec_bklg = data;
            break;
        case 0x74:
            ec_flags74 = data;
            break;
        case 0x75:
            ec_ecmx = data;
            break;
        case 0x76:
            ec_bios_sig = data;
            break;
        case 0x80:
            ec_flags80 = data;
            break;
    }
}
