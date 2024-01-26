// SPDX-License-Identifier: GPL-3.0-only

#include <ec/espi.h>

// The 8th byte contains flags, configure by defining the relevant SIGNATURE_
// macros in the board's board.mk.

// Bit 7: 0 == enable PWM blink during hardware initiated mirror
#ifdef SIGNATURE_ENABLE_MIRROR_PWM
#define S8B7 0
#else
#define S8B7 1
#endif

// Bit 6: when not using crystal-free mode, suspend switching from internal to
// external clock, so execution begins with internal clock.  Crystal-free mode
// is always enabled, so there's no config for this.
#define S8B6 0

// Bit 5: 0 == enable FSPI interface and compare e-flash to SPI at startup
//
// Define SIGNATURE_MIRROR_CHECK_KB to a value 2-128 to control the amount of flash
// checked at startup.  0 or undefined disables hardware mirror.
//
// If the configured range differs, SPI is mirrored to e-flash before execution
// begins.
#if defined(SIGNATURE_MIRROR_CHECK_KB) && (SIGNATURE_MIRROR_CHECK_KB) > 0
#define S8B5 0
// The 14th byte specifies the bits 16:10 of check end address.  Bits 9:0 are
// always 0x3FF, so specifying 1 checks the first 2 KB from 0x000-0x7FF, etc.
// Value 0 is a special case meaning no mirror, so the minimum mirror size is 2.
#define SIG_14TH ((SIGNATURE_MIRROR_CHECK_KB)-1)
#else
#define S8B5 1
#define SIG_14TH 0xAA
#endif

// Bit 4: Crystal-free mode.  Practically all boards do this, so it's always
// enabled, no config.
#define S8B4 1

// Bit 3: Explicit signature format including code base address
// This changes more of the signature and requires embedding the start address
// in it, so it's not supported right now.
#define S8B3 0

// Bit 2: 0 == Check CRC-16 after mirror and halt if corrupt.  Bytes 11/12
// contain the CRC, excluding the signature itself.
// This changes more bytes in the signature as well, so it's also not supported
// right now.
#define S8B2 1

// Bit 1: Not used, must be 0
#define S8B1 0

// Bit 0: If PWM blinking during hardware mirror is enabled, choose whether to
// blink PWM0 (value 0) or PWM1 (value 1).  Default is PWM0, define
// SIGNATURE_MIRROR_BLINK_PWM1 to choose PWM1 instead.
#ifdef SIGNATURE_MIRROR_BLINK_PWM1
#define S8B0 1
#else
#define S8B0 0
#endif

#define SIG_8TH_BITS2(b7, b6, b5, b4, b3, b2, b1, b0) (0b##b7##b6##b5##b4##b3##b2##b1##b0)
#define SIG_8TH_BITS(b7, b6, b5, b4, b3, b2, b1, b0) SIG_8TH_BITS2(b7, b6, b5, b4, b3, b2, b1, b0)
#define SIG_8TH SIG_8TH_BITS(S8B7, S8B6, S8B5, S8B4, S8B3, S8B2, S8B1, S8B0)

#if EC_ESPI
#define SIG_7TH 0xA4
#else
#define SIG_7TH 0xA5
#endif

static __code char __at(0x40) SIGNATURE[32] = {
    0xA5, 0xA5, 0xA5, 0xA5, 0xA5, 0xA5, SIG_7TH, SIG_8TH,
    0x85, 0x12, 0x5A, 0x5A, 0xAA, SIG_14TH, 0x55, 0x55,

    0x49, 0x54, 0x45, 0x20, 0x54, 0x65, 0x63, 0x68,
    0x2E, 0x20, 0x49, 0x6E, 0x63, 0x2E, 0x20, 0x20
};
