# Roadmap

Status labels: **done** is in the tree, **next** is the following engineering task, **later** waits for a concrete need.

## Done

- MIT repository, README, and license.
- ESP-IDF firmware 0.1.0 that logs identity and chip information on target `esp32`. Commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b` preserves that image for first hardware bring-up. Local annotated tag `firmware-0.1.0` names the same commit and has not been published.
- ESP-IDF firmware 0.2.0 with a portable sensor API, a deterministic simulated sensor, and one FreeRTOS poller.
- Portable host tests and a host-test CI job defined in the firmware workflow.
- Repeatable local build script.
- Architecture notes, ADRs, and a firmware compile workflow.
- ESP32 bring-up checklist in [bring-up.md](bring-up.md).

## Next

- Follow [bring-up.md](bring-up.md) for the first ESP32 session on firmware 0.1.0 at commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b`, or local tag `firmware-0.1.0` when that unpublished tag is present: compile, verify flash capacity, flash, confirm boot, and verify the original six `app_main` startup lines. Do not change `sdkconfig.defaults` during that first session.
- Align local ESP-IDF `release/v5.5` at `b5544a6f128` with CI image `v5.5.7`, or pin CI to the same local revision once an immutable image for that revision exists. Until then, treat the two builds as different.
- Keep the pinned image digest current when Espressif publishes a newer `v5.5` patch that this project chooses to adopt.

## Later

- Board support for one specific module, including flash size and pins.
- A real sensor driver behind the existing sensor API, after hardware is available.
- Target tests once behavior depends on the chip and a device is available.
- Connectivity, device protocol contracts, backend, and web client. Each one starts as its own build when the work begins, not as an empty directory now.
