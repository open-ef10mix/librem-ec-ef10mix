// SPDX-License-Identifier: GPL-3.0-only

#include <board/jack_detect.h>
#include <board/gpio.h>
#include <board/power.h>
#include <board/board.h>
#include <common/debug.h>
#include <ec/bram.h>
#include <arch/time.h>

#if HAVE_JACK_DETECT

// The jack detect assertion requires some specific sequencing: when a plug is
// plugged in, we must push the jack detect high briefly, then tristate it.
//
// Unfortunately, some Librem 14 v1-01 devices have an issue in the codec power
// and will shut off if the jack detect is asserted.  (These devices initially
// shipped with no jack detect, and it was implemented later.)
//
// We can't fix that issue (requires changing the power rail configuration of
// the codec), but we can mitigate it by disabling jack detect support if a
// shutoff occurs.
//
// This means we must continue to detect power state transitions during the jack
// detect assertion, and the jack detect assertion must be non-blocking.
//
// To do that, model the jack detect state:
enum JDState
{
    // Inactive - jack detect is not active (see supported/enabled/active/
    // asserted definition in jack_detect.h).  It's inactive if it is disabled
    // or the host is not in S0.
    JDStateInactive,
    // Deasserted - jack detect is active, but nothing is plugged in, so we are
    // not asserting jack detect.
    JDStateDeasserted,
    // AssertPush - a plug has been inserted, and we are asserting the jack
    // detect.  In this initial phase, we actively push high.  After
    // JDAssertPushTimeMs, we will tristate.
    JDStateAssertPush,
    // AssertTristate - a plug has been inserted, and we're done pushing high.
    // The jack detect is tristated, and we'll stay in this state until
    // something else happens.
    JDStateAssertTristate,
} jd_state = JDStateInactive;

// When in JDStateAssertPush, this is the time we started pushing high
uint16_t jd_assert_push_time;

enum
{
    // Minimum time to push high on the jack detect.  The actual time may be
    // longer since the jack detect assertion is nonblocking.  In normal
    // circumstances it should only be delayed by the 1s event limit at most,
    // but if the 1s event takes a long time, it might be delayed longer.
    JDStateAssertPushTimeMs = 10,
};

// The BRAM byte BRAM_JACK_DETECT_STATUS keeps track of the jack detect enable
// setting.  The default '0' state is 'enabled' so support is activated by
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
    // Fast event will update jd_state if needed and take appropriate action
}

static void assert_jack_detect(bool state)
{
    switch(jd_state)
    {
    case JDStateInactive:
        if(state)
            WARN_EVENT(EventWarningJackDetectInvalidAssertion, "Jack detect: tried to assert when inactive");
        // Otherwise, nothing to do, ignore unplug event when inactive
        break;
    case JDStateDeasserted:
        if(state)
        {
            // Start asserting jack detect
            INFO_EVENT(EventInfoJackDetectAssert, "Jack detect: plug inserted, assert\n");
            jd_state = JDStateAssertPush;
            jd_assert_push_time = time16_get();
            // Tri-state, plug present
            *(MIC_SELECT.data) |= MIC_SELECT.value;
            // Though there are pull-ups on this net, we have to briefly push high
            // for the codec to sense the change.  The mic select is multiplexed
            // with the second digital microphone's data line (DMIC_DATA1), and this
            // seems to cause the codec to switch the pad mux.
            GPOTF &= ~1;    // push-pull, go high briefly
            // After JDStateAssertPushTimeMs, we will go back to tristate
        }
        break;
    case JDStateAssertPush:
    case JDStateAssertTristate:
        if(!state)
        {
            INFO_EVENT(EventInfoJackDetectDeassert, "Jack detect: plug removed, deassert\n");
            jd_state = JDStateDeasserted;
            // In case this happened during JDStateAssertPush, go back to open
            // drain.
            GPOTF |= 1;     // back to open drain
            // Low, JD off
            *(MIC_SELECT.data) &= ~MIC_SELECT.value;
        }
        break;
    }
}

static void jack_detect_activate(bool active)
{
    switch(jd_state)
    {
    case JDStateInactive:
        if (active) {
            INFO_EVENT(EventInfoJackDetectActivated, "Jack detect is activated\n");
            jd_state = JDStateDeasserted;
            board_jack_detect_activate();
        }
        break;
    case JDStateDeasserted:
    case JDStateAssertPush:
    case JDStateAssertTristate:
        if (!active) {
            INFO_EVENT(EventInfoJackDetectDeactivated, "Jack detect is deactivated\n");
            assert_jack_detect(false);
            jd_state = JDStateInactive;
        }
        break;
    }
}

void jack_detect_event(void)
{
    // We can exit the JDStateAssertPush state in the fast event
    if (jd_state == JDStateAssertPush) {
        // If we are in JDStateAssertPush and the system has entered S5, then we
        // most likely caused a shutoff by asserting jack detect.  Disable jack
        // detect in that case.
        //
        // There is a chance that this could occur spuriously if the system
        // intentionally shuts down in the small window where we are pushing
        // high on jack detect.  However, that will still cause a backfeed and
        // power rail shutoff, so if it does happen, it is still reasonable to
        // disable jack detect in this case.
        //
        // Check just for S5, not DS5.  Since there's a delay to enter DS5 from
        // S5, we would always observe S5 first.
        if (power_state == POWER_STATE_S5) {
            WARN_EVENT(EventWarningJackDetectShutoff,
                "System in S5 while pushing jack detect, seems to have shut off");
            jack_detect_enable(false);
            // We'll deactivate and deassert below
        }
        // If we are in JDStateAssertPush and the time has elapsed, end the push
        // phase of the assertion
        else if (time16_get() - jd_assert_push_time >= JDStateAssertPushTimeMs) {
            // We don't want to stay pushing high forever.  If the S3 plane
            // powers off while pushing high (which can happen suddenly), we'll
            // be backfeeding another rail and that rail will go into a safety
            // shutoff until its own power is removed (disconnect AC adapter for
            // 10 seconds).  The codec will stay in this state until we actively
            // pull low again.
            GPOTF |= 1;     // back to open drain
            INFO_EVENT(EventInfoJackDetectAssertDone, "Jack detect: done asserting\n");
            jd_state = JDStateAssertTristate;
        }
    }

    jack_detect_activate(jack_detect_enabled() && power_state == POWER_STATE_S0);
}

void jack_detect_1s_event(void)
{
    switch(jd_state)
    {
    case JDStateInactive:
        // SDCC bug #3501 flags an empty case as unreachable.  It's fixed
        // upstream but Bookworm still has the bug.
        // https://sourceforge.net/p/sdcc/bugs/3501/
        // This no-op statement works around it.
        jd_state += 0;
        break; // Not active, nothing to do
    case JDStateDeasserted:
        // Update jack detect, last state is 'not asserted'
        assert_jack_detect(board_jack_detect_sense(false));
        break;
    case JDStateAssertPush:
    case JDStateAssertTristate:
        // Update jack detect, last state is 'asserted'
        assert_jack_detect(board_jack_detect_sense(true));
        break;
    }
}

#endif // HAVE_JACK_DETECT
