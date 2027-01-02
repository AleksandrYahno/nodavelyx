# Roadmap

Status labels: **done** is in the tree, **next** is the following engineering task, **later** waits for a concrete need.

## Done

- MIT repository, README, and license.
- ESP-IDF firmware 0.1.0 that logs identity and chip information on target `esp32`. Commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b` preserves that image. Published annotated tag `firmware-0.1.0` names the same commit.
- ESP-IDF firmware 0.2.0 with a portable sensor API, a deterministic simulated sensor, and one FreeRTOS poller.
- Portable host tests and a host-test CI job defined in the firmware workflow.
- Repeatable local build script.
- Architecture notes, ADRs, and a firmware compile workflow.
- ESP32 bring-up checklist and observed Phase 2 results in [bring-up.md](bring-up.md).
- Phase 2 hardware bring-up: firmware 0.1.0 and 0.2.0 flashed, booted, and ran on a physical ESP32-D0WD-V3.
- Phase 3 implementation: ESP-IDF firmware 0.3.0 with a board definition, multi-sensor polling, light sensor and DHT11 drivers, an OLED dashboard, and an animated cat screen.
- Phase 3 local hardware validation on the assembled prototype, with [wiring documentation](hardware/wiring.md) and [results](bring-up.md#observed-results).
- Phase 4 implementation: ESP-IDF firmware 0.4.0 with one-shot Wi-Fi discovery, a full 128x64 dual-color OLED layout, native typography, and a startup sequence that returns to the dashboard.

## Next

- Close the open Phase 3 and Phase 4 checks: compare the DHT11 with a reference and test its response, exercise peripheral failures on hardware, measure task stack margins, investigate the recovered OLED transfer error, and run a longer soak test.
- Keep physical DHT11 failure-and-recovery unverified until that scenario is observed on hardware.
- Secure the temporary OLED wiring.
- Align local ESP-IDF `release/v5.5` at `b5544a6f128` with CI image `v5.5.7`, or pin CI to the same local revision once an immutable image for that revision exists. Until then, treat the two builds as different.
- Keep the pinned image digest current when Espressif publishes a newer `v5.5` patch that this project chooses to adopt.

## Later

- Extend board support with the module flash size and further pins.
- Further real sensor drivers behind the existing sensor API.
- Automated target tests.
- Wi-Fi connection, credential handling, and later transports. Discovery is already implemented and does not join a network.
- Device protocol contracts, backend, and web client. Each one starts as its own build when the work begins, not as an empty directory now.
