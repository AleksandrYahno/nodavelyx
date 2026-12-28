# Roadmap

Status labels: **done** is in the tree, **next** is the following engineering task, **later** waits for a concrete need.

## Done

- MIT repository, README, and license.
- ESP-IDF firmware 0.1.0 that logs identity and chip information on target `esp32`.
- Repeatable local build script.
- Architecture notes, ADRs, and a firmware compile workflow. Pull request #1 recorded a successful `esp32` job for commit `ba6b8b3`.

## Next

- Align local ESP-IDF `release/v5.5` at `b5544a6f128` with CI image `v5.5.7`, or pin CI to the same local revision once an immutable image for that revision exists. Until then, treat the two builds as different.
- Keep the pinned image digest current when Espressif publishes a newer `v5.5` patch that this project chooses to adopt. Re-run the workflow after the runner label change to `ubuntu-24.04`.
- Flash a known ESP32 module and compare the serial log with `app_main`. Record the module's flash size before changing `sdkconfig.defaults`.

## Later

- Board support for one specific module, including flash size and pins.
- A host-side unit test once firmware contains portable logic worth asserting.
- Connectivity, device protocol contracts, backend, and web client. Each one starts as its own build when the work begins, not as an empty directory now.
