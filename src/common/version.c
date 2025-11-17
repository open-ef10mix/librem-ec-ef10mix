// SPDX-License-Identifier: GPL-3.0-only

#include <common/macro.h>
#include <stdint.h>

// Prevent failures to compile on AVR
#ifndef __SDCC
    #define __code
#endif

static const char __code BOARD[] =
    "76EC_BOARD="
    xstr(__BOARD__);

static const char __code VERSION[] =
    "76EC_VERSION="
    xstr(__FIRMWARE_VERSION__);

const char * board() {
    return &BOARD[11];
}

const char * version() {
    return &VERSION[13];
}

uint32_t field_log_version() {
    return __FIRMWARE_FIELD_LOG_VERSION__;
}
