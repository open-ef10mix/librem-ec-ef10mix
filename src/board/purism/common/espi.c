// SPDX-License-Identifier: GPL-3.0-only

#include <board/espi.h>
#include <board/gpio.h>
#include <board/power.h>
#include <common/debug.h>

#if EC_ESPI

extern uint8_t main_cycle;

void espi_event(void)
{
    // In DS5/default the SoC is held in reset, nothing to do.
    if(power_state < POWER_STATE_S5)
        return;

    // If the VW channel is not enabled or ready, we can't do anything.
    if((ESC1CAC0 & 0x03) != 0x03)
        return;

    // When coming out of reset, we must tell the SoC when we have finished
    // loading code from shared flash.  This happens after the virtual wire
    // channel is enabled.
    if(vw_get(&VW_BOOT_LOAD_STATUS) != VWS_HIGH ||
        vw_get(&VW_BOOT_LOAD_DONE) != VWS_HIGH)
    {
        DEBUG("%02X: %s: eSPI signal boot load done\n", main_cycle, __func__);
        // We don't support shared flash, so this always succeeds immediately.
        // Status must be set before Done
        vw_set(&VW_BOOT_LOAD_STATUS, VWS_HIGH);
        vw_set(&VW_BOOT_LOAD_DONE, VWS_HIGH);

        vw_set(&VW_WAKE_N, VWS_HIGH);
        vw_set(&VW_PME_N, VWS_HIGH);
    }

    // When the PCH deasserts SUS_WARN#, we must deassert SUS_ACK#
    if(vw_get(&VW_SUS_WARN_N) == VWS_HIGH && vw_get(&VW_SUS_ACK_N) != VWS_HIGH)
    {
        DEBUG("%02X: %s: eSPI acknowledge SUS_WARN# deassertion\n", main_cycle, __func__);
        vw_set(&VW_SUS_ACK_N, VWS_HIGH);
    }

    // Acknowledge HOST_RST_WARN (host shutting down; peripheral channel)
    if(vw_get(&VW_HOST_RST_WARN) == VWS_HIGH && vw_get(&VW_HOST_RST_ACK) != VWS_HIGH)
    {
        DEBUG("%02X: %s: eSPI acknowledge HOST_RST_WARN assertion\n", main_cycle, __func__);
        vw_set(&VW_HOST_RST_ACK, VWS_HIGH);
    }

    // Acknowledge OOB_RST_WARN (OOB processor down; OOB channel)
    if(vw_get(&VW_OOB_RST_WARN) == VWS_HIGH && vw_get(&VW_OOB_RST_ACK) != VWS_HIGH)
    {
        DEBUG("%02X: %s: eSPI acknowledge OOB_RST_WARN assertion\n", main_cycle, __func__);
        vw_set(&VW_OOB_RST_ACK, VWS_HIGH);
    }
}

#endif  // EC_ESPI
