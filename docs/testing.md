# Testing

Firmware 0.3.0 has portable sensor and display logic, peripheral drivers, and two FreeRTOS tasks. Host tests run that code against stubs. They do not run real FreeRTOS, ESP-IDF logging, or hardware. Hardware observation is a separate result, recorded in [bring-up.md](bring-up.md).

## Host tests

`./scripts/firmware-host-test.sh` builds seven suites in `firmware/host_test/` with the host C compiler and `-Wall -Wextra -Werror -Wpedantic`. Drivers and the poller are compiled unmodified against the stubs in `firmware/host_test/stubs/`.

| Suite | Coverage |
|---|---|
| `test_sensor` | Sensor API contracts, simulated sensor, sequence wrap, error paths, and recovery |
| `test_sensor_light` | Input-only setup, raw levels, and error paths. Its GPIO stub omits output calls. |
| `test_measurements` | Measurement validation, formatting, light polarity on screen, and layout |
| `test_sensor_dht11` | Decoding, timing limits, timeouts, checksum and range errors, using a simulated waveform |
| `test_oled` | Address discovery, profiles, partial updates, timed maintenance, and recovery |
| `test_sensor_poll` | Per-sensor schedules, failure isolation, initialization retry, and a missed deadline |
| `test_screens` | Screen transitions, animation timing, frame boundaries, clock wraparound, and restoring readings |

The display task wrapper in `screen_task.c` and `app_main.c` have no host tests. Host tests do not prove real GPIO, I2C, or FreeRTOS behavior, and the firmware image has no fault-injection path.

### Sanitizers

The script passes `CC` to the compiler as a single executable. To run with sanitizers, point `CC` at a small wrapper:

```bash
printf '#!/bin/sh\nexec cc -g -fsanitize=address,undefined -fno-sanitize-recover=all "$@"\n' > /tmp/san-cc
chmod +x /tmp/san-cc
CC=/tmp/san-cc ./scripts/firmware-host-test.sh
```

## Build and CI

`./scripts/firmware-build.sh` configures target `esp32` when needed, builds, and prints `idf.py size` and `idf.py partition-table`. Run it a second time to confirm the build is incremental and does not call `idf.py set-target` again.

The GitHub Actions workflow defines a compile check on the pinned `v5.5.7` image and a separate host-test job on `ubuntu-24.04`. Defining those jobs is not a record that GitHub Actions has executed them. A green local build is not a CI result. A green CI job is not evidence that the firmware has been flashed, that the device has booted, or that runtime behavior has been verified. Record a particular run in the pull request, not in this document.

## Emulation

QEMU, when used, is emulation. Firmware 0.3.0 has not been run in QEMU, and this project has no emulated model of its peripherals. A bounded QEMU session showed the 0.2.0 startup lines and simulated `sim0` readings, including the transition from sequence 9 value 1009 to sequence 10 value 1000. It is not hardware validation.

## Hardware validation

Hardware observation follows [bring-up.md](bring-up.md). The first physical session used firmware 0.1.0 at commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b`. Published tag `firmware-0.1.0` names that commit. Firmware 0.2.0 was later flashed and observed on the same board. Successful compilation, successful flashing, successful device boot, and verified firmware runtime behavior remain separate results.

Observed Phase 2 results:

- Firmware 0.1.0 flashed with verified image hashes, booted, printed all six startup diagnostics, and remained stable for 15 seconds. Application binary size: 136240 bytes.
- Firmware 0.2.0 host tests and compilation succeeded. Physical flashing verified image hashes. All six startup diagnostics matched. A clean capture recorded 32 consecutive `sim0` readings, sequence 0 through 31, with the deterministic 1000-to-1009 cycle and 1000 ms intervals from firmware log timestamps. Application binary size: 137792 bytes. About 87% of the factory application partition remained free.
- The clean 0.2.0 capture showed no deadline-miss warning, panic, watchdog reset, brownout, or unexpected reset.

These Phase 2 results are bounded observations on one USB-connected ESP32-D0WD-V3 with no external sensors attached.

Phase 3 local validation ran firmware 0.3.0 on the assembled prototype. A 65-second capture covered three animation cycles with uninterrupted sensor polling, and the maintainer visually confirmed the display, the animation, and the light polarity. Details are in [bring-up.md](bring-up.md#observed-results).

## Later layers

| Layer | When it starts | What it needs |
|---|---|---|
| Target tests | Manual hardware checks become repetitive. | One fixture board, a serial log or Unity target test, and a record of the module used. |
| Hardware-in-the-loop | Regressions need repeatable power, flash, and peripheral setup. | A fixture and a runner. This is separate from a one-time manual flash. |
| Integration | Firmware and another implemented domain share a contract. | Versioned protocol fixtures in both builds. |

## Limits

Do not claim runtime behavior from a compile, host tests, QEMU, or a successful flash. A flash-size error log means boot reached `app_main`, but flash size was not verified.

Not yet verified for firmware 0.3.0:

- DHT11 accuracy and response to a controlled change.
- Peripheral failure recovery and missed-deadline handling on hardware. Both are covered only by host tests.
- Task stack margins.
- QEMU emulation.
- Long-term stability. Observed runtime windows are about one minute.

CI results are recorded on the pull request.
