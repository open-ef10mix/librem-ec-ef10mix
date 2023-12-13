// SPDX-License-Identifier: GPL-3.0-only

#include <common/debug.h>

const char *true_str = "true";
const char *false_str = "false";
const char *gpio_set_debug_format = "%s = %s\n";

void debug_hexdump_xdata(const uint8_t __xdata *start,
    const uint8_t __xdata *end)
{
    DEBUG("      00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F\n");
    while(start < end)
    {
        DEBUG("%03X0:", ((uint16_t)start)>>4);
        // First time through, emit blanks if needed
        uint8_t blanks = (uint8_t)start;
        blanks &= 0x0F;
        while(blanks)
        {
            DEBUG("   ");
            --blanks;
        }

        // Emit bytes until we wrap to the next row or reach end
        do
        {
            DEBUG(" %02X", *start);
            ++start;
        }
        while(start < end && ((uint16_t)start & 0x0F));
        DEBUG("\n");
    }
}
