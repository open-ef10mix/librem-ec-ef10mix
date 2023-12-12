// SPDX-License-Identifier: GPL-3.0-only

#include <stdio.h>

#include <board/smfi.h>
#include <common/macro.h>

#ifdef SERIAL_DEBUGGER
    #include <mcs51/8051.h>
#endif

#ifdef I2C_DEBUGGER
    #include <ec/i2c.h>
#endif

#ifdef PARALLEL_DEBUG
    #include <board/parallel.h>
#endif // PARALLEL_DEBUG

#ifdef I2C_DEBUGGER
uint8_t __xdata i2cDbgCount = 0;
uint8_t __xdata i2cDbgBuf[16];

static void i2c_debug_flush()
{
    if(!i2cDbgCount)
        return;

    i2c_send(&I2C_DEBUG_BUS, I2C_DEBUGGER, i2cDbgBuf, i2cDbgCount);

    i2cDbgCount = 0;
}

static void i2c_debug_putchar(unsigned char c)
{
    i2cDbgBuf[i2cDbgCount] = c;
    ++i2cDbgCount;

    if(i2cDbgCount == ARRAY_SIZE(i2cDbgBuf) || c == '\n')
        i2c_debug_flush();
}
#endif

int putchar(int c) {
    unsigned char byte = (unsigned char)c;

    smfi_debug(byte);

#ifdef SERIAL_DEBUGGER
    SBUF = byte;
#endif

#ifdef I2C_DEBUGGER
    i2c_debug_putchar(byte);
#endif

#ifdef PARALLEL_DEBUG
    if (parallel_debug) {
        parallel_write(&byte, 1);
    }
#endif // PARALLEL_DEBUG

    return (int)byte;
}
