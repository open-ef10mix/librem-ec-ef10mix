// SPDX-License-Identifier: GPL-3.0-only

#ifndef _EF10MIX_GPIO_H
#define _EF10MIX_GPIO_H

#include <board/gpio.h>

extern struct Gpio __code CORE_PWROK;
extern struct Gpio __code PWR_KEEP;
extern struct Gpio __code CELL_STRAP;
extern struct Gpio __code EC_PROCHOT;
extern struct Gpio __code LED_PWR;
extern struct Gpio __code LED_BAT_CHG;
extern struct Gpio __code LED_BAT_OK;
extern struct Gpio __code LAN_PWR_ON;
extern struct Gpio __code PMU_BATLOW_N_EC;
extern struct Gpio __code V5_ON;
extern struct Gpio __code V3P3_ON;
extern struct Gpio __code V1P8_ON;
extern struct Gpio __code V1P35_ON;
extern struct Gpio __code V1P0_ON;
extern struct Gpio __code V5S_ON;
extern struct Gpio __code V3P3S_ON;
extern struct Gpio __code V1P8S_ON;
extern struct Gpio __code V1P5S_ON;
extern struct Gpio __code V1P35S_ON;
extern struct Gpio __code V1P05S_ON;
extern struct Gpio __code V1P0S_ON;
extern struct Gpio __code CORE_VCC_VNN_ON;
extern struct Gpio __code G_SENSOR_INT;

#endif
