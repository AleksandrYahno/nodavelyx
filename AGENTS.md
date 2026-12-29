# Agent notes

Nodavelyx is a polyglot monorepo. Firmware is the only implemented domain.

- Write code, comments, docs, and identifiers in English.
- Keep `firmware/main/app_main.c` small. Add a component only for a responsibility that already exists.
- Keep `firmware/components/sensor` portable and host-testable. Run `./scripts/firmware-host-test.sh` for portable sensor changes.
- Do not create `backend/`, `web/`, `hardware/`, `protocols/`, or `infrastructure/` as placeholders.
- Use C and native ESP-IDF for firmware. Add C++ only when it removes a concrete problem.
- Build with `./scripts/firmware-build.sh` after ESP-IDF `export.sh` is active. Do not run `idf.py set-target` on every build when the target is already `esp32`.
- Do not modify `~/esp/esp-idf`, shell startup files, or `.cursor/mcp.json`. Do not read or commit credentials.
- Do not commit, push, or open a pull request unless the maintainer asked for that Git operation.
- Local ESP-IDF is `release/v5.5` at `b5544a6f128`. The CI image is tagged `v5.5.7`. Do not treat those builds as identical.
- A green local compile, host tests, a green CI job, QEMU emulation, and a hardware flash are separate results. Do not report one as proof of another.

Project rules live in `.cursor/rules/`. Architecture decisions live in `docs/adr/`.
