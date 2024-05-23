// SPDX-License-Identifier: GPL-3.0-only

#ifndef _FLASH_FLASH_LAYOUT_H
#define _FLASH_FLASH_LAYOUT_H

// Some large (but infrequently-changed) data is stored in flash.  Boards may
// have one or both of:
// * e-flash: SPI flash embedded in the EC itself (typically 128 KB, 1K sectors)
// * backup flash: external SPI flash chip (typically 1 MB, 1K sectors)
//
// The default is to store data in e-flash.  Boards lacking e-flash can define
// FLASH_RUNTIME_DATA_IN_BACKUP=1 to store data in backup flash instead.
//
// Since only two things use flash data currently (keymap, field log), the
// allocation is relatively simple - sectors are allocated from the end of
// flash, and generally only 1K of a sector is used even if the sector is
// larger.  Use DATA_FLASH_ADDRESS_FROM_END() to get the address of the
// Nth-to-last flash sector.

#ifndef FLASH_RUNTIME_DATA_IN_BACKUP
#define FLASH_RUNTIME_DATA_IN_BACKUP 0 // default is e-flash
#endif

// 'DATA_FLASH' refers to the flash chip being used for runtime data, either
// e-flash or backup.
#if FLASH_RUNTIME_DATA_IN_BACKUP
// Backup flash has 4K sectors
#define DATA_FLASH_SECTOR_SIZE 4096
// Backup flash is 1 MB
#define DATA_FLASH_SIZE 0x100000
#else
// e-flash has 1K sectors
#define DATA_FLASH_SECTOR_SIZE 1024
// e-flash is 128 KB
#define DATA_FLASH_SIZE 0x20000
#endif

// Get the address of the Nth-to-last data flash sector.  (1 is the last sector,
// 2 the second-to-last, etc.)
#define DATA_FLASH_ADDRESS_FROM_END(sector_from_end) \
    (DATA_FLASH_SIZE - (sector_from_end)*DATA_FLASH_SECTOR_SIZE)

#endif // _FLASH_FLASH_LAYOUT_H
