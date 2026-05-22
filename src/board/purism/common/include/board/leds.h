// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_LEDS_H
#define _BOARD_LEDS_H

#include <ec/espi.h>
#include <stdint.h>
#include <stdbool.h>

// Power and charge LED functionality, provided by the selected leds strategy.
// Set LEDS in board.mk to a strategy name (basename of a file in common/leds/).
// Some strategies require the board to define GPIOs/PWMs, refer to the strategy
// source.

// Initialization and event hooks, called from initialization and main loop
void leds_init(void);
void leds_event(void);
void leds_1s_event(void);

// Possible states for the power LED.
enum PowerLedState
{
    PowerLedOff,        // "Off" / S5-DS5 - off
    PowerLedOn,         // "On" / S0 - solid-on
    PowerLedSuspend,    // "Suspend" / S3 - a "breathing" dim
};

// Possible states for the charge LED(s).
enum ChargeLedState
{
    // Neither charging nor discharging; system off and charger not connected
    ChargeLedIdle,
    // Neither charging nor discharging; charger connected and battery full
    ChargeLedFull,
    // Discharging, no runtime warning
    ChargeLedDischarge,
    // Charging
    ChargeLedCharge,
    // Not charging (discharging or idle) and battery state of charge is low
    // (<20% or terminate-discharge flag is set, but not critical yet)
    ChargeLedRuntimeLow,
    // Not charging (discharging or idle) and battery state of charge is
    // critical (<10% or terminate-discharge and capacity-alarm flags are set)
    ChargeLedRuntimeCritical,
};

// Set the power LED state.
void leds_set_power_state(enum PowerLedState state);

// Set the charge LED state.
void leds_set_charge_state(enum ChargeLedState state);

#endif // _BOARD_LEDS_H
