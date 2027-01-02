# ADR 0005: Integrated prototype peripherals

Status: Accepted, amended by ADR 0006 and ADR 0007
Date: 2026-12-30
Amends: ADR 0004

## Context

ADR 0004 introduced the portable sensor API with one simulated sensor, one value per reading, and one polled sensor. It rejected a real driver without hardware and a second poller. The ESP32-WROOM-32 prototype now carries a digital light sensor, a DHT11, and an I2C OLED display, all powered from 3.3 V. Wiring is in [hardware/wiring.md](../hardware/wiring.md).

## Decision

Firmware 0.3.0 supports all three peripherals in one image.

- `board` is a header-only definition of pin assignments, light sensor polarity, and the OLED profile. Drivers receive these facts from `app_main.c` and do not depend on `board`.
- `sensor_reading_t` holds up to four typed measurements. Each quantity fixes its unit: raw, digital level, temperature in tenths of a degree Celsius, and relative humidity in tenths of a percent. `sensor_read()` rejects an empty, oversized, or unknown measurement set.
- `sensor_light` configures its pin as an input with internal pulls and interrupts disabled. It reports the raw level, and the serial log shows that raw level. Only `status_screen` interprets it, using the polarity from `board`.
- `sensor_dht11` drives its pin open-drain with the internal pull-up. It enforces a 1 s power-up delay and at least 1.5 s between attempts, bounds every edge wait, and validates the checksum and range.
- `sensor_poll` remains one task. It polls up to four sensors on individual schedules, retries failed initialization, and isolates failures per sensor. An optional callback runs in the same task after each cycle.
- `oled` owns the I2C bus and a small SSD1306/SH1106 driver with bounded timeouts. `esp_lcd` was not used because it has no SH1106 support and its I2C transfers wait forever by default.
- `status_screen` is portable code that draws the latest readings.

The OLED address is discovered by scanning. Only a single device at 0x3C or 0x3D is driven. The controller and resolution cannot be read reliably over I2C, so `board` declares them together with a flag that records whether they were confirmed visually. An unverified profile logs a warning and draws a border around the assumed area.

No peripheral failure is fatal. A failed sensor is retried on its schedule and shown as `ERR`. A failed display is retried periodically while polling continues.

`sensor_sim` remains in the tree and in the host tests. `main` no longer links it. Host tests compile the unmodified drivers and poller against stubs in `firmware/host_test/stubs/`.

In the first version of this design the poller callback drew the screen. [ADR 0006](0006-display-task-and-cat-animation.md) moved drawing to a separate task before release. The configured flash size and partition table stay on the ESP-IDF defaults. The other contracts in ADR 0004 remain in force.

## Consequences

All sensors share one task, so each driver must bound its blocking time. A DHT11 read takes about 30 ms and masks interrupts on one core for about 5 ms. Future timing-sensitive work, such as radio use, may need a capture method that does not mask interrupts.

A disconnected light sensor still produces readings. Successful initialization of any peripheral does not by itself prove that it works. Light polarity depends on the module, so replacing it requires checking `BOARD_LIGHT_SENSOR_DARK_LEVEL`.

Firmware 0.2.0 with simulated readings can be rebuilt from commit `b3641b4139678c99805a5a20bf61c881bf5b05c2`.
