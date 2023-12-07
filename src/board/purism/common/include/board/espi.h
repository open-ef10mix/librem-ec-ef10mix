// SPDX-License-Identifier: GPL-3.0-only

#ifndef _BOARD_ESPI_H
#define _BOARD_ESPI_H

#include <ec/espi.h>

#if EC_ESPI
void espi_event(void);
#endif

#endif
