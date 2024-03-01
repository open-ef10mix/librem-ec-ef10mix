// SPDX-License-Identifier: GPL-3.0-only

#ifndef _COMMON_CYP_BCRHPI_H
#define _COMMON_CYP_BCRHPI_H

// Enable for boards using this with CFLAGS+=-DCYP_BCRHPI=1 in board.mk
#if CYP_BCRHPI

#include <stdint.h>
#include <stdbool.h>
#include <ec/i2c.h>

#define CYP_BCRHPI_PORT_1 1
#define CYP_BCRHPI_PORT_2 2

// INTR# input GPIO.  The board must define this.
extern struct Gpio __code CYP_BCRHPI_INTR_N;

// Init - board should call this with the appropriate I2C interface
void cyp_bcrhpi_init(struct I2C *i2c);
// Fast event - board should call this with the appropriate I2C interface.
// Returns true if any events occurred, board should re-check available power
// in that case.
bool cyp_bcrhpi_event(struct I2C *i2c);
// Get the current available PD power on each port.  The result is -1 for any
// port that isn't currently a sink.  For sink ports, the result is 0-100 W.  A
// result of 0 W may mean the port is a sink, but we cannot determine the
// available power.
void cyp_bcrhpi_current_port_sink_watts(int8_t *p1_watts, int8_t *p2_watts);

#endif  // CYP_BCRHPI
#endif  // _COMMON_CYP_BCRHPI_H
