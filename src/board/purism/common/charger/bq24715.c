// SPDX-License-Identifier: GPL-3.0-only
//
// TI BQ24715 Smart Charger
// https://www.ti.com/lit/gpn/BQ24715

#include <board/battery.h>
#include <board/smbus.h>
#include <common/debug.h>

#include <charger/bq24715.h>

// The BQ24715 initial state at POR is charge enabled, but with current=0 mA.
static bool charger_enabled = true;
// The charge current can change while charging is active due to the state of
// charge ramp.  To do this, set battery_charge_current and call
// battery_charge_enable() again; it will just update the current.
//
// charger_current is the currently-configured charge rate when charge is
// enabled, or 0 when charge is disabled (though the configured rate is not
// necessarily cleared in BQ24715).
static int charger_current = 0;

enum Bq24715Reg
{
    Bq24715RegChargeOption = 0x12,
    Bq24715RegChargeCurrent = 0x14,
    Bq24715RegChargeVoltage = 0x15,
    Bq24715RegMinSysVoltage = 0x3E,
    Bq24715RegInputCurrent = 0x3F,
    Bq24715RegManufacturerID = 0xFE,    // Datasheet spells it "ManufactureID"
    Bq24715RegDeviceID = 0xFF,
};

int battery_charger_disable(void) {
    int res = 0;

    if (!charger_enabled) {
        return 1;
    }

    DEBUG("CHG disable\n");

    // Set charge option 0 with 175s watchdog
    res = smbus_write(
        CHARGER_ADDRESS,
        Bq24715RegChargeOption,
        SBC_CHARGE_INHIBIT | SBC_LSFET_OCP_THR | SBC_PWM_FREQ_1MHZ | SBC_FIX_IOUT
    );
    if (res < 0) {
        ERROR_EVENT(EventInfoChargeDisableFailed, "CHG disable failed!\n");
        return res;
    }

    INFO_EVENT(EventInfoChargeDisabled, "CHG disabled\n");

    charger_enabled = false;
    charger_current = 0;

    battery_charger_debug();

    return 0;
}

int battery_charger_set_charge_current(int current)
{
    int res;

    // Set charge current in mA,
    if (current == charger_current)
        return 0;

    // Set charge voltage in mV,
    // must be set before charge current
    res = smbus_write(CHARGER_ADDRESS, Bq24715RegChargeVoltage, battery_charge_voltage & 0x7FF0);
    if (res < 0)
        goto error;

    res = smbus_write(CHARGER_ADDRESS, Bq24715RegChargeCurrent, current & 0x1FC0);
    if (res < 0) {
        goto error;
    } else {
        INFO_EVENT(EventInfoChargeCurrentChanged,
            "CHG current changed from %dmA to %dmA\n", charger_current,
            current);
        charger_current = current;
        return 0;
    }

error:
    ERROR_EVENT(EventInfoChargeCurrentChangeFailed,
        "CHG current change from %dmA to %dmA failed!\n", charger_current,
        current);
    return res;
}

int battery_charger_enable(void) {
    int res = 0;

    if (charger_enabled) {
        if (battery_charge_current != charger_current) {
            res = battery_charger_set_charge_current(battery_charge_current);
            return res;
        } else
            return 1;
    }

    DEBUG("CHG enable @ %dmV %dmA\n", battery_charge_voltage, battery_charge_current);

    // first make sure charge is inhibited before changing parameters
    res = smbus_write(
        CHARGER_ADDRESS,
        Bq24715RegChargeOption,
        SBC_CHARGE_INHIBIT | SBC_LSFET_OCP_THR | SBC_PWM_FREQ_1MHZ | SBC_FIX_IOUT
    );
    // res = battery_charger_disable();
    if (res < 0)
        goto error;

    // Set minimum system voltage
    res = smbus_write(CHARGER_ADDRESS, Bq24715RegMinSysVoltage, charger_min_system_voltage & 0x3F00);
    if (res < 0)
        goto error;

    // Set input current in mA
    res = smbus_write(CHARGER_ADDRESS, Bq24715RegInputCurrent, charger_input_current & 0x1FC0);
    if (res < 0)
        goto error;

    // Set charge current in mA
    res = battery_charger_set_charge_current(battery_charge_current & 0x1FC0);
    if (res < 0)
        goto error;

    // Set charge option 0 with watchdog disabled
    res = smbus_write(
        CHARGER_ADDRESS,
        Bq24715RegChargeOption,
        SBC_PWM_FREQ_1MHZ |
        SBC_FIX_IOUT |
        SBC_AUDIO_FREQ_LIM
    );

    INFO_EVENT(EventInfoChargeEnabled, "CHG enabled\n");
    charger_enabled = true;
    battery_charger_debug();

    return 0;

error:
    ERROR_EVENT(EventInfoChargeEnableFailed, "CHG enable failed!\n");
    return res;
}

bool battery_charger_is_enabled(void) {
    return charger_enabled;
}

void battery_charger_debug(void) {
    uint16_t data = 0;
    int res = 0;

    #define commandx(N, A, V) { \
        DEBUG("  " #N ": "); \
        res = smbus_read(A, V, &data); \
        if (res < 0) { \
            DEBUG("ERROR %04X\n", -res); \
        } else { \
            DEBUG("%04X\n", data); \
        } \
    }

    #define command(N, A, V) { \
        DEBUG("  " #N ": "); \
        res = smbus_read(A, V, &data); \
        if (res < 0) { \
            DEBUG("ERROR %04X\n", -res); \
        } else { \
            DEBUG("%d\n", data); \
        } \
    }

    DEBUG("Charger (bq24715):\n");
    commandx(ChargeOption0, CHARGER_ADDRESS, Bq24715RegChargeOption);
    command(ChargeCurrent, CHARGER_ADDRESS, Bq24715RegChargeCurrent);
    command(ChargeVoltage, CHARGER_ADDRESS, Bq24715RegChargeVoltage);
    command(MinSysVoltage, CHARGER_ADDRESS, Bq24715RegMinSysVoltage);
    command(InputCurrent, CHARGER_ADDRESS, Bq24715RegInputCurrent);
    commandx(ManufacturerID, CHARGER_ADDRESS, Bq24715RegManufacturerID);
    commandx(DeviceID, CHARGER_ADDRESS, Bq24715RegDeviceID);

    #undef command
}

void battery_charger_1s_event(void) {
    //TODO: watchdog
    //DEBUG("CHG event\n");
    //battery_charger_debug();
}

