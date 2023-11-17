// SPDX-License-Identifier: GPL-3.0-only

#ifndef _EC_WDT_H
#define _EC_WDT_H

volatile __sfr __at(0x008e) CKCON;
#define WDTCNT17	(0x00 << 6) // ~14ms
#define WDTCNT20	(0x01 << 6) // ~114ms
#define WDTCNT23	(0x02 << 6) // ~810ms
#define WDTCNT26	(0x03 << 6) // ~7294ms

volatile __sfr __at(0x00d8) WDTCON;
#define WDTRST		(1 << 0)
#define WDTEN		(1 << 1)

/*
 * wdt_init() will setuo the watchdog but not enable it yet
 * timeout:
 * 0 = ~14ms
 * 1 = ~114ms
 * 2 = ~810ms
 * 3 = ~7294ms
 */
void wdt_init(uint8_t timeout);
/* convenience definitions for timeouts */
#define WDT_TMO_17B	(0x00)
#define WDT_TMO_20B	(0x01)
#define WDT_TMO_23B	(0x02)
#define WDT_TMO_26B	(0x03)

/* wdt_enable() enables the watchdog,
   should call wdt_init() first */
void wdt_enable(void);

/* wdt_disable() resets and disables the watchdog */
void wdt_disable(void);

/* wdt_trigger() triggers / resets the watchdog,
   must be called before timeout expires or the EC will reset itself */
void wdt_trigger(void);

#endif
