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

// The current charger current is updated in battery_event() based on the
// current state of charge when the battery is charging (see
// battery_charger_configure().)  If board_init() needs to enable charging, set
// this value first.
extern uint16_t battery_charge_current;     // mA

// Mainboard logic must initialize these in board_init() even if no battery is
// detected.
extern uint16_t charger_input_current;      // mA
extern uint16_t charger_min_system_voltage; // mV

uint8_t battery_get_start_threshold(void);
bool battery_set_start_threshold(uint8_t value);

uint8_t battery_get_end_threshold(void);
bool battery_set_end_threshold(uint8_t value);

void battery_1s_event(void);
void battery_reset(void);

// Print the battery information above to the debug console
void battery_print_batinfo(void);

// Defined by charger/*.c
int battery_charger_disable(void);
int battery_charger_set_charge_current(int current);
int battery_charger_enable(void);
bool battery_charger_is_enabled(void);
void battery_charger_1s_event(void);
void battery_charger_debug(void);

#endif // _BOARD_BATTERY_H
