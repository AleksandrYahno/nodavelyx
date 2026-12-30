# Architecture

## Purpose

Nodavelyx is an open-source modular IoT and embedded systems platform. The long-term shape is a polyglot monorepo: firmware, a backend, a web client, hardware documentation, and versioned device contracts. Each part owns its build. This document describes the structure that exists now and the boundaries intended for later firmware work.

## Principles

- Keep each change as small as the problem. Do not add a framework, directory, or abstraction before a concrete caller needs it.
- Follow native ESP-IDF for firmware. The project does not wrap ESP-IDF in a private build system.
- `firmware/main/app_main.c` composes the application. It logs startup identity, initializes the display, binds the sensors, and starts the display and poller tasks.
- Dependencies between modules must be explicit and acyclic. Hardware-specific code stays separate from portable logic.
- Prefer C at the ESP-IDF boundary.

## Overview

```mermaid
flowchart LR
    subgraph main["main (composition root)"]
        app["app_main"]
    end
    board["board<br/>pins, polarity, OLED profile"] --> app

    subgraph poll["sensor_poll task, priority 5"]
        poller["sensor_poll"]
        light["sensor_light"]
        dht["sensor_dht11"]
        poller --> light
        poller --> dht
    end

    subgraph disp["screen task, priority 4"]
        sched["screen_manager"]
        dash["status_screen"]
        cat["cat_animation"]
        oled["oled"]
        sched --> dash
        sched --> cat
        sched --> oled
    end

    app -->|starts| poller
    app -->|starts| sched
    poller -->|snapshot copy| sched
    poller --> log["Serial log"]
    light --> hw1(["Light sensor"])
    dht --> hw2(["DHT11"])
    oled --> hw3(["OLED"])
```

## Components

| Path | Responsibility | Portable |
|---|---|---|
| `firmware/main/app_main.c` | Composition root and startup diagnostics | No |
| `firmware/components/board/` | Pins, light polarity, and OLED profile | Yes |
| `firmware/components/sensor/` | Sensor API and measurement types | Yes |
| `firmware/components/sensor_light/` | Input-only digital light sensor driver | No |
| `firmware/components/sensor_dht11/` | DHT11 temperature and humidity driver | No |
| `firmware/components/sensor_sim/` | Deterministic simulated sensor, not linked by `main` | Yes |
| `firmware/components/sensor_poll/` | FreeRTOS poller and reading logs | No |
| `firmware/components/oled/` | I2C OLED driver and framebuffer | Framebuffer only |
| `firmware/components/status_screen/` | Dashboard layout | Yes |
| `firmware/components/cat_animation/` | Cat animation frames and timing | Yes |
| `firmware/components/screen_manager/` | Screen schedule and display task | Schedule only |
| `firmware/host_test/` | Host tests and ESP-IDF stubs | Host only |

`firmware/CMakeLists.txt` sets version 0.3.0 and `MINIMAL_BUILD`, so every component declares its dependencies. Drivers privately require `esp_driver_gpio` or `esp_driver_i2c`. The application does not start a radio. Design rationale is in [ADR 0005](adr/0005-integrated-prototype-peripherals.md) and [ADR 0006](adr/0006-display-task-and-cat-animation.md).

## Board configuration

`board` is a single header. Only `app_main.c` reads it and passes the values to drivers and to the screen configuration. The physical wiring is in [hardware/wiring.md](hardware/wiring.md).

## Sensors and measurements

Operation status is the function return value. `sensor_reading_t` holds only successful-read data: `name`, `sequence`, and up to four typed measurements.

| Quantity | Unit |
|---|---|
| `SENSOR_QUANTITY_RAW` | Dimensionless, used by `sensor_sim` |
| `SENSOR_QUANTITY_DIGITAL_LEVEL` | 0 or 1 |
| `SENSOR_QUANTITY_TEMPERATURE` | Tenths of a degree Celsius |
| `SENSOR_QUANTITY_HUMIDITY` | Tenths of a percent relative humidity |

A failed read leaves the caller's output unchanged. The generic API zero-initializes a temporary reading, validates the measurements, and copies the temporary to the caller only after success.

Only `sensor_init()` writes `sensor.ready`. Bind functions validate arguments and install operations without initializing the sensor. Rebinding is allowed while `ready` is false. Sequence numbers are `uint32_t` and wrap from `UINT32_MAX` to zero.

- `sensor_light` configures an input without internal pulls and reports the raw level.
- `sensor_dht11` uses an open-drain line. It waits 1 s after initialization, allows at most one attempt per 1.5 s, bounds each edge wait, and checks the checksum and value range.

## Sensor polling task

Sensor objects live in static storage in `main`. One poller task at priority 5 serves up to four sensors on a 1000 ms cycle driven by `xTaskDelayUntil`. The light sensor is read every cycle. The DHT11 is read every 2000 ms, starting 2000 ms after the first cycle. Each result is logged over serial.

A missed deadline is logged, and the poller resynchronizes so later delays do not emit repeated catch-up samples. After resynchronization, one immediate follow-up sample may occur. `sensor_poll_start()` may be called once, from a single startup context, and is not thread-safe.

## Display task and data transfer

```mermaid
sequenceDiagram
    participant P as sensor_poll task
    participant S as Shared snapshot
    participant D as screen task
    participant O as OLED
    P->>S: Copy latest states (critical section)
    P->>D: Task notification
    D->>S: Copy states out (critical section)
    D->>D: Choose screen and render
    D->>O: Flush changed pixels
```

After each cycle the poller calls back into `main`, which builds a `screen_snapshot_t` and publishes it with `screen_task_publish()`. The lock covers only a memory copy, so the poller never waits for I2C.

`app_main` initializes the OLED and then hands it to the display task. From that point the display task is the only code that touches the `oled_t` object. It runs at priority 4 and sleeps on a timed notification until the next frame, the next screen change, new readings, or at most one second.

## Screens and animation

`screen_manager.c` derives the active screen from elapsed time: 15 seconds of dashboard, then 5 seconds of cat animation, repeating. The dashboard is redrawn from the latest snapshot, including on the first step after the animation.

`status_screen` shows temperature, humidity, and light. It maps the raw light level to `BRIGHT` or `DARK` using the polarity from `board`. It shows `--` before the first reading, `ERR` after a failure, and `N/A` if a sensor could not be bound.

`cat_animation` holds 12 pre-rendered 128x64 frames in read-only flash and advances every 140 ms. On other panel sizes the dashboard stays on screen.

The `oled` driver sends only the changed span of each 8-pixel page.

## Failure isolation and recovery

| Failure | Behavior | Recovery |
|---|---|---|
| Sensor bind fails | Logged, sensor skipped, `N/A` shown | None |
| Sensor init fails | Logged, `ERR` shown | Retried on the sensor's schedule |
| Sensor read fails | Logged, `ERR` shown, other sensors continue | Next scheduled read |
| Read requested too early | Skipped, previous state kept | Next scheduled read |
| OLED missing or transfer fails | Logged, polling continues | Retried every 10 s |
| OLED silently loses power | Not detected directly | Setup and full frame resent every 10 s |
| I2C bus creation fails | Logged, polling continues | None |
| Display task creation fails | Logged, polling continues | None |

Every I2C transfer and DHT11 edge wait has a timeout.

## Repository boundaries

| Path | State |
|---|---|
| `firmware/` | Implemented. ESP-IDF application with sensor and display components. |
| `scripts/` | Implemented. Build script and host-test script. |
| `docs/` | Implemented. Architecture, development, hardware wiring, roadmap, testing, bring-up, ADRs. |
| `.github/workflows/firmware.yml` | Compile check on the pinned `v5.5.7` image, plus a host-test job. |
| backend, web, hardware, protocols, infrastructure | Not created. |

## Firmware boundaries

| Boundary | Responsibility |
|---|---|
| Board support | `board` holds pins, light polarity, and the OLED profile. Module flash size and clocks may follow. |
| Drivers | `sensor_light`, `sensor_dht11`, and `oled`. |
| Services | `sensor_poll` schedules sampling. Configuration and telemetry do not exist yet. |
| Connectivity | Not implemented. Wi-Fi or other transports stay out of portable logic. |
| Application | `status_screen`, `cat_animation`, and `screen_manager`, which do not know pin assignments. |

`app_main` should keep calling those pieces rather than absorbing them.

## SDK versions

Local builds on the maintainer machine use ESP-IDF `release/v5.5` at revision `b5544a6f128`. That revision is 324 commits after tag `v5.5.7`.

The CI workflow pins Docker image `espressif/idf` tag `v5.5.7`, linux/amd64 manifest `sha256:0c586ef0d297a8f38ff30a7e43916173599c185733d1300c32fe4ed3d2078e6b`. That manifest was read from the registry index `sha256:aa17bee083eb2dddc80b9e42303da1b37c2339cec539fcb38ebf32c5c3e5cafe`, which lists `linux/amd64` and `linux/arm64`. GitHub-hosted `ubuntu-24.04` is linux/amd64, so the workflow pins the amd64 manifest rather than the index.

The image sets `IDF_PATH=/opt/esp/idf`. Its entrypoint sources `export.sh` and then runs the job command. The build script uses that environment. If `idf.py` is not on `PATH`, the script sources `export.sh` itself. If `idf.py` is on `PATH` but outside `IDF_PATH`, the script stops. ESP-IDF selects Python and the toolchain.

Image digests and activation steps are in [development.md](development.md). These SDKs are not identical. Object code, component versions, and toolchain patch levels can differ. Bringing the local checkout and the CI image onto one revision is tracked as future work in the roadmap. This repository does not retarget or reinstall the local SDK.

## Hardware validation

The target name `esp32` selects the ESP32 chip family. It does not select a module flash size or a pinout. `sdkconfig.defaults` leaves flash size on the ESP-IDF default of 2 MB, while the prototype has 4 MB. Compilation, host tests, QEMU emulation, flashing, device boot, and verified runtime behavior remain separate results.

Firmware 0.1.0, 0.2.0, and 0.3.0 have run on one physical ESP32-D0WD-V3. Firmware 0.1.0 is preserved by tag `firmware-0.1.0`. Results and limitations are in [bring-up.md](bring-up.md).
