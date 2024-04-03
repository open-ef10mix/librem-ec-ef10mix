// SPDX-License-Identifier: GPL-3.0-only
//
// TI BQ24715 Smart Charger
// https://www.ti.com/lit/gpn/BQ24715

#include <board/battery.h>
#include <board/smbus.h>
#include <common/debug.h>

#include <charger/bq24715.h>

// Typically, the BQ24715 is only powered by AC, not by the battery itself,
// since there is no point powering it when AC is not connected.  We avoid
// trying to program it when it's not powered, and we reprogram it as soon as it
// comes up.
//
// If the board does power the BQ24715 from battery though, add
// CFLAGS+=-DBQ24715_BATTERY_POWERED=1 to board.mk, and we'll expect it to
// remain powered when on battery.
#ifndef BQ24715_BATTERY_POWERED
#define BQ24715_BATTERY_POWERED 0
#endif

// By default, IDPM is used to limit charge if demand exceeds the adapter
// capacity.  To disable IDPM on a board, add CFLAGS+=-DBQ24715_NO_IDPM=1 to
// board.mk
#ifndef BQ24715_NO_IDPM
#define BQ24715_NO_IDPM 0
#endif

// The minimum system voltage applies when charging a very low battery.  See
// battery_charger_init().
static uint16_t charger_min_system_voltage_mV = 0;

// The battery charge maximum voltage, see battery_charger_init().
static uint16_t charger_max_charge_voltage_mV = 0;

// Input current limit for input DPM (Dynamic Power Management).  See
// battery_charger_set_input_current_mA().
//
// If we used AC overcurrent protection, this limit would also control the ACOC
// threshold (3.33x the set value), but we do not currently enable this.
static uint16_t charger_input_current_mA = 0;

// The currently intended charge current, in mA.  0 means charge inhibited.  We
// always inhibit charge with the inhibit flag when charge is not intended
// (never leave charge enabled with 0 mA current).
//
// However, this implementation is also designed to be resilient to errors, so
// we also do not assume that charge is inhibited in this state.  Before
// preparing to charge, we always inhibit again and only proceed if that
// completes.
static uint16_t charger_charge_current_mA = 0;

enum Bq24715Reg
{
    Bq24715RegChargeOption = 0x12,
    Bq24715RegChargeCurrent = 0x14, // 0.128 - 8.128 A, 64 mA increment
    Bq24715RegChargeVoltage = 0x15, // 4.096 - 14.5 V, 16 mV increment
    Bq24715RegMinSysVoltage = 0x3E, // 4.096 - 14.5 V, 256 mV increment
    Bq24715RegInputCurrent = 0x3F,  // 0.128 - 8.064 A, 64 mA increment
    Bq24715RegManufacturerID = 0xFE,    // Datasheet spells it "ManufactureID"
    Bq24715RegDeviceID = 0xFF,
};

// Masks of valid bits for each charge parameter.  Used in programming and
// validation.
enum Bq24715Mask
{
    Bq24715MaskChargeCurrent = 0x1FC0,
    Bq24715MaskChargeVoltage = 0x7FF0,
    Bq24715MaskMinSysVoltage = 0x3F00,
    Bq24715MaskInputCurrent = 0x1FC0,
};

#if BQ24715_BATTERY_POWERED
// This has to actually be a runtime variable even though we never change it.
// If it's inlined, sdcc fails compilation because the optimizer changes control
// flow - even though that's the desired behavior in this case.
static bool bq24715_powered = true;
#else // BQ24715_BATTERY_POWERED
static bool bq24715_powered = false;
#endif

static bool bq24715_inhibit_and_program(void);

void battery_charger_ac_event(bool ac)
{
#if !BQ24715_BATTERY_POWERED
    // We only track this if the charger isn't powered on battery.
    bq24715_powered = ac;
#endif

    if (ac) {
#if BQ24715_BATTERY_POWERED
        // Nothing to do, charger was already powered.  But we still need the
        // logic for AC unplug.
#else
        // BQ24715 is now up, program it now.  It powers on with charge
        // _enabled_ but with 0 charge current, we always want it inhibited when
        // not intending to charge.  We also need to tell it the minimum system
        // voltage and input current right away.
        INFO_EVENT(EventInfoChargerPowerOn, "BQ24715: Charger now powered, program\n");
        // If this fails, there's nothing we can do but retry later in
        // validation.
        bq24715_inhibit_and_program();
#endif
    } else {
        // BQ24715 is now offline.  Charge is already disabled since it's off,
        // update our state as well.
        // This is faster than the 1-second event that checks the battery state,
        // so it handles AC unplug/re-plug faster than 1-second.  (That can be
        // done manually, or some USB-C chargers do it when a second device is
        // plugged to reset the contract.  It has been observed in customer logs
        // as well.)
        battery_charger_disable();
    }
}

// Program a BQ24715 register and trace errors.
static bool bq24715_program(uint8_t index, uint16_t value) {
    int res = -1;

    res = smbus_write(CHARGER_ADDRESS, index, value);
    if (res < 0) {
        ERROR_EVENT(EventWarningChargeParamFailed,
            "BQ24715: Failed to write reg %u=%u: %u\n", index, value, res);
        return false;
    }

    if (res != 2) {
        ERROR_EVENT(EventWarningChargeParamUnexpectedResult,
            "BQ24715: Unexpected result writing reg %u=%u: %u\n", index, value,
            res);
        return false;
    }

    return true;
}

// Read a BQ24715 register.  If the value can't be read, returns def.
static uint16_t bq24715_get(uint8_t index, uint16_t def)
{
    uint16_t value = 0;
    int res = smbus_read(CHARGER_ADDRESS, index, &value);
    if (res < 0) {
        ERROR_EVENT(EventWarningChargeParamReadFailed,
            "BQ24715: Failed to read reg %u: %u\n", index, res);
        return def;
    }

    if (res != 2) {
        ERROR_EVENT(EventWarningChargeParamReadUnexpectedResult,
            "BQ24715: Unexpected result reading reg %u: %u\n", index, res);
        return def;
    }

    return value;
}

// Program just the input current parameter.  Used during inhibit-and-program,
// or can be programmed separately.
static bool bq24715_progam_input_current(void)
{
    return bq24715_program(Bq24715RegInputCurrent,
        charger_input_current_mA & Bq24715MaskInputCurrent);
}

// Inhibit charge and program the charge options for the 'disabled' state.
// This does not check whether we had already intended to inhibit charge, so
// enabling charge is resilient to errors.
static bool bq24715_inhibit(void)
{
    // SBC_AUDIO_FREQ_LIM isn't enabled when inhibited.  While there can be
    // audio noise in this state, enabling this seems to cause the charger to
    // charge the battery slightly when we don't want to charge - about 200 mA
    // have been observed even when the battery is reporting 100% and charge is
    // inhibited.
    return bq24715_program(Bq24715RegChargeOption,
#if !BQ24715_NO_IDPM
        SBC_IDPM_EN |
#endif
        SBC_CHARGE_INHIBIT | SBC_LSFET_OCP_THR | SBC_PWM_FREQ_1MHZ |
        SBC_FIX_IOUT);
}

// Program just the charge current parameter.  Used during inhibit-and-program,
// or when updating charge current while charging.
static bool bq24715_program_charge_current(void)
{
    return bq24715_program(Bq24715RegChargeCurrent,
        charger_charge_current_mA & Bq24715MaskChargeCurrent);
}

// Inhibit charge, then program all system and charge registers.  (Use when
// enabling charge, when validation fails, or when the BQ24715 has just powered
// up.)
//
// If any register cannot be programmed (including the initial charge inhibit
// setting), further registers are not programmed.  This ensures that if we
// can't inhibit charge, we won't start charging with incomplete settings
// (remember that charge is _enabled_ at POR, but with 0 A current), and that we
// won't enable charge if inhibit succeeds but the settings are not all
// programmed.
static bool bq24715_inhibit_and_program(void) {
    // Inhibit charge before programming, even if we already intended it to be
    // inhibited.
    if(!bq24715_inhibit())
        return false;

    // The minimum system voltage and input current don't have any special
    // considerations.
    if(!bq24715_program(Bq24715RegMinSysVoltage,
        charger_min_system_voltage_mV & Bq24715MaskMinSysVoltage))
        return false;
    if(!bq24715_progam_input_current())
        return false;

    // Set the charge voltage before setting the charge current.  This is the
    // recommendation from the datasheet, because the charge current is 0 A at
    // POR, but charge is _enabled_ initially and a default voltage is chosen
    // from CELL.
    //
    // We take care to only do this if the charge inhibit flag has been set, but
    // it is best to be cautious.
    if(!bq24715_program(Bq24715RegChargeVoltage,
        charger_max_charge_voltage_mV & Bq24715MaskChargeVoltage))
        return false;
    if(!bq24715_program_charge_current())
        return false;

    return true;
}

void battery_charger_init(uint16_t min_system_voltage_mV,
    uint16_t max_charge_voltage_mV, uint16_t input_current_mA)
{
    // Always inhibit charge during initialization, even if we can't do anything
    // else because a parameter was invalid.  Failure is ignored because we
    // will still try to inhibit before programming below.  If parameters were
    // invalid _and_ this inhibit somehow fails, there is nothing further we can
    // do.
    if (bq24715_powered)
        bq24715_inhibit();

    // Charger can't be initialized more than once, and input_current_mA can't
    // be 0.
    if (charger_min_system_voltage_mV || charger_max_charge_voltage_mV ||
        charger_input_current_mA || charger_charge_current_mA ||
        input_current_mA == 0) {
        ERROR("BQ24715: Invalid initialization\n");
        return;
    }

    // These parameters are allowed to be 0 (mainly in case the system does not
    // have a battery).  In that case, the BQ24715 default for 3-cell is used
    // (all current systems are strapped for 3-cell).  Charge should not be
    // enabled if the system doesn't have a battery.
    if (min_system_voltage_mV == 0)
        min_system_voltage_mV = 9216;
    // Max charge voltage reads 13.504 V by default for 3-cell but is reduced to
    // 12.600 V if a charge current is written without setting the voltage.
    // Default to the lower value.
    if (max_charge_voltage_mV == 0)
        max_charge_voltage_mV = 12600;

    // All parameters must be in range, BQ24715 will ignore them if out of range
    if (min_system_voltage_mV < 4096 || min_system_voltage_mV > 14500 ||
        max_charge_voltage_mV < 4096 || max_charge_voltage_mV > 14500 ||
        input_current_mA < 128 || input_current_mA > 8064) {
        ERROR("BQ24715: Initialization parameter out of range\n");
        return;
    }

    charger_min_system_voltage_mV = min_system_voltage_mV;
    charger_max_charge_voltage_mV = max_charge_voltage_mV;
    charger_input_current_mA = input_current_mA;
    // Charge current remains 0 mA until enabled

    // Inhibit charge (it is enabled at POR) and program the registers.
    if (bq24715_powered && !bq24715_inhibit_and_program()) {
        ERROR_EVENT(EventWarningChargeInitFailed,
            "BQ24715: Couldn't initialize registers\n");
    }
}

void battery_charger_set_input_current_mA(uint16_t input_current_mA)
{
    // Input current can't be out of range, BQ24715 would ignore it and we'd
    // continuously see validation errors
    if (input_current_mA < 128 || input_current_mA > 8128) {
        ERROR("BQ24715: Cannot set input current to %u mA\n", input_current_mA);
        return;
    }

    if (input_current_mA != charger_input_current_mA) {
        charger_input_current_mA = input_current_mA;
        // Program only this setting, we don't need to inhibit charge.  If the
        // charger isn't powered yet, just remember the setting for later (we
        // may be reverting to a low default when AC has been removed).
        if(bq24715_powered && !bq24715_progam_input_current()) {
            ERROR("BQ24715: Setting input current to %u mA failed\n",
                charger_input_current_mA);
            // Still remember this as the intended value, so we'll fail
            // validation and try again
        }
    }
}

static void battery_charger_update_charge_current(uint16_t charge_current_mA)
{
    if (charge_current_mA == charger_charge_current_mA)
        return; // Nothing to do

    uint16_t prior_charge_current_mA = charger_charge_current_mA; // For tracing
    // Store this even if the change fails, so we can check it in validation
    charger_charge_current_mA = charge_current_mA;

    // If the charger isn't powered, we update the stored current but don't
    // program anything.  This often occurs when disabling charge, we set the
    // current to 0 mA.  Higher-level functions check this as well to prevent
    // operations that don't make sense (like enabling charge when the charger
    // is not powered).
    if(bq24715_powered && !bq24715_program_charge_current()) {
        ERROR_EVENT(EventWarningChargeCurrentChangeFailed,
            "CHG current change from %umA to %umA failed!\n",
            prior_charge_current_mA, charger_charge_current_mA);
        return;
    }

    INFO_EVENT(EventInfoChargeCurrentChanged,
        "CHG current changed from %umA to %umA\n", prior_charge_current_mA,
        charger_charge_current_mA);
}

void battery_charger_disable(void) {
    // Nothing to do if already inhibited
    if (charger_charge_current_mA == 0)
        return;

    DEBUG("CHG disable\n");

    // Disabling is of course allowed if the charger isn't powered.  Don't
    // program anything in that case.
    if (bq24715_powered && !bq24715_inhibit()) {
        ERROR_EVENT(EventWarningChargeDisableFailed, "CHG disable failed!\n");
        // If this somehow failed, we should still try to set the charge current
        // to 0 mA, because we don't want to charge right now.
    }

    // Set the BQ24715 charge current to 0 (which _is_ allowed by BQ24715 and
    // preferred for resiliency).  This also sets charger_charge_current_mA=0,
    // indicating we intend charge to be disabled.
    battery_charger_update_charge_current(0);

    INFO_EVENT(EventInfoChargeDisabled, "CHG disabled\n");

    battery_charger_debug();
}

static bool charge_current_mA_valid(uint16_t charge_current_mA)
{
    return charge_current_mA >= 128 && charge_current_mA <= 8128;
}

void battery_charger_enable(uint16_t charge_current_mA)
{
    // If the charger is not powered, we can't enable charge.  The caller should
    // already know that AC is up.
    if (!bq24715_powered) {
        ERROR("BQ24715: Cannot enable charge, not powered\n");
        return;
    }

    // If we haven't initialized, we can't do anything
    if (charger_max_charge_voltage_mV == 0) {
        ERROR("BQ24715: Cannot enable charge without initialization\n");
        return;
    }

    // Current must be in range, BQ24715 would ignore it otherwise.
    // If it's invalid, inhibit charge and abort.
    if (!charge_current_mA_valid(charge_current_mA)) {
        ERROR("BQ24715: Cannot set charge current to %u mA, disable charge\n", charge_current_mA);
        battery_charger_disable();
        return;
    }

    // When already charging, just update the charge current.
    if (charger_charge_current_mA) {
        battery_charger_update_charge_current(charge_current_mA);
        return;
    }

    DEBUG("CHG enable @ %dmV %dmA\n", charger_max_charge_voltage_mV, charge_current_mA);

    charger_charge_current_mA = charge_current_mA;
    // Inhibit and program the settings to prepare for charge
    if(!bq24715_inhibit_and_program()) {
        ERROR_EVENT(EventWarningChargePrepareFailed, "CHG prepare failed!\n");
        battery_charger_debug();
        // Disable charge due to error
        battery_charger_disable();
        return;
    }

    // Enable charge by removing the inhibit flag and setting the desired
    // options for the 'charging' state.  This is the only place we ever
    // un-inhibit charge, and only after successfully inhibiting and programming
    // above.
    if(!bq24715_program(Bq24715RegChargeOption,
#if !BQ24715_NO_IDPM
        SBC_IDPM_EN |
#endif
        SBC_PWM_FREQ_1MHZ |
        SBC_FIX_IOUT |
        SBC_AUDIO_FREQ_LIM)) {
        ERROR_EVENT(EventWarningChargeEnableFailed, "CHG enable failed!\n");
        // Nothing further we can do, we'll try to initialize again during
        // validation.
        battery_charger_debug();
        // Disable charge due to error
        battery_charger_disable();
        return;
    }

    INFO_EVENT(EventInfoChargeEnabled, "CHG enabled\n");
    battery_charger_debug();
}

bool battery_charger_is_enabled(void) {
    return charger_charge_current_mA != 0;
}

void battery_charger_debug(void) {
    uint16_t data = 0;
    int res = 0;

    // If the charger isn't powered, just say so.
    if (!bq24715_powered) {
        DEBUG("Charger (bq24715) is not powered\n");
        return;
    }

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

static bool bq24715_validate_param(uint8_t index, uint16_t expected)
{
    // Read errors are tolerated here by defaulting to the expected value
    // (bq24715_get traces errors).  Occasional read errors shouldn't disable
    // charge.  Prior releases did not validate and would not have been affected
    // by occasional read errors, so do not risk introducing a new problem.
    uint16_t actual = bq24715_get(index, expected);
    if (actual != expected) {
        ERROR_EVENT(EventWarningChargeParamValidate,
            "BQ24715: Reg %u: expected %u, got %u\n", index, expected, actual);
        return false;
    }
    return true;
}

static void battery_charger_validate(void)
{
    // If the charger is not powered, we can't do anything.
    if (!bq24715_powered)
        return;

    // Check whether the charge inhibit state is correct.  Default to
    // 'inhibited' (SBC_CHARGE_INHIBIT) to tolerate read errors as in
    // bq24715_validate_param().
    uint16_t actualInhibit = bq24715_get(Bq24715RegChargeOption,
        SBC_CHARGE_INHIBIT);
    actualInhibit &= SBC_CHARGE_INHIBIT;
    uint16_t expectedInhibit = charger_charge_current_mA ? 0 : SBC_CHARGE_INHIBIT;

    if (actualInhibit && !expectedInhibit) {
        ERROR_EVENT(EventWarningChargeUnexpectedInhibit,
            "BQ24715: Charge is inhibited when expecting enabled, disable charge\n");
        // Disable charge - BQ24715 is already inhibited, this puts our expected
        // state back to "not charging" as well.
        battery_charger_disable();
        return;
    }

    if (!actualInhibit && expectedInhibit) {
        ERROR_EVENT(EventWarningChargeUnexpectedEnable,
            "BQ24715: Charge is enabled when expecting inhibited, disable charge\n");
        // Try to inhibit charge again.  (battery_charger_disable() wouldn't do
        // anything because our expected state is already 'disabled'.)
        bq24715_inhibit();
        battery_charger_debug();
        return;
    }

    // Check each charge parameter.  If anything is unexpected, disable charge.
    // If charging is desired, power logic will try to enable charge again at
    // the desired current, giving us another chance.
    if (!bq24715_validate_param(Bq24715RegChargeCurrent,
            charger_charge_current_mA & Bq24715MaskChargeCurrent) ||
        !bq24715_validate_param(Bq24715RegChargeVoltage,
            charger_max_charge_voltage_mV & Bq24715MaskChargeVoltage) ||
        !bq24715_validate_param(Bq24715RegMinSysVoltage,
            charger_min_system_voltage_mV & Bq24715MaskMinSysVoltage) ||
        !bq24715_validate_param(Bq24715RegInputCurrent,
            charger_input_current_mA & Bq24715MaskInputCurrent)) {
        // Call both battery_charger_disable() and bq24715_inhibit_and_program(),
        // to ensure we are in the disabled state and the charger is
        // reprogrammed.
        WARN("BQ24715: Disable and reprogram charger\n");
        battery_charger_disable();
        bq24715_inhibit_and_program();
        battery_charger_debug();
    }
}

void battery_charger_1s_event(void) {
    battery_charger_validate();
}

// Charger debug commands are mainly used to test validation, since validation
// errors don't normally occur.  Each of these validates immediately, because
// the battery logic will likely reset the charge state before the next normal
// validation.
enum ChargerDebugCmd
{
    // Inhibit charge without changing our expectation, then immediately
    // validate.  Used to test validation of an unexpected charge-inhibited
    // state - validation will see that we should be charging but are not.
    ChargerDebugCmdInhibit,
    // Change our expectation to charge-inhibited without altering the charger
    // state, then immediately validate.  Used to test validation of an
    // unexpected charge-enabled state (but of course we do not want to enable
    // charge when it really shouldn't be enabled, so we change the expectation
    // instead).
    ChargerDebugCmdExpectInhibit,
    // Reduce our expected charge current by half, then immediately validate.
    // This shouldn't actually enable charge at this rate, but if it did, a
    // reduction is always safe as long as it remains above the bq24715
    // minimum (which is checked).  Validation will observe this, disable the
    // charger and reprogram this value.  Enabling charge again must still pass
    // the desired charge current, so the debug level is never activated.
    ChargerDebugCmdHalveCurrent,
    // Dump the charger state.  Useful in particular to see whether we think the
    // charger is powered right now, which is not traced much otherwise to
    // minimize noise.
    ChargerDebugDumpState,
};

bool battery_charger_debug_cmd(uint8_t cmd)
{
    switch(cmd) {
    case ChargerDebugCmdInhibit:
        if(bq24715_powered && !bq24715_inhibit())
            return false;
        battery_charger_validate();
        return true;
    case ChargerDebugCmdExpectInhibit:
        charger_charge_current_mA = 0;
        battery_charger_validate();
        return true;
    case ChargerDebugCmdHalveCurrent:
        if (bq24715_powered && charge_current_mA_valid(charger_charge_current_mA/2)) {
            charger_charge_current_mA /= 2;
            battery_charger_validate();
            return true;
        }
        return false;
    case ChargerDebugDumpState:
        battery_charger_debug();
        return true;
    default:
        return false;
    }
}

