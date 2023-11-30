// SPDX-License-Identifier: GPL-3.0-only

#include <common/debug.h>
#include <librem_16/gpio.h>

struct Gpio __code ACIN_N =             GPIO(I, 1);
struct Gpio __code AC_PRESENT =         GPIO(C, 0);
struct Gpio __code BKL_EN =             GPIO(F, 5);
struct Gpio __code BUF_PLT_RST_N =      GPIO(J, 7);
struct Gpio __code CCD_EN =             GPIO(G, 1);
struct Gpio __code EC_RSMRST_N =        GPIO(H, 0);
// TODO: active low
// TODO: M.2 socket is also connected to this, probably can work as open-drain
// (either can light LED), is that OK?
struct Gpio __code LED_AIRPLANE =       GPIO(H, 3);   // Open-drain
// TODO - LED_BAT_FULL, GPG6, active low
struct Gpio __code LED_BAT_FULL =       GPIO(G, 6);
// TODO - active low
struct Gpio __code LED_BAT_CHG =        GPIO(A, 6);
// TODO - active low
struct Gpio __code LED_BAT_WARN =       GPIO(C, 6);
struct Gpio __code LED_PWR =            GPIO(A, 0);
struct Gpio __code PCH_DPWROK_EC =      GPIO(C, 4);
//struct Gpio __code PCH_PWROK_EC =       GPIO(E, 5);
//struct Gpio __code PM_PWROK =           GPIO(B, 5);
struct Gpio __code PWR_BTN_N =          GPIO(F, 4);
struct Gpio __code PWR_SW_N =           GPIO(B, 3);
struct Gpio __code SCI_N =              GPIO(D, 3);
struct Gpio __code SWI_N =              GPIO(D, 4);
struct Gpio __code WLAN_PWR_EN =        GPIO(E, 3);
struct Gpio __code CPU_C10_GATE_N =     GPIO(H, 4); // SLP_S0#
//struct Gpio __code ROP_VCCST_PWRGD =    GPIO(A, 2); // Open-drain
//struct Gpio __code DDR3VR_PWRGD =       GPIO(J, 2);
struct Gpio __code PM_SLP_S3_N =        GPIO(I, 7);
struct Gpio __code PM_SLP_S4_N =        GPIO(I, 6);
struct Gpio __code KBD_BACKLIGHT_EN =   GPIO(A, 1);
struct Gpio __code SMC_SHUTDOWN_N =     GPIO(H, 5);
struct Gpio __code EC_MUTE_N =          GPIO(D, 7);
struct Gpio __code BAT_DETECT_N =       GPIO(H, 6);

void gpio_init(void) {
    GCR = 0x06;     // Disable LPCRESET#
    GCR19 = 0x41;   // 1.8 V input on GPB6, GPD2
    GCR22 = 0x80;   // VCC is 1.8V

    // TODO: N/C pins should be GPIO_OUT, but leaving GPIO_IN until it is
    // certain nothing is connected to them

    // GPIO Port A
    // Port A has GPOT only for A0-A3, A4-A7 are always push-pull
    GPOTA = 0b00000100; // Open-drain on A2
    GPDRA = 0b00100000; // Raise A6

    GPCRA0 = GPIO_OUT;  // PWR_LED, push-pull
    GPCRA1 = GPIO_ALT;  // KB_BL_PWM, PWM
    GPCRA2 = GPIO_OUT;  // H_VCCST_PWRGD, open drain
    GPCRA3 = GPIO_ALT;  // OS_RLED#, PWM
    GPCRA4 = GPIO_ALT;  // OS_GLED#, PWM
    GPCRA5 = GPIO_ALT;  // OS_BLED#, PWM
    GPCRA6 = GPIO_OUT;  // CHG_GREEN_LED#, push-pull
    GPCRA7 = GPIO_ALT;  // FAN_PWM_CTRL, PWM

    // GPIO Port B
    GPOTB = 0b00000000;
    GPDRB = 0b00000000;

    GPCRB0 = GPIO_OUT;  // TP30, N/C
    GPCRB1 = GPIO_IN;   // N/C
    GPCRB2 = GPIO_IN;   // N/C (EC_3P3A_ON to R651 which is N/A)
    GPCRB3 = GPIO_IN;   // KB_PWRBTN_EC, in
    GPCRB4 = GPIO_IN;   // N/C
    GPCRB5 = GPIO_OUT;  // SYS_PWROK to SoC, push-pull
    GPCRB6 = GPIO_OUT;  // TP29, N/C
    // GPB7 is not present

    // GPIO Port C
    // Port C does not have GPOT, outputs always push-pull
    GPDRC = 0b01000000;

    GPCRC0 = GPIO_OUT;  // GPD_1_ACPRESENT to SoC,
    GPCRC1 = GPIO_ALT;  // I2C_CLK1
    GPCRC2 = GPIO_ALT;  // I2C_CLK1
    GPCRC3 = GPIO_IN;   // PD_EC_SMBUS1_ALERT_0_N, alert from type-C controller
    GPCRC4 = GPIO_OUT;  // DSW_PWROK to SoC, push-pull (has ext. pull-down)
    GPCRC5 = GPIO_OUT;  // ALL_SYS_PWRGD to SoC
    GPCRC6 = GPIO_OUT;  // CHG_LED_RED#
    GPCRC7 = GPIO_IN;   // N/C (R374 is N/A)

    // GPIO Port D
    GPOTD = 0b10001010; // Open drain on D1, D3, D7
    GPDRD = 0b00001010; // Raise D1, D3

    GPCRD0 = GPIO_OUT;  // DIS_BAT - controls bq24715 CELL
                        // Raising GPD0 pulls CELL low, otherwise CELL is high.
    GPCRD1 = GPIO_OUT;  // PM_BATLOW#, open-drain
    GPCRD2 = GPIO_ALT;  // ESPI_RST_N
    GPCRD3 = GPIO_OUT;  // SOC_WAKE_SCI_N, open-drain
    GPCRD4 = GPIO_OUT;  // GPPC_E7_SMI_N, push-pull
    GPCRD5 = GPIO_IN;   // 3.3VA_PG
    GPCRD6 = GPIO_IN;   // BATT_IN#
    GPCRD7 = GPIO_OUT;  // AMP_MUTE#, open-drain

    // GPIO Port E
    GPOTE = 0b10000000; // Open drain on E7
    GPDRE = 0b10000000; // Raise E7

    GPCRE0 = GPIO_OUT;  // EC_ME_LOCK - flash desc. override strap, push-pull
    GPCRE1 = GPIO_OUT;  // EC_USBPWR_EN - 5V power gate to type-A ports, push-pull
    GPCRE2 = GPIO_IN;   // CATERR# from SoC
    GPCRE3 = GPIO_OUT;  // wifi_poweron - gate Wi-Fi M.2 socket power, push-pull
    GPCRE4 = GPIO_IN;   // N/C (R647 is N/A)
    GPCRE5 = GPIO_OUT;  // PCH_PWROK to SoC, push-pull
    GPCRE6 = GPIO_IN;   // PM_SLP_SUS# from SoC
    GPCRE7 = GPIO_OUT;  // EC_PROCHOT_N to SoC and from others, input/open drain

    // GPIO Port F
    GPOTF = 0b00010000; // Open drain on F4
    GPDRF = 0b00010000; // Raise F4

    GPCRF0 = GPIO_OUT;  // EC_BL_ON, backlight power gate, push-pull
    GPCRF1 = GPIO_IN;   // MAIN_LID, lid sensor, input
    GPCRF2 = GPIO_ALT;  // SMB_TYPEC_SCLK
    GPCRF3 = GPIO_ALT;  // SMB_TYPEC_SDATA
    GPCRF4 = GPIO_OUT;  // PM_EC_PWRBTN# to SoC, open-drain
    GPCRF5 = GPIO_IN;   // PCH_LCDBKL_EN from SoC (AND with EC_BL_ON in HW)
    GPCRF6 = GPIO_ALT;  // PECI
    GPCRF7 = GPIO_IN;   // N/C

    // GPIO Port G
    // Port G does not have GPOT, outputs always push-pull
    GPDRG = 0b01000000; // Raise G6

    GPCRG0 = GPIO_IN;   // N/C
    GPCRG1 = GPIO_IN;   // CAM_EN - enable camera, OD output but GPG lacks GPOT
    GPCRG2 = GPIO_IN;   // Strapped high
    GPCRG6 = GPIO_OUT;  // CHG_FULL LED (active-low)

    // GPIO Port H
    GPOTH = 0b00001000; // Open drain on H3
    GPDRH = 0b00101000; // Raise H3, H5

    GPCRH0 = GPIO_OUT;  // PM_RSMRST_EC_N to SoC, push-pull (has ext. pull-down)
    GPCRH1 = GPIO_OUT;  // RXD1 test point
    GPCRH2 = GPIO_OUT;  // TXD1 test point
    GPCRH3 = GPIO_OUT;  // WIRELESS_LED#, open-drain
    GPCRH4 = GPIO_IN;   // PM_SLP_S0# from SoC
    GPCRH5 = GPIO_OUT;  // EC_PWR_LATCH, high keeps power latch on, push-pull
    GPCRH6 = GPIO_IN;   // BATT_IN#

    // GPIO Port I
    // Port I does not have GPOT, outputs always push-pull
    GPDRI = 0b00000000;

    GPCRI0 = GPIO_ALT;  // BAT_VDEK batt. voltage sense, ADC
    GPCRI1 = GPIO_IN;   // ADP_IN#
    GPCRI2 = GPIO_ALT;  // bq24715 IOUT measurement, ADC
    GPCRI3 = GPIO_IN;   // +V1P05S_VCCST_PWRGD
    GPCRI4 = GPIO_IN;   // ACOK from bq24715
    GPCRI5 = GPIO_IN;   // Strapped high
    GPCRI6 = GPIO_IN;   // PM_SLP_S4#
    GPCRI7 = GPIO_IN;   // PM_SLP_S3#

    // GPIO Port J
    GPOTJ = 0b00000000;
    GPDRJ = 0b00000000;

    GPCRJ0 = GPIO_ALT;  // FAN1_detect tachometer
    GPCRJ1 = GPIO_IN;   // N/C
    GPCRJ2 = GPIO_IN;   // VDD2_CPU_PWRGD
    GPCRJ3 = GPIO_IN;   // N/C
    GPCRJ4 = GPIO_IN;   // N/C
    GPCRJ5 = GPIO_IN;   // RSMRST_PWRGD_N
    GPCRJ6 = GPIO_IN;   // +V3P3SX_STAT, sense +3.3V rail
    GPCRJ7 = GPIO_IN;   // PLT_RST_BUF#

    // GPIO Port M
    // Port M does not have GPOT, outputs always push-pull
    GPDRM = 0b00000000;

    GPCRM0 = GPIO_ALT;  // ESPI_IO_0_R
    GPCRM1 = GPIO_ALT;  // ESPI_IO_1_R
    GPCRM2 = GPIO_ALT;  // ESPI_IO_2_R
    GPCRM3 = GPIO_ALT;  // ESPI_IO_3_R
    GPCRM4 = GPIO_ALT;  // ESPI_CLK_R
    GPCRM5 = GPIO_ALT;  // ESPI_CS_N_R
    GPCRM6 = GPIO_IN;   // N/C
}

void gpio_debug(void) {
    DEBUG("STUB: gpio_debug\n");
}
