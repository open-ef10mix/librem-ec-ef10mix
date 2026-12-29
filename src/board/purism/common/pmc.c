// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <arch/time.h>
#include <board/acpi.h>
#include <board/gpio.h>
#include <board/pmc.h>
#include <common/debug.h>
#include <ec/espi.h>

void pmc_init(void) {
    *(PMC_1.control) = 0x41;
    *(PMC_2.control) = 0x41;
}

enum PmcState {
    PMC_STATE_DEFAULT,
    PMC_STATE_WRITE,
    PMC_STATE_ACPI_READ,
    PMC_STATE_ACPI_WRITE,
    PMC_STATE_ACPI_WRITE_ADDR,
#if HAVE_PMC2
    PMC_STATE_WRITE_RAW,
    PMC_STATE_MEM_ADDR_LO,
    PMC_STATE_MEM_ADDR_HI,
    PMC_STATE_MEM_WRITE,
#endif
};

#define PMC_SCI_QUEUE_SIZE 16

static uint8_t pmc_sci_fifo[PMC_SCI_QUEUE_SIZE];
static uint8_t pmc_sci_head = 0;
static uint8_t pmc_sci_tail = 0;
static uint8_t pmc_sci_count = 0;
static uint16_t pmc_sci_last_ms = 0;

static void pmc_sci_push(uint8_t sci) {
    pmc_sci_fifo[pmc_sci_tail] = sci;
    pmc_sci_tail = (pmc_sci_tail + 1) & (PMC_SCI_QUEUE_SIZE - 1);
    pmc_sci_count++;
}

static uint8_t pmc_sci_pop(void) {
    uint8_t sci;
    if (pmc_sci_count == 0)
        return 0;
    sci = pmc_sci_fifo[pmc_sci_head];
    pmc_sci_head = (pmc_sci_head + 1) & (PMC_SCI_QUEUE_SIZE - 1);
    pmc_sci_count--;
    return sci;
}

static void pmc_sci_interrupt(void) {
#if EC_ESPI
    // Start SCI interrupt
    vw_set(&VW_SCI_N, VWS_LOW);

    // Must be asserted for 100 us - 600 series PCH datasheet, vol 1,
    // sect 23.1.4 (table 51 note 9)
    delay_us(100);

    // Stop SCI interrupt
    vw_set(&VW_SCI_N, VWS_HIGH);

    delay_us(100);
#else // EC_ESPI
    // Start SCI interrupt
    gpio_set(&SCI_N, false);
    *(SCI_N.control) = GPIO_OUT;

    // Delay T_HOLD (value assumed)
    delay_us(65);

    // Stop SCI interrupt
    *(SCI_N.control) = GPIO_IN;
    gpio_set(&SCI_N, true);

    // Delay T_HOLD (value assumed)
    delay_us(65);
#endif // EC_ESPI
}

bool pmc_sci(struct Pmc * pmc, uint8_t sci) {
    if (pmc_sci_count >= PMC_SCI_QUEUE_SIZE)
        return false;

    pmc_sci_push(sci);
    pmc_set_status(pmc, pmc_status(pmc) | (1 << 5));
    pmc_sci_last_ms = time16_get();
    pmc_sci_interrupt();
    return true;
}

void pmc_swi(void) {
#if EC_ESPI
    // Use SCI interrupt
    pmc_sci_interrupt();
#else // EC_ESPI
    // Start SWI interrupt
    gpio_set(&SWI_N, false);

    // Delay T_HOLD (value assumed)
    delay_us(65);

    // Stop SWI interrupt
    gpio_set(&SWI_N, true);

    // Delay T_HOLD (value assumed)
    delay_us(65);
#endif // EC_ESPI
}

struct PmcCtx {
    enum PmcState state;
    uint8_t data;
};

static struct PmcCtx pmc1_ctx = { PMC_STATE_DEFAULT, 0 };
#if HAVE_PMC2
static struct PmcCtx pmc2_ctx = { PMC_STATE_DEFAULT, 0 };
static uint8_t mem_addr_lo = 0;
static uint8_t mem_addr_hi = 0;

static struct PmcCtx * pmc_ctx(struct Pmc * pmc) {
    return (pmc == &PMC_2) ? &pmc2_ctx : &pmc1_ctx;
}
#else
static struct PmcCtx * pmc_ctx(struct Pmc * pmc) {
    (void)pmc;
    return &pmc1_ctx;
}
#endif

static void pmc_on_input_command(struct Pmc * pmc, struct PmcCtx * ctx, uint8_t data) {
    TRACE("pmc cmd: %02X\n", data);
    ctx->state = PMC_STATE_DEFAULT;
#if HAVE_PMC2
    if (pmc == &PMC_2) {
        switch (data) {
        case 0xA0:
            ctx->state = PMC_STATE_WRITE_RAW;
            ctx->data = acpi_read(0x3E);
            break;
        case 0xA1:
            ctx->state = PMC_STATE_WRITE_RAW;
            ctx->data = acpi_read(0x3F);
            break;
        case 0xA2:
            ctx->state = PMC_STATE_MEM_ADDR_LO;
            break;
        case 0xA3:
            ctx->state = PMC_STATE_MEM_ADDR_HI;
            break;
        case 0xA4:
            ctx->state = PMC_STATE_WRITE_RAW;
            ctx->data = (mem_addr_hi == 0x04) ? acpi_read(mem_addr_lo) : 0x00;
            break;
        case 0xA5:
            ctx->state = PMC_STATE_MEM_WRITE;
            break;
#if HAVE_PMC2_VERSION_SPOOF
        case 0xD7:
            ctx->state = PMC_STATE_WRITE_RAW;
            ctx->data = 0x46;
            break;
#endif
        case 0xE0:
        case 0xE1:
        case 0xE2:
        case 0xE3:
        case 0xE4:
        case 0xE5:
        case 0xE6:
            ctx->state = PMC_STATE_WRITE_RAW;
            ctx->data = 0x00;
            break;
        }
        return;
    }
#endif
    switch (data) {
    case 0x80:
        ctx->state = PMC_STATE_ACPI_READ;
        // Send SCI for IBF=0
        pmc_sci_interrupt();
        break;
    case 0x81:
        ctx->state = PMC_STATE_ACPI_WRITE;
        // Send SCI for IBF=0
        pmc_sci_interrupt();
        break;
    case 0x82:
        TRACE("  burst enable\n");
        // Set burst bit
        pmc_set_status(pmc, pmc_status(pmc) | (1 << 4));
        // Send acknowledgement byte
        ctx->state = PMC_STATE_WRITE;
        ctx->data = 0x90;
        break;
    case 0x83:
        TRACE("  burst disable\n");
        // Clear burst bit
        pmc_set_status(pmc, pmc_status(pmc) & ~(1 << 4));
        // Send SCI for IBF=0
        pmc_sci_interrupt();
        break;
    case 0x84:
        TRACE("  SCI queue\n");
        ctx->state = PMC_STATE_WRITE;
        ctx->data = pmc_sci_pop();
        if (pmc_sci_count > 0) {
            pmc_set_status(pmc, pmc_status(pmc) | (1 << 5));
            pmc_sci_last_ms = time16_get();
        } else {
            pmc_set_status(pmc, pmc_status(pmc) & ~(1 << 5));
        }
        break;
    case 0x87:
        ctx->state = PMC_STATE_WRITE;
        ctx->data = 0x00;
        break;
#if HAVE_PMC2
    case 0xA2:
        ctx->state = PMC_STATE_MEM_ADDR_LO;
        break;
    case 0xA3:
        ctx->state = PMC_STATE_MEM_ADDR_HI;
        break;
    case 0xA4:
        ctx->state = PMC_STATE_WRITE_RAW;
        ctx->data = (mem_addr_hi == 0x04) ? acpi_read(mem_addr_lo) : 0x00;
        break;
    case 0xA5:
        ctx->state = PMC_STATE_MEM_WRITE;
        break;
#endif
    }
}

static void pmc_on_input_data(struct PmcCtx * ctx, uint8_t data) {
    TRACE("pmc data: %02X\n", data);
    switch (ctx->state) {
    case PMC_STATE_ACPI_READ:
        // Send byte from ACPI space
        ctx->state = PMC_STATE_WRITE;
        ctx->data = acpi_read(data);
        break;
    case PMC_STATE_ACPI_WRITE:
        ctx->state = PMC_STATE_ACPI_WRITE_ADDR;
        ctx->data = data;
        // Send SCI for IBF=0
        pmc_sci_interrupt();
        break;
    case PMC_STATE_ACPI_WRITE_ADDR:
        ctx->state = PMC_STATE_DEFAULT;
        acpi_write(ctx->data, data);
        // Send SCI for IBF=0
        pmc_sci_interrupt();
        break;
#if HAVE_PMC2
    case PMC_STATE_MEM_ADDR_LO:
        ctx->state = PMC_STATE_DEFAULT;
        mem_addr_lo = data;
        break;
    case PMC_STATE_MEM_ADDR_HI:
        ctx->state = PMC_STATE_DEFAULT;
        mem_addr_hi = data;
        break;
    case PMC_STATE_MEM_WRITE:
        ctx->state = PMC_STATE_DEFAULT;
        if (mem_addr_hi == 0x04) {
            acpi_write(mem_addr_lo, data);
        }
        break;
#endif
    default:
        ctx->state = PMC_STATE_DEFAULT;
        break;
    }
}

static void pmc_on_output_empty(struct Pmc * pmc, struct PmcCtx * ctx) {
    switch (ctx->state) {
        case PMC_STATE_WRITE:
            TRACE("pmc write: %02X\n", ctx->data);
            ctx->state = PMC_STATE_DEFAULT;
            pmc_write(pmc, ctx->data);
            // Send SCI for OBF=1
            pmc_sci_interrupt();
            break;
#if HAVE_PMC2
        case PMC_STATE_WRITE_RAW:
            TRACE("pmc write raw: %02X\n", ctx->data);
            ctx->state = PMC_STATE_DEFAULT;
            pmc_write(pmc, ctx->data);
            break;
#endif
    }
}

void pmc_event(struct Pmc * pmc) {
    struct PmcCtx * ctx = pmc_ctx(pmc);
    uint8_t sts;

    // Read command/data if available
    sts = pmc_status(pmc);
    if (sts & PMC_STS_IBF) {
        uint8_t data = pmc_read(pmc);
        if (sts & PMC_STS_CMD) {
            pmc_on_input_command(pmc, ctx, data);
        } else {
            pmc_on_input_data(ctx, data);
        }
    }

    // Write data if possible
    sts = pmc_status(pmc);
    if (!(sts & PMC_STS_OBF)) {
        pmc_on_output_empty(pmc, ctx);
    }

    // Re-pulse SCI_N if queued events were missed by the host
    if (pmc == &PMC_1 && acpi_ecos != EC_OS_NONE && pmc_sci_count > 0) {
        sts = pmc_status(pmc);
        if (!(sts & (PMC_STS_IBF | PMC_STS_OBF)) &&
            (uint16_t)(time16_get() - pmc_sci_last_ms) >= 50) {
            pmc_set_status(pmc, sts | (1 << 5));
            pmc_sci_last_ms = time16_get();
            pmc_sci_interrupt();
        }
    }
}
