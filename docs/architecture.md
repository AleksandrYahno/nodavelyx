# Architecture

## Purpose

Nodavelyx is an open-source modular IoT and embedded systems platform. The long-term shape is a polyglot monorepo: firmware, a backend, a web client, hardware documentation, and versioned device contracts. Each part owns its build. This document describes the structure that exists now and the boundaries intended for later firmware work.

## Principles

- Keep each change as small as the problem. Do not add a framework, directory, or abstraction before a concrete caller needs it.
- Follow native ESP-IDF for firmware. The project does not wrap ESP-IDF in a private build system.
- `firmware/main/app_main.c` composes the application. It currently only logs startup identity.
- Dependencies between future modules must be explicit and acyclic. Hardware-specific code stays separate from portable logic.
- Prefer C at the ESP-IDF boundary.

## What exists

```text
firmware/main/app_main.c    composition root
firmware/CMakeLists.txt     ESP-IDF project, version 0.1.0, MINIMAL_BUILD
firmware/sdkconfig.defaults target esp32, info logs
scripts/firmware-build.sh   local configure-if-needed and build
```

The application links `esp_app_format`, `esp_common`, `esp_hw_support`, `log`, and `spi_flash`. It does not start a radio, touch GPIO, or create a FreeRTOS task.

## Repository boundaries

| Path | State |
|---|---|
| `firmware/` | Implemented. ESP-IDF application. |
| `scripts/` | Implemented. One build script. |
| `docs/` | Implemented. Architecture, roadmap, testing, bring-up, ADRs. |
| `.github/workflows/firmware.yml` | Compile check on the pinned `v5.5.7` image. |
| backend, web, hardware, protocols, infrastructure | Not created. |

## Firmware boundaries, later

Firmware still has only `main/`. A portable device core is not introduced until a concrete device behavior exists. These names describe future responsibilities. They are not components in the tree.

| Boundary | Responsibility |
|---|---|
| Board support | Module flash size, pins, clocks, and other facts about one board. |
| Drivers | Devices behind a stable call surface used by more than one feature. |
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

The target name `esp32` selects the ESP32 chip family. It does not select a module flash size or a pinout. `sdkconfig.defaults` leaves flash size on the ESP-IDF default. Startup code reads the flash size at runtime and logs an error if that read fails. Nothing in this repository has been observed on hardware. Compilation, flashing, device boot, and verified runtime behavior remain separate results. The first hardware session follows [bring-up.md](bring-up.md).
