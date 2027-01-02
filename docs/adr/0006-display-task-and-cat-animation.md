# ADR 0006: Display task and cat animation

Status: Accepted, screen schedule amended by ADR 0007
Date: 2026-12-30
Amends: ADR 0005

## Context

In the pre-release [ADR 0005](0005-integrated-prototype-peripherals.md) design, the poller callback drew the status screen once per second. An animated screen needs several frames per second, and drawing it there would disturb sensor timing.

## Decision

- `cat_animation` is a portable component with 12 pre-rendered 128x64 frames in read-only flash. It plays at one frame per 140 ms, about 7 frames per second.
- `screen_manager` alternates 15 seconds of dashboard with 5 seconds of animation. Its scheduling and rendering are portable and depend only on elapsed time.
- A dedicated display task in `screen_manager` owns the OLED after startup. It runs below the poller's priority and sleeps until the next frame, the next transition, or new readings.
- The poller callback only copies the latest readings into a shared snapshot under a short critical section and wakes the display task.
- The OLED driver now sends only the changed span of each page. Its retry and refresh interval changed from a count of ten flushes to 10 seconds of elapsed time, so the frame rate does not change it.

`sensor_poll` remains the only poller. This decision recorded firmware 0.3.0. [ADR 0007](0007-wifi-discovery-and-screen-lifecycle.md) later replaced the 15-second and 5-second screen schedule and added Wi-Fi discovery.

## Consequences

Sensor polling and display output no longer wait for each other. A failed sensor shows `ERR` when the dashboard returns, up to 5 seconds later. Panels other than 128x64 show only the dashboard. The frames are stored as bitmap data, so editing the artwork means regenerating them. If a display absent at boot appears later, the display task allocates its I2C device handle once. The poll loop itself does not allocate.
