// SPDX-License-Identifier: GPL-3.0-only

#include <ec/ec.h>

#include <8051.h>
#include <common/debug.h>
#include <ec/ecpm.h>
#include <ec/gctrl.h>
#include <ec/intc.h>

static void set_pll_espi(void)
{
#if EC_ESPI
    // eSPI requires raising the PLL frequency to at least 32.3 MHz (default for
    // IT5570E is 18.4 MHz)
    if((PLLFREQ & 0x0F) != PLLFREQ_32_3_MHZ)
    {
        PLLFREQ = PLLFREQ_32_3_MHZ;

        // To use the new frequency we must sleep and wake up, which powers
        // down the PLL when configured to do so.  ec_init() runs very early, so
        // we don't need to restore prior values of EA/PLLCTRL, just restore
        // the defaults.

        // Disable interrupts
        EA = 0;
        __asm
            nop
            nop
            nop
            nop
        __endasm;

        PLLCTRL = 0b01; // Disable and power down PLL in standby

        PCON |= 0b10; // Enter sleep.  A PLL change interrupt wakes immediately
        __asm
            nop
            nop
            nop
            nop
            nop
            nop
            nop
            nop
        __endasm;

        PLLCTRL = 0b01;   // Restore PLLCTRL to default

        // Clear the PLL-change interrupt status
        ISR19 = 0b10000000;

        // Enable interrupts again (ec_init() should be called after
        // arch_init(), which initially enables interrupts).
        EA = 1;
    }
#endif
}

void ec_init(void) {
    ec_vcc_power_status(false);
    set_pll_espi();
}

void ec_vcc_power_status(bool on)
{
    RSTS = on ? 0x44 : 0x04;
}
