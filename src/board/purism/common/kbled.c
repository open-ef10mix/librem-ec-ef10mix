// SPDX-License-Identifier: GPL-3.0-only

#include <board/kbled.h>
#include <common/macro.h>

enum
{
    InitialLevel = 4,
    InitialColor = 0,
};
static const uint8_t __code LEVELS[] = {
    0,
    128,
    172,
    215,
    254,
    255
};

static int COLOR_I = InitialColor;
static const uint32_t __code COLORS[] = {
    0xFFFFFF,
    0x0000FF,
    0xFF0000,
    0xFF00FF,
    0x00FF00,
    0x00FFFF,
    0xFFFF00
};

void kbled_init(void) {
    kbled_reset();
}

void kbled_reset(void) {
    // Set default brightness and color
    COLOR_I = InitialColor;
    kbled_set_color(COLORS[COLOR_I]);
    kbled_set(LEVELS[InitialLevel]);
}

void kbled_off(void) {
    COLOR_I = InitialColor;
    kbled_set_color(COLORS[COLOR_I]);
    kbled_set(0);
}

void kbled_hotkey_color(void) {
    if (COLOR_I < (ARRAY_SIZE(COLORS) - 1)) {
        COLOR_I += 1;
    } else {
        COLOR_I = 0;
    }
    kbled_set_color(COLORS[COLOR_I]);
}

void kbled_hotkey_down(void) {
    // Find the next level lower than the current output level.
    uint8_t current = kbled_get();
    // If current output is at or below the lowest level, wrap to the max.
    if(current <= LEVELS[0]) {
        kbled_set(LEVELS[ARRAY_SIZE(LEVELS)-1]);
        return;
    }

    // Output is not 0, so find the next lower level.  (The output might not be
    // one of our predefined levels, the OS can set it freely.)
    for(uint8_t i=ARRAY_SIZE(LEVELS)-1; i>0; --i) {
        // If this level is lower than the current output, use it.
        if(LEVELS[i] < current) {
            kbled_set(LEVELS[i]);
            return;
        }
    }

    kbled_set(LEVELS[0]);
}

void kbled_hotkey_up(void) {
    // Find the next higher level than the current output level.
    uint8_t current = kbled_get();
    // If it's at or above the highest level, wrap to the minimum.
    if(current >= LEVELS[ARRAY_SIZE(LEVELS)-1]) {
        kbled_set(LEVELS[0]);
        return;
    }

    // Find the next higher level.
    for(uint8_t i=0; i<ARRAY_SIZE(LEVELS)-1; ++i) {
        if(LEVELS[i] > current) {
            kbled_set(LEVELS[i]);
            return;
        }
    }

    kbled_set(LEVELS[ARRAY_SIZE(LEVELS)-1]);
}

void kbled_hotkey_toggle(void) {
    if (kbled_get() == 0) {
        kbled_set(LEVELS[InitialLevel]);
    } else {
        kbled_set(0);
    }
}
