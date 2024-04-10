// SPDX-License-Identifier: GPL-3.0-only

#include <common/debug.h>
#include <board/usb_pd.h>

// Dump the PDO/RDO with a label
static void usb_pd_dump_contract(const char *label, uint32_t pdo, uint32_t rdo) {
    // These are unreferenced when TRACE level tracing is not active
    label;
    pdo;
    rdo;
    TRACE("USB PD: %s - PDO: %04X%04X - RDO: %04X%04X\n", label,
        (unsigned)(pdo >> 16), (unsigned)pdo, (unsigned)(rdo >> 16),
        (unsigned)rdo);
}

// Subtract 5% tolerance from the value given, to get its lower bound.
static uint16_t usb_pd_5p_tolerance_low(uint16_t value) {
    value -= (value / 20);
    return value;
}

// Given a voltage value, current value, and the divisor to convert their
// product to watts, return the power in watts.
//
// The maximum power returned is 100 W.  (No boards support voltages above 20 V,
// so the input should never be higher.)
//
// E.g. if the voltage is in 100mV units and current is in 10mA units, their
// product is in 1mW units, so divide by 1000 to get watts.
static int8_t usb_pd_volt_curr_power_W(uint16_t voltage, uint16_t current,
    uint16_t divisor)
{
    uint32_t power = (uint32_t)voltage * current;
    power /= divisor;
    // While power shouldn't exceed 100 W (devices only support up to 20 V
    // input), check for robustness.
    if(power > 100)
        return 100;
    return (int8_t)power;
}

static int8_t usb_pd_apdo_sprpps_contract_guaranteed_power_W(uint32_t pdo,
    uint32_t rdo) {
    if(USB_APDO_SPRPPS_PPSPOWLIMITED(pdo)) {
        // PPS Power Limited sources are limited in total power by the device
        // PDP.  We have no way to get the device PDP, so we don't know how much
        // power we can actually draw.
        //
        // It's probably unlikely that we'll get one of these since we are
        // asking for 20 V, we will most likely get a fixed supply instead.
        return 0;
    }

    // 20mV * 50mA = 1mW units, divide by 1000
    uint16_t voltage = usb_pd_5p_tolerance_low(USB_FSPDO_VOLT_50mV(pdo));
    return usb_pd_volt_curr_power_W(voltage, USB_FVRDO_OPERCURR_10mA(rdo), 1000);
}

static int8_t usb_pd_brdo_guaranteed_power_W(uint32_t rdo) {
    // 250 mW -> W; 10 bits to 8.
    uint8_t power = (uint8_t)(USB_BRDO_OPERPOW_250mW(rdo) / 4);
    if (power > 100)
        return 100;
    return power;
}

int8_t usb_pd_contract_guaranteed_power_W(uint32_t pdo, uint32_t rdo) {
    uint16_t voltage;
    switch(USB_PDO_TYPE(pdo))
    {
    default:
        return 0;
    case USB_PDO_TYPE_FIXED:
        usb_pd_dump_contract("Fixed", pdo, rdo);
        // 50mV * 10mA = 500uW units, divide by 2000
        voltage = usb_pd_5p_tolerance_low(USB_FSPDO_VOLT_50mV(pdo));
        return usb_pd_volt_curr_power_W(voltage, USB_FVRDO_OPERCURR_10mA(rdo), 2000);
    case USB_PDO_TYPE_BATTERY:
        usb_pd_dump_contract("Battery", pdo, rdo);
        return usb_pd_brdo_guaranteed_power_W(rdo);
    case USB_PDO_TYPE_VARIABLE:
        usb_pd_dump_contract("Variable", pdo, rdo);
        // There is no 5% tolerance for a variable supply
        // 50mV * 10mA = 500uW units, divide by 2000
        return usb_pd_volt_curr_power_W(USB_VSPDO_MINVOLT_50mV(pdo),
            USB_FVRDO_OPERCURR_10mA(rdo), 2000);
    case USB_PDO_TYPE_AUGMENTED:
        break;  // Below
    }

    // Augmented PDO
    switch(USB_APDO_SUBTYPE(pdo))
    {
    default:
        usb_pd_dump_contract("Unknown", pdo, rdo);
        return 0;
    case USB_APDO_SUBTYPE_SPRPPS:
        usb_pd_dump_contract("Aug. SPR-PPS", pdo, rdo);
        return usb_pd_apdo_sprpps_contract_guaranteed_power_W(pdo, rdo);
    case USB_APDO_SUBTYPE_EPRAVS:
    case USB_APDO_SUBTYPE_SPRAVS:
        usb_pd_dump_contract("Aug. AVS", pdo, rdo);
        // 25mV * 50mA = 1.25mW units, divide by 800
        voltage = usb_pd_5p_tolerance_low(USB_AVSRDO_OUTVOLT_25mV(pdo));
        return usb_pd_volt_curr_power_W(voltage, USB_AVSRDO_OPERCURR_50mA(rdo), 800);
    }
}
