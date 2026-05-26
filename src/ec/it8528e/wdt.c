// SPDX-License-Identifier: GPL-3.0-only

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <ec/wdt.h>

volatile __sfr __at(0x008e) CKCON;

volatile __sfr __at(0x00d8) WDTCON;
#define WDTRST		(1 << 0)
#define WDTEN		(1 << 1)

// The 8032 internal watchdog timer can be configured with four options ranging
// from 17 to 26 bit counter.
//
// The clock source is the EC clock at 9.2 MHz.  The counter options are:
//
// | CKCON[7:6] | Meaning      | Time      |
// |------------|--------------|-----------|
// | 00         | 17-bit       |   14.2 ms |
// | 01         | 20-bit       |  114.0 ms |
// | 10         | (56/63)*2^23 |  810.5 ms |
// | 11         | 26-bit       | 7294.4 ms |
#define WDT_TMO_17B	(0x00)
#define WDT_TMO_20B	(0x01)
#define WDT_TMO_23B	(0x02)
#define WDT_TMO_26B	(0x03)
void wdt_start(void)
{
    // Ensure WDT is disabled in case we're initializing it again
    WDTCON &= ~WDTEN;
    // Select the 26-bit interval
    CKCON |= (WDT_TMO_26B << 6);

    // Enable the watchdog timer
    WDTCON |= WDTEN;
    wdt_trigger();
}

void wdt_disable(void)
{
    wdt_trigger();
    WDTCON &= ~WDTEN;
}

void wdt_trigger(void)
{
    WDTCON |= WDTRST;
    WDTCON &= ~WDTRST;
}
