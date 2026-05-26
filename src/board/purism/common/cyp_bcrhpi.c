// SPDX-License-Identifier: GPL-3.0-only

#include <board/cyp_bcrhpi.h>

#include <arch/delay.h>
#include <board/usb_pd.h>
#include <common/debug.h>
#include <ec/gpio.h>

#if CYP_BCRHPI

// Cypress BCR Host Processor Interface host implementation
// https://www.infineon.com/cms/en/product/gated-document/ez-pd-bcr-host-processor-interface-specification-8ac78c8c7d0d8da4017d0f8c4313766b/

// I2C address (7-bit)
#define CYP_BCRHPI_ADDRESS 0x08
// Device registers.  Use port 0 to read these; the top 4 bits are 0.
#define CYP_BCRHPI_DEV_INTERRUPT 0x006
#define CYP_BCRHPI_DEV_RESPONSE 0x07E
// Per-port registers.  This is the low 12 bits of the 16-bit address, the port
// index (1 or 2) goes in the top 4 bits.
#define CYP_BCRHPI_PORT_PD_STATUS 0x008
#define CYP_BCRHPI_PORT_CURRENT_PDO 0x010
#define CYP_BCRHPI_PORT_CURRENT_RDO 0x014
#define CYP_BCRHPI_PORT_EVENT_MASK 0x024
#define CYP_BCRHPI_PORT_EVENT_STATUS 0x044
#define CYP_BCRHPI_PORT_PD_RESPONSE 0x400

// INTERRUPT bits.  These can be asserted at the same time if more than one type
// of interrupt occurs, but multiple interrupts of the same type are queued
// until serviced.
#define CYP_BCRHPI_INTERRUPT_DEVICE (1<<0)
#define CYP_BCRHPI_INTERRUPT_PORT_1 (1<<1)
#define CYP_BCRHPI_INTERRUPT_PORT_2 (1<<2)

// PD_STATUS bits used
#define CYP_BCRHPI_PD_STATUS_SOURCE (1<<8) // 1=source, 0=sink
#define CYP_BCRHPI_PD_STATUS_HAS_CONTRACT (1<<10) // Have PD contract, other bits valid

int8_t port_1_sink_watts = -1;
int8_t port_2_sink_watts = -1;

// Read a register.  Cypress BCR HPI uses 16-bit register indices.
static int cyp_bcrhpi_read(struct I2C *i2c, uint16_t reg, uint8_t *data, int length) {
    int res = i2c_start(i2c, CYP_BCRHPI_ADDRESS, false);
    if (res < 0)
        return res;

    res = i2c_write(i2c, &reg, 2);
    if (res < 0)
        return res;

    res = i2c_start(i2c, CYP_BCRHPI_ADDRESS, true);
    if (res < 0)
        return res;

    res = i2c_read(i2c, data, length);
    if (res < 0)
        return res;

    i2c_stop(i2c);
    return res;
}

static bool cyp_bcrhpi_get_8(struct I2C *i2c, uint8_t port, uint8_t reg, uint8_t *value) {
    return cyp_bcrhpi_read(i2c, (port << 12) | reg, value, 1) == 1;
}

static bool cyp_bcrhpi_get_16(struct I2C *i2c, uint8_t port, uint8_t reg, uint16_t *value) {
    return cyp_bcrhpi_read(i2c, (port << 12) | reg, value, 2) == 2;
}

static bool cyp_bcrhpi_get_32(struct I2C *i2c, uint8_t port, uint8_t reg, uint32_t *value) {
    return cyp_bcrhpi_read(i2c, (port << 12) | reg, value, 4) == 4;
}

// Write a register.
static int cyp_bcrhpi_write(struct I2C *i2c, uint16_t reg, uint8_t *data, int length) {
    int res = i2c_start(i2c, CYP_BCRHPI_ADDRESS, false);
    if (res < 0)
        return res;

    res = i2c_write(i2c, &reg, 2);
    if (res < 0)
        return res;

    res = i2c_write(i2c, data, length);
    if (res < 0)
        return res;

    i2c_stop(i2c);
    return res;
}

static bool cyp_bcrhpi_put_8(struct I2C *i2c, uint8_t port, uint8_t reg, uint8_t value) {
    return cyp_bcrhpi_write(i2c, (port << 12) | reg, &value, 1) == 1;
}

static bool cyp_bcrhpi_put_16(struct I2C *i2c, uint8_t port, uint8_t reg, uint16_t value) {
    return cyp_bcrhpi_write(i2c, (port << 12) | reg, &value, 2) == 2;
}

static bool cyp_bcrhpi_put_32(struct I2C *i2c, uint8_t port, uint8_t reg, uint32_t value) {
    return cyp_bcrhpi_write(i2c, (port << 12) | reg, &value, 4) == 4;
}

// Get the pending interrupt types from the PD controller and clear them.
// (There could be more interrupts of the same type queued, INTR# might not
// deassert.)
//
// The values of DEV_RESPONSE/PD_RESPONSE and the data buffer are discarded,
// they would have to be read before clearing the interrupt.  Librem EC just
// needs to know when any event has occurred on either port to re-check the PD
// contracts.
static uint8_t cyp_bcrhpi_get_interrupts(struct I2C *i2c) {
    uint8_t interrupt = 0;

    if(!cyp_bcrhpi_get_8(i2c, 0, CYP_BCRHPI_DEV_INTERRUPT, &interrupt)) {
        ERROR("CYP BCRHPI: Can't read INTERRUPT\n");
        return 0;
    }

    if (!interrupt)
        return 0;   // No interrupts

    TRACE("CYP BCRHPI: INTERRUPT = %02X\n", interrupt);

    // Clear the interrupts
    if (!cyp_bcrhpi_put_8(i2c, 0, CYP_BCRHPI_DEV_INTERRUPT, interrupt)) {
        ERROR("CYP BCRHPI: unable to clear INTERRUPT type %02X\n", interrupt);
        // Still return the interrupts, it's OK for Librem EC if we service
        // the same interrupt more than once, and we'll try to clear it again
    }

    // Return the serviced interrupt type
    return interrupt;
}

// Enable interrupts for all events on a given PD port.
static void cyp_bcrhpi_port_enable_events(struct I2C *i2c, uint8_t port) {
    DEBUG("CYP BCRHPI (p%u): Enabling event interrupts\n", port);
    if(!cyp_bcrhpi_put_32(i2c, port, CYP_BCRHPI_PORT_EVENT_MASK, 0xFFFFFFFF)) {
        ERROR("CYP BCRHPI (p%u): Can't set event mask\n", port);
        return;
    }

    // The spec says that a write to EVENT_MASK results in a DEV_RESPONSE, but
    // it doesn't seem to actually do that.  There's no response, but it does
    // enable interrupts.
}

void cyp_bcrhpi_init(struct I2C *i2c) {
    // Clear all pending interrupts
    while(cyp_bcrhpi_get_interrupts(i2c));

    // Enable interrupts for all events for both ports
    cyp_bcrhpi_port_enable_events(i2c, CYP_BCRHPI_PORT_1);
    cyp_bcrhpi_port_enable_events(i2c, CYP_BCRHPI_PORT_2);
}

// Check if a port has an active PD sink contract.
static bool cyp_bcrhpi_port_is_pd_sink(struct I2C *i2c, uint8_t port) {
    uint32_t pd_status;
    if(!cyp_bcrhpi_get_32(i2c, port, CYP_BCRHPI_PORT_PD_STATUS, &pd_status)) {
        ERROR("CYP BCRHPI (p%u): Can't read PD_STATUS\n", port);
        return false; // Communication error
    }
    TRACE("CYP BCRHPI (p%u): PD_STATUS=%04X%04X\n", port,
        (unsigned)(pd_status>>16), (unsigned)pd_status);

    if((pd_status & CYP_BCRHPI_PD_STATUS_HAS_CONTRACT) == 0) {
        TRACE("CYP BCRHPI (p%u): No PD contract, sink 0 W\n", port);
        return false; // No PD contract
    }
    if((pd_status & CYP_BCRHPI_PD_STATUS_SOURCE) != 0) {
        TRACE("CYP BCRHPI (p%u): PD role is source, sink 0 W\n", port);
        return false; // Source, we only want sink
    }

    return true;
}

// Get the last PD contract power negotiated on this port.  By using this with
// cyp_bcrhpi_port_is_pd_sink(), board logic can identify whether a port is a
// sink, the current PD power, and still differentiate a communications error or
// unknown PD contract.  The return value is 0-100, see
// usb_pd_contract_guaranteed_power_W().
static int8_t cyp_bcrhpi_port_last_pd_watts(struct I2C *i2c, uint8_t port) {
    uint32_t pdo;
    if(!cyp_bcrhpi_get_32(i2c, port, CYP_BCRHPI_PORT_CURRENT_PDO, &pdo)) {
        ERROR("CYP BCRHPI (p%u): Can't read current PDO\n", port);
        return 0;
    }
    uint32_t rdo;
    if(!cyp_bcrhpi_get_32(i2c, port, CYP_BCRHPI_PORT_CURRENT_RDO, &rdo)) {
        ERROR("CYP BCRHPI (p%u): Can't read current RDO\n", port);
        return 0;
    }

    return usb_pd_contract_guaranteed_power_W(pdo, rdo);
}

// Get the sink power if the port is a sink, or -1 if it is not a sink.  A
// result of 0 indicates that the port is a sink, but we could not determine the
// available power.
static int8_t cyp_bcrhpi_port_pd_sink_watts(struct I2C *i2c, uint8_t port) {
    if(cyp_bcrhpi_port_is_pd_sink(i2c, port))
        return cyp_bcrhpi_port_last_pd_watts(i2c, port);
    return -1;   // Not a sink
}

// Read and clear all pending interrupts.  Librem EC only cares whether port 1
// or port 2 have any interrupts at all.  We don't bother looking at the
// specific events, we just recheck the PD state on the affected ports.  So this
// reads and clears all interrupts, returning the types of interrupts that were
// observed.
static uint8_t cyp_bcrhpi_has_interrupts(struct I2C *i2c) {
    uint8_t serviced_interrupts = 0;
    uint8_t all_interrupts = 0;

    // It is common that multiple interrupts appear quickly (stages of PD
    // negotiation), so keep checking until there are no more interrupts.
    //
    // The PD controller can take up to 50 us to deassert INTR# after clearing
    // the last interrupt, but that's OK, we don't want to add 50 us waits
    // between every interrupt just to find out there are more to clear.
    //
    // Checking the GPIO is still useful to skip all of this when there are no
    // events, which is very common.
    while(!gpio_get(&CYP_BCRHPI_INTR_N) &&
        (serviced_interrupts = cyp_bcrhpi_get_interrupts(i2c))) {
        all_interrupts |= serviced_interrupts;
    }
    return all_interrupts;
}

bool cyp_bcrhpi_event(struct I2C *i2c) {
    uint8_t interrupts = cyp_bcrhpi_has_interrupts(i2c);

    if (!interrupts)
        return false;

    DEBUG("CYP BCRHPI: interrupts: %02X\n", interrupts);

    // Indicate the interrupts that occurred in the field log.
    if (interrupts & CYP_BCRHPI_INTERRUPT_DEVICE)
        INFO_EVENT(EventInfoCypBcrHpiDeviceInterrupt, "CYP BCRHPI: Device interrupt\n");
    if (interrupts & CYP_BCRHPI_INTERRUPT_PORT_1)
        INFO_EVENT(EventInfoCypBcrHpiPort1Interrupt, "CYP BCRHPI: Port 1 interrupt\n");
    if (interrupts & CYP_BCRHPI_INTERRUPT_PORT_2)
        INFO_EVENT(EventInfoCypBcrHpiPort2Interrupt, "CYP BCRHPI: Port 2 interrupt\n");

    // Update the PD sink power values for the affected ports.  If a device
    // event occurs, assume both ports are affected.  (There are few device
    // events, but they include things like "message queue overflow", etc.)
    if (interrupts & (CYP_BCRHPI_INTERRUPT_DEVICE|CYP_BCRHPI_INTERRUPT_PORT_1))
        port_1_sink_watts = cyp_bcrhpi_port_pd_sink_watts(i2c, CYP_BCRHPI_PORT_1);
    if (interrupts & (CYP_BCRHPI_INTERRUPT_DEVICE|CYP_BCRHPI_INTERRUPT_PORT_2))
        port_2_sink_watts = cyp_bcrhpi_port_pd_sink_watts(i2c, CYP_BCRHPI_PORT_2);

    return true;
}

void cyp_bcrhpi_current_port_sink_watts(int8_t *p1_watts, int8_t *p2_watts) {
    *p1_watts = port_1_sink_watts;
    *p2_watts = port_2_sink_watts;
}

#endif // CYP_BCRHPI
