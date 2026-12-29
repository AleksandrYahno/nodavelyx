# Architecture

## Purpose

Nodavelyx is an open-source modular IoT and embedded systems platform. The long-term shape is a polyglot monorepo: firmware, a backend, a web client, hardware documentation, and versioned device contracts. Each part owns its build. This document describes the structure that exists now and the boundaries intended for later firmware work.

## Principles

- Keep each change as small as the problem. Do not add a framework, directory, or abstraction before a concrete caller needs it.
- Follow native ESP-IDF for firmware. The project does not wrap ESP-IDF in a private build system.
- `firmware/main/app_main.c` composes the application. It logs startup identity, then binds the simulated sensor and starts the poller.
- Dependencies between modules must be explicit and acyclic. Hardware-specific code stays separate from portable logic.
- Prefer C at the ESP-IDF boundary.

## What exists

```text
firmware/main/app_main.c                 composition root and startup diagnostics
firmware/components/sensor/              portable sensor API
firmware/components/sensor_sim/          deterministic simulated sensor
firmware/components/sensor_poll/         FreeRTOS poller and ESP-IDF logs
firmware/host_test/test_sensor.c         host tests for the portable API
firmware/CMakeLists.txt                  ESP-IDF project, version 0.2.0, MINIMAL_BUILD
firmware/sdkconfig.defaults              target esp32, info logs
scripts/firmware-build.sh                local configure-if-needed and build
scripts/firmware-host-test.sh            host compiler tests, no ESP-IDF
```

`main` links the existing startup libraries plus `sensor`, `sensor_sim`, and `sensor_poll`. `sensor` has no FreeRTOS or ESP-IDF log dependency. The application does not start a radio or touch GPIO.

## Sensor contracts

Operation status is the function return value. `sensor_reading_t` holds only successful-read data: `name`, `int32_t value`, and `sequence`. A failed read leaves the caller's output unchanged. The generic API zero-initializes a temporary reading, and a successful driver read must initialize every field of that reading. The generic API copies the temporary to the caller only after success.

Only `sensor_init()` writes `sensor.ready`. `sensor_sim_bind()` validates arguments and installs the simulated operations. It does not initialize the sensor. Rebinding is allowed while `ready` is false.

`int32_t` is enough for the current dimensionless simulated sample. A later real driver may use scaled integers. A multi-value sensor extends the reading struct when that sensor exists. Simulated sequence is `uint32_t` and wraps from `UINT32_MAX` to zero.

Sensor objects live in static storage in `main`. The one poller task is created with `xTaskCreate`. The poll loop uses `xTaskDelayUntil` with a 1000 ms period and does not allocate heap memory. A missed deadline is logged, and the poller resynchronizes so later delays do not emit repeated catch-up samples. After resynchronization, one immediate follow-up sample may occur. `sensor_poll_start()` may be called once, from a single startup context, and is not thread-safe.

## Repository boundaries

| Path | State |
|---|---|
| `firmware/` | Implemented. ESP-IDF application with sensor components. |
| `scripts/` | Implemented. Build script and host-test script. |
| `docs/` | Implemented. Architecture, roadmap, testing, bring-up, ADRs. |
| `.github/workflows/firmware.yml` | Compile check on the pinned `v5.5.7` image, plus a host-test job. |
| backend, web, hardware, protocols, infrastructure | Not created. |

## Firmware boundaries, later

These names describe future responsibilities. They are not components in the tree.

| Boundary | Responsibility |
|---|---|
| Board support | Module flash size, pins, clocks, and other facts about one board. |
| Drivers | Real devices behind the sensor API. |
| Services | Long-lived firmware behavior such as configuration or telemetry. |
| Connectivity | Wi-Fi or other transports, kept out of portable logic. |
| Application | Feature behavior that does not know which pins the board uses. |

`app_main` should keep calling those pieces rather than absorbing them.

## SDK versions

Local builds on the maintainer machine use ESP-IDF `release/v5.5` at revision `b5544a6f128`. That revision is 324 commits after tag `v5.5.7`.

The CI workflow pins Docker image `espressif/idf` tag `v5.5.7`, linux/amd64 manifest `sha256:0c586ef0d297a8f38ff30a7e43916173599c185733d1300c32fe4ed3d2078e6b`. That manifest was read from the registry index `sha256:aa17bee083eb2dddc80b9e42303da1b37c2339cec539fcb38ebf32c5c3e5cafe`, which lists `linux/amd64` and `linux/arm64`. GitHub-hosted `ubuntu-24.04` is linux/amd64, so the workflow pins the amd64 manifest rather than the index.

The image sets `IDF_PATH=/opt/esp/idf`. Its entrypoint sources `export.sh` and then runs the job command. The build script uses that environment. If `idf.py` is not on `PATH`, the script sources `export.sh` itself. If `idf.py` is on `PATH` but outside `IDF_PATH`, the script stops. ESP-IDF selects Python and the toolchain.

These SDKs are not identical. Object code, component versions, and toolchain patch levels can differ. Bringing the local checkout and the CI image onto one revision is tracked as future work in the roadmap. This repository does not retarget or reinstall the local SDK.

## Hardware validation

The target name `esp32` selects the ESP32 chip family. It does not select a module flash size or a pinout. `sdkconfig.defaults` leaves flash size on the ESP-IDF default. Startup code reads the flash size at runtime and logs an error if that read fails. Compilation, host tests, QEMU emulation, flashing, device boot, and verified runtime behavior remain separate results.

Phase 2 observed firmware 0.1.0 and 0.2.0 on one physical ESP32-D0WD-V3 revision 3.1 with 4 MB flash. Firmware remains configured for 2 MB. The first hardware session used firmware 0.1.0. Published annotated tag `firmware-0.1.0` peels to commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b`. Firmware 0.2.0 then ran simulated polling on the same board. No board-support component or physical sensor driver exists yet. Details and remaining limitations are in [bring-up.md](bring-up.md).
