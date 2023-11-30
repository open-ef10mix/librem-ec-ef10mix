// SPDX-License-Identifier: GPL-3.0-only

#include <board/leds.h>
#include <arch/time.h>
#include <ec/pwm.h>
#include <board/gpio.h>

// Separate power/charge LED control.  The EC has one active-high output
// controlling the power LED, which is a single pin multiplexing both GPIO and
// PWM functions.  The pad mux is changed to switch between GPIO or PWM control.
//
// Charge LEDs (charge, full, and warn) each have a separate active-low enable.
//
// S3 dimming uses the hardware LED dimming feature, so the PWM must be PWM0 or
// PWM1.  Initialize PWMnLCR1/PWMnLCR2 in pwm_init() with the desired dimming
// parameters.

// Power LED output, active-high.  The muxing of this pin is changed to switch
// between GPIO/PWM.
extern struct Gpio __code LED_PWR;
// "Charging" battery LED output, active-low.
extern struct Gpio __code LED_BAT_CHG_N;
// "Full" battery LED output, active-low.
extern struct Gpio __code LED_BAT_FULL_N;
// "Warning" battery LED output, active-low.
extern struct Gpio __code LED_BAT_WARN_N;
// PWM output to power LED.  This must be the PWM function of the same pin as
// LED_PWR.
extern volatile uint8_t __xdata DCR_PWRLED;
// LED dimming enable register for that PWM
extern volatile uint8_t __xdata PWMLHE_PWRLED;

enum ChargeLedState chargeState = ChargeLedIdle;

static void powerled_gpio()
{
    *LED_PWR.control = GPIO_OUT;
}

static void powerled_pwm()
{
    *LED_PWR.control = GPIO_ALT;
}

static void powerled_dim_enable()
{
    PWMLHE_PWRLED |= 1;
}

static void powerled_dim_disable()
{
    PWMLHE_PWRLED &= ~1;
}

void leds_init(void)
{
    powerled_dim_disable();
    powerled_gpio();
    gpio_set(&LED_PWR, false);
    gpio_set(&LED_BAT_CHG_N, true);
    gpio_set(&LED_BAT_FULL_N, true);
    gpio_set(&LED_BAT_WARN_N, true);
}

void leds_event(void)
{
}

void leds_1s_event(void)
{
    // In the runtime-critical state, the orange warning LED blinks.
    // TODO: The charge LEDs need electrical design changes.  Don't enable them
    // yet.
    /*
    if (chargeState == ChargeLedRuntimeCritical)
        gpio_set(&LED_BAT_WARN_N, !gpio_get(&LED_BAT_WARN_N));
    */
}

void leds_set_power_state(enum PowerLedState state)
{
    if (state == PowerLedSuspend)
    {
        powerled_pwm();
        powerled_dim_enable();
    }
    else
    {
        gpio_set(&LED_PWR, state == PowerLedOn);
        powerled_dim_disable();
        powerled_gpio();
    }
}

void leds_set_charge_state(enum ChargeLedState state)
{
    if (chargeState == state)
        return;
    chargeState = state;

    // TODO: The charge LEDs need electrical design changes.  Don't enable them
    // yet.
    /*
    gpio_set(&LED_BAT_FULL_N, state != ChargeLedIdle);
    gpio_set(&LED_BAT_CHG_N, state != ChargeLedCharge);
    gpio_set(&LED_BAT_WARN_N, !(state == ChargeLedRuntimeLow ||
        state == ChargeLedRuntimeCritical));
    */
}
