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
#define LAYOUT( \
    K0_0, K0_1, K0_2, K0_3, K0_4, K0_5, K0_6, K0_7, K0_8, K0_9, K0_A, K0_B, K0_C, K0_D, \
    K1_0, K1_1, K1_2, K1_3, K1_4, K1_5, K1_6, K1_7, K1_8, K1_9, K1_A, K1_B, K1_C, K1_D, \
    K2_0, K2_1, K2_2, K2_3, K2_4, K2_5, K2_6, K2_7, K2_8, K2_9, K2_A, K2_B, K2_C, K2_D, \
    K3_0, K3_1, K3_2, K3_3, K3_4, K3_5, K3_6, K3_7, K3_8, K3_9, K3_A, K3_B, K3_C, \
    K4_0, K4_1, K4_2, K4_3, K4_4, K4_5, K4_6, K4_7, K4_8, K4_9, K4_A, K4_B, \
    K5_0, K5_1, K5_2, K5_3, K5_4, K5_5, K5_6, K5_7, K5_8, K5_9, K5_A) \
{ \
    {  ___,  ___,  ___, K5_6,  ___, K5_0,  ___,  ___ }, \
    { K2_1, K1_1, K4_1, K3_1, K1_0, K2_0, K0_0, K3_0 }, \
    { K2_3, K1_3, K4_3, K3_3, K0_2, K0_3, K0_4, K0_1 }, \
    {  ___,  ___,  ___,  ___,  ___,  ___, K5_2,  ___ }, \
    { K2_4, K1_4, K4_4, K3_4, K1_5, K2_5, K3_5, K4_5 }, \
    { K2_2, K1_2, K4_2, K3_2, K0_5, K0_6, K0_7, K0_8 }, \
    { K2_8, K1_8, K4_8, K3_8,  ___, K2_C,  ___,  ___ }, \
    {  ___,  ___,  ___,  ___, K5_1,  ___,  ___,  ___ }, \
    { K2_7, K1_7, K4_7, K3_7, K1_6, K2_6, K3_6, K4_6 }, \
    { K4_B,  ___, K4_0,  ___,  ___,  ___,  ___,  ___ }, \
    { K2_A, K1_A, K4_A, K3_A, K1_B, K2_B, K3_B, K1_C }, \
    { K2_9, K1_9, K4_9, K3_9, K0_9, K0_A, K0_B, K0_C }, \
    {  ___,  ___,  ___,  ___,  ___,  ___,  ___,  ___ }, \
    {  ___, K5_3,  ___,  ___,  ___,  ___,  ___, K5_5 }, \
    { K5_8, K5_9, K5_4, K3_C, K2_D,  ___, K1_D,  ___ }, \
    { K5_7, K5_A,  ___,  ___,  ___,  ___,  ___, K0_D }, \
}

// Position of physical Esc key in the matrix
#define MATRIX_ESC_INPUT    6
#define MATRIX_ESC_OUTPUT   1

// Position of physical Fn key in the matrix
#define MATRIX_FN_INPUT     4
#define MATRIX_FN_OUTPUT    7

#endif // _BOARD_KEYMAP_H
