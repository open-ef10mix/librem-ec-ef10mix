// SPDX-License-Identifier: GPL-3.0-only

#include <board/jack_detect.h>
#include <board/gpio.h>
#include <board/power.h>
#include <board/board.h>
#include <common/debug.h>
#include <ec/bram.h>
#include <arch/delay.h>

#if HAVE_JACK_DETECT

// Persistent state for headphone jack measurements.  (As usual, EC has very
// little RAM, so we pack this as tightly as possible.)
struct
{
    // The last jack detect value sensed.  Cleared when the jack detect is
    // disabled.
    bool last_jack_det:1;
    // Whether the jack detect is active.  It's active when it is enabled (in
    // BRAM) and the system is in S0.
    bool active:1;
} jack_detect_state = {0};

// Librem 14s initially shipped with no jack detect support.  We added this
// later, but unfortuntely some v1-01 devices have an issue in the codec power
// and will shut off if the jack detect is asserted.
//
// We can't fix that issue (requires changing the power rail configuration of
// the codec), but we can mitigate it by disabling jack detect support if a
// shutoff occurs.  The BRAM byte BRAM_JACK_DETECT_STATUS keeps track of this
// setting.  The default '0' state is 'supported' so support is activated by
// default when updating.
//
// On v1-01, disabling EC jack detect causes coreboot to also disable jack
// detect in the codec.  The user can select headphones manually.
//
// On v1-02, there is no fallback in coreboot (the codec power was fixed so the
// jack detect assert never causes this shutoff; fallback is not needed).  If
// the jack detect is disabled anyway, it will not be possible to select
// headphones.
enum BramJackDetect
{
    BramJackDetectEnabled = 0,
    BramJackDetectDisabled = 1,
};

void jack_detect_trace_initial_state(void)
{
    // This uses the same field log events for both the initial state and for
    // later changes, to conserve field log event space.  It's clear from
    // context whether this is the initial state or a later change.
    if(jack_detect_enabled()) {
        INFO_EVENT(EventInfoJackDetectEnabled, "Jack detect: initially enabled\n");
    } else {
        INFO_EVENT(EventInfoJackDetectDisabled, "Jack detect: initially disabled\n");
    }
}

bool jack_detect_enabled(void)
{
    return BRAM[BRAM_JACK_DETECT_STATUS] == BramJackDetectEnabled;
}

void jack_detect_enable(bool enable)
{
    if(enable) {
        INFO_EVENT(EventInfoJackDetectEnabled, "Jack detect: enabled\n");
        bram_set_value(BRAM_JACK_DETECT_STATUS, BramJackDetectEnabled);
    } else {
        INFO_EVENT(EventInfoJackDetectDisabled, "Jack detect: disabled\n");
        bram_set_value(BRAM_JACK_DETECT_STATUS, BramJackDetectDisabled);
    }
}

static void assert_jack_detect(bool state)
{
    if (jack_detect_state.last_jack_det == state)
        return; // Nothing to do

    jack_detect_state.last_jack_det = state;
    if (jack_detect_state.last_jack_det) {
        INFO_EVENT(EventInfoJackDetectAssert, "Jack detect: plug inserted, assert\n");
        // Tri-state, plug present
        *(MIC_SELECT.data) |= MIC_SELECT.value;
        // Though there are pull-ups on this net, we have to briefly push high
        // for the codec to sense the change.  The mic select is multiplexed
        // with the second digital microphone's data line (DMIC_DATA1), and this
        // seems to cause the codec to switch the pad mux.
        //
        // Unfortunately this does not work on all devices.  In case it causes
        // a shutoff, disable jack detect before asserting this, and re-enable
        // it if it worked.
        jack_detect_enable(false);
        delay_ms(5);
        GPOTF &= ~1;    // push-pull, go high briefly
        delay_ms(10);
        // We don't want to stay pushing high forever.  If the S3 plane powers
        // off while pushing high (which can happen suddenly), we'll be
        // backfeeding another rail and that rail will go into a safety shutoff
        // until its own power is removed (disconnect AC adapter for 10
        // seconds).  The codec will stay in this state until we actively pull
        // low again.
        GPOTF |= 1;     // back to open drain
        // This worked, re-enable jack detect
        jack_detect_enable(true);
        INFO_EVENT(EventInfoJackDetectAssertDone, "Jack detect: done asserting\n");
    } else {
        INFO_EVENT(EventInfoJackDetectDeassert, "Jack detect: plug removed, deassert\n");
        // Pull low, no plug
        *(MIC_SELECT.data) &= ~MIC_SELECT.value;
    }
}

static void jack_detect_activate(bool active)
{
    if (active == jack_detect_state.active)
        return; // Nothing to do

    jack_detect_state.active = active;
    if (active) {
        INFO_EVENT(EventInfoJackDetectActivated, "Jack detect is activated\n");
        board_jack_detect_activate();
    } else {
        INFO_EVENT(EventInfoJackDetectDeactivated, "Jack detect is deactivated\n");
        assert_jack_detect(false);
    }
}

void jack_detect_event(void)
{
    jack_detect_activate(jack_detect_enabled() && power_state == POWER_STATE_S0);
}

void jack_detect_1s_event(void)
{
    if (!jack_detect_state.active)
        return; // Not active, nothing to do

    bool new_jack_det = board_jack_detect_sense(jack_detect_state.last_jack_det);
    assert_jack_detect(new_jack_det);
}

#endif // HAVE_JACK_DETECT
