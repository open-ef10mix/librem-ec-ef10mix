// SPDX-License-Identifier: GPL-3.0-only

#ifndef _FLASH_FLASH_LAYOUT_H
#define _FLASH_FLASH_LAYOUT_H

#include "features.h"

// Some large (but infrequently-changed) data is stored in flash.
//
// All of our boards have backup flash.  Some (but not all) also have e-flash.
// We always place settings in backup flash:
// * It's easy to replace in case the flash wears out.  (We design for 10 year
//   lifetime even under aggressive circumstances, but in case a bug or
//   pathological behavior wears it out anyway, replacing SPI flash is a good
//   solution.)
// * We can always rely on 4K sector erase, rather than adapting between 4K in
//   backup and 1K in e-flash.
// * In principle, devices executing from e-flash could do backup flash writes
//   asynchronously, in the future.
//
// We only store a few things in flash data, so we allocate a separate 4K flash
// sector to each purpose - persistent settings (if applicable), keymap, and
// field log.
//
// Use DATA_FLASH_ADDRESS_FROM_END() to get the address of the Nth-to-last flash
// sector.

// Backup flash has 4K sectors
#define DATA_FLASH_SECTOR_SIZE 4096
// Backup flash is 1 MB by default
#ifndef DATA_FLASH_SIZE
#define DATA_FLASH_SIZE 0x100000
#endif

// Get the address of the Nth-to-last data flash sector.  (1 is the last sector,
// 2 the second-to-last, etc.)
#define DATA_FLASH_ADDRESS_FROM_END(sector_from_end) \
    (DATA_FLASH_SIZE - (sector_from_end)*DATA_FLASH_SECTOR_SIZE)

// Flash data storage sector addresses
#define KEYMAP_FLASH_ADDRESS DATA_FLASH_ADDRESS_FROM_END(1)
#define FIELD_LOG_FLASH_ADDRESS DATA_FLASH_ADDRESS_FROM_END(2)
#if LACK_RTC_WELL_BATTERY
#define BRAM_FLASH_ADDRESS DATA_FLASH_ADDRESS_FROM_END(3)
#endif

#endif // _FLASH_FLASH_LAYOUT_H
