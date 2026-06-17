// SPDX-License-Identifier: GPL-3.0-only

#ifndef _COMMON_FIELD_LOG_H
#define _COMMON_FIELD_LOG_H

#include <stdbool.h>
#include <stdint.h>

// A 64-byte field debug log is maintained in BRAM for postmortem debugging in
// the field, in the event of a sudden shutoff or other issue.  The log tracks:
// * significant events (power transitions, warnings, errors)
// * the last trace or event location (file and line)
//
// In the event of a failure, the failure log is preserved so it can be
// collected from the OS.  Failures include EC unexpected resets (resetting the
// entire system) and failure events, such as an unexpected transition from S0
// to S5.
//
// Events must be assigned with care, as only 58 events can be tracked, and only
// 255 events can be described.
//
// The values don't necessarily have to remain stable over time, but it
// simplifies troubleshooting if they remain relatively stable, so empty space
// is left in each group.
enum Event {
    EventNone = 0x0, // The event log is initially cleared to all-0

    // Informational events
    // NOTE: Many events relate to assertion/deassertion of signals.
    // - Use 'Asserted'/'Deasserted' for inputs to the EC.  (The EC observes
    //   that the signal has (de)asserted.)
    // - Use 'Assert'/'Deassert' for outputs from the EC and typically trace
    //   before asserting/deasserting.  (The EC will (de)assert the signal.)
    // - Use the logical sense of the signal, and include N in the name for an
    //   active-low signal (for example, EventInfoSlpS3NAsserted.)
    EventInfoPowerOn,               // EC has powered on
    EventInfoPowerButtonSpurious,   // Spurious power button press/release, ignored
    EventInfoPowerButtonPress,      // Power button press (not spurious)
    EventInfoPowerButtonRelease,    // Power button release
    EventInfoPowerOnDs5,            // Power on/off power planes
    EventInfoPowerOnS5,
    EventInfoPowerOffS5,
    EventInfoPowerOnS0,
    EventInfoPowerOffS0,
    EventInfoAcPlugged,
    EventInfoAcUnplugged,
    EventInfoBoardPgAsserted,       // board_system_power_good() is asserted
    EventInfoBoardPgDeasserted,     // board_system_power_good() is deasserted
    EventInfoSlpS3NAsserted,        // SLP_S3# is asserted
    EventInfoSlpS3NDeasserted,      // SLP_S3# is deasserted
    EventInfoPowerGoodAsserted,     // System power good is asserted (required to enter S0)
    EventInfoPowerGoodDeasserted,   // System power good is deasserted (forces leaving S0)
    EventInfoPltrstNAsserted,       // PLT_RST# is asserted
    EventInfoPltrstNDeasserted,     // PLT_RST# is deasserted
    EventInfoPowerOffToDs5Delay,    // Reached S5, will power off to DS5 after a few seconds
    EventInfoPowerOffToDs5Now,      // Delay elapsed, power off to DS5 now
    EventInfoPowerOffToDs5Cancel,   // Returned to S3/S0, cancel power off to DS5
    EventInfoChargeEnabled,         // Battery charge is enabled (not current change)
    EventInfoChargeDisabled,        // Battery charge is disabled
    EventInfoChargeCurrentChanged,  // Battery charge current changes while enabled
    EventInfoDS5Shutdown,           // The EC is shutting down normally from DS5
    EventInfoEnterScratch,          // The EC is entering scratch ROM, which will reset
    EventInfoJackDetectAssert,      // Asserting jack detect from EC to codec
    EventInfoJackDetectAssertDone,  // Done asserting jack detect from EC to codec
    EventInfoPeciPl4Retry,          // Could not set PL4 due to retriable error
    EventInfoPeciPl4Set,            // PL4 set successfully
    EventInfoChargerPowerOn,        // The battery charger is now powered due to AC plug-in
    EventInfoShutdown,              // The EC is shutting down
    EventInfoInitialPl4Done,
    EventInfoWaitingPltrstNDeassert, // Waiting for PLTRST# to deassert to set PL4
    EventInfoDebugCommand,          // Invoking a debug command
    EventInfoSbsBatteryProbed,      // SBS battery probe completed successfully
    EventInfoSbsBatteryFound,       // SBS battery found and enumerated correctly, can charge
    EventInfoJackDetectDeassert,    // Jack detect pulls low to indicate plug removed
    EventInfoJackDetectActivated,   // Jack detect activated (in S0 and enabled)
    EventInfoJackDetectDeactivated, // Jack detect deactivated (not in S0 or disabled)
    EventInfoJackDetectEnabled,     // Jack detect enabled (by BRAM setting)
    EventInfoJackDetectDisabled,    // Jack detect disabled (by BRAM setting)
    EventInfoPowerStateDefault,     // Events for detected power state changes
    EventInfoPowerStateDs5,
    EventInfoPowerStateS5,
    EventInfoPowerStateDs3,
    EventInfoPowerStateS3,
    EventInfoPowerStateS0,
    EventInfoConfigReset,           // Reset persistent EC config (Fn+Esc at boot)
    EventInfoCypBcrHpiDeviceInterrupt,  // Cypress BCR-HPI device interrupt occurred
    EventInfoCypBcrHpiPort1Interrupt,  // Cypress BCR-HPI port 1 interrupt occurred
    EventInfoCypBcrHpiPort2Interrupt,  // Cypress BCR-HPI port 2 interrupt occurred
    EventInfoBramNotChanged,        // BRAM not changed, no need to write flash
    EventInfoBramSave,              // BRAM changed, writing to flash
    EventInfoRgbNormal,             // RGB LED went to normal state
    EventInfoRgbLongBoot,           // RGB LED went to long-boot state

    // Board-specific informational events can be defined in this range [60-7F]
    EventInfoBoard = 0x60,

    // Warnings (likely indicative of a problem)
    EventWarningPeciPl4Error = 0x80, // Could not set PL4 due to non-retriable error
    EventWarningPeciPl4Unknown,     // Unknown result when setting PL4
    EventWarningPeciPl4CheckUnset,  // PL4 isn't set yet while in S0 during PL4 check
    EventWarningPeciPl4CheckError,  // Error when checking PL4
    EventWarningPeciPl4CheckUnknown, // Unknown result when checking PL4
    EventWarningPeciPl4CheckIncorrect, // PL4 had the wrong value during a check
    EventWarningPowerOnS5Failed,
    EventWarningPowerOnS0Failed,
    EventWarning1sEventSlow,        // 1s events took longer than allowed
    EventWarningChargeParamFailed,  // Charge has many warnings due to important failure modes
    EventWarningChargeParamUnexpectedResult,
    EventWarningChargeParamReadFailed,
    EventWarningChargeParamReadUnexpectedResult,
    EventWarningChargeInitFailed,
    EventWarningChargePrepareFailed,
    EventWarningChargeEnableFailed,
    EventWarningChargeCurrentChangeFailed,
    EventWarningChargeDisableFailed,
    EventWarningChargeParamValidate,
    EventWarningChargeUnexpectedInhibit,
    EventWarningChargeUnexpectedEnable,
    EventWarningDebugCommandRejected,
    EventWarningShutdownFailed,
    EventWarningInitialPl4Failed,   // Failed to set PL4 initially after reaching S0
    EventWarningDebugCommandShutoff,
    EventWarningSbsBatteryNotPresent,   // SBS battery not found by detect GPIO
    EventWarningSbsProbeFailed,         // SBS battery probe failed
    EventWarningSbsOverrideCurrent,     // SBS battery invalid charge current, we overrode it (_can_ charge)
    EventWarningSbsInvalidChargeParams, // SBS battery provided invalid charge params, can't charge
    EventWarningSbsProbeModeReadFailed,
    EventWarningSbsProbeModeWriteFailed,
    EventWarningSbsProbeModeVerifyFailed,
    EventWarningJackDetectInvalidAssertion, // Jack detect assert occurred in invalid state
    EventWarningJackDetectShutoff,      // System seems to have shut off due to jack detect assertion
    EventWarningBatteryOverCharged,  // Battery has over charged alarm
    EventWarningBatteryOverTemp,    // Battery has over temp alarm


    // Board-specific warnings can be defined in this range [B0-CF]
    EventWarningBoard = 0xB0,

    // Failures
    // Force off with power button.  This detection is a little imprecise,
    // technically this is any event entering S5 while the power button is down,
    // we can't actually tell that it was a force off.  For example if the OS is
    // shutting down, and the user holds power just as we're entering S5, it'll
    // still trigger this even though it was actually a clean shut down.  This
    // is close enough for diagnostic purposes though.
    EventFailureForceOff = 0xD0,
    // User signaled a failure with Fn+X.  Used to capture diagnostics for
    // events the EC cannot detect, like a freeze.
    EventFailureUser,

    // Board-specific failures can be defined in this range [F0-FF]
    EventFailureBoard = 0xF0,
};

// Initialize the field debug log.  This must occur before any logging (either
// events or console tracing, which captures file/line).  If the current log
// indicates that the system had reset unexpectedly, it will be captured as the
// failure log.
void field_log_init(void);

// Indicate that we're ready to shut off the EC, so the log won't be captured as
// a failure.  The caller should also indicate the reason for the shutdown with
// INFO_EVENT().
void field_log_shutdown(void);

// Update the current battery state.  The battery state should be a percentage
// (0-100) or one of the error indicators defined here.  This is useful for
// troubleshooting as the battery state of charge can indicate whether the
// battery might play a role in a sudden shutoff, or what charge current we
// were using, etc.
enum FieldLogBattery
{
    FieldLogBatteryUnknown = 0x80,   // Not initialized yet, EC defaults to this
    FieldLogBatteryNotPresent,  // No battery detected
    FieldLogBatteryError,   // Battery indicates error
};
void field_log_update_battery(uint8_t battery_percent);

// Log a location.  Debug tracing calls this to log the file/line of the trace.
void field_log_location(uint16_t file, uint16_t line);

// Log an event (from the Event enum above, or a board-specific event), as well
// as a location.  Debug tracing calls this when an event is provided.
void field_log_event(uint8_t event, uint16_t file, uint16_t line);

// Log a failure - capture the current log as the failed log.  Use this to
// diagnose failures that can be identified from the EC but that do not reset
// the EC itself.  Indicate why the failure is being diagnosed with
// ERROR_EVENT() or another debug event before calling this.
void field_log_failure();

// Copy a log to a buffer to provide to the OS.  Copies the failed log if
// current is false, or the current log if it is true (usually only useful for
// debugging the log itself).
#define FIELD_LOG_SIZE 128
void field_log_copy(bool current, uint8_t __xdata *buffer);

void field_log_1s_event(void);

#endif // _COMMON_FIELD_LOG_H
