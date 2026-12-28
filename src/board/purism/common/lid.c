// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/acpi.h>
#include <board/gpio.h>
#include <board/lid.h>
#include <board/pmc.h>
#include <common/debug.h>

// Default closed to prevent spurious power on
bool lid_state = false;
bool lid_wake = false;

void lid_event(void) {
#if HAVE_LID_SW_N || HAVE_LID_SW
    static bool send_sci = true;

    // Check if the lid switch has changed
#if HAVE_LID_SW_N
    bool new = gpio_get(&LID_SW_N);
#else // HAVE_LID_SW since one must be set from test above
    bool new = !gpio_get(&LID_SW);
#endif
    if (new != lid_state) {
        DEBUG("Lid ");
        if (new) {
            DEBUG("open\n");

            if (lid_wake) {
                pmc_swi();
                lid_wake = false;
            }
        } else {
            DEBUG("closed\n");
        }

        // Send SCI if ACPI OS is loaded
        send_sci = true;
    }
    lid_state = new;

    if (send_sci) {
        // Send SCI 0x1B for lid event if ACPI OS is loaded
        if (acpi_ecos != EC_OS_NONE) {
            if (pmc_sci(&PMC_1, lid_state ? SCI_CODE_LID_OPEN : SCI_CODE_LID_CLOSE)) {
                send_sci = false;
            }
        }
    }
#endif
}
