// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_KEYMAP_H
#define _BOARD_KEYMAP_H

// Keymap layers (normal, Fn)
#define KM_LAY 2
// Keymap output pins
#define KM_OUT 16
// Keymap input pins
#define KM_IN 8

// common/keymap.h requires KM_LAY, KM_OUT, and KM_IN definitions
#include <common/keymap.h>

// Conversion of physical layout to keyboard matrix
// TODO
#define LAYOUT(K100) \
{ \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
    { K100, K100, K100, K100, K100, K100, K100, K100 }, \
}

// Position of physical Esc key in the matrix
// TODO
#define MATRIX_ESC_INPUT    4
#define MATRIX_ESC_OUTPUT   10

// Position of physical Fn key in the matrix
// TODO
#define MATRIX_FN_INPUT     2
#define MATRIX_FN_OUTPUT    13

#endif // _BOARD_KEYMAP_H
