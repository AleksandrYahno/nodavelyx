# nodavelyx

Open-source modular IoT and embedded systems platform.

Nodavelyx is a long-term engineering project. The repository is a polyglot monorepo: each domain keeps its own build, and a domain is added only when it has real code. The implemented domain today is firmware for the ESP32.

## Current status

Implemented:

- Native ESP-IDF application `nodavelyx` version 0.2.0 for the generic `esp32` target.
- Startup log of application version, ESP-IDF version, chip target, CPU core count, silicon revision, and flash size.
- Portable sensor API, a deterministic simulated sensor, and one FreeRTOS poller that logs simulated readings.
- Host tests for the portable sensor API, a local build script, and a GitHub Actions workflow file.
- Firmware 0.1.0 remains the first physical bring-up baseline. Annotated tag `firmware-0.1.0` currently exists only in the local repository and has not been published. An unpublished tag is distinct from an unavailable commit: `5450a447179b99f91fbdd1eba2277dcefbdcd88b` is the reproducible baseline.

Not implemented, and not present as directories: backend, web, hardware design, protocol contracts, device connectivity, real sensor drivers, and board support.

A local compile, host tests, the GitHub Actions compile, QEMU emulation, successful flashing, successful device boot, and verified firmware runtime behavior are separate results. No firmware has been flashed. Chip logs and partition fit on a real module have not been observed. The first hardware session uses firmware 0.1.0 from commit `5450a447179b99f91fbdd1eba2277dcefbdcd88b`, or from local tag `firmware-0.1.0` when that unpublished tag is present, and follows [docs/bring-up.md](docs/bring-up.md).

## ESP-IDF versions

These two SDKs are not the same tree and are not claimed to produce identical binaries.

| Use | Source | Identity |
|---|---|---|
| Local development | `~/esp/esp-idf` on this machine | branch `release/v5.5`, revision `b5544a6f128` (324 commits after tag `v5.5.7`) |
| CI image | `espressif/idf` linux/amd64 manifest | tag `v5.5.7`, digest `sha256:0c586ef0d297a8f38ff30a7e43916173599c185733d1300c32fe4ed3d2078e6b` |

The multi-arch index for tag `v5.5.7` is `sha256:aa17bee083eb2dddc80b9e42303da1b37c2339cec539fcb38ebf32c5c3e5cafe`. The workflow pins the linux/amd64 child manifest and runs on GitHub-hosted `ubuntu-24.04`, which is linux/amd64. Aligning the local checkout with `v5.5.7`, or moving CI to revision `b5544a6f128`, is future work. The local SDK is not modified by this repository.

The current maintainer machine has a local ESP-IDF observation that does not apply to other checkouts. See [docs/bring-up.md](docs/bring-up.md).

## Build

Activate ESP-IDF, then build from any directory:

```bash
. "${IDF_PATH:-$HOME/esp/esp-idf}/export.sh"
./scripts/firmware-build.sh
```

The script sources `export.sh` itself when `idf.py` is not already on `PATH`. It refuses to run when `idf.py` and `IDF_PATH` come from different checkouts. It runs `idf.py set-target esp32` only when the target is not already `esp32`. A second run reuses the build directory. ESP-IDF chooses the Python interpreter and toolchain. This script does not install them and does not edit shell startup files.

On the maintainer macOS machine, the installed ESP-IDF virtualenv was created with Python 3.12. `export.sh` uses the first `python3` it can run. That is not Python 3.12 on this machine, so point `python3` at 3.12 in the current shell before sourcing `export.sh`:

```bash
py312=$(command -v python3.12)
shim=$(mktemp -d)
ln -s "${py312}" "${shim}/python3"
ln -s "${py312}" "${shim}/python"
export PATH="${shim}:${PATH}"
. "${HOME}/esp/esp-idf/export.sh"
./scripts/firmware-build.sh
```

The CI image already activates ESP-IDF through its entrypoint. Generated `firmware/sdkconfig` and `firmware/build/` stay untracked. Do not commit them.

## Host tests

Portable sensor tests compile with the host C compiler and do not use ESP-IDF:

```bash
./scripts/firmware-host-test.sh
```

## Layout

```text
firmware/     ESP-IDF project. app_main is the composition root.
scripts/      Local developer commands.
docs/         Architecture, roadmap, testing, bring-up, and ADRs.
.github/      Firmware compile and host-test workflow.
```

## Further reading

- [Architecture](docs/architecture.md)
- [Roadmap](docs/roadmap.md)
- [Testing](docs/testing.md)
- [ESP32 bring-up](docs/bring-up.md)
- [Contributing](CONTRIBUTING.md)
- [ADR 0001: Polyglot monorepo](docs/adr/0001-polyglot-monorepo.md)
- [ADR 0002: Native ESP-IDF](docs/adr/0002-native-esp-idf.md)
- [ADR 0003: Firmware boundaries](docs/adr/0003-firmware-boundaries.md)
- [ADR 0004: Sensor firmware foundation](docs/adr/0004-sensor-firmware-foundation.md)

## License

MIT. See [LICENSE](LICENSE).
