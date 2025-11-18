// SPDX-License-Identifier: GPL-3.0-only

#include <board/debug_cmd.h>
#include <board/battery.h>
#include <board/jack_detect.h>
#include <board/power.h>
#include <common/debug.h>

// Debug commands facilitate testing of EC functionality that cannot be tested
// otherwise.  The EC contains important resiliency, such as PL4/battery
// charging validation, and the watchdog timer.  These aren't expected to
// trigger under normal circumstances, but they are an important defense against
// possible bugs, and they also help identify such bugs.
//
// Debug commands are enabled in release firmware builds to facilitate QA testing.
// It is important to validate these resiliency measures in the firmware that is
// released to customers.
//
// Debug commands should never do anything damaging - they should be safe to
// invoke without any risk of permanent damage.  However, they can cause
// unexpected system operation (such as a sudden shutoff).
//
// Many components have debug commands, and they do not need to remain stable
// over time.  The debug version is increased whenever a backward-incompatible
// change occurs to any debug command, so past versions of the EC tool will not
// invoke it unintentionally.

enum
{
    // Current debug command version.  Bump this if backward-incompatible changes
    // occur in a debug command.  It does not need to be increased for
    // backward-compatible changes, like adding a new component or function.
    DebugCommandVersion = 1,
};

enum Component
{
    // Other functions that aren't associated with a particular component,
    // implemented here in debug_event.c.
    ComponentMisc,
    // Battery charger - common/charger/*.c
    ComponentCharger,
    // Debug log - common/debug.c
    ComponentDebugLog,
    // Jack detect - common/jack_detect.c
    // This enum value exists even if the EC doesn't participate in jack detect,
    // but the commands will result in an error in that case.
    ComponentJackDetect,
};

enum MiscDebugCmd
{
    // Freeze the EC, test the watchdog timer reset.
    MiscDebugCmdFreeze,
    // Try to shut off the power latch.  This will shut off the system if
    // running on battery and the power button isn't held.  If on AC or the
    // power button is pressed, it will not shut off (and the EC must close the
    // power latch again to ensure it doesn't shut off when that condition is
    // removed).
    MiscDebugCmdShutoff,
};

bool misc_debug_cmd(uint8_t cmd)
{
    switch(cmd) {
        case MiscDebugCmdFreeze:
            // Freeze the EC to test the watchdog timer reset
            WARN("debug: Freezing the EC to test watchdog timer reset\n");
            while(true);
            // Unreachable
            break;
        case MiscDebugCmdShutoff:
            WARN_EVENT(EventWarningDebugCommandShutoff, "Shutting off system due to debug command\n");
            power_shutdown();
            break;
        default:
            return false;
    }
    return true;
}

bool debug_cmd(uint8_t debug_version, uint8_t component, uint8_t cmd)
{
    if (debug_version != DebugCommandVersion) {
        WARN("debug: Debug command version %u does not match expected %u, rejecting debug command\n",
            debug_version, DebugCommandVersion);
        return false;
    }

    switch(component) {
    case ComponentMisc:
        return misc_debug_cmd(cmd);
    case ComponentCharger:
        return battery_charger_debug_cmd(cmd);
    case ComponentDebugLog:
        return debug_log_debug_cmd(cmd);
    case ComponentJackDetect:
#if HAVE_JACK_DETECT
        return jack_detect_debug_cmd(cmd);
#else
        WARN("debug: Jack detect not supported\n");
        return false;
#endif
    default:
        WARN("debug: Unknown component %u\n", component);
        return false;
    }
}
