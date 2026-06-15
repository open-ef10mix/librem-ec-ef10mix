// SPDX-License-Identifier: GPL-3.0-only

#include <board/rgb.h>
#include <board/pwm.h>
#include <common/debug.h>
#include <common/field_log.h>
#include <arch/delay.h>
#include <arch/time.h>

enum
{
    WhiteR = (BOARD_RGB_WHITE >> 16) & 0xFF,
    WhiteG = (BOARD_RGB_WHITE >> 8) & 0xFF,
    WhiteB = BOARD_RGB_WHITE & 0xFF,
};

enum RgbState
{
    RgbStateNormal, // Show the configured RGB color
    RgbStateLongBoot,   // Show the long-boot indicator
};

// These are the RGB values actually specified with rgb_set_*(), so we can
// return the same values from rgb_get_*() even though the actual PWM values
// lose precision in calibration.
uint8_t __xdata rgb_r = 0, rgb_g = 0, rgb_b = 0;

enum RgbState __xdata rgb_state = RgbStateNormal;
// Timestamp when we entered the current state
static uint16_t rgb_state_time = 0;

void rgb_off(void)
{
    rgb_r = rgb_g = rgb_b = 0;
    DCR_OSNOT_R = DCR_OSNOT_G = DCR_OSNOT_B = 0;
}

uint8_t rgb_get_r(void)
{
    return rgb_r;
}

uint8_t rgb_get_b(void)
{
    return rgb_b;
}

uint8_t rgb_get_g(void)
{
    return rgb_g;
}

static uint8_t rgb_cal(uint8_t configured, uint8_t white)
{
    // The white point value is the result we should get for a configured value
    // of 0xFF = 255.
    //
    // The perfect calculation would be:
    //   actual = configured * white / 255
    //
    // But division by 255 in the EC is painful.  Division by 256 is trivial, so
    // approximate with:
    //   actual = configured * (white+1) / 256
    uint16_t cal = white;
    cal += 1;
    cal *= configured;
    cal >>= 8;
    return (uint8_t)cal;
}

void rgb_set_r(uint8_t r)
{
    rgb_r = r;
    if(rgb_state == RgbStateNormal)
        DCR_OSNOT_R = rgb_cal(r, WhiteR);
}

void rgb_set_g(uint8_t g)
{
    rgb_g = g;
    if(rgb_state == RgbStateNormal)
        DCR_OSNOT_G = rgb_cal(g, WhiteG);
}

void rgb_set_b(uint8_t b)
{
    rgb_b = b;
    if(rgb_state == RgbStateNormal)
        DCR_OSNOT_B = rgb_cal(b, WhiteB);
}

static void write_rgb_cal(uint8_t r, uint8_t g, uint8_t b)
{
    DCR_OSNOT_R = rgb_cal(r, WhiteR);
    DCR_OSNOT_G = rgb_cal(g, WhiteG);
    DCR_OSNOT_B = rgb_cal(b, WhiteB);
}

void rgb_event(void)
{
    if(rgb_state == RgbStateLongBoot)
    {
        uint16_t elapsed = time16_get() - rgb_state_time;

        // The animation progresses from:
        // idx:       0       1       2        3
        // phase: off -> blue -> cyan -> white -> [repeat ...]
        // R:         0       0     0->255  255->0
        // G:         0     0->255   255    255->0
        // B:       0->255   255     255    255->0
        //
        //
        // The total animation length should be about 1 second, and we want it
        // to be a factor of UINT16_MAX so we don't have to deal with
        // wraparound.  So use 1024 ms per phase, and use the next two bits to
        // choose the phase.
        elapsed >>= 2;
        uint8_t phase = (elapsed >> 8) & 0b11;
        uint8_t progress = elapsed & 0xFF;
        switch((elapsed >> 8) & 0b11)
        {
        case 0b00:  // Off -> blue
            write_rgb_cal(0, 0, progress);
            break;
        case 0b01:  // blue -> cyan
            write_rgb_cal(0, progress, 255);
            break;
        case 0b10:  // cyan -> white
            write_rgb_cal(progress, 255, 255);
            break;
        case 0b11:  // white -> off
            progress ^= 0xFF;   // Invert direction
            write_rgb_cal(progress, progress, progress);
            break;
        }
    }
}

void rgb_long_boot_enable(bool en)
{
    enum RgbState nextState = en ? RgbStateLongBoot : RgbStateNormal;
    if(nextState == rgb_state)
        return;

    rgb_state = nextState;
    rgb_state_time = time16_get();

    switch(rgb_state)
    {
    // Restore the configured color when returning to the normal state
    default:
    case RgbStateNormal:
        INFO_EVENT(EventInfoRgbNormal, "RGB: Return to normal state\n");
        DCR_OSNOT_R = rgb_cal(rgb_r, WhiteR);
        DCR_OSNOT_G = rgb_cal(rgb_g, WhiteG);
        DCR_OSNOT_B = rgb_cal(rgb_b, WhiteB);
        break;
    case RgbStateLongBoot:
        INFO_EVENT(EventInfoRgbLongBoot, "RGB: Show long-boot indicator\n");
        DCR_OSNOT_R = DCR_OSNOT_G = DCR_OSNOT_B = 0;
        break;
    }

    // Otherwise, let rgb_event() update the state
}

void rgb_blink_rgb_error(uint8_t r, uint8_t g, uint8_t b)
{
    for(uint8_t i=8; i>0; --i)
    {
        write_rgb_cal(r, g, b);
        delay_ms(250);
        write_rgb_cal(0, 0, 0);
        delay_ms(250);
    }

    switch(rgb_state)
    {
    default:
    case RgbStateNormal:
        // Restore the configured value
        write_rgb_cal(rgb_r, rgb_g, rgb_b);
        break;
    case RgbStateLongBoot:
        // The blink-error state doesn't get an explicit state value since this
        // is a modal state, but reset the elapsed time to reset this animation
        // as if we changed states.  The PWM outputs are already off since we
        // ended on that state above.
        rgb_state_time = time16_get();
        break;
    }
}
