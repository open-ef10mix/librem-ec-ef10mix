// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_JACK_DETECT_H
#define _BOARD_JACK_DETECT_H

#include <stdbool.h>
#include <stdint.h>

#if HAVE_JACK_DETECT

// Jack detect has some complexities due to hardware issues in original v1-01
// Librem 14s.  (This implementation is only used on Librem 14.)
//
// Jack detect may be _supported_, _enabled_, _active_, and/or _asserted_.
//
// * _Supported_: The EC supports enabling or disabling jack detect.
//   This allows devices with hardware issues relating to jack detect to run the
//   latest EC with jack detect disabled.  (Note that one EC version shipped
//   with jack detect enabled, but without support for enabling/disabling it at
//   runtime.)
// * _Enabled_: Whether jack detect is in use or not.  This setting is stored in
//   EC BRAM for persistence, and so the EC can disable jack detect
//   automatically in case a shutoff occurs.
// * _Active_: Whether we are currently checking the jack detect and will assert
//   it if a jack is plugged.  Jack detect is active when it is enabled and the
//   system is in S0.
// * _Asserted_: The jack detect output is asserted when a jack is plugged in.

// Trace the initial enabled/disabled state at EC POR.
void jack_detect_trace_initial_state(void);

// Whether jack detect support is enabled at all.  It can be disabled in BRAM if
// there is a problem.
bool jack_detect_enabled(void);
// Set the jack detect enable setting in BRAM.
void jack_detect_enable(bool enable);

// Jack detect fast task.  Disables the jack detect if not in S0.  We do this in
// the fast task because it is important that we never try to assert the jack
// detect if we return to S0 but the codec hasn't been configured yet.
void jack_detect_event(void);
// Jack detect 1 second task.  If jack detect is enabled, checks board's jack
// sense and updates jack detect GPIO.
void jack_detect_1s_event(void);

// Boards with HAVE_JACK_DETECT=1 must provide the following:

// board_jack_detect_sense() senses whether anything is currently plugged into
// the headphone jack.  This is called every 1 second when the jack detect is
// active.  If no new sense measurement is ready, it may return the last
// sensed value (such as if an ADC measurement is not complete yet).
bool board_jack_detect_sense(bool last_sense);

// board_jack_detect_activate() is called when the jack detect becomes active;
// we are in S0 _and_ the jack detect is enabled.  The board can activate ADC
// measurements, etc.
void board_jack_detect_activate(void);

#endif // HAVE_JACK_DETECT

#endif // _BOARD_SMFI_H
