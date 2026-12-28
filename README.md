# nodavelyx

Open-source modular IoT and embedded systems platform.

Nodavelyx is a long-term engineering project. The repository is a polyglot monorepo: each domain keeps its own build, and a domain is added only when it has real code. The implemented domain today is firmware for the ESP32.

## Current status

Implemented:

- Native ESP-IDF application `nodavelyx` version 0.1.0 for the generic `esp32` target.
- Startup log of application version, ESP-IDF version, chip target, CPU core count, silicon revision, and flash size.
- Local build script and a GitHub Actions workflow file.

Not implemented, and not present as directories: backend, web, hardware design, protocol contracts, device connectivity, drivers, and board support.

Local compile checks and the GitHub Actions compile check are separate from hardware validation. No firmware has been flashed. Chip logs and partition fit on a real module have not been observed. The `esp32` job on pull request #1 completed successfully for commit `ba6b8b3`. That run used the workflow as first committed, including `ubuntu-latest`. It does not validate later unpushed workflow edits.

## ESP-IDF versions

These two SDKs are not the same tree and are not claimed to produce identical binaries.

| Use | Source | Identity |
|---|---|---|
| Local development | `~/esp/esp-idf` on this machine | branch `release/v5.5`, revision `b5544a6f128` (324 commits after tag `v5.5.7`) |
| CI image | `espressif/idf` linux/amd64 manifest | tag `v5.5.7`, digest `sha256:0c586ef0d297a8f38ff30a7e43916173599c185733d1300c32fe4ed3d2078e6b` |

The multi-arch index for tag `v5.5.7` is `sha256:aa17bee083eb2dddc80b9e42303da1b37c2339cec539fcb38ebf32c5c3e5cafe`. The workflow pins the linux/amd64 child manifest and runs on GitHub-hosted `ubuntu-24.04`, which is linux/amd64. Aligning the local checkout with `v5.5.7`, or moving CI to revision `b5544a6f128`, is future work. The local SDK is not modified by this repository.

## Build

Prerequisites: ESP-IDF at `$IDF_PATH` or `~/esp/esp-idf`, and an existing ESP-IDF Python virtualenv for that checkout. The selected SDK accepts Python 3.9 or newer. The script uses an already activated environment only when `idf.py` resolves to `$IDF_PATH/tools/idf.py`. Otherwise it sources `export.sh` and selects a working interpreter whose virtualenv already exists. Python 3.12 is used on this machine because that is the virtualenv installed for the local SDK. The script does not install packages or edit shell startup files.

```bash
./scripts/firmware-build.sh
```

The script resolves `firmware/` from its own path. It runs `idf.py set-target esp32` only when `sdkconfig` is missing or the configured target is not `esp32`. A second run reuses the existing build directory.

Generated `firmware/sdkconfig` and `firmware/build/` stay untracked. Do not commit them.

## Layout

```text
firmware/     ESP-IDF project. app_main is the composition root.
scripts/      Local developer commands.
docs/         Architecture, roadmap, testing, and ADRs.
.github/      Firmware compile workflow.
```

## Further reading

- [Architecture](docs/architecture.md)
- [Roadmap](docs/roadmap.md)
- [Testing](docs/testing.md)
- [Contributing](CONTRIBUTING.md)
- [ADR 0001: Polyglot monorepo](docs/adr/0001-polyglot-monorepo.md)
- [ADR 0002: Native ESP-IDF](docs/adr/0002-native-esp-idf.md)
- [ADR 0003: Firmware boundaries](docs/adr/0003-firmware-boundaries.md)

## License

MIT. See [LICENSE](LICENSE).
