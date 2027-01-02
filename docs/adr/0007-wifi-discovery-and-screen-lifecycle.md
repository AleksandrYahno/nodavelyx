# ADR 0007: Wi-Fi discovery and screen lifecycle

Status: Accepted
Date: 2027-01-02
Amends: ADR 0005, ADR 0006

## Context

Firmware 0.3.0 polled the light sensor and DHT11 and drew a dashboard that periodically yielded to a full-screen cat. The prototype has no network path, and the yellow upper band of the OLED was left unused.

A one-shot scan of nearby access points is useful on its own. Connecting to a network, storing credentials, and talking to a backend are separate later decisions.

## Decision

Firmware 0.4.0 adds discovery without adding connectivity.

- `wifi_scan` owns one FreeRTOS task at priority 3. It initializes NVS, starts station mode with configuration stored in RAM, runs one asynchronous scan, copies a bounded result into a snapshot, and exits. It does not call `esp_wifi_connect`, does not read credentials, and does not touch the OLED.
- Station setup uses `esp_netif_new()`, `esp_netif_attach_wifi_station()`, and `esp_wifi_set_default_wifi_sta_handlers()`, with every return value checked. `esp_netif_create_default_wifi_sta()` is not used, because that helper can abort on initialization errors.
- Recoverable Wi-Fi initialization errors are logged and isolated. Internal fatal assertions inside ESP-IDF cannot be universally intercepted by application code.
- NVS initialization failure is logged and left as-is. The task does not erase NVS.
- A Wi-Fi initialization failure unwinds only the resources this task created, publishes `FAILED`, and leaves sensor polling and OLED rendering running.
- After a successful initialization the scan task exits, the Wi-Fi driver and station interface remain initialized, and the scan event handler is unregistered with the same `WIFI_EVENT` / `ESP_EVENT_ANY_ID` pair used at registration. The temporary scan event group is deleted only after that handler cannot run, or after this task has destroyed an event loop it created. The default event loop is deleted only when this task created it. The driver task and its buffers stay allocated.
- Scan collection publishes `COMPLETED` only when every reported access point is retrieved. Zero networks is a successful scan. A retrieval error or a premature end of the AP list is `FAILED`. Driver scan memory is released on every collection exit.
- `wifi_discovery` is the portable snapshot: idle, initializing, scanning, completed, or failed, plus at most three strongest access points. The display task copies it under a short critical section. Equal RSSI keeps the earlier entry.
- `wifi_connection` is a separate UI model. Runtime snapshots stay disconnected. A completed scan does not imply `CONNECTED`.
- `screen_manager` no longer alternates 15 seconds of dashboard with 5 seconds of cat. Startup shows a 2000 ms boot animation measured from the first successful flush, then the scan, a 5000 ms results screen, or a short failure screen, and then stays on the dashboard. Results and failure durations also start after those screens are successfully flushed. If the OLED never accepts a frame, a 10000 ms fallback keeps the dashboard reachable. Sensor failure uses the dashboard footer or the compact cat. Discovery failure cannot hold the dashboard off forever: the wait is bounded by 30000 ms from the first successful boot flush, or from screen-manager start when the OLED is unavailable.
- The framebuffer uses all 128x64 pixels. Rows 0–15 are the system header because that band is yellow glass. Rows 16–63 are content because that band is blue glass. The framebuffer stays monochrome.
- Text stays at native 5x7 scale 1. The cat artwork is a compact 32x20 sequence stored as source pixels, not a generated full-frame bitmap.

Configured flash size and the partition table stay on the ESP-IDF defaults.

## Consequences

The Wi-Fi stack accounts for most of the image growth from 0.3.0. Heap used by the driver is not returned after the one-shot scan. A later connection feature can reuse that initialized station interface, but it must not infer association from discovery results.

DHT11 capture still disables interrupts on one core for a few milliseconds. That can coincide with Wi-Fi timing. This decision does not change the capture method.

ADR 0006 remains the record of moving drawing out of the poller. Its periodic full-screen cat schedule is superseded by the lifecycle above.
