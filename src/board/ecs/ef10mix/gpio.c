// SPDX-License-Identifier: GPL-3.0-only

#include <ef10mix/gpio.h>

GPIO(V1P0S_ON,         A, 1);
GPIO(LED_PWR,          A, 2);
GPIO(LED_BAT_CHG,      A, 4);
GPIO(LED_BAT_OK,       A, 5);
GPIO(LED_CAPS_LOCK_N,  A, 6);
GPIO(LED_NUM_LOCK_N,   A, 7);

GPIO(LAN_PWR_ON,       B, 1);
GPIO(V3P3_ON,          B, 2);
GPIO(V1P35_ON,         B, 5);
GPIO(CELL_STRAP,       B, 6);
GPIO(PWR_KEEP,         B, 7);

GPIO(CORE_VCC_VNN_ON,  C, 3);
GPIO(V1P05S_ON,        C, 4);
GPIO(V3P3S_ON,         C, 5);
GPIO(G_SENSOR_INT,     C, 7);

GPIO(EC_MUTE_N,        D, 0);
GPIO(PMU_BATLOW_N_EC,  D, 1);
GPIO(BUF_PLT_RST_N,    D, 2);
GPIO(SCI_N,            D, 3);
GPIO(SWI_N,            D, 4);
GPIO(AC_PRESENT_N,     D, 5);
GPIO(V1P35S_ON,        D, 6);
GPIO(PWR_BTN_N,        D, 7);

GPIO(V1P8S_ON,         E, 1);
GPIO(EC_RSMRST_N,      E, 2);
GPIO(V5S_ON,           E, 3);
GPIO(PWR_SW,           E, 4);
GPIO(PM_SLP_S3_N,      E, 5);
GPIO(PM_SLP_S4_N,      E, 6);
GPIO(CORE_PWROK,       E, 7);

GPIO(EC_PROCHOT,       F, 0);
GPIO(ACIN,             F, 1);
GPIO(LID_SW_N,         F, 2);

GPIO(V1P8_ON,          G, 1);
GPIO(V1P5S_ON,         G, 6);

GPIO(V1P0_ON,          H, 0);

GPIO(V5_ON,            J, 4);

// GPB7 (PWR_KEEP) latches system power on battery.
GPIO(SMC_SHUTDOWN_N,   B, 7);

void gpio_init(void)
{
    GCR = 0x06;

    GPDRA = 0xC4;
    GPCRA0 = GPIO_OUT;
    GPCRA1 = GPIO_OUT;
    GPCRA2 = GPIO_OUT;
    GPCRA3 = GPIO_IN;
    GPCRA4 = GPIO_OUT;
    GPCRA5 = GPIO_OUT;
    GPCRA6 = GPIO_OUT;
    GPCRA7 = GPIO_OUT;

    GPDRB = 0x80;
    GPCRB0 = GPIO_IN;
    GPCRB1 = GPIO_OUT;
    GPCRB2 = GPIO_OUT;
    GPCRB3 = GPIO_ALT | GPIO_UP;
    GPCRB4 = GPIO_ALT | GPIO_UP;
    GPCRB5 = GPIO_OUT;
    GPCRB6 = GPIO_OUT;
    GPCRB7 = GPIO_OUT;

    GPDRC = 0x06;
    GPCRC0 = GPIO_OUT;
    GPCRC1 = GPIO_ALT;
    GPCRC2 = GPIO_ALT;
    GPCRC3 = GPIO_OUT;
    GPCRC4 = GPIO_OUT;
    GPCRC5 = GPIO_OUT;
    GPCRC6 = GPIO_IN;
    GPCRC7 = GPIO_IN;

    GPDRD = 0x98;
    GPCRD0 = GPIO_OUT;
    GPCRD1 = GPIO_OUT;
    GPCRD2 = GPIO_ALT;
    GPCRD3 = GPIO_OUT;
    GPCRD4 = GPIO_OUT;
    GPCRD5 = GPIO_OUT;
    GPCRD6 = GPIO_OUT;
    GPCRD7 = GPIO_OUT;

    GPDRE = 0x00;
    GPCRE0 = GPIO_OUT;
    GPCRE1 = GPIO_OUT;
    GPCRE2 = GPIO_OUT;
    GPCRE3 = GPIO_OUT;
    GPCRE4 = GPIO_IN;
    GPCRE5 = GPIO_IN | GPIO_DOWN;
    GPCRE6 = GPIO_IN | GPIO_DOWN;
    GPCRE7 = GPIO_OUT;

    GPDRF = 0x86;
    GPCRF0 = GPIO_OUT;
    GPCRF1 = GPIO_IN;
    GPCRF2 = GPIO_IN;
    GPCRF3 = GPIO_IN;
    GPCRF4 = GPIO_ALT;
    GPCRF5 = GPIO_ALT;
    GPCRF6 = GPIO_OUT;
    GPCRF7 = GPIO_OUT;

    GPCRG0 = GPIO_IN;
    GPCRG1 = GPIO_OUT;
    GPCRG2 = GPIO_ALT;
    GPCRG6 = GPIO_OUT;

    GPCRH0 = GPIO_OUT;
    GPCRH1 = GPIO_IN;
    GPCRH2 = GPIO_IN;
    GPCRH3 = GPIO_IN;
    GPCRH4 = GPIO_IN;
    GPCRH5 = GPIO_IN;
    GPCRH6 = GPIO_IN;

    GPDRJ = 0x08;
    GPCRJ0 = GPIO_IN;
    GPCRJ1 = GPIO_IN;
    GPCRJ2 = GPIO_IN;
    GPCRJ3 = GPIO_OUT;
    GPCRJ4 = GPIO_OUT;
    GPCRJ5 = GPIO_OUT;
    GPCRJ6 = GPIO_IN;
    GPCRJ7 = GPIO_OUT;
}

void gpio_debug(void)
{
}
