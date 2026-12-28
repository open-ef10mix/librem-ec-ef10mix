// SPDX-License-Identifier: GPL-3.0-only

#include <board/keymap.h>

uint16_t __code KEYMAP[KM_LAY][KM_OUT][KM_IN] = {
    {
        { ___, ___, ___, ___, ___, ___, ___, ___ },
        { ___, ___, ___, ___, ___, ___, K_LEFT_SUPER, ___ },
        { K_A, K_Q, K_1, K_TICK, K_TAB, K_FN, ___, ___ },
        { ___, ___, ___, ___, ___, ___, K_RIGHT_ALT, K_LEFT_ALT },
        { K_D, K_E, K_3, K_CAPS, K_F4, K_F3, K_SPACE, K_C },
        { K_S, K_W, K_2, K_ESC, K_F1, K_F2, K_Z, K_X },
        { K_F, K_R, K_4, K_5, K_T, K_G, K_B, K_V },
        { K_J, K_U, K_7, K_6, K_Y, K_H, K_N, K_M },
        { K_L, K_O, K_9, K_F10, K_F11, ___, K_DOWN, K_PERIOD },
        { ___, ___, ___, ___, ___, ___, K_LEFT_SHIFT, K_RIGHT_SHIFT },
        { K_K, K_I, K_8, K_F5, K_F6, K_F7, K_INSERT, K_COMMA },
        { K_LEFT, K_APP, K_INT_1, K_INT_2, K_F9, K_F8, ___, ___ },
        { ___, ___, ___, K_RIGHT_CTRL, ___, ___, K_LEFT_CTRL, ___ },
        { K_SEMICOLON, K_BRACE_OPEN, K_P, K_0, K_F12, K_MINUS, K_UP, K_SLASH },
        { K_BACKSLASH, K_BRACE_CLOSE, K_BKSP, K_EQUALS, K_PAUSE, ___, K_ENTER, K_QUOTE },
        { K_PGDN, K_PGUP, K_HOME, K_DEL, K_PRINT_SCREEN, ___, K_RIGHT, K_END },
    },
    {
        { ___, ___, ___, ___, ___, ___, ___, ___ },
        { ___, ___, ___, ___, ___, ___, K_LEFT_SUPER, ___ },
        { K_A, K_Q, K_1, K_TICK, K_TAB, K_FN, ___, ___ },
        { ___, ___, ___, ___, ___, ___, K_RIGHT_ALT, K_LEFT_ALT },
        { K_D, K_E, K_3, K_CAPS, K_VOLUME_DOWN, K_MUTE, K_SPACE, K_C },
        { K_S, K_W, K_2, K_ESC, K_AIRPLANE_MODE, K_SUSPEND, K_Z, K_X },
        { K_F, K_R, K_4, K_5, K_T, K_G, K_B, K_V },
        { K_NUM_1, K_NUM_4, K_NUM_7, K_6, K_Y, K_H, K_N, K_NUM_0 },
        { K_NUM_3, K_NUM_6, K_NUM_9, K_F10, K_F11, ___, K_PGDN, K_NUM_PERIOD },
        { ___, ___, ___, ___, ___, ___, K_LEFT_SHIFT, K_RIGHT_SHIFT },
        { K_NUM_2, K_NUM_5, K_NUM_8, K_VOLUME_UP, K_DISPLAY_TOGGLE, K_BRIGHTNESS_DOWN, K_NUM_LOCK, K_COMMA },
        { K_HOME, K_APP, K_INT_1, K_INT_2, K_F9, K_BRIGHTNESS_UP, ___, ___ },
        { ___, ___, ___, K_RIGHT_CTRL, ___, ___, K_LEFT_CTRL, ___ },
        { K_NUM_MINUS, K_BRACE_OPEN, K_NUM_ASTERISK, K_NUM_SLASH, K_F12, K_MINUS, K_PGUP, K_NUM_PLUS },
        { K_BACKSLASH, K_BRACE_CLOSE, K_BKSP, K_EQUALS, K_PAUSE, ___, K_ENTER, K_QUOTE },
        { K_PGDN, K_PGUP, K_HOME, K_SCROLL_LOCK, K_PRINT_SCREEN, ___, K_END, K_END },
    },
};
