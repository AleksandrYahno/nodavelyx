# Architecture

## Purpose

Nodavelyx is an open-source modular IoT and embedded systems platform. The long-term shape is a polyglot monorepo: firmware, a backend, a web client, hardware documentation, and versioned device contracts. Each part owns its build. This document describes the structure that exists now and the boundaries intended for later firmware work.

## Principles

- Keep each change as small as the problem. Do not add a framework, directory, or abstraction before a concrete caller needs it.
- Follow native ESP-IDF for firmware. The project does not wrap ESP-IDF in a private build system.
- `firmware/main/app_main.c` composes the application. It logs startup identity, initializes the display, binds the sensors, starts the display and poller tasks, and then starts one Wi-Fi scan.
- Dependencies between modules must be explicit and acyclic. Hardware-specific code stays separate from portable logic.
- Prefer C at the ESP-IDF boundary.

## Overview

```mermaid
flowchart LR
    subgraph main["main (composition root)"]
        app["app_main"]
    end
    board["board<br/>pins, polarity, OLED profile"] --> app

    subgraph poll["sensor_poll task, priority 5, stack 4096"]
        poller["sensor_poll"]
        light["sensor_light"]
        dht["sensor_dht11"]
        poller --> light
        poller --> dht
    end

    subgraph disp["screen task, priority 4, stack 4096"]
        sched["screen_manager"]
        dash["status_screen"]
        cat["cat_animation"]
        oled["oled"]
        sched --> dash
        sched --> cat
        sched --> oled
    end

    subgraph radio["wifi_scan task, priority 3, stack 8192"]
        scan["wifi_scan"]
        snap["wifi_discovery snapshot"]
        scan --> snap
    end

    app -->|starts| poller
    app -->|starts| sched
    app -->|starts| scan
    poller -->|sensor snapshot| sched
    snap -->|copied by display task| sched
    poller --> log["Serial log"]
    scan --> log
    light --> hw1(["Light sensor"])
    dht --> hw2(["DHT11"])
    oled --> hw3(["OLED"])
    scan --> hw4(["Wi-Fi radio"])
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
| `firmware/components/status_screen/` | Dashboard, results, and connection-state drawing | Yes |
| `firmware/components/cat_animation/` | Compact cat frames and timing | Yes |
| `firmware/components/screen_manager/` | Screen schedule and display task | Schedule only |
| `firmware/components/wifi_scan/` | One-shot scan task and portable discovery snapshot | Snapshot helpers only |
| `firmware/host_test/` | Host tests and ESP-IDF stubs | Host only |

`firmware/CMakeLists.txt` sets version 0.4.0 and `MINIMAL_BUILD`, so every component declares its dependencies. Drivers privately require `esp_driver_gpio` or `esp_driver_i2c`. `wifi_scan` privately requires NVS, netif, the event loop, and the Wi-Fi driver. Design rationale is in [ADR 0005](adr/0005-integrated-prototype-peripherals.md), [ADR 0006](adr/0006-display-task-and-cat-animation.md), and [ADR 0007](adr/0007-wifi-discovery-and-screen-lifecycle.md).

`status_screen` currently lists `wifi_scan` as a component requirement because it includes the portable discovery header that lives in that component. Host tests compile only `wifi_discovery.c` from that directory.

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
- `sensor_dht11` uses an open-drain line. It waits 1 s after initialization, allows at most one attempt per 1.5 s, bounds each edge wait, and checks the checksum and value range. A failed read releases the line. After three consecutive failures it reconfigures the pin and keeps retrying. A read blocks for about 30 ms and masks interrupts on one core for up to about 6 ms.

## Sensor polling task

Sensor objects live in static storage in `main`. One poller task at priority 5 with a 4096-byte stack serves up to four sensors on a 1000 ms cycle driven by `xTaskDelayUntil`. The light sensor is read every cycle. The DHT11 is read every 2000 ms, starting 2000 ms after the first cycle. Each successful result is logged over serial. Failures are logged on the first occurrence and then every eighth consecutive failure.

Each published `sensor_state_t` carries `consecutive_failures`. A successful read clears that counter. A `SENSOR_ERR_NOT_READY` result keeps the previous state and does not increment the counter.

A missed deadline is logged, and the poller resynchronizes so later delays do not emit repeated catch-up samples. After resynchronization, one immediate follow-up sample may occur. `sensor_poll_start()` may be called once, from a single startup context, and is not thread-safe.

## Display task and data transfer

```mermaid
sequenceDiagram
    participant P as sensor_poll task
    participant W as wifi_scan task
    participant S as Shared sensor snapshot
    participant D as screen task
    participant O as OLED
    P->>S: Copy latest sensor states (critical section)
    P->>D: Task notification
    D->>S: Copy sensor states out (critical section)
    D->>W: Copy discovery snapshot (critical section)
    D->>D: Choose screen and render
    D->>O: Flush changed pixels
```

After each cycle the poller calls back into `main`, which builds a `screen_snapshot_t` of the sensor states and publishes it with `screen_task_publish()`. The lock covers only a memory copy, so the poller never waits for I2C.

The display task copies that sensor snapshot, then copies the latest discovery snapshot from `wifi_scan_get_snapshot()`. Connection state is not published by the poller or the scan task. The zero-initialized connection snapshot stays `DISCONNECTED`.

`app_main` initializes the OLED and then hands it to the display task. From that point the display task is the only code that touches the `oled_t` object. It runs at priority 4 with a 4096-byte stack and sleeps on a timed notification until the next frame, the next screen change, new readings, or at most one second.

## Wi-Fi initialization and discovery

`wifi_scan_start()` creates one task at priority 3 with an 8192-byte stack and returns immediately. The task:

1. Publishes `INITIALIZING`.
2. Initializes NVS. On failure it logs the error, does not erase NVS, publishes `FAILED`, and exits.
3. Initializes netif, creates the default event loop when needed, creates the station interface with checked `esp_netif_new()`, attach, and default-handler calls, registers a Wi-Fi event handler, initializes the driver, stores configuration in RAM, sets station mode, and starts Wi-Fi. It does not call `esp_netif_create_default_wifi_sta()`.
4. Waits up to 5 seconds for station start, then starts one asynchronous scan with a 20 second completion timeout.
5. Copies at most three strongest access points into the snapshot, logs up to 32 records with control and non-ASCII SSID bytes replaced, releases driver scan memory, unregisters the event handler, releases the scan event group, and deletes itself.

The task never calls `esp_wifi_connect`, never reads or writes credentials, and never touches the OLED. Recoverable initialization errors are checked, unwound, and published as `FAILED`. Internal fatal assertions inside ESP-IDF cannot be universally intercepted. Initialization failure does not stop the poller or display task. After a successful initialization the Wi-Fi driver, station interface, and default event loop remain allocated. The scan event group is deleted only after the scan handler cannot run, or after this task has destroyed an event loop it created. A later connection feature could reuse that station interface. Discovery results must not be treated as association. A completed scan is published only when every reported access point was retrieved. Zero networks is success.

Discovery states are `IDLE`, `INITIALIZING`, `SCANNING`, `COMPLETED`, and `FAILED`. The snapshot is owned by `wifi_scan` and copied out under a short critical section. SSIDs used on the OLED are copied, truncated to 32 characters, uppercased, and sanitized so unsupported bytes become `?`. Serial logs keep a bounded copy and replace control or non-ASCII bytes with `?`. Equal RSSI keeps the earlier access point ahead.

## Screens and animation

`screen_manager.c` owns the screen lifecycle. Startup always shows the compact cat for 2000 ms after the first successful flush. Results and scan-failure durations also start after those screens are successfully flushed. If the OLED never accepts a frame, a 10000 ms fallback keeps startup moving. Discovery screens follow, then the dashboard stays visible. Details and coordinates are in [oled.md](oled.md).

| Screen | When it is shown |
|---|---|
| Boot cat | From start until 2000 ms after the first successful flush |
| Scan cat | After boot while discovery is initializing or scanning |
| Results | After a completed scan, for 5000 ms |
| Scan failure | After a failed scan or a 30000 ms wait from the first successful boot flush, for 1500 ms after that screen is flushed |
| Dashboard | After startup, while at least one bound sensor has a usable reading |
| Failure cat | After startup, when no bound sensor has a usable reading |

`status_screen` shows temperature, humidity, light, and the last-scan count. It maps the raw light level to `BRIGHT` or `DARK` using the polarity from `board`. It shows `--` before the first reading or after a failure, and `N/A` if a sensor could not be bound. A completed scan never produces an `ONLINE` header.

`cat_animation` draws original 32x20 artwork at `(48, 20)` and advances every 140 ms. Twelve frames make one loop. On other panel sizes the dashboard stays on screen.

The `oled` driver sends only the changed span of each 8-pixel page.

## Failure isolation and recovery

| Failure | Behavior | Recovery |
|---|---|---|
| Sensor bind fails | Logged, sensor skipped, `N/A` shown | None |
| Sensor init fails | Logged, retried on the sensor's schedule | Next scheduled init |
| Sensor read fails | Logged, `--` shown for that sensor, other sensors continue | Next scheduled read |
| One sensor fails and another succeeds | Dashboard keeps the valid reading and shows `RETRYING` or `UNAVAILABLE` | Next successful read of the failed sensor |
| Both sensors fail | Compact cat with `RETRYING` or `UNAVAILABLE` | First later successful reading |
| Read requested too early | Skipped, previous state kept | Next scheduled read |
| OLED missing or transfer fails | Logged, polling continues | Retried every 10 s |
| OLED silently loses power | Not detected directly | Setup and full frame resent every 10 s |
| I2C bus creation fails | Logged, polling continues | None |
| Display task creation fails | Logged, polling continues | None |
| Wi-Fi start or scan fails | Logged, failure screen, then dashboard | None in this firmware |
| NVS init fails | Logged, NVS is not erased, scan skipped | None |

`UNAVAILABLE` starts at five consecutive failures. Every I2C transfer and DHT11 edge wait has a timeout.

## Repository boundaries

| Path | State |
|---|---|
| `firmware/` | Implemented. ESP-IDF application with sensor, display, and discovery components. |
| `scripts/` | Implemented. Build script and host-test script. |
| `docs/` | Implemented. Architecture, development, hardware wiring, OLED interface, roadmap, testing, bring-up, ADRs. |
| `.github/workflows/firmware.yml` | Compile check on the pinned `v5.5.7` image, plus a host-test job. |
| backend, web, hardware, protocols, infrastructure | Not created. |

## Firmware boundaries

| Boundary | Responsibility |
|---|---|
| Board support | `board` holds pins, light polarity, and the OLED profile. Module flash size and clocks may follow. |
| Drivers | `sensor_light`, `sensor_dht11`, `oled`, and the ESP-IDF side of `wifi_scan`. |
| Services | `sensor_poll` schedules sampling. `wifi_scan` runs one discovery. Configuration and telemetry do not exist yet. |
| Connectivity | Discovery is implemented. Association, credentials, and transports are not. |
| Application | `status_screen`, `cat_animation`, and `screen_manager`, which do not know pin assignments. |

`app_main` should keep calling those pieces rather than absorbing them.

## SDK versions

Local builds on the maintainer machine use ESP-IDF `release/v5.5` at revision `b5544a6f128`. That revision is 324 commits after tag `v5.5.7`.

The CI workflow pins Docker image `espressif/idf` tag `v5.5.7`, linux/amd64 manifest `sha256:0c586ef0d297a8f38ff30a7e43916173599c185733d1300c32fe4ed3d2078e6b`. That manifest was read from the registry index `sha256:aa17bee083eb2dddc80b9e42303da1b37c2339cec539fcb38ebf32c5c3e5cafe`, which lists `linux/amd64` and `linux/arm64`. GitHub-hosted `ubuntu-24.04` is linux/amd64, so the workflow pins the amd64 manifest rather than the index.

The image sets `IDF_PATH=/opt/esp/idf`. Its entrypoint sources `export.sh` and then runs the job command. The build script uses that environment. If `idf.py` is not on `PATH`, the script sources `export.sh` itself. If `idf.py` is on `PATH` but outside `IDF_PATH`, the script stops. ESP-IDF selects Python and the toolchain.

Image digests and activation steps are in [development.md](development.md). These SDKs are not identical. Object code, component versions, and toolchain patch levels can differ. Bringing the local checkout and the CI image onto one revision is tracked as future work in the roadmap. This repository does not retarget or reinstall the local SDK.

## Hardware validation

The target name `esp32` selects the ESP32 chip family. It does not select a module flash size or a pinout. `sdkconfig.defaults` leaves flash size on the ESP-IDF default of 2 MB, while the prototype has 4 MB. Compilation, host tests, QEMU emulation, flashing, device boot, and verified runtime behavior remain separate results.

Firmware 0.1.0, 0.2.0, 0.3.0, and 0.4.0 have run on one physical ESP32-D0WD-V3. Firmware 0.1.0 is preserved by tag `firmware-0.1.0`. Results and limitations are in [bring-up.md](bring-up.md).
