# SPDX-License-Identifier: GPL-3.0-only

EC=it5570e

KEYMAP?=default
SRC+=$(BOARD_DIR)/keymap/$(KEYMAP).c

KBLED=white_pwm
LEDS=separate

# Set charger and battery I2C bus
CFLAGS+=-DI2C_SMBUS=I2C_1
CFLAGS+=-DI2C_BATTERY=I2C_1

# Set I2C bus for debug output
# Connects to CN2964, at top edge of board near MH7 hole.
# Pinout: 1-dat, 2-clk, 3-gnd.  3.3V
CFLAGS+=-DI2C_DEBUG_BUS=I2C_1

# Feature enables
CFLAGS+=-DEC_ESPI=1
CFLAGS+=-DHAVE_LED_CAPS_LOCK_N=1
CFLAGS+=-DHAVE_LID_SW_N=1
CFLAGS+=-DHAVE_LED_WLAN_N=1
CFLAGS+=-DHAVE_SLP_SUS_N=1
CFLAGS+=-DHAVE_XLP_OUT=0
CFLAGS+=-DCYP_BCRHPI=1
CFLAGS+=-DLACK_RTC_WELL_BATTERY=1

# RGB LED white point.  The RGB LED is much brighter and skews towards green;
# this calibration matches the white indicator LEDs very closely.
CFLAGS+=-DBOARD_RGB_WHITE=0x804080

CFLAGS+=-DBOARD_HEATUP=5
CFLAGS+=-DBOARD_COOLDOWN=20
CFLAGS+=-DBOARD_FAN_POINTS="\
	FAN_POINT(50, 20), \
	FAN_POINT(55, 25), \
	FAN_POINT(60, 30), \
	FAN_POINT(65, 40), \
	FAN_POINT(70, 50), \
	FAN_POINT(75, 60), \
	FAN_POINT(80, 75), \
	FAN_POINT(85, 90), \
	FAN_POINT(90, 100) \
"

# Configuration flags in signature
#
# Check and mirror 64 KB - the current code size limit.  The mirror size from
# SPI (not e-flash) is used if they differ, so we can change this at any time
# if needed.  Custom keymap data will be preserved when e-flash is updated by
# hardware mirror since it is above 64 KB.
#
# Enabling hardware PWM blink would be nice, but it causes issues controlling
# the power LED later - evidently it puts the power LED into a reserved mode,
# and reconfiguring it later does not always work.
CFLAGS+=\
	-DSIGNATURE_MIRROR_CHECK_KB=64

# Add purism common code
include src/board/purism/common/common.mk
