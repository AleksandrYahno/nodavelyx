#!/usr/bin/env bash
# Build firmware/ from any working directory.
# ESP-IDF owns the toolchain and Python environment. Source its export.sh
# before running this script, or let the script source it. This script does
# not install tools or edit shell startup files.

set -euo pipefail

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
FIRMWARE_DIR=$(cd "${SCRIPT_DIR}/../firmware" && pwd)
TARGET="esp32"

die() {
    echo "error: $*" >&2
    exit 1
}

idf_py=$(command -v idf.py 2>/dev/null || true)

if [[ -n "${idf_py}" && -z "${IDF_PATH:-}" ]]; then
    die "idf.py is at ${idf_py}, but IDF_PATH is not set. Source export.sh from the ESP-IDF checkout you intend to use."
fi

if [[ -n "${idf_py}" && -n "${IDF_PATH:-}" && "${idf_py}" != "${IDF_PATH}/"* ]]; then
    die "idf.py (${idf_py}) is not under IDF_PATH (${IDF_PATH}). Source export.sh from one ESP-IDF checkout in a shell that does not already contain another."
fi

if [[ -z "${idf_py}" ]]; then
    if [[ -z "${IDF_PATH:-}" ]]; then
        export IDF_PATH="${HOME}/esp/esp-idf"
        echo "IDF_PATH is not set. Using ${IDF_PATH}."
    fi
    if [[ ! -f "${IDF_PATH}/export.sh" ]]; then
        die "export.sh was not found at ${IDF_PATH}/export.sh. Set IDF_PATH and source that checkout's export.sh. See README.md. This script does not install ESP-IDF."
    fi
    echo "Sourcing ${IDF_PATH}/export.sh."
    set +u
    # shellcheck disable=SC1091
    . "${IDF_PATH}/export.sh"
    set -u
    idf_py=$(command -v idf.py 2>/dev/null || true)
    if [[ -z "${idf_py}" || "${idf_py}" != "${IDF_PATH}/"* ]]; then
        die "Sourcing ${IDF_PATH}/export.sh did not put its idf.py on PATH. On the maintainer macOS machine, Python 3.12 must be the python3 that export.sh finds. See README.md."
    fi
fi

echo "Using ESP-IDF at ${IDF_PATH}."

cd "${FIRMWARE_DIR}"

sdkconfig="${FIRMWARE_DIR}/sdkconfig"
cache="${FIRMWARE_DIR}/build/CMakeCache.txt"
if [[ -f "${sdkconfig}" ]] \
    && grep -q '^CONFIG_IDF_TARGET="esp32"$' "${sdkconfig}" \
    && { [[ ! -f "${cache}" ]] || grep -q '^IDF_TARGET:STRING=esp32$' "${cache}"; }; then
    echo "ESP-IDF target ${TARGET} is already configured. Skipping idf.py set-target."
else
    echo "Configuring ESP-IDF target ${TARGET}."
    idf.py set-target "${TARGET}"
fi

idf.py build
idf.py size
idf.py partition-table
