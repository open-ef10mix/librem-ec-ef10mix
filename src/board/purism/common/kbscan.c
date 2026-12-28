// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <arch/time.h>
#include <board/acpi.h>
#include <board/bram.h>
#include <board/fan.h>
#include <board/gpio.h>
#include <board/kbc.h>
#include <board/kbled.h>
#include <board/kbscan.h>
#include <board/lid.h>
#include <board/pmc.h>
#include <board/power.h>
#include <common/debug.h>
#include <common/macro.h>

// Default to not n-key rollover
#ifndef KM_NKEY
#define KM_NKEY 0
#endif // KM_NKEY

// By default, F1-F12 activate F## by default, special functions activate with
// Fn.  When function toggle is on (from the Fn Tg key), F1-F12 swap roles - the
// special functions activate by default and F## activates with Fn.  This
// doesn't affect any other keys with Fn overlays.

bool kbscan_enabled = false;
uint16_t kbscan_repeat_period = 91;
uint16_t kbscan_repeat_delay = 500;

uint8_t kbscan_matrix[KM_OUT] = { 0 };

uint8_t sci_extra = 0;

bool kbscan_apply_function_toggle(uint16_t key) {
    switch(key)
    {
    case K_F1:
    case K_F2:
    case K_F3:
    case K_F4:
    case K_F5:
    case K_F6:
    case K_F7:
    case K_F8:
    case K_F9:
    case K_F10:
    case K_F11:
    case K_F12:
        return true;
    default:
        return false;
    }
}

void kbscan_init(void) {
    KSOCTRL = 0x05;
    KSICTRLR = 0x04;

    // Set all outputs to GPIO mode, low, and inputs
    KSOL = 0;
    KSOLGCTRL = 0xFF;
    KSOLGOEN = 0;
    KSOH1 = 0;
    KSOHGCTRL = 0xFF;
    KSOHGOEN = 0;
    KSOH2 = 0;

    // Set all inputs to KBS mode, low, and inputs
    KSIGCTRL = 0;
    KSIGOEN = 0;
    KSIGDAT = 0;
}

// Debounce time in milliseconds
#define DEBOUNCE_DELAY 15

static uint8_t kbscan_get_row(int i) {
    // Set current line as output
    if (i < 8) {
        KSOLGOEN = 1 << i;
        KSOHGOEN = 0;
#if KM_OUT >= 17
        GPCRC3 = GPIO_IN;
#endif
#if KM_OUT >= 18
        GPCRC5 = GPIO_IN;
#endif
    } else if (i < 16) {
        KSOLGOEN = 0;
        KSOHGOEN = 1 << (i - 8);
#if KM_OUT >= 17
        GPCRC3 = GPIO_IN;
#endif
#if KM_OUT >= 18
        GPCRC5 = GPIO_IN;
#endif
    } else if (i == 16) {
        KSOLGOEN = 0;
        KSOHGOEN = 0;
#if KM_OUT >= 17
        GPCRC3 = GPIO_OUT;
#endif
#if KM_OUT >= 18
        GPCRC5 = GPIO_IN;
#endif
    } else if (i == 17) {
        KSOLGOEN = 0;
        KSOHGOEN = 0;
#if KM_OUT >= 17
        GPCRC3 = GPIO_IN;
#endif
#if KM_OUT >= 18
        GPCRC5 = GPIO_OUT;
#endif
    }
#if KM_OUT >= 17
    GPDRC &= ~(1 << 3);
#endif
#if KM_OUT >= 18
    GPDRC &= ~(1 << 5);
#endif

    // TODO: figure out optimal delay
    delay_ticks(20);

    return ~KSI;
}

#if KM_NKEY
static bool kbscan_has_ghost_in_row(int row, uint8_t rowdata) {
    // Use arguments
    row = row;
    rowdata = rowdata;
    return false;
}
#else // KM_NKEY
static inline bool popcount_more_than_one(uint8_t rowdata) {
    return rowdata & (rowdata - 1);
}

static uint8_t kbscan_get_real_keys(int row, uint8_t rowdata) {
    // Remove any "active" blanks from the matrix.
    uint8_t realdata = 0;
    for (uint8_t col = 0; col < KM_IN; col++) {
        // This tests the default keymap intentionally, to avoid blanks in the
        // dynamic keymap
        if (KEYMAP[0][row][col] && (rowdata & (1 << col))) {
            realdata |=  1 << col;
        }
    }

    return realdata;
}

static bool kbscan_has_ghost_in_row(int row, uint8_t rowdata) {
    rowdata = kbscan_get_real_keys(row, rowdata);

    // No ghosts exist when  less than 2 keys in the row are active.
    if (!popcount_more_than_one(rowdata)) {
        return false;
    }

    // Check against other rows to see if more than one column matches.
    for (int i = 0; i < KM_OUT; i++) {
        uint8_t otherrow = kbscan_get_real_keys(i, kbscan_get_row(i));
        if (i != row && popcount_more_than_one(otherrow & rowdata)) {
            return true;
        }
    }

    return false;
}
#endif // KM_NKEY

static void hardware_hotkey(uint16_t key) {
    switch (key) {
        case K_DISPLAY_TOGGLE:
#if HAVE_BKL_EN
            gpio_set(&BKL_EN, !gpio_get(&BKL_EN));
#endif
            break;
        case K_CAMERA_TOGGLE:
#if HAVE_CCD_EN
            gpio_set(&CCD_EN, !gpio_get(&CCD_EN));
#endif
            break;
        case K_FAN_TOGGLE:
            fan_max = !fan_max;
            break;
        case K_KBD_BKL:
            if (power_state == POWER_STATE_S0)
                kbled_hotkey_up();
            break;
        case K_KBD_COLOR:
            if (acpi_ecos != EC_OS_FULL) kbled_hotkey_color();
            break;
        case K_KBD_DOWN:
            if (acpi_ecos != EC_OS_FULL) kbled_hotkey_down();
            break;
        case K_KBD_UP:
            if (acpi_ecos != EC_OS_FULL) kbled_hotkey_up();
            break;
        case K_KBD_TOGGLE:
            if (acpi_ecos != EC_OS_FULL) kbled_hotkey_toggle();
            break;
        case K_LOG_FAILURE:
            INFO_EVENT(EventFailureUser, "User indicated failure with key combination\n");
            field_log_failure();
            break;
    }
}

// Process a press or release of a key - do whatever that key does.  For many
// keys this sends a scancode corresponding to the key.  Special keys may cause
// an SCI, a combination of keys, or control a hardware function.
//
// Finally, the Fn key itself controls the internal Fn state which is not
// directly observable by the OS.  If the Fn key is pressed or released, the
// action is to update *fn_pressed.
//
// * key - a key code of the key being pressed or released; see keymap.h
// * pressed - true if the key is being pressed, false if it is being released
// * fn_pressed - point to the current Fn state, updated if it was Fn itself
//   pressed or released
//
// Sometimes it is not possible to execute a key's action.  The function returns
// true if the action was taken, false if it was not.
//
// The only failure modes causing a false result are:
// - Fn was pressed or released, but the caller passed NULL for fn_pressed (we
//   cannot update the Fn state).
// - We tried to invoke an SCI but it was ignored by the OS.
bool kbscan_press(uint16_t key, bool pressed, uint8_t *fn_pressed) {
    // Wake from sleep on keypress
    if (pressed &&
        lid_state &&
        (power_state == POWER_STATE_S3 || power_state == POWER_STATE_DS3)) {
        pmc_swi();
    }

    switch (key & KT_MASK) {
        case (KT_NORMAL):
            if (kbscan_enabled) {
                kbc_scancode(&KBC, key, pressed);
            }
            break;
        case (KT_FN):
            switch (key & 0xFF) {
                case FN_LAYER:
                    if (fn_pressed != NULL) {
                        *fn_pressed = pressed ? 1 : 0;
                    } else {
                        // In the case no layer can be set, reset bit
                        return false;
                    }
                    break;
                case FN_TOGGLE:
                    if (pressed) {
                        bram_set_fn_tg_enabled(!bram_get_fn_tg_enabled());
                    }
                    break;
            }
            break;
        case (KT_COMBO):
            switch (key & 0xFF) {
                case COMBO_DISPLAY_MODE:
                    if (kbscan_enabled) {
                        if (pressed) {
                            kbc_scancode(&KBC, K_LEFT_SUPER, true);
                            kbc_scancode(&KBC, K_P, true);
                            kbc_scancode(&KBC, K_P, false);
                        } else {
                            kbc_scancode(&KBC, K_LEFT_SUPER, false);
                        }
                    }
                    break;
                case COMBO_PRINT_SCREEN:
                    if (kbscan_enabled) {
                        if (pressed) {
                            kbc_scancode(&KBC, KF_E0 | 0x12, true);
                            kbc_scancode(&KBC, KF_E0 | 0x7C, true);
                        } else {
                            kbc_scancode(&KBC, KF_E0 | 0x7C, false);
                            kbc_scancode(&KBC, KF_E0 | 0x12, false);
                        }
                    }
                    break;
                case COMBO_PAUSE:
                    if (kbscan_enabled && pressed) {
                        kbc_scancode_pause(&KBC);
                    }
                    break;
            }
            break;
        case (KT_SCI):
#if defined(SCI_AIRPLANE_MODE_OFF) || defined(SCI_DISPLAY_TOGGLE_OFF) || \
    defined(SCI_BRIGHTNESS_DOWN_OFF) || defined(SCI_BRIGHTNESS_UP_OFF)
            if (!pressed) {
                uint8_t rel = 0;
#ifdef SCI_AIRPLANE_MODE_OFF
                if (key == K_AIRPLANE_MODE) rel = SCI_AIRPLANE_MODE_OFF;
#endif
#ifdef SCI_DISPLAY_TOGGLE_OFF
                if (key == K_DISPLAY_TOGGLE) rel = SCI_DISPLAY_TOGGLE_OFF;
#endif
#ifdef SCI_BRIGHTNESS_DOWN_OFF
                if (key == K_BRIGHTNESS_DOWN) rel = SCI_BRIGHTNESS_DOWN_OFF;
#endif
#ifdef SCI_BRIGHTNESS_UP_OFF
                if (key == K_BRIGHTNESS_UP) rel = SCI_BRIGHTNESS_UP_OFF;
#endif
                if (rel && acpi_ecos != EC_OS_NONE && !pmc_sci(&PMC_1, rel))
                    return false;
                break;
            }
#endif
            if (pressed) {
                // Send SCI if ACPI OS is loaded
                if (acpi_ecos != EC_OS_NONE) {
                    uint8_t sci = (uint8_t)(key & 0xFF);
                    if (!pmc_sci(&PMC_1, sci)) {
                        // In the case of ignored SCI, reset bit
                        return false;
                    }
                }

                // Handle hardware hotkeys
                hardware_hotkey(key);
            }
            break;
        case (KT_SCI_EXTRA):
            if (pressed) {
                // Send SCI if ACPI OS is loaded
                if (acpi_ecos != EC_OS_NONE) {
                    uint8_t sci = SCI_EXTRA;
                    sci_extra = (uint8_t)(key & 0xFF);
                    if (!pmc_sci(&PMC_1, sci)) {
                        // In the case of ignored SCI, reset bit
                        return false;
                    }
                }

                // Handle hardware hotkeys
                hardware_hotkey(key);
            }
            break;
    }
    return true;
}

static inline bool key_should_repeat(uint16_t key) {
    switch (key) {
    case K_TOUCHPAD:
    case K_AIRPLANE_MODE:
    case K_CAMERA_TOGGLE:
    case K_DISPLAY_TOGGLE:
    case K_FAN_TOGGLE:
    case K_SUSPEND:
    case K_KBD_BKL:
    case K_KBD_COLOR:
    case K_KBD_TOGGLE:
    case K_PAUSE:
        return false;
    }

    return true;
}

// Persistent state used by kbscan_event()
static struct {
    // Whether the Fn key is currently held
    uint8_t fn_pressed;
    // The layer that a currently held key activated.  This ensures that while
    // a key is held, pressing/releasing Fn doesn't change the key, and
    // releasing it will release the same key.
    uint8_t last_layer[KM_OUT][KM_IN];
    // Whether each row currently has a ghost keypress
    bool ghost[KM_OUT];
    // Whether we are in a debounce period (no symbols reported, we wait to let
    // the key matrix settle)
    bool debounce;
    // The timestamp when the debounce started, when active
    uint32_t debounce_time;
    // The key we could repeat if it remains held (or are currently repeating).
    // (There can be none if no keys are held, or if the last-pressed key is
    // released while other keys remain held.)
    uint16_t repeat_key;
    // Whether we are currently repeating repeat_key (it has been held for the
    // repeat delay)
    bool repeat;
    // Timestamp when repeat_key was held, used to trigger repeats after the
    // repeat delay
    uint32_t repeat_key_time;
    // Timestamp when the last repeat was triggered
    uint32_t repeat_start;
} kbscan = { 0 };

void kbscan_event(void) {
    // If debounce complete
    if (kbscan.debounce) {
        uint32_t time = time_get();
        if ((time_get() - kbscan.debounce_time) >= DEBOUNCE_DELAY) {
            // Finish debounce
            kbscan.debounce = false;
        }
    }

    int i;
    for (i = 0; i < KM_OUT; i++) {
        uint8_t new = kbscan_get_row(i);
        uint8_t last = kbscan_matrix[i];
        // Has anything changed in this row?
        if (new != last) {
            // Pressing three keys that form three corners of a rectangle in
            // the key matrix causes the fourth corner to conduct as well (a
            // 'ghost').  If there are keys in all four of those positions, it
            // is impossible to know which three are actually pressed.
            //
            // Check if this row is involved in a ghost key press.
            if (kbscan_has_ghost_in_row(i, new)) {
                // This row is ghosting, we can't report key presses in this row
                // until the ghosts disappear.
                kbscan.ghost[i] = true;
                continue;
            } else if (kbscan.ghost[i]) {
                // The row was ghosting, but the ghost is gone now.
                kbscan.ghost[i] = false;
                // Debounce to allow remaining ghosts to settle.
                kbscan.debounce = true;
                kbscan.debounce_time = time_get();
            }

            // A key was pressed or released in this row.
            int j;
            // Check each key in the row
            for (j = 0; j < KM_IN; j++) {
                uint8_t new_b = new & BIT(j);
                // Did this key change?
                if (new_b != (last & BIT(j))) {
                    bool reset = false;

                    // If debouncing
                    if (kbscan.debounce) {
                        // Debounce presses and releases
                        reset = true;
                    } else {
                        uint16_t key;

                        // Begin debounce
                        kbscan.debounce = true;
                        kbscan.debounce_time = time_get();

                        // If the key is being pressed (not released), we need
                        // to decide what layer to active.
                        if (new_b) {
                            // Decide what layer to activate for this key.  For
                            // most keys, it's just determined by the FN key.
                            kbscan.last_layer[i][j] = kbscan.fn_pressed;
                            // For F## keys, if Fn Tg is enabled, we swap the
                            // layers.  Check layer 0 to see if it's an F## key.
                            keymap_get(0, i, j, &key);
                            if (key && bram_get_fn_tg_enabled() &&
                                kbscan_apply_function_toggle(key)) {
                                kbscan.last_layer[i][j] = kbscan.fn_pressed ^ 1;
                            }
                        }
                        // Get the layer activated for this key and the mapped
                        // key code.  (For a press, we just chose the layer
                        // above.  For a release, we chose it earlier when the
                        // key was pressed.)
                        uint8_t key_layer = kbscan.last_layer[i][j];
                        key = 0;
                        keymap_get(key_layer, i, j, &key);
                        if (key) {
                            // Send the key event to the OS.  (Except for Fn
                            // itself, which toggles kbscan.fn_pressed.)
                            if(!kbscan_press(key, new_b, &kbscan.fn_pressed)){
                                // In the case of ignored key press/release, reset bit
                                reset = true;
                            }

                            if (new_b) {
                                // New key pressed.  Keep track of the last key
                                // pressed to generate repeats.
                                kbscan.repeat_key = key;
                                kbscan.repeat_key_time = time_get();
                                kbscan.repeat = false;
                            } else if (key == kbscan.repeat_key) {
                                // Repeat key was released.  No key will
                                // generate repeats now.
                                kbscan.repeat_key = 0;
                                kbscan.repeat = false;
                            }
                        } else {
                            WARN("KB %d, %d, %d missing\n", i, j, key_layer);
                        }
                    }

                    // If the key event wasn't sent (either due to debounce or
                    // because kbscan_press() failed), roll back to the prior
                    // state.
                    if (reset) {
                        if (!new_b) {
                            new |= (1 << j);
                        } else {
                            new &= ~(1 << j);
                        }
                    }
                }
            }

            kbscan_matrix[i] = new;
        } else if (new && kbscan.repeat_key != 0 && key_should_repeat(kbscan.repeat_key)) {
            // The pressed keys in this row did not change, but we might have a
            // key to repeat if:
            // - at least one key is held in this row
            // - the last event was a key press that could repeat (it set repeat_key)
            // - that key actually should repeat (some keys do not repeat)
            uint32_t time = time_get();

            // If we haven't started repeating yet, check if the delay has
            // elapsed to start repeating
            if (!kbscan.repeat) {
                if (time < kbscan.repeat_key_time) {
                    // Overflow, reset repeat_key_time
                    kbscan.repeat_key_time = time;
                } else if ((time - kbscan.repeat_key_time) >= kbscan_repeat_delay) {
                    // Typematic repeat
                    kbscan.repeat = true;
                    kbscan.repeat_start = time;
                }
            }

            // If repeat has started, generate a repeat each time the repeat
            // period elapses
            if (kbscan.repeat) {
                if ((time - kbscan.repeat_start) > kbscan_repeat_period) {
                    kbscan_press(kbscan.repeat_key, true, &kbscan.fn_pressed);
                    kbscan.repeat_start = time;
                }
            }
        }
    }

    // Reset all lines to inputs
    KSOLGOEN = 0;
    KSOHGOEN = 0;
#if KM_OUT >= 17
    GPCRC3 = GPIO_IN;
#endif
#if KM_OUT >= 18
    GPCRC5 = GPIO_IN;
#endif

    // TODO: figure out optimal delay
    delay_ticks(10);
}

bool kbscan_realtime_fn_esc_state(void) {
    return (kbscan_get_row(MATRIX_FN_OUTPUT) & (1 << MATRIX_FN_INPUT)) &&
        (kbscan_get_row(MATRIX_ESC_OUTPUT) & (1 << MATRIX_ESC_INPUT));
}
