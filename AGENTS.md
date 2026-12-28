# Agent notes

Nodavelyx is a polyglot monorepo. Firmware is the only implemented domain.

- Write code, comments, docs, and identifiers in English.
- Keep `firmware/main/app_main.c` small. Add a component only for a responsibility that already exists.
- Do not create `backend/`, `web/`, `hardware/`, `protocols/`, or `infrastructure/` as placeholders.
- Use C and native ESP-IDF for firmware. Add C++ only when it removes a concrete problem.
- Build with `./scripts/firmware-build.sh`. Do not run `idf.py set-target` on every build when the target is already `esp32`.
- Do not modify `~/esp/esp-idf`, shell startup files, or `.cursor/mcp.json`. Do not read or commit credentials.
- Do not commit, push, or open a pull request unless the maintainer asked for that Git operation.
- Local ESP-IDF is `release/v5.5` at `b5544a6f128`. The proposed CI image is tagged `v5.5.7`. Do not treat those builds as identical.
- A green compile is not evidence of hardware behavior or of a GitHub Actions run.

Project rules live in `.cursor/rules/`. Architecture decisions live in `docs/adr/`.
