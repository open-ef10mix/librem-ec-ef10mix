// SPDX-License-Identifier: GPL-3.0-only

#include <arch/time.h>
#include <board/pmc.h>
#include <board/power.h>
#include <ec/smbus.h>
#include <ef10mix/gpio.h>

enum {
    AdxlAddr = 0x53,
    AdxlDevid = 0xE5,
    AdxlRegDevid = 0x00,
    AdxlRegOfsX = 0x1E,
    AdxlRegOfsY = 0x1F,
    AdxlRegOfsZ = 0x20,
    AdxlRegThreshAct = 0x24,
    AdxlRegActInactCtl = 0x27,
    AdxlRegThreshFf = 0x28,
    AdxlRegTimeFf = 0x29,
    AdxlRegBwRate = 0x2C,
    AdxlRegPowerCtl = 0x2D,
    AdxlRegIntEnable = 0x2E,
    AdxlRegIntSource = 0x30,
    AdxlRegDataFormat = 0x31,
    AdxlRegDataX0 = 0x32,
    AdxlRegDataY0 = 0x34,
    AdxlRegDataZ0 = 0x36,
    AccelPollMs = 50,
    AccelProbeRetryMs = 500,
    AccelProbeMaxRetries = 5,
    AccelFfCooldownTicks = 50,
    SciAccelFf = 0x3E,
    SciAccelOrient = 0x3F,
};

static bool accel_present = false;
static bool accel_probe_done = false;
static uint8_t accel_probe_retries = 0;
static bool accel_probe_started = false;
static uint16_t accel_last_ms = 0;
static uint8_t accel_devid = 0;
static uint8_t accel_flags = 0;
static uint8_t accel_int_en = 0x14;
static uint8_t accel_handshake = 0;
static uint8_t accel_ff_cooldown = 0;
static int16_t accel_xyz[3];
static int16_t accel_base[3];
static uint8_t accel_gwrg = 0;
static uint8_t accel_grrg = 0;
static uint8_t accel_geta = 0;
static uint8_t accel_tact = 0;
static uint8_t accel_ofs[3];
static uint16_t accel_getb = 0;

static bool smb1_xfer(uint8_t addr, uint8_t reg, bool read, bool word, uint16_t *val)
{
    uint16_t timeout;
    uint8_t st = 0;

    SCLKTSB = 0x12;
    HOCTL2B = 0x00;
    HOCTLB = 0x00;
    HOCTL2B = 0x01;
    HOSTAB = 0xFF;
    HOCMDB = reg;
    TRASLAB = (addr << 1) | (read ? 1 : 0);
    if (!read) {
        D0REGB = (uint8_t)(*val);
        D1REGB = (uint8_t)(*val);
    }
    HOCTLB = word ? 0x4C : 0x48;
    for (timeout = 10000; timeout > 0; timeout--) {
        st = HOSTAB;
        if (st & (HOSTA_FINISH | HOSTA_ERR))
            break;
    }
    if (read) {
        *val = word ? ((uint16_t)D0REGB | ((uint16_t)D1REGB << 8)) : (uint16_t)D0REGB;
    }
    HOSTAB = 0xFF;
    HOCTLB = 0x00;
    HOCTL2B = 0x00;
    return (st & HOSTA_FINISH) && !(st & HOSTA_ERR);
}

static bool smb1_read_byte(uint8_t reg, uint8_t *val)
{
    uint16_t tmp = 0;
    if (!smb1_xfer(AdxlAddr, reg, true, false, &tmp))
        return false;
    *val = (uint8_t)tmp;
    return true;
}

static bool smb1_read_word(uint8_t reg, int16_t *val)
{
    uint16_t tmp = 0;
    if (!smb1_xfer(AdxlAddr, reg, true, true, &tmp))
        return false;
    *val = (int16_t)tmp;
    return true;
}

static bool smb1_write_byte(uint8_t reg, uint8_t val)
{
    uint16_t tmp = val;
    return smb1_xfer(AdxlAddr, reg, false, false, &tmp);
}

static void accel_clear_runtime(void)
{
    accel_present = false;
    accel_probe_done = false;
    accel_probe_started = false;
    accel_probe_retries = 0;
    accel_ff_cooldown = 0;
    accel_handshake &= ~0x02;
}

void board_accel_reset(void)
{
    uint8_t i;

    accel_clear_runtime();
    accel_devid = 0;
    accel_flags = 0;
    accel_int_en = 0x14;
    accel_handshake = 0;
    accel_gwrg = 0;
    accel_grrg = 0;
    accel_geta = 0;
    accel_tact = 0;
    accel_getb = 0;
    for (i = 0; i < 3; i++) {
        accel_xyz[i] = 0;
        accel_base[i] = 0;
        accel_ofs[i] = 0;
    }
}

static bool accel_probe(void)
{
    uint8_t devid = 0;

    if (!smb1_read_byte(AdxlRegDevid, &devid) || devid != AdxlDevid)
        return false;

    if (!smb1_write_byte(AdxlRegPowerCtl, 0x08) ||
        !smb1_write_byte(AdxlRegBwRate, 0x0A) ||
        !smb1_write_byte(AdxlRegDataFormat, 0x08) ||
        !smb1_write_byte(AdxlRegIntEnable, 0x14) ||
        !smb1_write_byte(AdxlRegActInactCtl, 0x60) ||
        !smb1_write_byte(AdxlRegTimeFf, 0x04)) {
        return false;
    }

    accel_devid = devid;
    accel_int_en = 0x14;
    accel_base[0] = 0;
    accel_base[1] = 0;
    accel_base[2] = 0;
    accel_xyz[0] = 0;
    accel_xyz[1] = 0;
    accel_xyz[2] = 0;
    accel_present = true;
    accel_probe_done = true;
    return true;
}

static void accel_service_cmds(void)
{
    uint8_t val = 0;

    if (accel_flags & 0x04) {
        accel_flags &= ~0x04;
        smb1_write_byte(AdxlRegDataFormat, accel_gwrg | 0x08);
    }
    if (accel_flags & 0x08) {
        accel_flags &= ~0x08;
        if (smb1_read_byte(AdxlRegDataFormat, &val))
            accel_grrg = val;
    }
    if (accel_flags & 0x10) {
        accel_flags &= ~0x10;
        smb1_write_byte(AdxlRegThreshFf, accel_geta);
        if (accel_geta)
            accel_int_en |= 0x04;
        else
            accel_int_en &= ~0x04;
        smb1_write_byte(AdxlRegIntEnable, accel_int_en);
    }
    if (accel_flags & 0x20) {
        accel_flags &= ~0x20;
        smb1_write_byte(AdxlRegThreshAct, accel_tact);
        if (accel_tact)
            accel_int_en |= 0x10;
        else
            accel_int_en &= ~0x10;
        smb1_write_byte(AdxlRegIntEnable, accel_int_en);
    }
    if (accel_flags & 0x40) {
        accel_flags &= ~0x40;
        smb1_write_byte(AdxlRegOfsX, accel_ofs[0]);
        smb1_write_byte(AdxlRegOfsY, accel_ofs[1]);
        smb1_write_byte(AdxlRegOfsZ, accel_ofs[2]);
    }
}

static bool accel_orient_changed(void)
{
    uint8_t i;
    int32_t th = (int32_t)accel_getb;

    if (th == 0)
        return false;

    for (i = 0; i < 3; i++) {
        int32_t base = (int32_t)accel_base[i];
        int32_t cur = (int32_t)accel_xyz[i];
        int32_t hi = (i == 2) ? (base + th + 20) : (base + th);
        int32_t lo = (i == 2) ? (base - th + 15) : (base - th);

        if (cur > hi || cur < lo)
            return true;
    }
    return false;
}

void board_accel_event(void)
{
    uint16_t now;
    uint8_t int_src = 0;
    int16_t x, y, z;

    if (power_state != POWER_STATE_S0) {
        if (accel_present || accel_probe_done || accel_probe_started)
            accel_clear_runtime();
        return;
    }

    now = time16_get();
    if (!accel_present) {
        if (accel_probe_done)
            return;
        if (accel_probe_started && (uint16_t)(now - accel_last_ms) < AccelProbeRetryMs)
            return;
        accel_probe_started = true;
        accel_last_ms = now;
        if (!accel_probe()) {
            accel_probe_retries++;
            if (accel_probe_retries >= AccelProbeMaxRetries)
                accel_probe_done = true;
        }
        return;
    }

    accel_service_cmds();

    if ((uint16_t)(now - accel_last_ms) < AccelPollMs)
        return;
    accel_last_ms = now;

    if (accel_ff_cooldown > 0)
        accel_ff_cooldown--;
    if ((accel_flags & 0x02) && gpio_get(&G_SENSOR_INT) && accel_ff_cooldown == 0) {
        if (pmc_sci(&PMC_1, SciAccelFf))
            accel_ff_cooldown = AccelFfCooldownTicks;
    }

    // Clear latched INT1 source after sampling G_SENSOR_INT.
    smb1_read_byte(AdxlRegIntSource, &int_src);

    if (!(accel_handshake & 0x01)) {
        accel_handshake |= 0x02;
        if (smb1_read_word(AdxlRegDataX0, &x) &&
            smb1_read_word(AdxlRegDataY0, &y) &&
            smb1_read_word(AdxlRegDataZ0, &z)) {
            accel_xyz[0] = x;
            accel_xyz[1] = y;
            accel_xyz[2] = z;
        }
        accel_handshake &= ~0x02;
    }

    if ((accel_flags & 0x02) && accel_orient_changed()) {
        accel_base[0] = accel_xyz[0];
        accel_base[1] = accel_xyz[1];
        accel_base[2] = accel_xyz[2];
        pmc_sci(&PMC_1, SciAccelOrient);
    }
}

bool board_accel_present(void)
{
    return accel_present;
}

bool board_accel_read(uint8_t addr, uint8_t *data)
{
    switch (addr) {
        case 0xB0: *data = accel_devid; return true;
        case 0xB1: *data = (accel_flags & ~0x01) | (accel_present ? 0x01 : 0x00); return true;
        case 0xB3: *data = (uint8_t)accel_xyz[0]; return true;
        case 0xB4: *data = (uint8_t)((uint16_t)accel_xyz[0] >> 8); return true;
        case 0xB5: *data = (uint8_t)accel_xyz[1]; return true;
        case 0xB6: *data = (uint8_t)((uint16_t)accel_xyz[1] >> 8); return true;
        case 0xB7: *data = (uint8_t)accel_xyz[2]; return true;
        case 0xB8: *data = (uint8_t)((uint16_t)accel_xyz[2] >> 8); return true;
        case 0xC0: *data = accel_gwrg; return true;
        case 0xC1: *data = accel_grrg; return true;
        case 0xC2: *data = accel_geta; return true;
        case 0xC3: *data = accel_tact; return true;
        case 0xC4: *data = accel_ofs[0]; return true;
        case 0xC5: *data = accel_ofs[1]; return true;
        case 0xC6: *data = accel_ofs[2]; return true;
        case 0xC7: *data = (uint8_t)accel_getb; return true;
        case 0xC8: *data = (uint8_t)(accel_getb >> 8); return true;
        case 0xCF: *data = accel_handshake; return true;
        default: return false;
    }
}

bool board_accel_write(uint8_t addr, uint8_t data)
{
    switch (addr) {
        case 0xB1: accel_flags = data & ~0x01; return true;
        case 0xC0: accel_gwrg = data; return true;
        case 0xC1: accel_grrg = data; return true;
        case 0xC2: accel_geta = data; return true;
        case 0xC3: accel_tact = data; return true;
        case 0xC4: accel_ofs[0] = data; return true;
        case 0xC5: accel_ofs[1] = data; return true;
        case 0xC6: accel_ofs[2] = data; return true;
        case 0xC7: accel_getb = (accel_getb & 0xFF00) | data; return true;
        case 0xC8: accel_getb = (accel_getb & 0x00FF) | ((uint16_t)data << 8); return true;
        case 0xCF: accel_handshake = (accel_handshake & ~0x01) | (data & 0x01); return true;
        default: return false;
    }
}
