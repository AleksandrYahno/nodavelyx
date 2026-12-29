# Testing

Firmware 0.2.0 has portable sensor logic and a FreeRTOS poller. Host tests cover the portable API and the simulated sensor. They do not run FreeRTOS, ESP-IDF logging, or the poller task. QEMU can show emulated boot and simulated readings. Hardware observation is a separate result, recorded in [bring-up.md](bring-up.md).

## What runs now

`./scripts/firmware-host-test.sh` compiles `sensor.c`, `sensor_sim.c`, and `firmware/host_test/test_sensor.c` with the host C compiler, `-Wall -Wextra -Werror -Wpedantic`, and runs the binary. The tests cover deterministic simulated reads through sequence 10, the value transition from 1009 to 1000, defined `uint32_t` sequence wrap from `UINT32_MAX` to zero, invalid arguments, missing operations before and after initialization, initialization failure and retry, repeated initialization, rebinding before initialization, read-before-init, known and unknown status names, a driver that mutates a temporary reading and then fails, unchanged caller output after failure, and a successful read after a failed read.

Those host tests prove Sensor API recovery after a failed read. They do not prove that the FreeRTOS poller continues after a failed read. The firmware image has no fault-injection path, and the simulated sensor always succeeds.

`./scripts/firmware-build.sh` configures target `esp32` when needed, builds, and prints `idf.py size` and `idf.py partition-table`. Run it a second time to confirm the build is incremental and does not call `idf.py set-target` again.

The GitHub Actions workflow defines a compile check on the pinned `v5.5.7` image and a separate host-test job on `ubuntu-24.04`. Defining those jobs is not a record that GitHub Actions has executed them. A green local build is not a CI result. A green CI job is not evidence that the firmware has been flashed, that the device has booted, or that runtime behavior has been verified. Record a particular run in the pull request, not in this document.

QEMU, when used, is emulation. A bounded QEMU session can show the 0.2.0 startup lines and simulated `sim0` readings, including the transition from sequence 9 value 1009 to sequence 10 value 1000. It is not hardware validation.

Hardware observation follows [bring-up.md](bring-up.md). The first physical session used firmware 0.1.0 at commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b`. Published tag `firmware-0.1.0` names that commit. Firmware 0.2.0 was later flashed and observed on the same board. Successful compilation, successful flashing, successful device boot, and verified firmware runtime behavior remain separate results.

Observed hardware results from that session:

- Firmware 0.1.0 flashed with verified image hashes, booted, printed all six startup diagnostics, and remained stable for 15 seconds. Application binary size: 136240 bytes.
- Firmware 0.2.0 host tests and compilation succeeded. Physical flashing verified image hashes. All six startup diagnostics matched. A clean capture recorded 32 consecutive `sim0` readings, sequence 0 through 31, with the deterministic 1000-to-1009 cycle and 1000 ms intervals from firmware log timestamps. Application binary size: 137792 bytes. About 87% of the factory application partition remained free.
- The clean 0.2.0 capture showed no deadline-miss warning, panic, watchdog reset, brownout, or unexpected reset.

These are bounded observations on one USB-connected ESP32-D0WD-V3 with no external sensors attached.

## Later layers

| Layer | When it starts | What it needs |
|---|---|---|
| Target tests | Behavior depends on the chip and a device is available. | One fixture board, a serial log or Unity target test, and a record of the module used. |
| Hardware-in-the-loop | Regressions need repeatable power, flash, and peripheral setup. | A fixture and a runner. This is separate from a one-time manual flash. |
| Integration | Firmware and another implemented domain share a contract. | Versioned protocol fixtures in both builds. |

## Limits

Do not claim runtime behavior from a compile, host tests, QEMU, or a successful flash. The completed Phase 2 session verified chip information, physical 4 MB flash capacity, firmware-reported configured size of 2097152 bytes, partition fit, 0.1.0 startup diagnostics, and 0.2.0 simulated polling on one physical module. A flash-size error log means boot reached `app_main`, but flash size was not verified. FreeRTOS poller continuation after a failed sensor read remains unverified. Missed-deadline handling, poller error paths, and stack margins also remain unverified. Physical sensor drivers have not been validated. The observed runtime windows are bounded tests, not long-term reliability guarantees.
