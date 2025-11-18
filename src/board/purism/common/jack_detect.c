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
    // Whether the jack detect is enabled; disabled in any sleep state.
    // (This is different from the _supported_ state held in BRAM - jack detect
    // can still be disabled while it is supported if the system is in a sleep
    // state.)
    bool enabled:1;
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
    BramJackDetectSupported = 0,
    BramJackDetectDisabled = 1,
};

bool jack_detect_supported(void)
{
    return BRAM[BRAM_JACK_DETECT_STATUS] == BramJackDetectSupported;
}

static void set_jack_detect(bool state)
{
    if (jack_detect_state.last_jack_det == state)
        return; // Nothing to do

    jack_detect_state.last_jack_det = state;
    if (jack_detect_state.last_jack_det) {
        INFO_EVENT(EventInfoJackDetectAssert, "Jack detect: plug inserted\n");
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
        bram_set_value(BRAM_JACK_DETECT_STATUS, BramJackDetectDisabled);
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
        bram_set_value(BRAM_JACK_DETECT_STATUS, BramJackDetectSupported);
        INFO_EVENT(EventInfoJackDetectAssertDone, "Jack detect: done asserting\n");
    } else {
        INFO_EVENT(EventInfoJackDetectPlugRemoved, "Jack detect: plug removed\n");
        // Pull low, no plug
        *(MIC_SELECT.data) &= ~MIC_SELECT.value;
    }
}

static void enable_jack_detect(bool enable)
{
    if (enable == jack_detect_state.enabled)
        return; // Nothing to do

    jack_detect_state.enabled = enable;
    if (enable) {
        INFO_EVENT(EventInfoJackDetectEnabled, "Jack detect is enabled\n");
        board_jack_detect_activate();
    } else {
        INFO_EVENT(EventInfoJackDetectDisabled, "Jack detect is disabled\n");
        set_jack_detect(false);
    }
}

void jack_detect_event(void)
{
    enable_jack_detect(jack_detect_supported() && power_state == POWER_STATE_S0);
}

void jack_detect_1s_event(void)
{
    if (!jack_detect_state.enabled)
        return; // Not enabled, nothing to do

    bool new_jack_det = board_jack_detect_sense(jack_detect_state.last_jack_det);
    set_jack_detect(new_jack_det);
}

// Jack detect has debug commands to force the jack detect support on or off.
enum JackDetectDebugCmd
{
    JackDetectDebugCmdEnableSupport,
    JackDetectDebugCmdDisableSupport,
};

bool jack_detect_debug_cmd(uint8_t cmd)
{
    switch(cmd) {
    case JackDetectDebugCmdEnableSupport:
        bram_set_value(BRAM_JACK_DETECT_STATUS, BramJackDetectSupported);
        return true;
    case JackDetectDebugCmdDisableSupport:
        bram_set_value(BRAM_JACK_DETECT_STATUS, BramJackDetectDisabled);
        return true;
    default:
        return false;
    }
}

#endif // HAVE_JACK_DETECT
