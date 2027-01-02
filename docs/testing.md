# Testing

Firmware 0.4.0 has portable sensor, discovery, and display logic, peripheral drivers, and three FreeRTOS tasks. Host tests run that code against stubs. They do not run real FreeRTOS, ESP-IDF logging, the Wi-Fi driver, or hardware. Hardware observation is a separate result, recorded in [bring-up.md](bring-up.md).

Host tests, compilation, serial logs, framebuffer previews, and looking at the physical panel are separate checks. A host test or a preview does not prove that the OLED looks correct on the desk.

## Host tests

`./scripts/firmware-host-test.sh` builds eight suites in `firmware/host_test/` with the host C compiler and `-Wall -Wextra -Werror -Wpedantic`. Drivers and the poller are compiled unmodified against the stubs in `firmware/host_test/stubs/`.

| Suite | Coverage |
|---|---|
| `test_sensor` | Sensor API contracts, simulated sensor, sequence wrap, error paths, and recovery |
| `test_sensor_light` | Input-only setup, raw levels, and error paths. Its GPIO stub omits output calls. |
| `test_measurements` | Measurement validation, formatting, light polarity on screen, and layout |
| `test_wifi_discovery` | SSID sanitizing, serial-log escaping, truncation, hidden names, strongest-access-point selection, equal RSSI, bounds, state names, scan-result collection for successful, empty, partial, failed, and log-bounded cases, and the rule that the scan event group is released only after the handler cannot run or the event loop is destroyed |
| `test_sensor_dht11` | Decoding, timing limits, timeouts, checksum and range errors, stuck-low detection, line release, pin reconfigure after three failures, and recovery, using a simulated waveform |
| `test_oled` | Address discovery, profiles, partial updates, timed maintenance, and recovery |
| `test_sensor_poll` | Per-sensor schedules, failure isolation, consecutive-failure counts, initialization retry, recovery, and a missed deadline |
| `test_screens` | Startup timing from the first successful flush, delayed and failed flushes, OLED-unavailable fallback, scan timeout from the boot frame, scan and results transitions, 128x64 and 128x32 layout bounds, native 5x7 values, connection-state rendering, sensor recovery, and the absence of the old periodic cat |

The display task wrapper in `screen_task.c`, `wifi_scan.c`, and `app_main.c` have no host tests. Host tests do not prove real GPIO, I2C, FreeRTOS, or radio behavior, and the firmware image has no fault-injection path.

DHT11 host tests use a simulated waveform and a GPIO stub. They show that the driver recovery path runs. They do not show that the physical sensor recovers.

### Sanitizers

The script passes `CC` to the compiler as a single executable. To run with sanitizers, point `CC` at a small wrapper:

```bash
printf '#!/bin/sh\nexec cc -g -fsanitize=address,undefined -fno-sanitize-recover=all "$@"\n' > /tmp/san-cc
chmod +x /tmp/san-cc
CC=/tmp/san-cc ./scripts/firmware-host-test.sh
```

## Framebuffer previews

Host rendering can write PBM framebuffers and enlarged nearest-neighbor images for review. A dual-color preview paints the yellow and blue bands as a visual aid. Generated previews stay outside the repository. They are not committed and they are not a substitute for looking at the panel.

## Build and CI

`./scripts/firmware-build.sh` configures target `esp32` when needed, builds, and prints `idf.py size` and `idf.py partition-table`. Run it a second time to confirm the build is incremental and does not call `idf.py set-target` again.

The GitHub Actions workflow defines a compile check on the pinned `v5.5.7` image and a separate host-test job on `ubuntu-24.04`. Defining those jobs is not a record that GitHub Actions has executed them. A green local build is not a CI result. A green CI job is not evidence that the firmware has been flashed, that the device has booted, or that runtime behavior has been verified. Record a particular run in the pull request, not in this document.

## Automatic hardware workflow

After a successful firmware implementation, the local workflow is:

1. Run `./scripts/firmware-host-test.sh`.
2. Build with `./scripts/firmware-build.sh`.
3. Confirm that the image fits the factory partition.
4. Verify the connected ESP32. Select the serial device from `NODAVELYX_SERIAL_PORT` when that variable is set; otherwise identify the connected adapter. Device identity must still be checked before flashing.
5. Flash without a full chip erase or NVS erase.
6. Capture serial logs at 115200 baud.
7. Close the serial monitor and confirm that the port is released.

Stop before flashing if tests fail, the build fails, the image does not fit, or the expected device cannot be verified. Serial logs do not show what the OLED looks like.

## Emulation

QEMU, when used, is emulation. Firmware 0.3.0 and 0.4.0 have not been run in QEMU, and this project has no emulated model of its peripherals. A bounded QEMU session showed the 0.2.0 startup lines and simulated `sim0` readings, including the transition from sequence 9 value 1009 to sequence 10 value 1000. It is not hardware validation.

## Hardware validation

Hardware observation follows [bring-up.md](bring-up.md). The first physical session used firmware 0.1.0 at commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b`. Published tag `firmware-0.1.0` names that commit. Firmware 0.2.0 was later flashed and observed on the same board. Successful compilation, successful flashing, successful device boot, and verified firmware runtime behavior remain separate results.

Observed Phase 2 results:

- Firmware 0.1.0 flashed with verified image hashes, booted, printed all six startup diagnostics, and remained stable for 15 seconds. Application binary size: 136240 bytes.
- Firmware 0.2.0 host tests and compilation succeeded. Physical flashing verified image hashes. All six startup diagnostics matched. A clean capture recorded 32 consecutive `sim0` readings, sequence 0 through 31, with the deterministic 1000-to-1009 cycle and 1000 ms intervals from firmware log timestamps. Application binary size: 137792 bytes. About 87% of the factory application partition remained free.
- The clean 0.2.0 capture showed no deadline-miss warning, panic, watchdog reset, brownout, or unexpected reset.

These Phase 2 results are bounded observations on one USB-connected ESP32-D0WD-V3 with no external sensors attached.

Phase 3 local validation ran firmware 0.3.0 on the assembled prototype. A 65-second capture covered three animation cycles with uninterrupted sensor polling, and the maintainer visually confirmed the display, the animation, and the light polarity. Details are in [bring-up.md](bring-up.md#observed-results).

Phase 4 local validation ran firmware 0.4.0 on the assembled prototype. A 125-second capture recorded one Wi-Fi scan, uninterrupted sensor polling, and one recovered OLED transfer error. The maintainer visually approved the latest OLED interface on physical hardware during development. That visual approval is separate from the serial capture. Details are in [bring-up.md](bring-up.md).

## Later layers

| Layer | When it starts | What it needs |
|---|---|---|
| Target tests | Manual hardware checks become repetitive. | One fixture board, a serial log or Unity target test, and a record of the module used. |
| Hardware-in-the-loop | Regressions need repeatable power, flash, and peripheral setup. | A fixture and a runner. This is separate from a one-time manual flash. |
| Integration | Firmware and another implemented domain share a contract. | Versioned protocol fixtures in both builds. |

## Limits

Do not claim runtime behavior from a compile, host tests, QEMU, a framebuffer preview, or a successful flash. A flash-size error log means boot reached `app_main`, but flash size was not verified.

Not yet verified for firmware 0.4.0 unless a later bring-up section records them:

- DHT11 accuracy and response to a controlled change.
- Physical DHT11 failure and recovery.
- Task stack margins.
- QEMU emulation.
- Long-term stability.
- Actual Wi-Fi association, which this firmware does not implement.

CI results are recorded on the pull request.
