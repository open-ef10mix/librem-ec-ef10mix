// SPDX-License-Identifier: GPL-3.0-only

#include <common/debug.h>
#include <ec/gpio.h>
#include <string.h>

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

void debug_print(uint16_t file, uint16_t line, const char *fmt, ...) {
    field_log_location(file, line);

    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
}

void debug_print_event(uint8_t event, uint16_t file, uint16_t line,
    const char *fmt, ...) {
    field_log_event(event, file, line);

    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
}

// BCD tables each nibble of a 16-bit value.  (Generated from a spreadsheet.)
// n0 - least significant nibble, yields up to 2 digits.
const uint8_t __code bcd_n0[16] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15,
};
// n1 - next nibble, yields up to 3 digits.  Table split for each pair of
// digits.
const uint16_t __code bcd_n1_d23[16] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x02, 0x02,
};
const uint16_t __code bcd_n1_d01[16] = {
    0x00, 0x16, 0x32, 0x48, 0x64, 0x80, 0x96, 0x12,
    0x28, 0x44, 0x60, 0x76, 0x92, 0x08, 0x24, 0x40,
};
// n2 - next nibble, yields up to 4 digits.  Table split as before.
const uint16_t __code bcd_n2_d23[16] = {
    0x00, 0x02, 0x05, 0x07, 0x10, 0x12, 0x15, 0x17,
    0x20, 0x23, 0x25, 0x28, 0x30, 0x33, 0x35, 0x38,
};
const uint16_t __code bcd_n2_d01[16] = {
    0x00, 0x56, 0x12, 0x68, 0x24, 0x80, 0x36, 0x92,
    0x48, 0x04, 0x60, 0x16, 0x72, 0x28, 0x84, 0x40,
};
// n3 - highest nibble, yields up to 5 digits, so 3 tables.
const uint8_t __code bcd_n3_d4[16] = {
    0x00, 0x00, 0x00, 0x01, 0x01, 0x02, 0x02, 0x02,
    0x03, 0x03, 0x04, 0x04, 0x04, 0x05, 0x05, 0x06,
};
const uint8_t __code bcd_n3_d23[16] = {
    0x00, 0x40, 0x81, 0x22, 0x63, 0x04, 0x45, 0x86,
    0x27, 0x68, 0x09, 0x50, 0x91, 0x32, 0x73, 0x14,
};
const uint8_t __code bcd_n3_d01[16] = {
    0x00, 0x96, 0x92, 0x88, 0x84, 0x80, 0x76, 0x72,
    0x68, 0x64, 0x60, 0x56, 0x52, 0x48, 0x44, 0x40,
};

// Hexadecimal digits
const char __code hexadecimalDigits[16] = {
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'
};

// Add an 8-bit BCD value to a 3-digit BCD accumulator.  No carry is performed
// out of the third BCD digit, so this works for sums up to BCD 999.
static uint16_t bcd_accumulate_3digit(uint16_t accum, uint8_t add) __naked
{
    accum;
    add;
    __asm
        // accum is passed in dpl/dph
        // add is on the stack
        mov a, sp
        add a, #0xfe // 0xfe = -2, offset past ret addr
        mov r0, a
        mov a, @r0  // a = add
        // Add BCD value of accum low byte to a
        add a, dpl

        // Decimal adjust - handle low nibble >=A manually due to the broken CPU
        // instruction.
        //
        // If a BCD addition results in a low nibble >=A, and carry is not set,
        // DA A adds 6 to the low nibble correctly but fails to increment the
        // high nibble. To compensate, handle a high nibble overflow manually
        // (regardless of the carry bit).
        //
        // High nibble overflow and half carry flag can't occur at the same
        // time, so as long as we preserve the flags we don't have to deal with
        // half carry.
        //
        // This is still faster than any other decimal integer method even with
        // the compensation, and 'da a' still helps by handling both carries and
        // the high nibble.  It also does not depend on the broken behavior, so
        // it won't break if run on a CPU with working DA A.
        mov dpl, psw // Stash flags in dpl, not using it right now
        mov b, a // Intermediate BCD result in B
        anl a, #0x0f // Low nibble only
        add a, #246 // Low nibble >=A will carry
        clr a
        jnc _bcd_accumulate_3digit_nolowadjust
        mov a, #6 // Offset for low nibble >=A
    _bcd_accumulate_3digit_nolowadjust: // Now A=0 if no offset needed, 6 if offset needed
        add a, b // Add back the intermediate result
        // Low adjustment can cause a full carry (e.g. 96+68 -> FE = 164), and
        // we can't forget about it by naively restoring the original flags.
        jnc _bcd_accumulate_3digit_nofullcarry
        orl dpl, #0x80 // Set the full carry in the stashed flags
    _bcd_accumulate_3digit_nofullcarry:
        mov psw, dpl // Restore original flags
        da a // Rest of decimal adjust

        // Move low byte back to accum, clear a
        mov dpl, a
        clr a
        // Carry into high byte of accum if needed
        addc a, dph
        // No decimal adjust here since we assume the third digit doesn't carry
        mov dph, a
        ret
    __endasm;
}

// Convert a 16-bit unsigned integer to up to 5 decimal digits, quickly.
// Instead of repeated division, uses BCD lookup tables and BCD addition.
//
// The caller must provide a buffer for exactly 5 digit characters, which are
// written at 'buf'.  Exactly 5 characters are always written, and no null
// character is provided (the caller can set one if needed).
static void uint16_5digit_fast(uint16_t value, char __xdata *buf)
{
    // 16-bit BCD accumulator
    uint16_t bcdacc = 0;

    // Add up the lowest two digits.  3-digit BCD adds are OK, 4x 99 would fit.
    // Nibble 0
    bcdacc = bcd_n0[value & 0xF];
    // Nibble 1
    bcdacc = bcd_accumulate_3digit(bcdacc, bcd_n1_d01[(value>>4)&0xF]);
    // Nibble 2
    bcdacc = bcd_accumulate_3digit(bcdacc, bcd_n2_d01[(value>>8)&0xF]);
    // Nibble 3
    bcdacc = bcd_accumulate_3digit(bcdacc, bcd_n3_d01[value>>12]);

    // Lowest two BCD digits.
    uint8_t bcd01 = (uint8_t)bcdacc;
    uint8_t bcd23 = (uint8_t)(bcdacc >> 8);

    // Nibble 1
    bcd23 = bcd_accumulate_3digit(bcd23, bcd_n1_d23[(value>>4)&0xF]);
    // Nibble 2
    bcd23 = bcd_accumulate_3digit(bcd23, bcd_n2_d23[(value>>8)&0xF]);
    // Nibble 3 (may carry)
    bcdacc = bcd_accumulate_3digit(bcd23, bcd_n3_d23[value>>12]);
    bcd23 = (uint8_t)bcdacc;

    // Highest BCD digit, does not half-carry or carry
    uint8_t bcd4 = (uint8_t)(bcdacc >> 8);
    bcd4 += bcd_n3_d4[value>>12];

    // Render into the output buffer
    buf[0] = bcd4 + '0';
    buf[1] = (bcd23 >> 4) + '0';
    buf[2] = (bcd23 & 0xF) + '0';
    buf[3] = (bcd01 >> 4) + '0';
    buf[4] = (bcd01 & 0xF) + '0';
}

// Render a 16-bit unsigned integer to decimal, using a 6-character buffer,
// including a terminating null character and trimming leading 0s.  Returns the
// start position of the trimmed integer.
const char __xdata *uint16_decimal_fast(uint16_t value, char __xdata *buf)
{
    buf[5] = 0;
    uint16_5digit_fast(value, buf);
    char __xdata *last_digit = buf + 4;

    while (buf != last_digit && *buf == '0')
        ++buf;
    return buf;
}

// Render a 16-bit signed integer to decimal, using a 7-character buffer,
// including a terminating null character and trimming leading 0s.  Returns the
// start position of the trimmed integer.
const char __xdata *int16_decimal_fast(int16_t value, char __xdata *buf)
{
    // If it's 0 or positive, render unsigned
    if (value >= 0)
        return uint16_decimal_fast((uint16_t)value, buf);

    // Negative value
    buf[6] = 0;
    // Render starting from position 1 to allow room for the minus sign
    uint16_5digit_fast(-value, buf + 1);
    char __xdata *last_digit = buf + 5;
    // buf[0] is not set yet.  buf[1] is the first digit.  If it's 0, skip it
    // until we reach a nonzero digit or the last digit.
    while (buf != last_digit && buf[1] == '0')
        ++buf;
    buf[0] = '-';
    return buf;
}

// Render a 16-bit unsigned integer to hexadecimal, using a 5-character buffer,
// including a terminating null character and _with_ leading 0s.  Returns buf.
const char __xdata *uint16_hex_fast(uint16_t value, char __xdata *buf)
{
    buf[4] = 0;
    buf[3] = hexadecimalDigits[value & 0x0F];
    value >>= 4;
    buf[2] = hexadecimalDigits[value & 0x0F];
    value >>= 4;
    buf[1] = hexadecimalDigits[value & 0x0F];
    value >>= 4;
    buf[0] = hexadecimalDigits[value & 0x0F];
    value >>= 4;
    return buf;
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

enum DebugLogDebugCmd
{
    // Check the fast decimal rendering above against printf
    DebugLogDebugCmdCheckFastDecimal,
    // Check the fast hexadecimal rendering above against printf
    DebugLogDebugCmdCheckFastHexadecimal,
};

// We can only check a subset of values at a time without tripping WDT.  Run the
// debug command multiple times to check the whole range.  (WDT may still trip
// if failures occur, because printing the output adds a lot of time, that's
// OK.)
static uint16_t debug_check_fast_decimal_next = 0;
enum
{
    DebugCheckFastDecimalTestRange = 0x400,
};

bool debug_log_debug_cmd(uint8_t cmd)
{
    switch(cmd) {
    case DebugLogDebugCmdCheckFastDecimal:
        {
            uint16_t value = debug_check_fast_decimal_next;
            debug_check_fast_decimal_next += DebugCheckFastDecimalTestRange;
            DEBUG("Check fast decimal rendering from %04X to %04X...\n",
                value, debug_check_fast_decimal_next);
            static char __xdata actual[6], expected[6];
            actual[5] = 0;
            expected[5] = 0;
            do
            {
                sprintf(expected, "%05u", value);
                uint16_5digit_fast(value, actual);
                if(memcmp(actual, expected, 5)) {
                    DEBUG("Error at %04X: actual %s, expected %s\n", value,
                        actual, expected);
                }
                ++value;
            }
            while(value != debug_check_fast_decimal_next);
            DEBUG("Finished checking fast decimal formatting\n");
            return true;
        }
    case DebugLogDebugCmdCheckFastHexadecimal:
        {
            uint16_t value = 0;
            DEBUG("Check fast hexadecimal rendering...\n",
                value, debug_check_fast_decimal_next);
            static char __xdata actual[5], expected[5];
            actual[4] = 0;
            expected[4] = 0;
            do
            {
                sprintf(expected, "%04X", value);
                uint16_hex_fast(value, actual);
                if(memcmp(actual, expected, 4)) {
                    DEBUG("Error at %04X: actual %s, expected %s\n", value,
                        actual, expected);
                }
                ++value;
            }
            while(value);
            DEBUG("Finished checking fast hexadecimal formatting\n");
            return true;
        }
    default:
        return false;
    }
}
