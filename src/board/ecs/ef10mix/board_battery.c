// SPDX-License-Identifier: GPL-3.0-only

#include <arch/delay.h>
#include <board/acpi.h>
#include <board/battery.h>
#include <board/pmc.h>
#include <board/power.h>
#include <ec/adc.h>
#include <ec/smbus.h>
#include <ef10mix/gpio.h>

enum {
    Batt3SChargeVoltagemV = 12600,
    Batt3SChargeMaxCurrentmA = 2048,
    Batt3SMinimumVoltagemV = 8960,
    Batt2SMinimumVoltagemV = 6000,
    Batt3SInputCurrentmA = 3648,
    BattPackRintmOhm = 250,
    SysThermalShutdownCounts = 119,
    SysThermalResumeCounts = 136,
    SysThermalDebounceS = 3,
};

// Bank 1 thermistor curve from EC v1.06 (0..69 C, 1 C per entry, 3 kOhm pull-up).
static const uint16_t __code batt_th_table[70] = {
    1016, 1011, 1007, 1002, 997, 992, 987, 982, 977, 971,
     966,  960,  954,  948, 942, 936, 929, 923, 916, 909,
     902,  895,  888,  881, 873, 866, 858, 851, 843, 835,
     827,  819,  810,  802, 794, 785, 777, 768, 759, 750,
     742,  733,  724,  715, 706, 697, 688, 679, 670, 661,
     652,  643,  634,  625, 616, 607, 598, 589, 581, 572,
     563,  554,  546,  537, 529, 520, 512, 503, 495, 487,
};

static const uint16_t __code ocv_cell_mv[11] = {
    3200, 3550, 3680, 3740, 3790, 3830, 3880, 3940, 4010, 4090, 4180,
};

static uint8_t pack_cells = 3;
static uint16_t pack_max_chg_i = Batt3SChargeMaxCurrentmA;
static int32_t soc_mas = 0;
static uint8_t full_taper_s = 0;
static uint8_t sys_overtemp_s = 0;
static uint8_t last_reported_soc = 0xFF;
static bool last_charger_en = false;

static uint8_t ocv_to_soc(uint16_t pack_mv, int16_t cur_ma, uint8_t cells)
{
    int32_t ocv_mv;
    uint16_t cell_mv;

    if (cells == 0 || pack_mv < 1000)
        return 0;

    ocv_mv = (int32_t)pack_mv - ((int32_t)cur_ma * BattPackRintmOhm) / 1000;
    if (ocv_mv <= 0)
        return 0;

    cell_mv = (uint16_t)(ocv_mv / cells);
    if (cell_mv <= ocv_cell_mv[0])
        return 0;
    if (cell_mv >= ocv_cell_mv[10])
        return 100;

    for (uint8_t i = 0; i < 10; i++) {
        if (cell_mv < ocv_cell_mv[i + 1]) {
            uint16_t span = ocv_cell_mv[i + 1] - ocv_cell_mv[i];
            return (uint8_t)(i * 10 + ((uint32_t)(cell_mv - ocv_cell_mv[i]) * 10) / span);
        }
    }
    return 100;
}

static bool smb0_read_byte(uint8_t addr, uint8_t cmd, uint8_t *val)
{
    uint16_t timeout;
    uint8_t st = 0;

    HOCTL2A = 0x00;
    HOCTLA = 0x00;
    HOCTL2A = 0x01;
    HOSTAA = 0xFF;
    HOCMDA = cmd;
    TRASLAA = (addr << 1) | 1;
    HOCTLA = 0x48;
    for (timeout = 10000; timeout > 0; timeout--) {
        st = HOSTAA;
        if (st & (HOSTA_FINISH | HOSTA_ERR))
            break;
    }
    *val = D0REGA;
    HOSTAA = 0xFF;
    HOCTLA = 0x00;
    HOCTL2A = 0x00;
    return (st & HOSTA_FINISH) && !(st & HOSTA_ERR);
}

static bool smb0_read_u16(uint8_t addr, uint8_t cmd, uint16_t *val)
{
    uint8_t lo, hi;
    if (!smb0_read_byte(addr, cmd, &lo))
        return false;
    if (!smb0_read_byte(addr, cmd + 1, &hi))
        return false;
    *val = (uint16_t)lo | ((uint16_t)hi << 8);
    return true;
}

static bool adc_read_ch_checked(uint8_t ch, uint16_t *out)
{
    uint16_t timeout;
    bool valid = false;
    uint16_t val = 0;

    ADCCTL = 0x15;
    ADCCFG = 0x20;
    VCH0CTL = 0x80 | (ch & 0x1F);
    ADCCFG = 0x21;
    for (timeout = 2000; timeout > 0; timeout--) {
        if (VCH0CTL & 0x80)
            break;
        delay_us(5);
    }
    if (VCH0CTL & 0x80) {
        val = (uint16_t)VCH0DATL | ((uint16_t)(VCH0DATM & 0x03) << 8);
        valid = true;
    }
    VCH0CTL = 0x80 | (ch & 0x1F);
    ADCCFG = 0x20;
    *out = val;
    return valid;
}

static uint16_t adc_read_ch(uint8_t ch)
{
    uint16_t val = 0;
    adc_read_ch_checked(ch, &val);
    return val;
}

static uint16_t adc_read_ch_trimmed(uint8_t ch)
{
    uint16_t sum = 0;
    uint16_t lo = 0xFFFF;
    uint16_t hi = 0;
    uint8_t count = 0;

    for (uint8_t i = 0; i < 6; i++) {
        uint16_t v;
        if (adc_read_ch_checked(ch, &v)) {
            sum += v;
            if (v < lo) lo = v;
            if (v > hi) hi = v;
            count++;
        }
        delay_ms(1);
    }
    if (count == 0)
        return 0;
    if (count >= 3)
        return (sum - lo - hi) / (count - 2);
    return sum / count;
}

static uint16_t batt_th_to_dk(uint16_t raw)
{
    for (uint8_t i = 0; i < 70; i++) {
        if (raw >= batt_th_table[i])
            return 2732 + ((uint16_t)i * 10);
    }
    return 2732 + 700;
}

static bool ef10_pack_probe(void)
{
    uint8_t cells = 0, cells_mirror = 0, cap_100 = 0, soc = 0;
    uint16_t charge_v = 0, design_cap = 0, design_v = 0, max_chg_i = 0;
    uint16_t raw_i, raw_v;

    if (!smb0_read_byte(0x50, 0x0A, &cells))
        return false;
    if (cells != 2 && cells != 3)
        return false;
    if (!smb0_read_byte(0x50, 0x2A, &cells_mirror) || cells_mirror != cells)
        return false;

    smb0_read_u16(0x50, 0x0E, &charge_v);
    smb0_read_u16(0x50, 0x12, &design_cap);
    smb0_read_u16(0x50, 0x16, &design_v);
    smb0_read_u16(0x50, 0x1A, &max_chg_i);
    smb0_read_byte(0x50, 0x42, &cap_100);

    if (design_cap == 0)
        design_cap = (uint16_t)cap_100 * 100;
    if (charge_v == 0)
        charge_v = Batt3SChargeVoltagemV;
    if (max_chg_i == 0 || max_chg_i > Batt3SChargeMaxCurrentmA)
        max_chg_i = Batt3SChargeMaxCurrentmA;

    pack_cells = cells;
    pack_max_chg_i = max_chg_i;
    battery_design_capacity = design_cap;
    battery_full_capacity = cap_100 ? (uint16_t)cap_100 * 100 : design_cap;
    battery_design_voltage = design_v;
    battery_charge_voltage = charge_v;
    battery_charge_max_current = max_chg_i;
    battery_min_voltage = (cells == 2) ? Batt2SMinimumVoltagemV : Batt3SMinimumVoltagemV;

    raw_i = adc_read_ch_trimmed(2);
    raw_v = adc_read_ch_trimmed(3);
    battery_voltage = (uint16_t)((uint32_t)raw_v * 2344 / 100);
    battery_current = (uint16_t)(int16_t)(((int32_t)raw_i - 581) * 10);

    if (battery_voltage > 1000) {
        soc = ocv_to_soc(battery_voltage, (int16_t)battery_current, cells);
    } else if (!smb0_read_byte(0x50, 0x47, &soc) || soc > 100) {
        soc = 50;
    }

    soc_mas = (int32_t)battery_full_capacity * 36 * soc;
    full_taper_s = 0;
    last_reported_soc = soc;
    last_charger_en = false;
    battery_charge = soc;
    battery_remaining_capacity = (uint16_t)((uint32_t)battery_full_capacity * soc / 100);
    battery_present = true;
    battery_status |= BATTERY_INITIALIZED;
    return true;
}

void board_battery_update_state(void);

void board_battery_init(void)
{
    battery_voltage = 0;
    battery_temp = 0;
    battery_current = 0;
    battery_remaining_capacity = 0;
    battery_full_capacity = 0;
    battery_design_capacity = 0;
    battery_design_voltage = 0;
    battery_min_voltage = 0;
    battery_present = false;
    battery_status &= ~BATTERY_INITIALIZED;

    adc_init();
    if (ef10_pack_probe()) {
        board_battery_update_state();
    }

    battery_charger_init(Batt3SMinimumVoltagemV,
        battery_charge_voltage ? battery_charge_voltage : Batt3SChargeVoltagemV,
        Batt3SInputCurrentmA);
}

void board_battery_update_state(void)
{
    uint16_t raw_i, raw_v, raw_th;
    int16_t eff_i;
    int32_t full_mas;
    uint32_t pct_mas;
    uint8_t soc;
    bool chg_en;

    if (!(battery_status & BATTERY_INITIALIZED))
        return;

    raw_i = adc_read_ch(2);
    raw_v = adc_read_ch(3);
    raw_th = adc_read_ch(6);

    battery_voltage = (uint16_t)((uint32_t)raw_v * 2344 / 100);
    battery_current = (uint16_t)(int16_t)(((int32_t)raw_i - 581) * 10);

    chg_en = battery_charger_is_enabled();
    eff_i = (int16_t)battery_current;
    if (acin_is_present() && !chg_en && eff_i > -50 && eff_i < 50) {
        eff_i = 0;
    }

    pct_mas = (uint32_t)battery_full_capacity * 36;
    full_mas = (int32_t)pct_mas * 100;
    if (pct_mas > 0) {
        soc_mas += (int32_t)eff_i;
        if (soc_mas < 0)
            soc_mas = 0;
        if (soc_mas > full_mas)
            soc_mas = full_mas;

        if (chg_en && battery_voltage >= (battery_charge_voltage - 100) &&
            eff_i >= 0 && eff_i < 150) {
            if (full_taper_s < 15)
                full_taper_s++;
            if (full_taper_s >= 15) {
                soc_mas = full_mas;
                battery_status |= BATTERY_FULLY_CHARGED;
            }
        } else {
            full_taper_s = 0;
        }

        if (!acin_is_present() && battery_voltage > 1000 &&
            battery_voltage <= battery_min_voltage) {
            soc_mas = 0;
        }

        soc = (uint8_t)((uint32_t)soc_mas / pct_mas);
        if (soc > 100)
            soc = 100;
        if (chg_en && full_taper_s < 15 && soc > 99)
            soc = 99;
        if (soc < 95)
            battery_status &= ~BATTERY_FULLY_CHARGED;

        battery_charge = soc;
        battery_remaining_capacity = (uint16_t)((uint32_t)battery_full_capacity * soc / 100);
    }

    if (raw_th > 10 && raw_th < 1015) {
        int16_t temp_c;
        battery_temp = batt_th_to_dk(raw_th);
        temp_c = ((int16_t)battery_temp - 2732) / 10;
        if (temp_c >= 44) {
            battery_status |= BATTERY_OVER_TEMP_ALARM;
        } else {
            battery_status &= ~BATTERY_OVER_TEMP_ALARM;
            if (temp_c <= 5)
                battery_charge_max_current = 256;
            else
                battery_charge_max_current = pack_max_chg_i;
        }
    } else {
        battery_temp = 2982;
        battery_status &= ~BATTERY_OVER_TEMP_ALARM;
    }

    if (acpi_ecos != EC_OS_NONE &&
        (battery_charge != last_reported_soc || chg_en != last_charger_en)) {
        if (pmc_sci(&PMC_1, SCI_CODE_BATTERY)) {
            last_reported_soc = battery_charge;
            last_charger_en = chg_en;
        }
    }
}

void board_thermal_1s_event(void)
{
    uint16_t raw_sys;

    if (!adc_read_ch_checked(5, &raw_sys))
        return;

    if (raw_sys <= SysThermalShutdownCounts) {
        if (sys_overtemp_s < SysThermalDebounceS)
            sys_overtemp_s++;
        if (sys_overtemp_s >= SysThermalDebounceS &&
            power_state != POWER_STATE_DS5) {
            board_power_off_s0();
            board_power_off_s5();
            if (!acin_is_present())
                power_shutdown();
        }
    } else if (raw_sys >= SysThermalResumeCounts) {
        sys_overtemp_s = 0;
    }
}
