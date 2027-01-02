# Prototype wiring

This page describes the assembled JARVIS prototype used with firmware 0.3.0 and 0.4.0. The firmware pin assignments live in [`firmware/components/board/include/board.h`](../../firmware/components/board/include/board.h). Update both together.

![Wiring diagram of the ESP32 connected to the OLED, DHT11, and light sensor](wiring.svg)

The diagram shows logical connections. It does not show physical pin positions or pin order, which vary between boards and modules. Follow the labels printed on your hardware.

## Connections

| Peripheral | Pin | ESP32 connection | Firmware setting |
|---|---|---|---|
| OLED | VCC | 3V3 | |
| OLED | GND | GND | |
| OLED | SDA | GPIO21 | `BOARD_I2C_SDA_GPIO` |
| OLED | SCL | GPIO22 | `BOARD_I2C_SCL_GPIO` |
| DHT11 | VCC | 3V3 | |
| DHT11 | GND | GND | |
| DHT11 | DATA | GPIO18 | `BOARD_DHT11_GPIO` |
| Light sensor | VCC | 3V3 | |
| Light sensor | GND | GND | |
| Light sensor | DO | GPIO19 | `BOARD_LIGHT_SENSOR_GPIO` |
| Light sensor | AO | Not connected | |

All three peripherals share the board's 3.3 V supply and ground. The board is powered over USB.

## Interfaces

| Peripheral | Interface | Direction | Firmware configuration |
|---|---|---|---|
| OLED | I2C | ESP32 to display | 100 kHz, internal pull-ups enabled |
| DHT11 | DHT single-wire protocol | Bidirectional | Open-drain with internal pull-up, read every 2 s |
| Light sensor | Digital level | Sensor to ESP32 | Input only, internal pulls disabled, read every 1 s |

GPIO18, GPIO19, GPIO21, and GPIO22 are general-purpose pins on the classic ESP32. None of them is a boot strapping, flash, or console UART pin.

## Peripherals

### Controller board

An ESP32-WROOM-32 development board. The chip identifies as ESP32-D0WD-V3, revision 3.1, with 4 MB of flash. See [bring-up](../bring-up.md#observed-physical-hardware) for the recorded details.

### OLED display

- I2C address: `0x3C`, found by the bus scan at boot. The firmware accepts a single device at `0x3C` or `0x3D`.
- Profile: SSD1306-compatible, 128x64 pixels. The profile was confirmed visually.
- The glass is dual-color. Rows 0–15 appear yellow and rows 16–63 appear blue. Firmware writes a monochrome framebuffer and cannot change those colors.
- Firmware 0.4.0 uses the yellow band as the system header and the blue band as content.
- The exact controller chip was not identified, because it cannot be read reliably over I2C.
- The connections on this prototype are temporary and unsoldered.

### DHT11

Reports temperature and relative humidity. The sensor on this prototype returns tenths of a degree. Whether the module carries its own pull-up resistor was not recorded.

### Light sensor

A digital light sensor module of unrecorded model. Only its digital output is used.

| DO level | Meaning | Shown on OLED |
|---|---|---|
| LOW (0) | Bright conditions | `BRIGHT` |
| HIGH (1) | Darkness | `DARK` |

This polarity was verified on the prototype and is set by `BOARD_LIGHT_SENSOR_DARK_LEVEL`. The serial log keeps the raw level. Check the polarity again if the module is replaced.

## Before powering on

- Disconnect USB before changing any wiring.
- Check each module's pin labels. VCC and GND order differs between OLED modules.
- Power every peripheral from 3V3. ESP32 GPIO pins are not 5 V tolerant.
- Make sure loose leads cannot touch neighboring pins.
