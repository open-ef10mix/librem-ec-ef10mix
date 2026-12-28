// SPDX-License-Identifier: GPL-3.0-only

#include <board/gpio.h>
#include <board/leds.h>

extern struct Gpio __code LED_PWR;
extern struct Gpio __code LED_BAT_CHG;
extern struct Gpio __code LED_BAT_OK;

static enum PowerLedState power_state = PowerLedOff;
static enum ChargeLedState charge_state = ChargeLedIdle;

void leds_init(void)
{
    gpio_set(&LED_PWR, false);
    gpio_set(&LED_BAT_CHG, false);
    gpio_set(&LED_BAT_OK, false);
}

void leds_event(void)
{
}

void leds_1s_event(void)
{
    if (power_state == PowerLedSuspend)
        gpio_set(&LED_PWR, !gpio_get(&LED_PWR));
    if (charge_state == ChargeLedRuntimeCritical)
        gpio_set(&LED_BAT_CHG, !gpio_get(&LED_BAT_CHG));
}

void leds_set_power_state(enum PowerLedState state)
{
    if (power_state == state)
        return;
    power_state = state;
    gpio_set(&LED_PWR, state == PowerLedOn);
}

void leds_set_charge_state(enum ChargeLedState state)
{
    if (charge_state == state)
        return;
    charge_state = state;
    gpio_set(&LED_BAT_CHG, state == ChargeLedCharge ||
        state == ChargeLedRuntimeLow || state == ChargeLedRuntimeCritical);
    gpio_set(&LED_BAT_OK, state == ChargeLedFull);
}
