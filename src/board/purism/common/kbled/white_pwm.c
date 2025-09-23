// SPDX-License-Identifier: GPL-3.0-only

#include <board/kbled.h>
#include <ec/pwm.h>
#include <common/debug.h>

// Boards selecting the white_pwm strategy must define this, same as PWM DCR
// aliases in pwm.h.
extern volatile uint8_t __xdata DCR_KBLED;

void kbled_init(void) {
    kbled_reset();
}

void kbled_reset(void) {
    // Set default brightness and color
    kbled_set_color(0xFFFFFF);
    kbled_set(0xfe);
}

uint8_t kbled_get(void) {
    // Get PWM for power
    return DCR_KBLED;
}

uint8_t kbled_max(void) {
    return 0xff;
}

void kbled_set(uint8_t level) {
    // Set PWM for power
    DCR_KBLED = level;
}

uint32_t kbled_get_color(void) {
    return 0xffffff;
}

void kbled_set_color(uint32_t color) {
    color = color;
    return;
}
