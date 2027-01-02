# ESP32 bring-up

This document records the completed hardware sessions and keeps the checklists used for them. It does not assume that every ESP32 module has the same flash capacity or pinout.

The first session used firmware 0.1.0. Annotated tag `firmware-0.1.0` is published and peels to commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b`. Check out that commit or the published tag before rebuilding the first-session image. Firmware 0.2.0 was validated on the same board after the 0.1.0 session. Keep the original six expected startup diagnostics below. Later polling logs are additional 0.2.0 evidence. Firmware 0.3.0 peripheral checks are in [Prototype peripherals](#prototype-peripherals-firmware-030). Firmware 0.4.0 discovery checks are in [Wi-Fi discovery and OLED interface](#wi-fi-discovery-and-oled-interface-firmware-040).

Keep these results separate:

- Successful compilation: `./scripts/firmware-build.sh` produced the firmware images.
- Successful flashing: `idf.py -p PORT flash` wrote those images and exited successfully.
- Successful device boot: the chip reset and produced boot or application serial output.
- Verified firmware runtime behavior: the startup lines from `firmware/main/app_main.c` were captured and matched.

A later result does not follow from an earlier one. Host unit tests and QEMU emulation are not hardware results.

## Observed physical hardware

The completed session used USB power and the on-board USB-to-UART interface only. No external sensors or peripherals were attached.

| Fact | Observed value |
|---|---|
| Chip | ESP32-D0WD-V3 |
| Silicon revision | 3.1 |
| Cores | Dual-core |
| Crystal | 40 MHz |
| Physical flash capacity | 4 MB |
| Flash voltage | 3.3 V |
| USB-to-UART | FT232R |

The firmware configuration remained the ESP-IDF default of 2 MB. The 0.1.0 and 0.2.0 images both fit that configuration and the physical 4 MB capacity. Runtime `esp_flash_get_size()` reported `2097152` bytes, matching the configured usable size.

## Factory backup investigation

Two complete 4 MB factory snapshots were preserved before the first flash. The snapshots differed in one active factory NVS page. The differing bytes showed structured NVS updates and exclusively 1-to-0 bit transitions.

Three later targeted reads of that sector were identical while the device remained in download mode. That evidence strongly supports persistent factory data updates between hard resets. It does not support a diagnosis of random read instability.

Full-device backup equivalence and restorability remain unverified. Those backup limitations were explicitly accepted before flashing. This document does not record backup locations, backup contents, or device-specific identifiers.

## Observed firmware 0.1.0 validation

Firmware 0.1.0 was built from commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b`. The application binary size was 136240 bytes.

Physical flashing succeeded, and esptool verified the written image hashes. ROM and second-stage bootloader execution succeeded. All six expected application startup diagnostics were captured:

```text
Application: nodavelyx 0.1.0
ESP-IDF: v5.5.7-324-gb5544a6f128-dirty
Target: esp32
CPU cores: 2
Silicon revision: 3.1
Flash size: 2097152 bytes
```

The application remained stable through a 15-second observation window. No boot loop, panic, watchdog reset, brownout, or flash-access error was observed in that window.

QEMU previously ran the same 0.1.0 identity contract, with silicon revision 3.0 and a Winbond flash model. Hardware reported revision 3.1 and a generic flash chip, and it emitted the expected warning that the detected 4 MB capacity is larger than the 2 MB image header. QEMU remains emulation. The hardware session is a separate result.

## Observed firmware 0.2.0 validation

Host tests passed, and the 0.2.0 firmware compiled. The application binary size was 137792 bytes. About 87% of the 1 MB factory application partition remained free.

Physical flashing succeeded, and esptool verified the written image hashes. All six expected application startup diagnostics were captured:

```text
Application: nodavelyx 0.2.0
ESP-IDF: v5.5.7-324-gb5544a6f128-dirty
Target: esp32
CPU cores: 2
Silicon revision: 3.1
Flash size: 2097152 bytes
```

Simulated sensor polling started successfully. A clean runtime capture recorded 32 consecutive readings, sequence 0 through 31, with no missing or duplicate sequence numbers. Values followed the deterministic cycle from 1000 through 1009 and then repeated. All 31 intervals measured 1000 ms using firmware log timestamps.

During that clean capture, no deadline-miss warning, panic, watchdog reset, brownout, or unexpected reset was observed. QEMU previously showed the same 0.2.0 startup lines and the same simulated `sim0` cycle. The hardware capture is the physical result.

## Known limitations

- Physical flash capacity is 4 MB. Firmware remains configured for 2 MB. The corresponding boot warning is expected.
- Firmware 0.3.0 and 0.4.0 limitations are listed under [Remaining limitations](#remaining-limitations).
- FreeRTOS error paths and missed-deadline handling are covered only by host tests. Stack margins remain unverified.
- Runtime observations are bounded tests. They are not long-term reliability guarantees.
- Local ESP-IDF differs from the pinned CI environment. See [development.md](development.md).
- Factory backup restorability has not been tested.

## Shell and directories

Activate ESP-IDF in the shell that will build, detect flash, flash, and monitor. Follow [development.md](development.md). On the maintainer macOS machine, that includes making Python 3.12 the `python3` that `export.sh` finds.

`./scripts/firmware-build.sh` can run from any directory. If `idf.py` is absent, the script sources `export.sh` only for that script process. That does not activate the parent shell. Flash, flash detection, and monitor still need ESP-IDF active in the current shell.

`idf.py flash` and `idf.py monitor` operate on the ESP-IDF project in `firmware/`. Run them from `firmware/`, or pass `-C firmware` from the repository root. Replace `PORT` with the identified serial device. Do not invent a port name.

## Before the board is connected

1. Record the board marking, USB cable, and host operating system. Do not assume flash capacity or pinout from the chip name `esp32`. ESP32 modules do not all have the same flash capacity.
2. For a rebuild of the first-session image, check out commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b` or published tag `firmware-0.1.0`. Activate ESP-IDF in the current shell, then run `./scripts/firmware-build.sh`. This is a compile check only.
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

Do not proceed with flashing if any of those checks cannot be established. A larger module than the configured image can still be compatible. A smaller module is not. Do not change `sdkconfig.defaults` in a first session to force a fit.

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
10. Verified firmware 0.1.0 runtime behavior requires these `app_main` lines, allowing the usual ESP-IDF log prefix:

```text
Application: nodavelyx 0.1.0
ESP-IDF: <version string from the SDK used to build>
Target: esp32
CPU cores: <logged core count>
Silicon revision: <major>.<minor>
Flash size: <bytes> bytes
```

Record the logged ESP-IDF version, core count, silicon revision, and flash size. Do not assume a core count or revision. The ESP-IDF line must match the SDK that produced the flashed image. On the current maintainer machine, a local build may append `-dirty` to that version string.

Firmware 0.2.0 uses the same six lines with application version `0.2.0`, then starts simulated polling. Firmware 0.3.0 reports `0.3.0` and starts the physical peripherals. Firmware 0.4.0 reports `0.4.0`, starts the physical peripherals, and then starts one Wi-Fi scan.

11. If the flash-size read fails, `app_main` logs this error and continues without aborting:

```text
Failed to read flash size: <error name>
```

Classify that path as follows:

- If the identity lines before it are present, device boot and partial runtime observation succeeded.
- Flash size was not verified.
- Do not treat the session as complete hardware validation.
- Do not change `sdkconfig.defaults` from that error.

12. If the logged flash size is present, compare it with the pre-flash detected capacity and the module marking. The completed session logged the configured 2 MB size on a 4 MB module, which matches the current firmware configuration. A mismatch with the configured image still stops a session. Configuration changes, if needed later, are a separate board-support decision.
13. If the expected log is missing, debug the cable, serial port, baud rate, and boot mode before changing firmware architecture.

## What the first session did not include

The first session did not start Wi-Fi, GPIO experiments, a portable device core, or a command protocol. A compile, a CI job, a successful flash, a boot banner, or this checklist is still not proof that later hardware work is complete.

## Prototype peripherals (firmware 0.3.0)

Phase 3 implementation and local hardware validation are complete. Wiring is documented in [hardware/wiring.md](hardware/wiring.md). The log names are `light0` for the light sensor on GPIO19, `dht0` for the DHT11 on GPIO18, and `oled` for the display on GPIO21 and GPIO22.

### Checklist

1. With USB disconnected, check each module's pin labels, its 3.3 V rating, and that no loose leads can short.
2. Run `./scripts/firmware-host-test.sh` and `./scripts/firmware-build.sh`, then complete steps 4 to 8 of the checklist above.
3. Confirm the six startup diagnostics with `Application: nodavelyx 0.3.0`, followed by an initialization result for `OLED`, `light0`, and `dht0`.
4. Confirm `light0` readings every second and `dht0` readings every two seconds, with no failed reads, missed deadlines, brownouts, or unexpected resets. Initialization alone does not prove that a peripheral works.
5. Light sensor: hold bright light and full darkness for at least five readings each, three times. On this prototype, expect raw 0 and `BRIGHT` in light, and raw 1 and `DARK` in darkness. Pass only when each condition gives one stable, opposite level. If the level never changes and the module has a threshold adjustment, adjust it.
6. DHT11: compare with a reference thermometer or hygrometer, then breathe gently near the sensor and confirm that humidity rises and later falls.
7. OLED: for an unknown panel, clear `BOARD_OLED_PROFILE_VERIFIED` in `board.h`. A correct profile shows clean text and all four border edges. A shifted image or noisy edge strip suggests SH1106. Squashed or partial output suggests the wrong height.
8. Cat animation: after 15 seconds of dashboard, confirm 5 seconds of animation with blinking eyes and a moving tail, then a clean return to the dashboard. The log marks each switch with `screen: Showing`.

### Observed results

- Flashing succeeded with verified image hashes. The application binary is 197808 bytes, and 81% of the factory partition is free. The partition table is unchanged.
- A 65-second capture covering three animation cycles showed all startup diagnostics, 65 consecutive `light0` readings at 1000 ms intervals, and 32 consecutive `dht0` readings at 2000 ms intervals. No failed read, missed deadline, brownout, watchdog error, or unexpected reset appeared.
- DHT11: checksum-valid readings of 23.4 to 24.1 C and 41 to 44 % relative humidity across captures. The sensor reports tenths of a degree.
- Light sensor: the maintainer verified on the prototype that LOW (0) means bright conditions and HIGH (1) means darkness. The driver and serial log keep the raw level, and the OLED shows `BRIGHT` or `DARK`.
- OLED: one device answered at 0x3C. The maintainer visually confirmed clean text and a complete border with the SSD1306 128x64 profile, which is now marked verified.
- Cat animation: the log showed switches at 15 and 5 second intervals. The maintainer visually confirmed clean animation and a clean return to the dashboard.

### Remaining limitations

- Light polarity applies to this module only. The switching threshold is fixed by the module, and the one-second poll can miss brief changes. A disconnected or floating input still produces readings.
- DHT11 accuracy was not compared with a reference, and its response to a controlled change in conditions was not tested. A single failed read replaces the displayed values with `ERR` until the next read.
- Each DHT11 read masks interrupts on one core for about 5 ms. This may conflict with future radio or other timing-sensitive work.
- The OLED controller and resolution cannot be detected over I2C. The visual check confirms compatibility with the SSD1306 128x64 profile and does not identify the exact chip.
- The OLED wiring is temporary and unsoldered. After the first successful attach, recovery only looks for the display at the same address.
- Both sensors share one task, so a slow read delays the other sensor within that cycle.
- While the cat is shown, a sensor failure appears only in the log until the dashboard returns, up to 5 seconds later.
- The cat animation supports only 128x64 panels, and its frame timing follows the 10 ms FreeRTOS tick.
- Peripheral failure handling and missed-deadline handling were exercised only in host tests. Task stack margins were not measured.
- `sensor_sim` is not included in the firmware image, and firmware 0.3.0 was not run in QEMU. CI results are recorded on the pull request.
- Runtime observations cover about one minute per capture.

To return to the simulated-sensor baseline, build and flash firmware 0.2.0 from commit `b3641b4139678c99805a5a20bf61c881bf5b05c2`.

## Wi-Fi discovery and OLED interface (firmware 0.4.0)

Firmware 0.4.0 keeps the Phase 3 wiring and adds one Wi-Fi scan plus the current OLED layout. It does not join a network and does not store credentials. A completed scan is not a connection.

### Checklist

1. With USB disconnected, check each module's pin labels, its 3.3 V rating, and that no loose leads can short.
2. Run `./scripts/firmware-host-test.sh` and `./scripts/firmware-build.sh`, then complete steps 4 to 8 of the checklist above. Do not erase the chip or NVS.
3. Confirm the six startup diagnostics with `Application: nodavelyx 0.4.0`, followed by an initialization result for `OLED`, `light0`, and `dht0`.
4. Confirm that the scan task starts, initializes station mode, logs `not connecting`, and finishes one scan. There must be no association or credential log.
5. Confirm `light0` readings every second and `dht0` attempts every two seconds. Record successes and failures separately. A failed DHT11 read is not a successful recovery.
6. Confirm that the display task logs the boot loader, then scan or results, then the dashboard.
7. OLED appearance is a visual check. Serial logs do not show pixel layout, colors, or animation quality.

### Observed results

- Host tests passed, and the local ESP-IDF `release/v5.5` build at `b5544a6f128` produced firmware 0.4.0. The application binary is 804960 bytes, and 23% of the factory partition is free. The partition table is unchanged.
- The connected board identified as ESP32-D0WD-V3 revision 3.1 with 4 MB of detected flash. Flashing succeeded with verified image hashes and without a full chip erase or NVS erase.
- A 125-second capture recorded `Application: nodavelyx 0.4.0`, OLED initialization at `0x3C`, `light0` and `dht0` initialization, one station-mode scan that logged `not connecting`, and a completed scan of 6 access points in 2420 ms. Nearby SSIDs appeared in the serial log and are omitted here.
- The display task logged the scanning loader, the results screen, and the dashboard. Serial logs do not show the physical OLED appearance. The maintainer visually approved the latest OLED interface on hardware during development.
- The capture recorded 125 consecutive `light0` readings at 1000 ms intervals and 62 consecutive `dht0` readings at 2000 ms intervals. DHT11 values were 25.8 to 26.2 C and 40.0 to 42.0 % relative humidity. No failed DHT11 read appeared in this capture.
- Free heap was 255536 bytes before Wi-Fi initialization and 211688 bytes after scan completion. Minimum free heap after the scan was 210988 bytes.
- One OLED transfer failed at 86688 ms with `ESP_ERR_INVALID_STATE`. Sensor polling continued, and the driver accepted the panel again at 96798 ms.
- No Wi-Fi connection attempt, missed poll deadline, brownout, watchdog event, panic, or unexpected reset appeared after the initial power-on boot. One serial fragment during Wi-Fi initialization was garbled in the capture; later lines remained readable.

### Remaining limitations

- Light polarity applies to this module only. The switching threshold is fixed by the module, and the one-second poll can miss brief changes. A disconnected or floating input still produces readings.
- DHT11 accuracy was not compared with a reference, and its response to a controlled change in conditions was not tested.
- Driver recovery logic and host tests are separate from a verified physical failure-and-recovery run.
- Each DHT11 read masks interrupts on one core for about 5 ms. This can coincide with Wi-Fi activity.
- The OLED controller and resolution cannot be detected over I2C. The visual check confirms compatibility with the SSD1306 128x64 profile and does not identify the exact chip.
- Physical pixel colors are fixed by the dual-color glass.
- The OLED wiring is temporary and unsoldered. After the first successful attach, recovery only looks for the display at the same address.
- Both sensors share one task, so a slow read delays the other sensor within that cycle.
- Wi-Fi discovery does not connect. After the one-shot scan the driver remains initialized.
- Serial logs can include nearby SSIDs. Those names must not be copied into the repository.
- The cat animation supports only 128x64 panels, and its frame timing follows the 10 ms FreeRTOS tick.
- Peripheral failure handling and missed-deadline handling were exercised in host tests. Task stack margins were not measured.
- `sensor_sim` is not included in the firmware image, and firmware 0.4.0 was not run in QEMU. CI results are recorded on the pull request.
- Runtime observations are bounded captures.

## Maintainer environment observation

On the current maintainer machine, the local ESP-IDF checkout at `~/esp/esp-idf` reports five dirty submodule entries:

- `components/bt/controller/lib_esp32c2/esp32c2-bt-lib`
- `components/bt/controller/lib_esp32c3_family`
- `components/bt/controller/lib_esp32c5/esp32c5-bt-lib`
- `components/bt/controller/lib_esp32c6/esp32c6-bt-lib`
- `components/bt/controller/lib_esp32h2/esp32h2-bt-lib`

Those submodules still point at the commits recorded by the parent SDK. Inside them, files including prebuilt Bluetooth controller archives are staged as deleted and absent from disk. The ESP32 classic library `components/bt/controller/lib_esp32` is clean on that machine.

This is a local environment observation, not a project requirement. Other checkouts may be clean. The current firmware targets `esp32` and does not enable Bluetooth, so the missing archives belong to other chip families. A dirty local SDK can still cause the embedded ESP-IDF version string to end in `-dirty`. Do not repair, reset, or otherwise modify `~/esp/esp-idf` as part of this bring-up. SDK cleanup, if needed, is a separate decision.
