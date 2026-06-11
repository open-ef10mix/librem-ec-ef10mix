# SPDX-License-Identifier: GPL-3.0-only

EC=it8528e

# Add keymap to src
KEYMAP?=default
SRC+=$(BOARD_DIR)/keymap/$(KEYMAP).c

# Set keyboard LED mechanism
KBLED=white_pwm
# Librem 14 has combined power/charge LEDs
LEDS=combined

# Set charger I2C bus
CFLAGS+=-DI2C_SMBUS=I2C_3
# Charger is powered on battery
CFLAGS+=-DBQ24715_BATTERY_POWERED=1
# IDPM is not used on Librem 14
CFLAGS+=-DBQ24715_NO_IDPM=1

# Set battery I2C bus
CFLAGS+=-DI2C_BATTERY=I2C_0

# Set I2C bus for debug output
CFLAGS+=-DI2C_DEBUG_BUS=I2C_0

CFLAGS+=-DHAVE_LED_CAPS_LOCK=1
CFLAGS+=-DHAVE_LID_SW=1
CFLAGS+=-DHAVE_LED_WLAN=1
CFLAGS+=-DHAVE_JACK_DETECT=1
CFLAGS+=-DHAVE_POWER_ETH_ON=1
CFLAGS+=-DHAVE_POWER_TP_ON=1
CFLAGS+=-DHAVE_XLP_OUT=0
CFLAGS+=-DHAVE_PWM_FAN1=1

# RGB LED white point.  The Librem 14 RGB LED was not calibrated.
CFLAGS+=-DBOARD_RGB_WHITE=0xFFFFFF

# Custom fan curve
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
# Set CPU power limits in watts
CFLAGS+=\
	-DPOWER_LIMIT_AC=35 \
	-DPOWER_LIMIT_DC=25 \
	-DPOWER_LIMIT_DC_LOW=10

# Add purism common code
include src/board/purism/common/common.mk
