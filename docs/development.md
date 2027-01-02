# Development environment

## ESP-IDF versions

These two SDKs are not the same tree and are not claimed to produce identical binaries.

| Use | Source | Identity |
|---|---|---|
| Local development | `~/esp/esp-idf` on this machine | branch `release/v5.5`, revision `b5544a6f128` (324 commits after tag `v5.5.7`) |
| CI image | `espressif/idf` linux/amd64 manifest | tag `v5.5.7`, digest `sha256:0c586ef0d297a8f38ff30a7e43916173599c185733d1300c32fe4ed3d2078e6b` |

The multi-arch index for tag `v5.5.7` is `sha256:aa17bee083eb2dddc80b9e42303da1b37c2339cec539fcb38ebf32c5c3e5cafe`. The workflow pins the linux/amd64 child manifest and runs on GitHub-hosted `ubuntu-24.04`, which is linux/amd64. Aligning the local checkout with `v5.5.7`, or moving CI to revision `b5544a6f128`, is future work. The local SDK is not modified by this repository.

The current maintainer machine has a local ESP-IDF observation that does not apply to other checkouts. See [bring-up.md](bring-up.md).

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

## Flash and monitor

Follow the [bring-up checklist](bring-up.md) before flashing a board for the first time. Keep ESP-IDF active in the same shell and replace `PORT` with the serial device.

```bash
idf.py -C firmware -p PORT flash
idf.py -C firmware -p PORT monitor
```

The monitor runs at 115200 baud. Exit with `Ctrl+]`.

## Host tests

```bash
./scripts/firmware-host-test.sh
```

The script needs only a C11 compiler and honors `CC`. See [testing.md](testing.md) for coverage, sanitizer runs, framebuffer previews, and the automatic hardware workflow.
