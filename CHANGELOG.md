# Changelog

This file records firmware releases. Historical bring-up details stay in [docs/bring-up.md](docs/bring-up.md). Git tags, when published, are listed with the version they name.

## 0.4.0

Firmware for Wi-Fi discovery and the current OLED interface. No Git tag or GitHub release has been published for this version.

### New functionality

- One-shot asynchronous Wi-Fi discovery in station mode.
- Thread-safe discovery snapshots with at most three strongest access points.
- OLED screens for scanning, results, and scan failure.
- Automatic return to the dashboard after results or failure.

### UI improvements

- Full 128x64 framebuffer use, with a system header in the yellow band and content in the blue band.
- Native 5x7 typography for every label and value.
- Compact dashboard with temperature, humidity, light, and last-scan count.
- Compact 32x20 cat artwork for startup, scanning, and complete sensor failure.
- Guaranteed 2 second startup animation measured from the first successful flush.
- Partial-failure footer and recovery indicators.

### Sensor recovery

- DHT11 releases the data line after a failed read and reconfigures the pin after repeated failures.
- The poller counts consecutive failures and logs recovery after a later successful read.
- A failed climate reading no longer hides a still-valid light reading.

### Architecture

- New `wifi_scan` component. Portable discovery helpers live beside the ESP-IDF scan task.
- Discovery state and connection state are separate. Runtime connection state stays disconnected.
- The display task remains the only OLED owner after startup.
- Screen schedule no longer alternates 15 seconds of dashboard with 5 seconds of cat.

### Tests

- Host suite for SSID sanitizing, strongest-access-point selection, and discovery state names.
- Screen tests for startup timing, scan and results transitions, layout bounds, connection-state rendering, and sensor recovery.

### Known limitations

- The device does not join a network and does not store credentials.
- Connection labels other than `OFFLINE` are UI preparation only.
- After the one-shot scan the Wi-Fi driver remains initialized.
- Host tests and framebuffer previews are not physical OLED or radio validation.

## 0.3.0

Phase 3 integrated hardware prototype. Tag `firmware-0.3.0` names commit `357f0fe`.

- Board definition, light sensor and DHT11 drivers, and one multi-sensor poller.
- OLED dashboard and a periodic full-screen cat animation on a dedicated display task.
- Local hardware validation on the assembled prototype.

## 0.2.0

Sensor firmware foundation. This version was not given a Git tag.

- Portable sensor API, deterministic simulated sensor, and one FreeRTOS poller.
- Host tests for the portable sensor path.
- Later flashed and observed on the same ESP32 used for 0.1.0.

## 0.1.0

Project and ESP-IDF foundation. Tag `firmware-0.1.0` names commit `5450a44`.

- Native ESP-IDF application that logs identity and chip information on target `esp32`.
