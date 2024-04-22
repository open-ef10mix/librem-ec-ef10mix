// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_DEBUG_CMD_H
#define _BOARD_DEBUG_CMD_H

#include <stdbool.h>
#include <stdint.h>

// Trigger a debug command from an SMFI debug command.  See the implementation
// for details about debug commands.
//
// debug_version is a compatible version indicator used to ensure that if debug
// commands change over time, an incompatible ectool doesn't invoke unexpected
// commands.  If it does not match the expected version, the command is
// rejected.
//
// component and cmd identify the debug command to invoke.
bool debug_cmd(uint8_t debug_version, uint8_t component, uint8_t cmd);

#endif // _BOARD_DEBUG_CMD_H
