// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/board.h>
#include <common/debug.h>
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
