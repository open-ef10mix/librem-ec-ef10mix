// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_BATTERY_H
#define _BOARD_BATTERY_H

#include <stdbool.h>
#include <stdint.h>

#ifndef BATTERY_ADDRESS
    #define BATTERY_ADDRESS 0x0B
#endif

#ifndef CHARGER_ADDRESS
    #define CHARGER_ADDRESS 0x09
#endif

/* SBS status register */
#define BATTERY_OVER_CHARGED_ALARM        (1U << 15)
#define BATTERY_TERMINATE_CHARGE_ALARM    (1U << 14)
#define BATTERY_OVER_TEMP_ALARM           (1U << 12)
#define BATTERY_TERMINATE_DISCHARGE_ALARM (1U << 11)
#define BATTERY_REMAINING_CAPACITY_ALARM  (1U << 9)
#define BATTERY_REMAINING_TIME_ALARM      (1U << 8)
#define BATTERY_INITIALIZED               (1U << 7)
#define BATTERY_DISCHARGING               (1U << 6)
#define BATTERY_FULLY_CHARGED             (1U << 5)
#define BATTERY_FULLY_DISCHARGED          (1U << 4)

#define BATTERY_OK                        (0x0000)
#define BATTERY_BUSY                      (0x0001)
#define BATTERY_RESERVED_COMMAND          (0x0002)
#define BATTERY_UNSUPPORTED_COMMAND       (0x0003)
#define BATTERY_ACCESS_DENIED             (0x0004)
#define BATTERY_OVER_UNDER_FLOW           (0x0005)
#define BATTERY_BAD_SIZE                  (0x0006)
#define BATTERY_UNKNOWN_ERROR             (0x0007)

// Mainboard logic must initialize these in board_init().  These never change.
// - battery_present indicates whether a battery appears to be connected at all
//   (using a sense pin on the battery connector).  Initialize this using the
//   sense pin (even if the battery is not responding).
// - The BATTERY_INITIALIZED bit of battery_status indicates that we got
//   charge parameters from the battery.
//
// If the battery responds, set everything and then set the BATTERY_INITIALIZED
// bit.  Otherwise, leave everything at 0 and ensure BATTERY_INITIALIZED is
// clear.
extern uint16_t battery_design_capacity;    // mAh
extern uint16_t battery_design_voltage;     // mV
extern uint16_t battery_charge_voltage;     // mV
extern uint16_t battery_charge_max_current; // mA
extern uint16_t battery_min_voltage;        // mV
extern uint16_t battery_manufacturing_date;
extern uint16_t battery_serial;
extern bool battery_present;

// Mainboard logic must initialize these in board_init() (same as above).  If
// the battery is responsive, update them in board_battery_update_state().
extern uint16_t battery_temp;               // 1/10 kelvin
extern uint16_t battery_voltage;            // mV
extern uint16_t battery_current;            // mA
extern uint16_t battery_charge;             // % (state of charge)
extern uint16_t battery_remaining_capacity; // mAh
extern uint16_t battery_full_capacity;      // mAh
extern uint16_t battery_status;
extern uint16_t battery_cycle_count;

// Get the battery start threshold.  This applies business logic to ensure we
// always return a valid start threshold, even if the BRAM setting has an
// invalid value.
uint8_t battery_get_start_threshold(void);
// Set the battery start threshold.  The threshold can't be below the minimum or
// above the end threshold - if it is, it's ignored and the function returns
// false.
bool battery_set_start_threshold(uint8_t value);

// Get the battery end threshold.  This applies business logic to ensure we
// always return a valid end threshold, even if the BRAM setting has an
// invalid value.
uint8_t battery_get_end_threshold(void);
// Set the battery end threshold.  It can't be below the start threshold or
// above 100% - if it is, it's ignored and the function returns false.
bool battery_set_end_threshold(uint8_t value);

void battery_1s_event(void);

// Print the battery information above to the debug console
void battery_print_batinfo(void);

// Defined by charger/*.c

// Initialize the battery charger.  The mainboard must call this before charging
// is possible, and must initialize even if no battery is present.
//
// * min_system_voltage_mV applies when charging a very low battery - the
//   BQ24715 will limit charge in order to keep the system voltage above the
//   minimum.  If 0, the charger default is used.
// * max_charge_voltage_mV is the maximum charge voltage used to charge the
//   battery.  While the SBS spec allows the battery to change the charge
//   voltage over time, none of our shipped batteries do this, so we use a
//   single constant voltage.  If 0, the charger default is used.
// * input_current_mA is the initial AC input current limit.  See
//   battery_charger_set_input_current_mA().  This should not be 0, use a
//   minimum value if AC is not present or the input power is not yet known.
void battery_charger_init(uint16_t min_system_voltage_mV,
    uint16_t max_charge_voltage_mV, uint16_t input_current_mA);

// Set the input current limit for input DPM (Dynamic Power Management).
// The charger limits battery charge in response to system load to ensure we do
// not overcurrent the adapter; this allows us to charge fast but also provide
// high system performance with a compact adapter.  If system load alone exceeds
// the input current limit, the charger can supplement from the battery.
//
// If we used AC overcurrent protection, this limit would also control the ACOC
// threshold (3.33x the set value), but we do not currently enable this.
//
// The charger defaults to a positive value defined by the charger, and
// battery_charger_init() initializes this to a board value.  The board should
// update it if the input power changes.  Do not set 0 A, instead use an
// appropriate minimum value if the input power is not known (say, default to a
// low value of 1.5 A ~= 30 W for 19-20 V).
void battery_charger_set_input_current_mA(uint16_t input_current_mA);

// Disable charge.  Does nothing if we already inhibited charge.
void battery_charger_disable(void);

// Enable charge with the given current limit.  If charge is disabled, charge
// begins.  If charge is enabled and the current has changed, the current limit
// is updated without interrupting charge.  If charge is enabled and the current
// has not changed, nothing happens.
void battery_charger_enable(uint16_t charge_current_mA);

// Check if we have enabled charge right now.
bool battery_charger_is_enabled(void);

// 1-second event.
void battery_charger_1s_event(void);

// AC-changed event.
void battery_charger_ac_event(bool ac);

// Get and trace the state of the charger.
void battery_charger_debug(void);

// Debug SMFI commands
bool battery_charger_debug_cmd(uint8_t cmd);

#endif // _BOARD_BATTERY_H
