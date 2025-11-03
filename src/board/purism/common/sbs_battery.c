// SPDX-License-Identifier: GPL-3.0-only

#include <board/sbs_battery.h>

#include <arch/delay.h>
#include <board/battery.h>
#include <board/gpio.h>
#include <common/debug.h>
#include <ec/gpio.h>
#include <stdbool.h>

#define BAT_GAS_GAUGE_ADDR (0x16 >> 1)

enum SbsReg
{
    SbsRegManufacturerAccess,
    SbsRegRemainingCapacityAlarm,
    SbsRegRemainingTimeAlarm,
    SbsRegBatteryMode,
    SbsRegAtRate,
    SbsRegAtRateTimeToFull,
    SbsRegAtRateTimeToEmpty,
    SbsRegAtRateOK,
    SbsRegTemperature,
    SbsRegVoltage,
    SbsRegCurrent,
    SbsRegAverageCurrent,
    SbsRegMaxError,
    SbsRegRelativeStateOfCharge,
    SbsRegAbsoluteStateOfCharge,
    SbsRegRemainingCapacity,
    SbsRegFullChargeCapacity,
    SbsRegRunTimeToEmpty,
    SbsRegAverageTimeToEmpty,
    SbsRegAverageTimeToFull,
    SbsRegChargingCurrent,
    SbsRegChargingVoltage,
    SbsRegBatteryStatus,
    SbsRegCycleCount,
    SbsRegDesignCapacity,
    SbsRegDesignVoltage,
    SbsRegSpecificationInfo,
    SbsRegManufactureDate,
    SbsRegSerialNumber,
    // Reserved: 0x1d - 0x1f
    SbsRegManufacturerName = 0x20,
    SbsRegDeviceName,
    SbsRegDeviceChemistry,
    SbsRegManufacturerData,
    // Reserved: 0x25 - 0x2e
    SbsRegOptionalMfgFunction5 = 0x2f,
    // Reserved: 0x30 - 0x3b
    SbsRegOptionalMfgFunction4 = 0x3c,
    SbsRegOptionalMfgFunction3,
    SbsRegOptionalMfgFunction2,
    SbsRegOptionalMfgFunction1,
};

// Flags in SbsRegBatteryMode
enum SbsBatteryMode
{
    SbsBatteryModeInternalChargeController = 1<<0,
    SbsBatteryModePrimaryBatterySupport = 1<<1,
    SbsBatteryModeConditionFlag = 1<<7,
    SbsBatteryModeChargeControllerEnabled = 1<<8,
    SbsBatteryModePrimaryBattery = 1<<9,
    SbsBatteryModeAlarmMode = 1<<13,
    SbsBatteryModeChargerMode = 1<<14,
    SbsBatteryModeCapacityMode = 1<<15,
    // All reserved bits:
    SbsBatteryModeReserved = 0b0001110001111100,
};

// Read a 16-bit battery parameter from I2C addr BAT_GAS_GAUGE_ADDR into *value,
// with retries and an expected value range.  *value is not modified if the
// value can't be read or is invalid.
static bool i2c_get_safe(struct I2C *i2c, uint8_t index, int16_t *value,
    int16_t min, int16_t max, uint8_t tries)
{
    int res;
    int16_t tval;

    tval = -1;
    res=-1;

    while (tries--) {
        res = i2c_get(i2c, BAT_GAS_GAUGE_ADDR, index, &tval, 2);
        if (res < 0)
            WARN("SBS: get 0x%02x unexpected result %d\n", index, res);
        else if (res != 2)
            WARN("SBS: get 0x%02x incorrect length %d\n", index, res);
        else if (tval < min || tval > max)
            WARN("SBS: get 0x%02x value %d out of range [%d, %d]\n", index,
                tval, min, max);
        else {
            *value = tval;
            return true;
        }
        delay_ms(1);
    }

    ERROR("SBS: get %02x giving up, result %d\n", index, res);
    return false;
}

// Write a 16-bit battery parameter, with retries.
static bool i2c_write_safe(struct I2C *i2c, uint8_t index, int16_t value,
    uint8_t tries)
{
    int res = -1;

    while (tries--) {
        res = i2c_set(i2c, BAT_GAS_GAUGE_ADDR, index, &value, 2);
        if (res < 0)
            WARN("SBS: set 0x%02x unexpected result %d\n", index, res);
        else if (res != 2)
            WARN("SBS: set 0x%02x incorrect length %d\n", index, res);
        else
            return true;
        delay_ms(1);
    }

    ERROR("SBS: set %02x giving up, result %d\n", index, res);
    return false;
}

// Update the battery mode by performing a read-modify-write of the battery mode
// register, with validation.  Fill set_mask with the bits to set, and set_value
// with the new values of those bits.
static bool sbs_battery_mode_write(struct I2C *i2c, uint16_t set_mask,
    uint16_t set_value)
{
    uint16_t initial_mode = 0;

    // Read the current battery mode
    if (!i2c_get_safe(i2c, SbsRegBatteryMode, &initial_mode, INT16_MIN, INT16_MAX, 3)) {
        ERROR_EVENT(EventWarningSbsProbeModeReadFailed,
            "SBS set mode - failure reading mode\n");
        return false;
    }

    // Alter the mode
    uint16_t desired_mode = initial_mode;
    desired_mode &= ~set_mask;
    desired_mode |= set_mask & set_value;

    // Write the mode
    if (!i2c_write_safe(i2c, SbsRegBatteryMode, desired_mode, 3)) {
        ERROR_EVENT(EventWarningSbsProbeModeWriteFailed,
            "SBS set mode - failure writing mode\n");
        return false;
    }

    // Verify the mode is now correct
    uint16_t verify_mode = 0;
    if (!i2c_get_safe(i2c, SbsRegBatteryMode, &verify_mode, INT16_MIN, INT16_MAX, 3)) {
        ERROR_EVENT(EventWarningSbsProbeModeVerifyFailed,
            "SBS set mode - failure verifying mode\n");
        return false;
    }

    if (verify_mode != desired_mode) {
        ERROR_EVENT(EventWarningSbsProbeModeVerifyFailed,
            "SBS set mode - changed mode from %04X to %04X, but got %04X\n",
            initial_mode, desired_mode, verify_mode);
        return false;
    }

    if (initial_mode != verify_mode) {
        INFO("SBS set mode - changed mode from %04X to %04X\n",
            initial_mode, verify_mode);
    }

    INFO_EVENT(EventInfoSbsBatteryProbed,
            "SBS probe - is SBS, current mode %04X\n", verify_mode);
    if (verify_mode & SbsBatteryModeInternalChargeController)
        DEBUG("  has internal chg-ctl support\n");
    if (verify_mode & SbsBatteryModePrimaryBatterySupport)
        DEBUG("  has primary battery support\n");
    if (verify_mode & SbsBatteryModeConditionFlag)
        DEBUG("  condition cycle requested\n");
    if (verify_mode & SbsBatteryModeChargeControllerEnabled)
        DEBUG("  internal chg-ctl enabled\n");
    if (verify_mode & SbsBatteryModePrimaryBattery)
        DEBUG("  is primary\n");
    // Both of these bits _disable_ broadcasts - 1=disabled, 0=enabled
    DEBUG("  alarm warning broadcasts: %sabled\n",
        (verify_mode & SbsBatteryModeAlarmMode) ? "dis" : "en");
    DEBUG("  charge param broadcasts %sabled\n",
        (verify_mode & SbsBatteryModeChargerMode) ? "dis" : "en");
    if (verify_mode & SbsBatteryModeCapacityMode)
        DEBUG("  capacity 10 mW mode active\n");
    if (verify_mode & SbsBatteryModeReserved)
        DEBUG("  mode reserved bits: %04X\n", verify_mode & SbsBatteryModeReserved);

    return true;
}

bool sbs_battery_probe(struct I2C *i2c)
{
    // We'll set this bit if probe succeeds
    battery_status &= ~BATTERY_INITIALIZED;

    // Check whether the battery is sensed at all first
    battery_present = !gpio_get(&BAT_DETECT_N);
    if (!battery_present) {
        ERROR_EVENT(EventWarningSbsBatteryNotPresent,
            "SBS: no battery sensed, not probing\n");
        return false;
    }

    // Probe by configuring the needed battery mode.  We need the charger mode
    // set (do not broadcast charge params, EC will manage it), and the
    // capacity mode must be clear (mA/mAh reporting)
    if (!sbs_battery_mode_write(i2c,
        SbsBatteryModeChargerMode | SbsBatteryModeCapacityMode,
        SbsBatteryModeChargerMode)) {
        ERROR_EVENT(EventWarningSbsProbeFailed,
            "SBS probe - failure\n");
        return false;
    }

    i2c_get_safe(i2c, SbsRegDesignCapacity, &battery_design_capacity, 0, INT16_MAX, 3);

    i2c_get_safe(i2c, SbsRegDesignVoltage, &battery_design_voltage, 0, INT16_MAX, 3);

    i2c_get_safe(i2c, SbsRegManufactureDate, &battery_manufacturing_date, INT16_MIN, INT16_MAX, 3);

    i2c_get_safe(i2c, SbsRegSerialNumber, &battery_serial, INT16_MIN, INT16_MAX, 3);

    i2c_get_safe(i2c, SbsRegChargingVoltage, &battery_charge_voltage, 7000, 14000, 3);

    i2c_get_safe(i2c, SbsRegChargingCurrent, &battery_charge_max_current, 1000, 5000, 3);

    // If the SBS didn't report a maximum current for some reason, but the
    // voltage was given, use a default value.  If the voltage wasn't given
    // or isn't reasonable for a 3S or 2S2P battery, the battery probe fails.
    if (battery_charge_max_current == 0) {
        // 3-cell
        if ((battery_charge_voltage > 11000) && (battery_charge_voltage < 14000)) {
            battery_charge_max_current = 3000;
            WARN_EVENT(EventWarningSbsOverrideCurrent,
                "SBS: Invalid charge current, use 3S default %d mA for %d mV\n",
                battery_charge_max_current, battery_charge_voltage);
        // 4-cell
        } else if ((battery_charge_voltage > 7000) && (battery_charge_voltage < 9000)) {
            battery_charge_max_current = 4000;
            WARN_EVENT(EventWarningSbsOverrideCurrent,
                "SBS: Invalid charge current, use 2S2P default %d mA for %d mV\n",
                battery_charge_max_current, battery_charge_voltage);
        } else {
            ERROR_EVENT(EventWarningSbsInvalidChargeParams,
                "SBS: Can't enable charger, battery reported max current %d mA and voltage %d mV\n",
                battery_charge_max_current, battery_charge_voltage);

            return false;
        }
    }

    INFO_EVENT(EventInfoSbsBatteryFound, "SBS: bat found\n");

    battery_status |= BATTERY_INITIALIZED;

    // Also read all parameters we read for an update
    sbs_battery_update(i2c);

    // Print the initial battery state
    battery_print_batinfo();

    return true;
}

void sbs_battery_update(struct I2C *i2c)
{
    if(!(battery_status & BATTERY_INITIALIZED))
        return; // No battery, nothing to do

    i2c_get_safe(i2c, SbsRegBatteryStatus, &battery_status, INT16_MIN, INT16_MAX, 3);

    i2c_get_safe(i2c, SbsRegVoltage, &battery_voltage, 5500, 14000, 3);

    i2c_get_safe(i2c, SbsRegCurrent, &battery_current, -15000, 15000, 3);

    i2c_get_safe(i2c, SbsRegRelativeStateOfCharge, &battery_charge, 0, 100, 3);

    i2c_get_safe(i2c, SbsRegRemainingCapacity, &battery_remaining_capacity, 0, 12000, 3);

    i2c_get_safe(i2c, SbsRegFullChargeCapacity, &battery_full_capacity, 0, 12000, 3);

    i2c_get_safe(i2c, SbsRegCycleCount, &battery_cycle_count, 0, INT16_MAX, 3);

    i2c_get_safe(i2c, SbsRegTemperature, &battery_temp, 0, INT16_MAX, 3);
}
