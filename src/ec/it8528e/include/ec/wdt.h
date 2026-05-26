// SPDX-License-Identifier: GPL-3.0-only

#ifndef _EC_WDT_H
#define _EC_WDT_H

/*
 * Set up the watchdog timer and start it.  The EC configures an interval of
 * 7-10 seconds, depending on how the EC implements this timer.
 *
 * IT8528E uses a 7.294 second watchdog timer.
 */
void wdt_start();

/* Reset and disable the watchdog timer */
void wdt_disable(void);

/* Reset the watchdog timer.  Call this periodically when servicing events.  If
 * it's not called before the watchdog interval elapses, the EC will reset.
 *
 * Don't call it when busy doing work - it's the watchdog timer's purpose to
 * reset the EC if it gets stuck in some way that's unable to process events.
 * If you have work to do that takes longer than the watchdog interval, you must
 * break it up into smaller pieces.
 */
void wdt_trigger(void);

#endif
