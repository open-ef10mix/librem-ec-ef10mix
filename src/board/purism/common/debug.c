// SPDX-License-Identifier: GPL-3.0-only

#include <common/debug.h>
#include <ec/gpio.h>

const char __code *true_str = "true";
const char __code *false_str = "false";
const char __code *gpio_set_debug_format = "%s = %s\n";

// Temporary storage for DEBUG_{U,I,H}16()
char debug_integer_str[7];

void debug_puts_code(const __code char *s)
{
    while(*s) {
        putchar(*s);
        ++s;
    }
}

void debug_puts_xdata(const __xdata char *s)
{
    while(*s) {
        putchar(*s);
        ++s;
    }
}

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

bool has_gpio_assertion_changed(const char __code *trace_name,
    const struct Gpio __code *gpio, bool __xdata *last_state, bool sense,
    uint8_t assert_event, uint8_t deassert_event)
{
    return has_assertion_changed(trace_name, gpio_get(gpio), last_state, sense,
        assert_event, deassert_event);
}

extern uint8_t main_cycle;

bool has_assertion_changed(const char __code *trace_name, bool input,
    bool __xdata *last_state, bool sense, uint8_t assert_event,
    uint8_t deassert_event)
{
    if (input == *last_state)
        return false;

    INFO("%02X: %s ", main_cycle, trace_name);
    if (input == sense)
        INFO_EVENT(assert_event, "asserted\n");
    else
        INFO_EVENT(deassert_event, "deasserted\n");
    *last_state = input;
    return true;
}
