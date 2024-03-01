// SPDX-License-Identifier: GPL-3.0-only

#ifndef _COMMON_USB_PD_H
#define _COMMON_USB_PD_H

#include <stdint.h>

// Mask for the 'length' lowest bits of an integer.  'length' can be 0-15.
// E.g. LSB_MASK(2) = 0x03; LSB_MASK(8) = 0xFF.
#define LSB_MASK(length) ((2 << (length)) - 1)

// Get a bit field at position 'offset' and width 'length' from an integer.
// 'offset' must be less than the width of 'value' in bits (and >=0).
// 'length' can be 0-15.
#define UINT_FIELD(value, offset, length) (((value) >> offset) & LSB_MASK(length))

// USB Power Delivery object fields.  Refer to the USB PD specification,
// section 6.4, "Data Message".
//
// Voltage/current/power fields, and many of the other fields, are the same for
// source and sink PDOs.  A few fields differ between source and sink.

// Power Data Object - Table 6.7.  The top two bits indicate the type of PDO,
// the remaining bits have different meaning for each PDO type.
#define USB_PDO_TYPE(pdo) UINT_FIELD(pdo, 30, 2)
#define USB_PDO_TYPE_FIXED 0b00
#define USB_PDO_TYPE_BATTERY 0b01
#define USB_PDO_TYPE_VARIABLE 0b10
#define USB_PDO_TYPE_AUGMENTED 0b11

// Fixed Supply PDO - Table 6.9 (Source), Table 6.17 (Sink)
// Bits 23-29 are meaningful for vSafe5V only.
#define USB_FSPDO_DR_POWER(pdo) UINT_FIELD(pdo, 29, 1) // Dual-Role Power
// Bit 28 differs between source and sink.
#define USB_FSPDO_SRC_USBSUSP(pdo) UINT_FIELD(pdo, 28, 1) // USB Suspend Supported
#define USB_FSPDO_SNK_HIGHERCAP(pdo) UINT_FIELD(pdo, 28, 1) // Higher Capability
#define USB_FSPDO_UNCONST(pdo) UINT_FIELD(pdo, 27, 1) // Unconstrained Power
#define USB_FSPDO_USBCOMM(pdo) UINT_FIELD(pdo, 26, 1) // USB Communications Capable
#define USB_FSPDO_DRDATA(pdo) UINT_FIELD(pdo, 25, 1) // Dual-Role Data
// Bits 23-24 differ between source and sink.
#define USB_FSPDO_SRC_UNCHEXT(pdo) UINT_FIELD(pdo, 24, 1) // Unchunked Extended Messages Supported
#define USB_FSPDO_SRC_EPRMODE(pdo) UINT_FIELD(pdo, 23, 1) // EPR Mode Capable
#define USB_FSPDO_SNK_FASTSWAP(pdo) UINT_FIELD(pdo, 23, 2) // Fast Role Swap required USB Type-C current
// Bit 22 is reserved
// Bits 20-21 are reserved for sink
#define USB_FSPDO_SRC_PEAKCURR(pdo) UINT_FIELD(pdo, 20, 2) // Peak Current Capability
#define USB_FSPDO_VOLT_50mV(pdo) UINT_FIELD(pdo, 10, 10) // Voltage in 50mV units
#define USB_FSPDO_MAXCURR_10mA(pdo) UINT_FIELD(pdo, 0, 10) // Maximum Current in 10mA units

// Variable Supply (non-Battery) PDO - Table 6.11 (Source), Table 6.18 (Sink)
#define USB_VSPDO_MAXVOLT_50mV(pdo) UINT_FIELD(pdo, 20, 10) // Maximum Voltage in 50mV units
#define USB_VSPDO_MINVOLT_50mV(pdo) UINT_FIELD(pdo, 10, 10) // Minimum Voltage in 50mV units
#define USB_VSPDO_MAXCURR_10mA(pdo) UINT_FIELD(pdo, 0, 10) // Maximum Current in 10mA units

// Battery Supply PDO - Table 6.12 (Source), Table 6.19 (Sink)
#define USB_BSPDO_MAXVOLT_50mV(pdo) UINT_FIELD(pdo, 20, 10) // Maximum Voltage in 50mV units
#define USB_BSPDO_MINVOLT_50mV(pdo) UINT_FIELD(pdo, 10, 10) // Minimum Voltage in 50mV units
#define USB_BSPDO_MAXPOW_250mW(pdo) UINT_FIELD(pdo, 0, 10) // Maximum Allowable Power in 250mW units

// Augmented Power Data Object - Table 6.8
#define USB_APDO_SUBTYPE(pdo) UINT_FIELD(pdo, 29, 2)
#define USB_APDO_SUBTYPE_SPRPPS 0b00 // SPR Programmable Power Supply
#define USB_APDO_SUBTYPE_EPRAVS 0b01 // EPR Adjustable Voltage Supply
#define USB_APDO_SUBTYPE_SPRAVS 0b10 // SPR Adjustable Voltage Supply
// 0b11 is reserved

// SPR Programmable Power Supply APDO - Table 6.13 (Source).  This type is not
// used for sinks.
#define USB_APDO_SPRPPS_PPSPOWLIMITED(pdo) UINT_FIELD(pdo, 27, 1) // PPS Power Limited
// Bits 25-26 are reserved
#define USB_APDO_SPRPPS_MAXVOLT_100mV(pdo) UINT_FIELD(pdo, 17, 8) // Maximum Voltage in 100mV increments
// Bit 16 is reserved
#define USB_APDO_SPRPPS_MINVOLT_100mV(pdo) UINT_FIELD(pdo, 8, 8) // Minimum Voltage in 100mV increments
// Bit 7 is reserved
#define USB_APDO_SPRPPS_MAXCURR_50mA(pdo) UINT_FIELD(pdo, 0, 7) // Maximum Current in 50mA increments

// EPR Adjustable Voltage Supply APDO - Table 6.14 (Source), Table 6.21 (Sink)
// Bits 26-27 are reserved for sink
#define USB_APDO_EPRAVS_SRC_PEAKCURR(pdo) UINT_FIELD(pdo, 26, 2) // Peak Current
#define USB_APDO_EPRAVS_MAXVOLT_100mV(pdo) UINT_FIELD(pdo, 17, 8) // Maximum Voltage in 100mV increments
// Bit 16 is reserved
#define USB_APDO_EPRAVS_MINVOLT_100mV(pdo) UINT_FIELD(pdo, 8, 8) // Minimum Voltage in 100mV increments
#define USB_APDO_EPRAVS_PDP_1W(pdo) UINT_FIELD(0, 8) // PDP in 1W increments

// SPR Adjustable Voltage Supply APDO - Table 6.16 (Source).  This type is not
// used for sinks.
#define USB_APDO_SPRAVS_PEAKCURR(pdo) UINT_FIELD(pdo, 26, 2) // Peak Current
// Bits 20-25 are reserved
#define USB_APDO_SPRAVS_9V15VMAXCURR_10mA UINT_FIELD(pdo, 10, 10) // For 9V - 15V range: Maximum Current
    // in 10mA units equal to the Maximum Current field of the 15V Fixed Source PDO
#define USB_APDO_SPRAVS_15V20VMAXCURR_10mA UINT_FIELD(pdo, 0, 10) // For 15V - 20V range: Maximum Current
    // in 10mA units equal to the Maximum Current field of the 20V Fixed Source PDO, set to 0 if the Maximum
    // voltage in the SPR AVS range is 15V.

// Request Data Object.  Unlike PDO, the RDO does not have a type field.
// Instead, it has an object position field referring to a PDO from the source's
// capabilities message.  The RDO type corresponds to the type of that PDO.
// The fields are defined in Table 6.22 - Table 6.27.
#define USB_RDO_OBJPOS(rdo) UINT_FIELD(rdo, 28, 4)
// The GiveBack flag is common to the "Fixed and Variable Request Data Object"
// and the "Battery Request Data Object".  Bit 27 is reserved for the other RDOs.
#define USB_RDO_GIVEBACK(rdo) UINT_FIELD(rdo, 27, 1) // GiveBack flag
// These fields are common to all RDOs.
#define USB_RDO_CAPMISMATCH(rdo) UINT_FIELD(rdo, 26, 1) // Capability Mismatch
#define USB_RDO_USBCOMM(rdo) UINT_FIELD(rdo, 25, 1) // USB Communications Capable
#define USB_RDO_NOUSBSUSP(rdo) UINT_FIELD(rdo, 24, 1) // No USB Suspend
#define USB_RDO_UNCHEXT(rdo) UINT_FIELD(rdo, 23, 1) // Unchunked Extended Messages Supported
#define USB_RDO_EPRCAP(rdo) UINT_FIELD(rdo, 22, 1) // EPR Mode Capable

// Fixed and Variable Request Data Object - Table 6.22 / 6.23
// Bits 20-21 are reserved
#define USB_FVRDO_OPERCURR_10mA(rdo) UINT_FIELD(rdo, 10, 10) // Operating current in 10mA units
// Bits 0-9 have different meaning depending on the GiveBack flag (maximum or minimum)
#define USB_FVRDO_NOGIVEBACK_MAXOPERCURR_10mA(rdo) UINT_FIELD(rdo, 0, 10) // Maximum Operating Current in 10mA units
#define USB_FVRDO_GIVEBACK_MINOPERCURR_10mA(rdo) UINT_FIELD(rdo, 0, 10) // Minimum Operating Current in 10mA units

// Battery Request Data Object - Table 6.24 / 6.25
// Bits 20-21 are reserved
#define USB_BRDO_OPERPOW_250mW(rdo) UINT_FIELD(rdo, 10, 10) // Operating Power in 250mW units
// Bits 0-9 have different meaning depending on the GiveBack flag (maximum or minimum)
#define USB_BRDO_NOGIVEBACK_MAXOPERPOW_250mW UINT_FIELD(rdo, 0, 10) // Maximum Operating Power in 250mW units
#define USB_BRDO_GIVEBACK_MINOPERPOW_250mW UINT_FIELD(rdo, 0, 10) // Minimum Operating Power in 250mW units

// PPS Request Data Object - Table 6.26
// Bit 21 is reserved
#define USB_PPSRDO_OUTVOLT_20mV(rdo) UINT_FIELD(rdo, 9, 12) // Output Voltage in 20mV units
// Bits 7-8 are reserved
#define USB_PPSRDO_OPERCURR_50mA(rdo) UINT_FIELD(rdo, 0, 7) // Operating Current 50mA units

// AVS Request Data Object - Table 6.27
// Bit 21 is reserved
#define USB_AVSRDO_OUTVOLT_25mV(rdo) UINT_FIELD(rdo, 9, 12) // Output Voltage in 25mV units, the least two
    // significant bits Shall be set to zero making the effective voltage step size 100mV
// Bits 7-8 are reserved
#define USB_AVSRDO_OPERCURR_50mA(rdo) UINT_FIELD(rdo, 0, 7) // Operating Current 50mA units

// Get the minimum guaranteed power for a USB-PD contract, consisting of a PDO
// and RDO, in watts.  The sink can always consume this amount of power.
// * PeakCurrent is ignored.
// * Variable power supplies consider the minimum voltage (more power is
//   available if the voltage is higher in the range, but is not guaranteed)
// * GiveBack is ignored.  If the sink set the GiveBack flag, the minimum is the
//   guaranteed power, so we could respond to GotoMin without actually changing
//   anything.
// * 5% tolerances are applied as relevant in the USB-PD spec (e.g. a "20V 5A"
//   fixed supply could drop as low as 19V, so only 95W are guaranteed).
//
// If the value can't be determined, the result is 0.  The maximum returned
// power is 100 W.  The result is a signed int8_t because 0-100 fits in a signed
// range.  Typically the caller will want to subtract a few watts for various
// loads and check for underflow, so signed int8_t is suitable.
int8_t usb_pd_contract_guaranteed_power_W(uint32_t pdo, uint32_t rdo);

#endif // _COMMON_USB_PD_H
