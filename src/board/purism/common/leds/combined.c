// SPDX-License-Identifier: GPL-3.0-only

#include <board/leds.h>
#include <arch/time.h>
#include <ec/pwm.h>
#include <ec/gpio.h>

// "Combined" power and charge LED control, for power and charge LEDs that share
// a physical hole.  Effectively, the separate LEDs just change the color of a
// single indicator.  The EC has an active-high PWM controlling all power charge
// LEDs, as well as separate active-low "enable" signals for each LED.
//
// Since the LEDs are colocated (same physical hole), the power LED is
// suppressed internally when a charge LED is active.  We never light more
// than one of the three LEDs at a time.
//
// S3 dimming is done in firmware, so the PWM can be any PWM output.
//
// The indications displayed are:
// * White ("Power") - S0-S3, not charging, no runtime warning.
//   * Dimming means S3, solid S0.
//   * "Not charging" can occur because the battery is full (considering charge
//     limits), or AC is unplugged, or charge is not possible due to error, etc.
// * Green ("Charge") - charging (any state S0-DS5).
//   * Dimming means S3, solid S0/S5/DS5.
// * Orange ("Warn") - not charging, runtime warning (S0-S3)
//   * Solid means <20% or terminate-discharge flag is set
//     * Dim means S3, solid S0 (or rarely, S5)
//   * Blinking means <10% or capacity-alarm flag is set
//     * Orange-white alternating blink means S0
//     * Orange blink+dimming occurs in S3
//     * Orange-off alternating blink occurs in S5

// Enable output for power LED, active-low.
extern struct Gpio __code LED_PWR_ENABLE_N;
// "Charging" battery LED output, active-low.
extern struct Gpio __code LED_BAT_CHG_N;
// "Warning" battery LED output, active-low.
extern struct Gpio __code LED_BAT_WARN_N;

// PWM duty control for all LEDs.  Default active-high, use PWM polarity to
// invert if needed.
extern volatile uint8_t __xdata DCR_PWRLED;

enum PowerLedState powerState = PowerLedOff;
enum ChargeLedState chargeState = ChargeLedIdle;
bool suspendDimdir = true;

void leds_init(void)
{
    DCR_PWRLED = 0xFF;
    gpio_set(&LED_PWR_ENABLE_N, true);
    gpio_set(&LED_BAT_CHG_N, true);
    gpio_set(&LED_BAT_WARN_N, true);
}

void leds_event(void)
{
    // In suspend, apply the "breathing" dim effect to whichever LED is
    // otherwise active.
    if (powerState == PowerLedSuspend)
    {
        DCR_PWRLED += suspendDimdir ? 1 : -1;
        if (DCR_PWRLED == 0xff)
            suspendDimdir = false;
        if (DCR_PWRLED == 0x00)
            suspendDimdir = true;
    }
}

void leds_1s_event(void)
{
    // In the runtime-critical state, the orange warning LED blinks and all
    // others are off.  S3 dim is still applied when in that state.
    if (chargeState == ChargeLedRuntimeCritical)
    {
        bool newBatWarnN = !gpio_get(&LED_BAT_WARN_N);
        gpio_set(&LED_BAT_WARN_N, newBatWarnN);
        // Blink alternating with white in S0.  Alternate with "off" in any
        // other state.
        gpio_set(&LED_PWR_ENABLE_N, !(powerState == PowerLedOn && newBatWarnN));
    }
}

void update_pwr_enable(void)
{
    // Disable the power LED if either:
    // - it is off, or
    // - it is logically on, but suppressed by a charge LED (including the
    //   runtime-critical state, we initially light the warn LED when entering
    //   that state).
    gpio_set(&LED_PWR_ENABLE_N, powerState == PowerLedOff ||
        chargeState == ChargeLedCharge ||
        chargeState == ChargeLedRuntimeLow ||
        chargeState == ChargeLedRuntimeCritical);
}

void leds_set_power_state(enum PowerLedState state)
{
    if(powerState == state)
        return;

    powerState = state;

    // If the breathing effect stops, reset PWM duty, even if the power LED will
    // not light.
    if(powerState != PowerLedSuspend)
        DCR_PWRLED = 0xFF;
    else
        suspendDimdir = false;  // Always start dimming down

    // In the runtime-critical state, the power LED is controlled by
    // leds_1s_event() and may be blinking in coordination with the warn LED.
    // Don't touch it in that state.  In any other state, update the power LED.
    if(chargeState != ChargeLedRuntimeCritical)
        update_pwr_enable();

    // The charge LEDs are unaffected by the power state, they don't need to be
    // updated.
}

void leds_set_charge_state(enum ChargeLedState state)
{
    if (chargeState == state)
        return; // No change, nothing to do (don't reset warn LED blink)

    chargeState = state;

    // Changing the charge state can affect the power LED.
    update_pwr_enable();

    // Librem 14 does not have a charge LED full light, so we do not
    // differentiate ChargeLedIdle and ChargeLedFull.

    // The charge LED lights for the charge state only.
    gpio_set(&LED_BAT_CHG_N, chargeState != ChargeLedCharge);

    // The warn LED lights for the low or critical states.  (Light immediately
    // when entering the critical state, then blink later in the 1s task.)
    gpio_set(&LED_BAT_WARN_N, !(chargeState == ChargeLedRuntimeLow ||
        chargeState == ChargeLedRuntimeCritical));
}
