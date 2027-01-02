# Nodavelyx

Open-source modular IoT and embedded systems platform.

Nodavelyx is a long-term engineering project for building connected devices end to end. Its planned shape is a polyglot monorepo with firmware, a backend, a web client, hardware design, and versioned device protocols. Each domain is added only when it has real code. Today the implemented domain is ESP32 firmware, developed on a desk prototype called **JARVIS**.

## Status

| | |
|---|---|
| Firmware version | 0.4.0 |
| Current milestone | Phase 4, Wi-Fi discovery and OLED interface |
| Implementation | Complete for discovery and the current display |
| Local hardware validation | One 125-second capture on the prototype; see [bring-up](docs/bring-up.md) |
| Pending validation | DHT11 accuracy, physical fault recovery, long-term stability, actual Wi-Fi connection |

## Features

Implemented in firmware 0.4.0:

- **Environment monitoring:** temperature and relative humidity from a DHT11 every 2 seconds.
- **Light monitoring:** bright or dark state from a digital light sensor every second.
- **OLED dashboard:** live readings on a 128x64 dual-color panel, with a yellow system header and a blue content area.
- **Wi-Fi discovery:** one scan of nearby access points after startup. The device does not join a network.
- **Serial logging:** startup diagnostics, peripheral status, scan results, and every reading.
- **Fault isolation:** one failed peripheral does not stop the others. Failed reads are retried on the sensor schedule.
- **Startup sequence:** a compact cat animation, then the scan or its results, then the dashboard.

Not implemented:

- Joining a Wi-Fi network, storing credentials, or using the internet.
- HTTP, MQTT, WebSocket, backend, or OTA updates.
- Recurring Wi-Fi scans.

## Hardware

| Component | Connection | Interface |
|---|---|---|
| ESP32-WROOM-32 development board | USB | Power and serial |
| OLED display, SSD1306-compatible 128x64, dual-color | GPIO21 (SDA), GPIO22 (SCL) | I2C at `0x3C` |
| DHT11 temperature and humidity sensor | GPIO18 | Single-wire |
| Digital light sensor | GPIO19 | Digital input |

![Wiring diagram of the ESP32 connected to the OLED, DHT11, and light sensor](docs/hardware/wiring.svg)

See the [wiring guide](docs/hardware/wiring.md) for the full connection table and notes. Rows 0–15 of the panel appear yellow and rows 16–63 appear blue. Firmware cannot change those colors.

## Architecture

```mermaid
flowchart LR
    sensors["Light and DHT11 drivers"] --> poller["Sensor polling task"]
    poller --> serial["Serial log"]
    poller -->|latest readings| display["Display task"]
    wifi["Wi-Fi scan task"] -->|discovery snapshot| display
    display --> oled["OLED driver"]
```

The firmware is written in C on native ESP-IDF. Board settings, drivers, polling, discovery, and rendering live in separate components, and `app_main.c` wires them together. Sensor logic, discovery snapshots, and screen rendering are portable and tested on the host. Read more in [Architecture](docs/architecture.md) and [OLED interface](docs/oled.md).

## Getting started

### Prerequisites

- [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/get-started/) v5.5 with its toolchain
- A C11 compiler for host tests
- An ESP32 board wired as above and a USB data cable

### Build

```bash
. "${IDF_PATH:-$HOME/esp/esp-idf}/export.sh"
./scripts/firmware-build.sh
```

### Flash and monitor

Replace `PORT` with your serial device. Before the first flash, follow the [bring-up checklist](docs/bring-up.md).

```bash
idf.py -C firmware -p PORT flash
idf.py -C firmware -p PORT monitor
```

### Test

```bash
./scripts/firmware-host-test.sh
```

Host tests do not need ESP-IDF. SDK versions and environment notes are in [Development environment](docs/development.md).

## Wi-Fi discovery

After the display and poller start, firmware 0.4.0 initializes station mode, scans once, and keeps up to three strongest access points for the results screen. The dashboard then shows how many networks were found. A completed scan is not a connection: the header stays `OFFLINE`.

The scan task does not store credentials and does not call the connect API. After the one-shot scan the Wi-Fi driver remains initialized.

## OLED interface

The dashboard uses the full 128x64 framebuffer and native 5x7 text. Startup shows a 32x20 cat for 2 seconds, then a scanning animation or the results, and then returns to the dashboard. A failed sensor keeps any still-valid reading on screen and marks the failure in the footer. Details are in [OLED interface](docs/oled.md).

## Repository layout

```text
firmware/     ESP-IDF project, components, and host tests
scripts/      Build and test commands
docs/         Architecture, hardware, OLED, testing, roadmap, and ADRs
.github/      CI workflow
```

## Documentation

- [Architecture](docs/architecture.md)
- [OLED interface](docs/oled.md)
- [Hardware wiring](docs/hardware/wiring.md)
- [Development environment](docs/development.md)
- [ESP32 bring-up](docs/bring-up.md)
- [Testing](docs/testing.md)
- [Roadmap](docs/roadmap.md)
- [Changelog](CHANGELOG.md)
- [Contributing](CONTRIBUTING.md)

Architecture decision records:

1. [Polyglot monorepo](docs/adr/0001-polyglot-monorepo.md)
2. [Native ESP-IDF](docs/adr/0002-native-esp-idf.md)
3. [Firmware boundaries](docs/adr/0003-firmware-boundaries.md) (superseded)
4. [Sensor firmware foundation](docs/adr/0004-sensor-firmware-foundation.md)
5. [Integrated prototype peripherals](docs/adr/0005-integrated-prototype-peripherals.md)
6. [Display task and cat animation](docs/adr/0006-display-task-and-cat-animation.md)
7. [Wi-Fi discovery and screen lifecycle](docs/adr/0007-wifi-discovery-and-screen-lifecycle.md)

## Known limitations

- Validated on a single prototype in bounded captures.
- DHT11 readings have not been checked against a reference instrument.
- Driver recovery logic and host tests are not the same as a verified physical failure-and-recovery run.
- Light polarity is specific to the module used, and a disconnected light sensor cannot be detected.
- Wi-Fi discovery does not connect, and the firmware uses 2 MB of the board's 4 MB flash.
- The Wi-Fi driver stays initialized after the one-shot scan.

The full list is in [bring-up](docs/bring-up.md#remaining-limitations).

## Next steps

- Complete the remaining validation checks and secure the OLED wiring.
- Align the local and CI ESP-IDF versions.
- Later, add Wi-Fi connection, device protocols, a backend, and a web client.

See the [roadmap](docs/roadmap.md).

## License

[MIT](LICENSE)
