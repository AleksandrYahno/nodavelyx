#pragma once

/*
 * Board definition for the ESP32-WROOM-32 prototype.
 * Pin assignments and module facts live here. Drivers receive them from the
 * caller. Wiring is documented in docs/hardware/wiring.md.
 */

/* Digital output (DO) of the light sensor module. Input only. */
#define BOARD_LIGHT_SENSOR_GPIO 19

/* Level verified on this module: 1 in darkness, 0 in bright light. */
#define BOARD_LIGHT_SENSOR_DARK_LEVEL 1

/* DHT11 single-wire data line. */
#define BOARD_DHT11_GPIO 18

/* I2C bus for the OLED display. */
#define BOARD_I2C_SDA_GPIO 21
#define BOARD_I2C_SCL_GPIO 22

/*
 * OLED profile. The I2C address is discovered at boot, but the controller and
 * resolution cannot be read over I2C. Supported profiles are SSD1306 128x64,
 * SSD1306 128x32, and SH1106 128x64. This profile was confirmed visually on
 * the prototype. Set BOARD_OLED_PROFILE_VERIFIED to 0 for an unknown panel to
 * log a warning and draw a border around the assumed area.
 */
#define BOARD_OLED_IS_SH1106 0
#define BOARD_OLED_WIDTH 128
#define BOARD_OLED_HEIGHT 64
#define BOARD_OLED_PROFILE_VERIFIED 1
