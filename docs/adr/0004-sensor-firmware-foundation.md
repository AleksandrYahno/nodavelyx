# ADR 0004: Sensor firmware foundation

Status: Accepted, amended by ADR 0005
Date: 2026-12-29
Supersedes: ADR 0003

## Context

ADR 0003 kept the whole application in `firmware/main/app_main.c` and forbade background work until a real responsibility existed. Firmware 0.2.0 adds periodic sensor polling with a portable sensor interface and one deterministic simulated sensor. That is a concrete split: portable sensor logic, a simulated implementation, and a FreeRTOS poller.

The first physical hardware session used firmware 0.1.0, preserved at commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b`. Published annotated tag `firmware-0.1.0` names that commit. Firmware 0.2.0 was validated on the same board after that baseline session.

## Decision

`firmware/main/app_main.c` remains the composition root. It keeps the existing startup diagnostics, binds and initializes the simulated sensor, and may start the single sensor poller task. It does not configure pins, start Wi-Fi or Bluetooth, or absorb driver logic.

Firmware 0.2.0 is split into:

- `sensor`: portable API, reading model, validation, and `ready` ownership.
- `sensor_sim`: deterministic simulated sensor. It does not access hardware.
- `sensor_poll`: FreeRTOS scheduling and ESP-IDF logging.

Operation status is the function return value only. A failed read leaves the caller's output unchanged. The generic API zero-initializes a temporary reading. A successful driver read must initialize every field of `sensor_reading_t`. The generic API copies the temporary only after a successful driver read. Only `sensor_init()` writes `sensor.ready`. `sensor_sim_bind()` validates arguments and installs operations; it does not initialize the sensor. Simulated sequence is `uint32_t` and wraps from `UINT32_MAX` to zero.

`sensor_poll_start()` may be called once, from a single startup context, and is not thread-safe. Sensor objects live in static storage owned by `main`. The one long-lived poller is created with `xTaskCreate`. The poll loop uses `xTaskDelayUntil` and does not allocate heap memory. A missed deadline is logged and the poller resynchronizes so later delays do not emit repeated catch-up samples. After resynchronization, one immediate follow-up sample may occur.

The project version is `0.2.0`. ADR 0002 remains the historical record of the 0.1.0 ESP-IDF decision.

## Consequences

Reviewers should keep portable sensor code free of FreeRTOS and ESP-IDF logging. They should reject a second poller, a real driver without hardware, and any claim that host tests or QEMU replace a hardware flash. A later real sensor may extend the reading model when that sensor exists. `int32_t` is enough for the current dimensionless simulated sample.
