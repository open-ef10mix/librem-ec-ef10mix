// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/board.h>
#include <common/debug.h>
#include <ec/adc.h>
#include <ec/espi.h>
#include <ec/pwm.h>
#include <ec/gpio.h>
#include <ec/smbus.h>
#include <librem_16/gpio.h>

void board_console_init(void) {
    // 400 kHz on SMbus design B.  The default speed (1 MHz) is too fast for the
    // long traces/wires to the I2C debugger.
    SCLKTSB = 0b11;
}

void board_init(void) {
    // Use eSPI RESET# to as the DSW reset for virtual wires in the deep sleep
    // well.  (The default is to use a scratch bit that the firmware would
    // update as the deep sleep well goes up/down.)
    VWCTRL2 |= 0x80;

    adc_init();
    adc_enable(true);

    // V1P05S_VCCST_PWRGD is sensed with the ADC because it is tied to the CPU
    // 1.05V power rail, digital I/O does not have the right thresholds to sense
    // it.  board_system_power_good() is called every iteration by
    // power_event(), so use a voltage comparator to sense it every 1 ms.
    // Use voltage comparator 1, as GPJ4 is unused.
    VCH3CTL = 0x03; // VCH3 = ADC3 (GPI3)
    ADCIVMFSCS1 &= ~0x08; // 3V (AVCC/1.1) limit for VCH3
    VCMPSCP = 0x60; // 1 ms scan period
    // CMP1 threshold 0x12F = 0.89 V (0x12F / 0x3FF * 3V = 0.89 V)
    VCMP1DATM = 0x01;
    VCMP1DATL = 0x2F;
    // CMP1:     .-enable comparator
    //           |.-disable interrupt
    //           ||.-greater-than threshold
    //           |||.-level-sensed
    //           ||||.-GPIO active-high (unused, default)
    //           |||||...-ADC channel 3
    VCMP1CTL = 0b10100011;
    // Enable VCMP1 output to GPJ4.  We don't actually use GPJ4, but VCMPSTS is
    // only updated if the GPIO output is enabled.
    GCR15 |= 0x02;
}

void board_event(void) {
}

uint8_t board_pl4_watts(bool ac) {
    return 20;
}

void board_1s_event(void) {
    DEBUG("board_1s_event()\n");
}

void board_battery_update_state(void) {
}

void bram_set_value(uint8_t offset, uint8_t value) {
    offset;
    value;
}
