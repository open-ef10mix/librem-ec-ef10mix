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
static bool sbs_i2c_get_safe(uint8_t index, int16_t *value, int16_t min,
    int16_t max, uint8_t tries)
{
    int res;
    int16_t tval;

    tval = -1;
    res=-1;

    while (tries--) {
        res = i2c_get(&I2C_BATTERY, BAT_GAS_GAUGE_ADDR, index, &tval, 2);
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
static bool sbs_i2c_write_safe(uint8_t index, int16_t value, uint8_t tries)
{
    int res = -1;

    while (tries--) {
        res = i2c_set(&I2C_BATTERY, BAT_GAS_GAUGE_ADDR, index, &value, 2);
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

// Log the battery mode (SbsRegBatteryMode; SBS register 0x03), following a
// probe of the battery.
static void show_battery_mode(uint16_t mode)
{
    INFO("SBS current mode %04X\n", mode);
    if (mode & SbsBatteryModeInternalChargeController)
        DEBUG("  has internal chg-ctl support\n");
    if (mode & SbsBatteryModePrimaryBatterySupport)
        DEBUG("  has primary battery support\n");
    if (mode & SbsBatteryModeConditionFlag)
        DEBUG("  condition cycle requested\n");
    if (mode & SbsBatteryModeChargeControllerEnabled)
        DEBUG("  internal chg-ctl enabled\n");
    if (mode & SbsBatteryModePrimaryBattery)
        DEBUG("  is primary\n");
    // Both of these bits _disable_ broadcasts - 1=disabled, 0=enabled
    DEBUG("  alarm warning broadcasts: %sabled\n",
        (mode & SbsBatteryModeAlarmMode) ? "dis" : "en");
    DEBUG("  charge param broadcasts %sabled\n",
        (mode & SbsBatteryModeChargerMode) ? "dis" : "en");
    if (mode & SbsBatteryModeCapacityMode)
        DEBUG("  capacity 10 mW mode active\n");
    if (mode & SbsBatteryModeReserved)
        DEBUG("  mode reserved bits: %04X\n", mode & SbsBatteryModeReserved);
}

// Update the battery mode by performing a read-modify-write of the battery mode
// register, with validation.  Fill set_mask with the bits to set, and set_value
// with the new values of those bits.
static bool sbs_battery_mode_write(uint16_t set_mask, uint16_t set_value)
{
    uint16_t initial_mode = 0;

    // Read the current battery mode
    if (!sbs_i2c_get_safe(SbsRegBatteryMode, &initial_mode, INT16_MIN, INT16_MAX, 3)) {
        ERROR_EVENT(EventWarningSbsProbeModeReadFailed,
            "SBS set mode - failure reading mode\n");
        return false;
    }

    // Alter the mode
    uint16_t desired_mode = initial_mode;
    desired_mode &= ~set_mask;
    desired_mode |= set_mask & set_value;

    // Write the mode
    if (!sbs_i2c_write_safe(SbsRegBatteryMode, desired_mode, 3)) {
        ERROR_EVENT(EventWarningSbsProbeModeWriteFailed,
            "SBS set mode - failure writing mode\n");
        return false;
    }

    // Verify the mode is now correct
    uint16_t verify_mode = 0;
    if (!sbs_i2c_get_safe(SbsRegBatteryMode, &verify_mode, INT16_MIN, INT16_MAX, 3)) {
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

    show_battery_mode(verify_mode);

    return true;
}

static void sbs_battery_show_state(void)
{
    uint16_t mode = 0;
    if (sbs_i2c_get_safe(SbsRegBatteryMode, &mode, INT16_MIN, INT16_MAX, 3)) {
        show_battery_mode(mode);
    } else {
        INFO("SBS show state - unable to read battery mode\n");
        // Continue and show the rest of the state anyway, it could still be
        // meaningful
    }

    battery_print_batinfo();
}

bool sbs_battery_probe(void)
{
    // We'll set this bit if probe succeeds
    battery_status &= ~BATTERY_INITIALIZED;

#if HAVE_BAT_DETECT_N
    // Check whether the battery is sensed at all first
    battery_present = !gpio_get(&BAT_DETECT_N);
    if (!battery_present) {
        ERROR_EVENT(EventWarningSbsBatteryNotPresent,
            "SBS: no battery sensed, not probing\n");
        return false;
    }
#endif

    // Probe by configuring the needed battery mode.  We need the charger mode
    // set (do not broadcast charge params, EC will manage it), and the
    // capacity mode must be clear (mA/mAh reporting)
    if (!sbs_battery_mode_write(
        SbsBatteryModeChargerMode | SbsBatteryModeCapacityMode,
        SbsBatteryModeChargerMode)) {
#if !HAVE_BAT_DETECT_N
        battery_present = false;
#endif
        ERROR_EVENT(EventWarningSbsProbeFailed,
            "SBS probe - failure\n");
        return false;
    }
#if !HAVE_BAT_DETECT_N
    battery_present = true;
#endif

    sbs_i2c_get_safe(SbsRegDesignCapacity, &battery_design_capacity, 0, INT16_MAX, 3);

    sbs_i2c_get_safe(SbsRegDesignVoltage, &battery_design_voltage, 0, INT16_MAX, 3);

    sbs_i2c_get_safe(SbsRegManufactureDate, &battery_manufacturing_date, INT16_MIN, INT16_MAX, 3);

    sbs_i2c_get_safe(SbsRegSerialNumber, &battery_serial, INT16_MIN, INT16_MAX, 3);

    INFO_EVENT(EventInfoSbsBatteryFound, "SBS: bat found\n");

    battery_status |= BATTERY_INITIALIZED;

    // Also read all parameters we read for an update
    sbs_battery_update();

    // Print the initial battery state
    battery_print_batinfo();

    return true;
}

void sbs_battery_update(void)
{
    if(!(battery_status & BATTERY_INITIALIZED))
        return; // No battery, nothing to do

    sbs_i2c_get_safe(SbsRegBatteryStatus, &battery_status, INT16_MIN, INT16_MAX, 3);

    sbs_i2c_get_safe(SbsRegVoltage, &battery_voltage, 5500, 14000, 3);

    sbs_i2c_get_safe(SbsRegCurrent, &battery_current, -15000, 15000, 3);

    sbs_i2c_get_safe(SbsRegRelativeStateOfCharge, &battery_charge, 0, 100, 3);

    sbs_i2c_get_safe(SbsRegRemainingCapacity, &battery_remaining_capacity, 0, 12000, 3);

    sbs_i2c_get_safe(SbsRegFullChargeCapacity, &battery_full_capacity, 0, 12000, 3);

    sbs_i2c_get_safe(SbsRegCycleCount, &battery_cycle_count, 0, INT16_MAX, 3);

    sbs_i2c_get_safe(SbsRegTemperature, &battery_temp, 0, INT16_MAX, 3);
}

enum BatteryDebugCmd
{
    // Show the battery probe and state information, which is otherwise only
    // traced at POR.
    BatteryShowState,
};

bool sbs_battery_debug_cmd(uint8_t cmd)
{
    switch(cmd) {
    case BatteryShowState:
        sbs_battery_show_state();
        return true;
    default:
        return false;
    }
}
