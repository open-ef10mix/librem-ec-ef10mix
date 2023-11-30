# SPDX-License-Identifier: GPL-3.0-only

EC=it5570e

# TODO for build: keymap.h, default.c
KEYMAP?=default
SRC+=$(BOARD_DIR)/keymap/$(KEYMAP).c

# TODO: kbled

# Set charger I2C bus
CFLAGS+=-DI2C_SMBUS=I2C_1

# Set I2C bus for debug output
# Connects to CN2964, at top edge of board near MH7 hole.
# Pinout: 1-dat, 2-clk, 3-gnd.  3.3V
CFLAGS+=-DI2C_DEBUG_BUS=I2C_1

# TODO: Feature enables
CFLAGS+=-DEC_ESPI=1
CFLAGS+=-DHAVE_XLP_OUT=0

# TODO: Custom fan curve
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
# TODO: Set CPU power limits in watts
CFLAGS+=\
	-DPOWER_LIMIT_AC=65 \
	-DPOWER_LIMIT_DC=25 \
	-DPOWER_LIMIT_DC_LOW=10

# Configuration flags in signature
# Check full 128 KB and mirror to e-flash automatically, blink PWM0 (power LED)
CFLAGS+=\
	-DSIGNATURE_MIRROR_CHECK_KB=128

# It'd be ideal to enable mirror PWM blinking (-DSIGNATURE_ENABLE_MIRROR_PWM),
# but this applies configuration to pin A0 that interferes with normal use
# later, resetting GPIO/PWM doesn't clear it.  (GPCRA0 is set to a reserved mode
# that seems impossible to disable.)

# Add purism common code
include src/board/purism/common/common.mk
