# Contributing

Nodavelyx is an open-source engineering project. Changes should stay small, buildable, and limited to the domain they belong to.

## Language

Code, comments, documentation, identifiers, and commit messages are English.

## Local build

```bash
. "${IDF_PATH:-$HOME/esp/esp-idf}/export.sh"
./scripts/firmware-build.sh
./scripts/firmware-host-test.sh
```

Run the build script from any directory after ESP-IDF is active. If `idf.py` is absent, the script sources `export.sh` from `IDF_PATH`, or from `$HOME/esp/esp-idf` when `IDF_PATH` is unset. If `idf.py` is not under `IDF_PATH`, the script stops. It does not install Python or the toolchain. The macOS Python 3.12 activation used on the maintainer machine is in [docs/development.md](docs/development.md).

Do not flash hardware from a contribution unless the change is specifically a hardware bring-up that you have run on a device you control. Say so in the pull request. A successful compile does not show that the firmware boots.

## What to change

- Keep `firmware/main/app_main.c` as a composition root. Add an ESP-IDF component only when a separate responsibility already exists in the code.
- Do not add empty directories for backend, web, hardware, protocols, or infrastructure.
- Record architectural decisions in `docs/adr/` when the choice is expensive to reverse.
- Keep the local ESP-IDF checkout and global shell configuration untouched.

## Security

- Do not commit `.cursor/mcp.json`, `.env` files, private keys, or generated `sdkconfig` and `build/` output.
- Public certificates can be committed when a feature needs them. The ignore rules do not hide `*.crt` or `*.pem`.
- Do not add GitHub Actions secrets or extra workflow permissions. The firmware workflow uses `contents: read`.
- Do not paste credentials into issues, pull requests, or logs.

## Review

A firmware change should build with `./scripts/firmware-build.sh` twice: once to configure, and once to show the incremental path. Run `./scripts/firmware-host-test.sh` when firmware code changes. Mention warnings that remain. Do not describe device behavior that was not observed. Host tests and QEMU are not hardware results.
