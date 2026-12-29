# ESP32 bring-up

This checklist prepares the first hardware session. It does not assume a module flash capacity, a pinout, a serial port name, or that the firmware has already run on a device.

The first session uses firmware 0.1.0. Annotated tag `firmware-0.1.0` currently exists only in the local repository and has not been published. An unpublished tag is distinct from an unavailable commit: baseline commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b` remains available as the reproducible first-session image. Check out that commit, or the local tag when it is present, before building the image that will be flashed. Firmware 0.2.0 on the current development branch is not the first-session image. Keep the original six expected startup diagnostics below. Do not replace them with later polling logs.

Keep these results separate:

- Successful compilation: `./scripts/firmware-build.sh` produced the firmware images.
- Successful flashing: `idf.py -p PORT flash` wrote those images and exited successfully.
- Successful device boot: the chip reset and produced boot or application serial output.
- Verified firmware runtime behavior: the startup lines from `firmware/main/app_main.c` were captured and matched.

A later result does not follow from an earlier one. Host unit tests are not part of this checklist.

## Shell and directories

Activate ESP-IDF in the shell that will build, detect flash, flash, and monitor. Follow [README.md](../README.md). On the maintainer macOS machine, that includes making Python 3.12 the `python3` that `export.sh` finds.

`./scripts/firmware-build.sh` can run from any directory. If `idf.py` is absent, the script sources `export.sh` only for that script process. That does not activate the parent shell. Flash, flash detection, and monitor still need ESP-IDF active in the current shell.

`idf.py flash` and `idf.py monitor` operate on the ESP-IDF project in `firmware/`. Run them from `firmware/`, or pass `-C firmware` from the repository root. Replace `PORT` with the identified serial device. Do not invent a port name.

## Before the board is connected

1. Record the board marking, USB cable, and host operating system. Do not assume flash capacity or pinout from the chip name `esp32`. ESP32 modules do not all have the same flash capacity.
2. Check out commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b`, or local tag `firmware-0.1.0` when that unpublished tag is present. Activate ESP-IDF in the current shell, then run `./scripts/firmware-build.sh`. This is a compile check only.
3. Read the effective firmware configuration produced by that build. Do not rely on memory, and do not edit `firmware/sdkconfig.defaults`.
   - `firmware/sdkconfig`: `CONFIG_ESPTOOLPY_FLASHSIZE`, `CONFIG_ESPTOOLPY_HEADER_FLASHSIZE_UPDATE`, and the partition-table choice.
   - The build output of `idf.py size` and `idf.py partition-table`.
   - `firmware/build/flasher_args.json`: `flash_size` and the flash offsets.

On a current local build of this tree, `sdkconfig.defaults` sets only the `esp32` target and info logs. ESP-IDF `release/v5.5` then defaults flash size to 2 MB, leaves bootloader flash-size update off, and selects the single-app partition table. That table is documented by ESP-IDF as fitting 2 MB or larger flash, with a 1 MB factory app partition. Confirm those generated values again after the build you will flash. They are build outputs, not board facts.

## Identify the serial port and flash capacity

4. Connect the board with a data-capable USB cable. Identify the serial device. On Linux, compare `ls /dev/tty*` with the board unplugged and plugged in. On macOS, use `ls /dev/cu.*` the same way. Do not continue if the port is unknown.
5. Verify the actual flash capacity before flashing. Module marking is not enough on its own. From an ESP-IDF-activated shell, run the read-only esptool command:

```bash
cd firmware
python -m esptool --chip esp32 -p PORT flash_id
```

This command reads the SPI flash manufacturer and device ID. It does not write flash. Record `Detected flash size`. If the command fails, or the detected size is `Unknown`, stop. Do not flash.

6. Compare the detected capacity with the effective firmware configuration:
   - Detected capacity must be known.
   - Detected capacity must be at least `CONFIG_ESPTOOLPY_FLASHSIZE` and the `flash_size` in `firmware/build/flasher_args.json`.
   - Every partition offset plus size from `idf.py partition-table` must fit inside the detected capacity.
   - `firmware/build/nodavelyx.bin` must fit inside the factory app partition.
   - If the module marking states a capacity, it must agree with the detected capacity.

Do not proceed with flashing if any of those checks cannot be established. A larger module than the configured image can still be compatible. A smaller module is not. Do not change `sdkconfig.defaults` in this first session to force a fit.

## Flash and monitor

7. Keep ESP-IDF active in the current shell. From `firmware/`, flash with the identified port:

```bash
cd firmware
idf.py -p PORT flash
```

Record the command and whether it succeeded. A successful flash means the images were written. It does not mean the application ran.

8. In the same activated shell, open the serial monitor:

```bash
cd firmware
idf.py -p PORT monitor
```

The current generated monitor baud is 115200. Exit the monitor with `Ctrl+]`.

## Classify boot and runtime

9. Successful device boot means the chip reset and produced serial output after flash. Bootloader or ROM output alone is not verified Nodavelyx runtime behavior.
10. Verified firmware runtime behavior requires these `app_main` lines, allowing the usual ESP-IDF log prefix:

```text
Application: nodavelyx 0.1.0
ESP-IDF: <version string from the SDK used to build>
Target: esp32
CPU cores: <logged core count>
Silicon revision: <major>.<minor>
Flash size: <bytes> bytes
```

Record the logged ESP-IDF version, core count, silicon revision, and flash size. Do not assume a core count or revision. The ESP-IDF line must match the SDK that produced the flashed image. On the current maintainer machine, a local build may append `-dirty` to that version string.

11. If the flash-size read fails, `app_main` logs this error and returns without aborting:

```text
Failed to read flash size: <error name>
```

Classify that path as follows:

- If the identity lines before it are present, device boot and partial runtime observation succeeded.
- Flash size was not verified.
- Do not treat the session as complete hardware validation.
- Do not change `sdkconfig.defaults` from that error.

12. If the logged flash size is present, compare it with the pre-flash detected capacity and the module marking. A mismatch stops the session. Configuration changes, if needed later, are a separate board-support decision.
13. If the expected log is missing, debug the cable, serial port, baud rate, and boot mode before changing firmware architecture.

## What this first session does not include

Do not start Wi-Fi, GPIO experiments, a portable device core, or a command protocol in this first session. Do not treat a compile, a CI job, a successful flash, a boot banner, or this checklist as proof that hardware validation is complete.

## Maintainer environment observation

On the current maintainer machine, the local ESP-IDF checkout at `~/esp/esp-idf` reports five dirty submodule entries:

- `components/bt/controller/lib_esp32c2/esp32c2-bt-lib`
- `components/bt/controller/lib_esp32c3_family`
- `components/bt/controller/lib_esp32c5/esp32c5-bt-lib`
- `components/bt/controller/lib_esp32c6/esp32c6-bt-lib`
- `components/bt/controller/lib_esp32h2/esp32h2-bt-lib`

Those submodules still point at the commits recorded by the parent SDK. Inside them, files including prebuilt Bluetooth controller archives are staged as deleted and absent from disk. The ESP32 classic library `components/bt/controller/lib_esp32` is clean on that machine.

This is a local environment observation, not a project requirement. Other checkouts may be clean. The current firmware targets `esp32` and does not enable Bluetooth, so the missing archives belong to other chip families. A dirty local SDK can still cause the embedded ESP-IDF version string to end in `-dirty`. Do not repair, reset, or otherwise modify `~/esp/esp-idf` as part of this bring-up. SDK cleanup, if needed, is a separate decision.
