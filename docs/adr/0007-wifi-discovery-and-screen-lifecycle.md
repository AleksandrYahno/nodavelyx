# ADR 0007: Wi-Fi discovery and screen lifecycle

Status: Accepted
Date: 2026-01-02
Amends: ADR 0005, ADR 0006

## Context

Firmware 0.3.0 polled the light sensor and DHT11 and drew a dashboard that periodically yielded to a full-screen cat. The prototype has no network path, and the yellow upper band of the OLED was left unused.

A one-shot scan of nearby access points is useful on its own. Connecting to a network, storing credentials, and talking to a backend are separate later decisions.

## Decision

Firmware 0.4.0 adds discovery without adding connectivity.

- `wifi_scan` owns one FreeRTOS task at priority 3. It initializes NVS, starts station mode with configuration stored in RAM, runs one asynchronous scan, copies a bounded result into a snapshot, and exits. It does not call `esp_wifi_connect`, does not read credentials, and does not touch the OLED.
- NVS initialization failure is logged and left as-is. The task does not erase NVS.
- After the scan task exits, the Wi-Fi driver and station interface remain initialized. The scan event handler is unregistered. The driver task and its buffers stay allocated.
- `wifi_discovery` is the portable snapshot: idle, initializing, scanning, completed, or failed, plus at most three strongest access points. The display task copies it under a short critical section. Equal RSSI keeps the earlier entry.
- `wifi_connection` is a separate UI model. Runtime snapshots stay disconnected. A completed scan does not imply `CONNECTED`.
- `screen_manager` no longer alternates 15 seconds of dashboard with 5 seconds of cat. Startup shows a 2000 ms boot animation, then the scan, a 5000 ms results screen, or a short failure screen, and then stays on the dashboard. Sensor failure uses the dashboard footer or the compact cat. Discovery failure cannot hold the dashboard off forever: the wait is bounded by 30000 ms.
- The framebuffer uses all 128x64 pixels. Rows 0–15 are the system header because that band is yellow glass. Rows 16–63 are content because that band is blue glass. The framebuffer stays monochrome.
- Text stays at native 5x7 scale 1. The cat artwork is a compact 32x20 sequence stored as source pixels, not a generated full-frame bitmap.

Configured flash size and the partition table stay on the ESP-IDF defaults.

## Consequences

The Wi-Fi stack accounts for most of the image growth from 0.3.0. Heap used by the driver is not returned after the one-shot scan. A later connection feature can reuse that initialized station interface, but it must not infer association from discovery results.

DHT11 capture still disables interrupts on one core for a few milliseconds. That can coincide with Wi-Fi timing. This decision does not change the capture method.

ADR 0006 remains the record of moving drawing out of the poller. Its periodic full-screen cat schedule is superseded by the lifecycle above.
