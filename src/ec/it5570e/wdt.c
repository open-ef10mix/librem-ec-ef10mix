// SPDX-License-Identifier: GPL-3.0-only

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <common/debug.h>
#include <ec/etwd.h>
#include <ec/wdt.h>

// ETWCFG bits
#define ETWCFG_EWDKEYEN (1<<5)
#define ETWCFG_EWDSRC (1<<4)

// ETWCTRL bits
#define ETWCTRL_EWDSCEN (1<<5)
#define ETWCTRL_EWDSCMS (1<<4)

// ET1PSR bits
#define ET1PSR_ET1PS (0b00000011)
#define ET1PSR_ET1PS_32_768_kHz (0b00000000)   // 32.768 kHz
#define ET1PSR_ET1PS_1_024_kHz (0b00000001)    // 1.024 kHz
#define ET1PSR_ET1PS_32_Hz (0b00000010)        // 32 Hz

void wdt_start(void)
{
    // The first time we initialize WDT, we need to set EWDSCMS (stop count mode
    // select) to allow stopping the WDT later.  This has to be set before
    // touching EWDCNTLL.  If we reinitialize later, this write is ignored.
    ETWCTRL |= ETWCTRL_EWDSCMS;

    // Ensure WDT is disabled in case we're initializing it again
    ETWCTRL |= ETWCTRL_EWDSCEN;  // Set stop count enable bit

    // Enable writes to WDT key register
    ETWCFG |= ETWCFG_EWDKEYEN;
    // Select external timer 1 output as WDT clock source.  (External timer 1
    // acts as an additional scaler for the WDT.)
    ETWCFG &= ~ETWCFG_EWDSRC;

    // Select 32.768 kHz input for external timer 1
    ET1PSR &= ~ET1PSR_ET1PS;
    ET1PSR |= ET1PSR_ET1PS_32_768_kHz;

    // Configure a 10 second interval:
    // * timer 1 interval 0x100 = start count 0xFF
    // * WDT interval 0x500 = start count 0x4FF
    //
    // 0x500 counts * 0x100 counts / 32768 Hz = 10 seconds
    ET1CNTLLR = 0xFF;   // Starts external timer 1
    EWDCNTLHR = 0x04;
    EWDCNTLLR = 0xFF;   // Starts WDT

    // Enable WDT count again
    ETWCTRL &= ~ETWCTRL_EWDSCEN;
}

void wdt_disable(void)
{
    // Stop count
    ETWCTRL |= ETWCTRL_EWDSCEN;
}

void wdt_trigger(void)
{
    EWDKEYR = 0x5C;
}
