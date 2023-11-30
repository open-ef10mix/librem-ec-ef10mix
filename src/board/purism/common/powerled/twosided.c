// SPDX-License-Identifier: GPL-3.0-only

#include <board/powerled.h>
#include <arch/time.h>
#include <ec/pwm.h>
#include <ec/gpio.h>

// "Two sided" power LED control.  The EC has two outputs simultaneously
// controlling the power LED - an active-low "enable" GPIO and active-high PWM
// output.  Both must be active to light the LED.
//
// S3 dimming is done in firmware, so the PWM can be any PWM output.

// Enable output for power LED, active-low.
extern struct Gpio __code LED_PWR_ENABLE_N;
// PWM duty control for power LED.  Default active-high, use PWM polarity to
// invert if needed.
extern volatile uint8_t __xdata DCR_PWRLED;

void powerled_init(void)
{
    powerled_off();
}

void powerled_on()
{
    DCR_PWRLED = 0xFF;
    gpio_set(&LED_PWR_ENABLE_N, false);
}

void powerled_off()
{
    DCR_PWRLED = 0xFF;
    gpio_set(&LED_PWR_ENABLE_N, true);
}

// In the "twosided" strategy, powerled_enable() does not affect the duty to
// match historical behavior until the code calling this is improved.
void powerled_enable(bool enable)
{
    gpio_set(&LED_PWR_ENABLE_N, !enable);
}

#if EC_MODERN_STANDBY
void powerled_event_c10()
{
    static uint32_t last_time = 0;
    uint32_t time = time_get();

    if (
        (time < last_time) // overflow
        ||
        (time >= (last_time + 1000)) // timeout
    ) {
        gpio_set(&LED_PWR_ENABLE_N, !gpio_get(&LED_PWR_ENABLE_N));
        last_time = time;
    }
}
#endif

// In the "twosided" strategy, this dim is done manually instead of using the
// hardware LED dimming, so the PWM output can be one without a hardware
// dimmer.
void powerled_event_s3()
{
    static bool dimdir=true;
    DCR_PWRLED += dimdir ? 1 : -1;
    if (DCR_PWRLED == 0xff)
        dimdir = false;
    if (DCR_PWRLED == 0x00)
        dimdir = true;
}
