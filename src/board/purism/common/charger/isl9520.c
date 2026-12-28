// SPDX-License-Identifier: GPL-3.0-only

#include <board/battery.h>
#include <board/smbus.h>
#include <common/debug.h>

#define REG_CHARGE_CURRENT 0x14
#define REG_CHARGE_VOLTAGE 0x15
#define REG_CONTROL2       0x3D
#define REG_MIN_SYS_VOLT   0x3E
#define REG_INPUT_CURRENT  0x3F
#define REG_VENDOR_44      0x44

#ifndef ISL9520_RS1_MOHM
#define ISL9520_RS1_MOHM 10
#endif
#ifndef ISL9520_RS2_MOHM
#define ISL9520_RS2_MOHM 10
#endif

static uint16_t scale_input_ma(uint16_t ma)
{
    return (uint16_t)(((uint32_t)ma * ISL9520_RS1_MOHM) / 10);
}

static uint16_t scale_charge_ma(uint16_t ma)
{
    return (uint16_t)(((uint32_t)ma * ISL9520_RS2_MOHM) / 10);
}

static bool charger_enabled = false;
static uint16_t active_current_mA = 0;
static uint16_t charger_min_sys_mV = 0;
static uint16_t charger_max_volt_mV = 0;
static uint16_t charger_input_mA = 0;

void battery_charger_init(uint16_t min_system_voltage_mV,
    uint16_t max_charge_voltage_mV, uint16_t input_current_mA)
{
    charger_min_sys_mV = min_system_voltage_mV;
    charger_max_volt_mV = max_charge_voltage_mV;
    charger_input_mA = input_current_mA;
    active_current_mA = 0;
    charger_enabled = false;

    smbus_write(CHARGER_ADDRESS, REG_CHARGE_CURRENT, 0);
    if (charger_max_volt_mV)
        smbus_write(CHARGER_ADDRESS, REG_CHARGE_VOLTAGE, charger_max_volt_mV);
    if (charger_min_sys_mV)
        smbus_write(CHARGER_ADDRESS, REG_MIN_SYS_VOLT, charger_min_sys_mV);
    if (charger_input_mA)
        smbus_write(CHARGER_ADDRESS, REG_INPUT_CURRENT, scale_input_ma(charger_input_mA));
    smbus_write(CHARGER_ADDRESS, REG_VENDOR_44, 0x0600);
    smbus_write(CHARGER_ADDRESS, REG_CONTROL2, 0x0000);
}

void battery_charger_set_input_current_mA(uint16_t input_current_mA)
{
    charger_input_mA = input_current_mA;
    smbus_write(CHARGER_ADDRESS, REG_INPUT_CURRENT, scale_input_ma(input_current_mA));
}

void battery_charger_disable(void)
{
    if (!charger_enabled)
        return;
    smbus_write(CHARGER_ADDRESS, REG_CHARGE_CURRENT, 0);
    active_current_mA = 0;
    charger_enabled = false;
}

void battery_charger_enable(uint16_t charge_current_mA)
{
    if (charger_enabled && active_current_mA == charge_current_mA)
        return;
    smbus_write(CHARGER_ADDRESS, REG_CHARGE_CURRENT, scale_charge_ma(charge_current_mA));
    active_current_mA = charge_current_mA;
    charger_enabled = charge_current_mA != 0;
}

bool battery_charger_is_enabled(void)
{
    return charger_enabled;
}

void battery_charger_1s_event(void)
{
    if (charger_enabled) {
        smbus_write(CHARGER_ADDRESS, REG_CONTROL2, 0x0020);
        smbus_write(CHARGER_ADDRESS, REG_CHARGE_CURRENT, scale_charge_ma(active_current_mA));
    }
}

void battery_charger_ac_event(bool ac)
{
    if (!ac)
        battery_charger_disable();
}

void battery_charger_debug(void)
{
    DEBUG("ISL9520 en=%d ichg=%u vmax=%u vmin=%u iin=%u\n",
        charger_enabled, active_current_mA, charger_max_volt_mV,
        charger_min_sys_mV, charger_input_mA);
}

bool battery_charger_debug_cmd(uint8_t cmd)
{
    (void)cmd;
    return false;
}
