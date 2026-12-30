# Nodavelyx

Open-source modular IoT and embedded systems platform.

Nodavelyx is a long-term engineering project for building connected devices end to end. Its planned shape is a polyglot monorepo with firmware, a backend, a web client, hardware design, and versioned device protocols. Each domain is added only when it has real code. Today the implemented domain is ESP32 firmware, developed on a desk prototype called **JARVIS**.

## Status

| | |
|---|---|
| Firmware version | 0.3.0 |
| Current milestone | Phase 3, integrated hardware prototype |
| Implementation | Complete |
| Local hardware validation | Complete on one prototype |
| Pending validation | DHT11 accuracy, on-device fault handling, long-term stability |

## Features

- **Environment monitoring:** temperature and relative humidity from a DHT11 every 2 seconds.
- **Light monitoring:** bright or dark state from a digital light sensor every second.
- **OLED dashboard:** live readings, with clear placeholders for pending or failed sensors.
- **Serial logging:** startup diagnostics, peripheral status, and every reading.
- **Fault isolation:** one failed peripheral does not stop the others, and most failures are retried automatically.
- **A resident cat:** after every 15 seconds of dashboard, an animated pixel-art cat takes over the screen for 5 seconds. It blinks, sways its tail, and says "MEOW!" while sensor polling continues.

## Hardware

| Component | Connection | Interface |
|---|---|---|
| ESP32-WROOM-32 development board | USB | Power and serial |
| OLED display, SSD1306-compatible 128x64 | GPIO21 (SDA), GPIO22 (SCL) | I2C at `0x3C` |
| DHT11 temperature and humidity sensor | GPIO18 | Single-wire |
| Digital light sensor | GPIO19 | Digital input |

![Wiring diagram of the ESP32 connected to the OLED, DHT11, and light sensor](docs/hardware/wiring.svg)

See the [wiring guide](docs/hardware/wiring.md) for the full connection table and notes.

## Architecture

```mermaid
flowchart LR
    sensors["Light and DHT11 drivers"] --> poller["Sensor polling task"]
    poller --> serial["Serial log"]
    poller -->|latest readings| display["Display task"]
    display --> oled["OLED driver"]
```

The firmware is written in C on native ESP-IDF. Board settings, drivers, polling, and rendering live in separate components, and `app_main.c` wires them together. Sensor logic and screen rendering are portable and tested on the host. Read more in [Architecture](docs/architecture.md).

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

## Repository layout

```text
firmware/     ESP-IDF project, components, and host tests
scripts/      Build and test commands
docs/         Architecture, hardware, testing, roadmap, and ADRs
.github/      CI workflow
```

## Documentation

- [Architecture](docs/architecture.md)
- [Hardware wiring](docs/hardware/wiring.md)
- [Development environment](docs/development.md)
- [ESP32 bring-up](docs/bring-up.md)
- [Testing](docs/testing.md)
- [Roadmap](docs/roadmap.md)
- [Contributing](CONTRIBUTING.md)

Architecture decision records:

1. [Polyglot monorepo](docs/adr/0001-polyglot-monorepo.md)
2. [Native ESP-IDF](docs/adr/0002-native-esp-idf.md)
3. [Firmware boundaries](docs/adr/0003-firmware-boundaries.md) (superseded)
4. [Sensor firmware foundation](docs/adr/0004-sensor-firmware-foundation.md)
5. [Integrated prototype peripherals](docs/adr/0005-integrated-prototype-peripherals.md)
6. [Display task and cat animation](docs/adr/0006-display-task-and-cat-animation.md)

## Known limitations

- Validated on a single prototype in runs of about one minute.
- DHT11 readings have not been checked against a reference instrument.
- Fault recovery has been tested only on the host.
- Light polarity is specific to the module used, and a disconnected light sensor cannot be detected.
- No network connectivity yet, and the firmware uses 2 MB of the board's 4 MB flash.

The full list is in [bring-up](docs/bring-up.md#remaining-limitations).

## Next steps

- Complete the remaining validation checks and secure the OLED wiring.
- Align the local and CI ESP-IDF versions.
- Later, add connectivity, device protocols, a backend, and a web client.

See the [roadmap](docs/roadmap.md).

## License

[MIT](LICENSE)
