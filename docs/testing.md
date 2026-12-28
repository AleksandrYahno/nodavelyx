# Testing

The firmware currently logs identity and returns. There is no portable logic, no connected device, and no second service to integrate with. The useful check today is that the ESP-IDF project configures and links.

## What runs now

`./scripts/firmware-build.sh` configures target `esp32` when needed, builds, and prints `idf.py size` and `idf.py partition-table`. Run it a second time to confirm the build is incremental and does not call `idf.py set-target` again.

The GitHub Actions workflow is the same compile check on the pinned `v5.5.7` image, on `ubuntu-24.04`. Pull request #1, commit `ba6b8b3`, job `esp32`, completed successfully. That result covers the workflow as first committed. A green local build is not a CI result, and a green CI job is not evidence that the firmware has booted.

## Later layers

| Layer | When it starts | What it needs |
|---|---|---|
| Host unit tests | A function exists that does not need the chip. | A host build of that function. ESP-IDF Unity is a candidate. No test harness is added before that function exists. |
| Target tests | Behavior depends on the chip and a device is available. | One fixture board, a serial log or Unity target test, and a record of the module used. |
| Hardware-in-the-loop | Regressions need repeatable power, flash, and peripheral setup. | A fixture and a runner. This is separate from a one-time manual flash. |
| Integration | Firmware and another implemented domain share a contract. | Versioned protocol fixtures in both builds. |

## Limits

Do not claim runtime behavior from a compile. Do not add a test that only asserts a constant in order to have a test binary. Chip information, flash size, and partition fit on a physical module are unverified until a device is flashed and the log is captured.
