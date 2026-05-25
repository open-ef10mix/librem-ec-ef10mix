// SPDX-License-Identifier: GPL-3.0-only

#ifndef _EC_BRAM_H
#define _EC_BRAM_H

#include <stdint.h>

#define EC_BRAM_SIZE 192
volatile uint8_t __xdata __at(0x2200) BRAM[EC_BRAM_SIZE];

#endif // _EC_BRAM_H
