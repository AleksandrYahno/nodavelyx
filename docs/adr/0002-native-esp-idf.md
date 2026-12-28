# ADR 0002: Native ESP-IDF for firmware

Status: Accepted
Date: 2026-12-28

## Context

The firmware target is an ESP32. ESP-IDF is installed locally and is the toolchain that already builds Espressif's own examples. Arduino or a third-party build wrapper would hide the platform the project needs to learn.

## Decision

Firmware is a native ESP-IDF CMake project under `firmware/`. The language at the boundary is C. `MINIMAL_BUILD` is on, and component requirements are listed explicitly. The project version is `0.1.0`.

Local development uses the existing checkout at `~/esp/esp-idf`, branch `release/v5.5`, revision `b5544a6f128`. That tree is 324 commits after tag `v5.5.7`. The repository does not switch, update, or reinstall it.

Continuous integration uses the published `espressif/idf:v5.5.7` linux/amd64 image pinned by digest `sha256:0c586ef0d297a8f38ff30a7e43916173599c185733d1300c32fe4ed3d2078e6b`, on a GitHub-hosted `ubuntu-24.04` runner. That image and the local revision are different SDKs. Builds from them are not expected to match byte for byte. Pull request #1 recorded a successful `esp32` job for commit `ba6b8b3` on the workflow as first committed.

## Consequences

Contributors need ESP-IDF and follow its conventions (`idf.py`, `sdkconfig.defaults`, Kconfig). A later task is to put local development and CI on one ESP-IDF revision. Until that happens, a failure in one environment has to be reproduced on that environment before it is treated as a project defect.
