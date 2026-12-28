#!/usr/bin/env bash
# Build firmware/ with ESP-IDF. Safe to run from any working directory.
# Does not install tools, change shell startup files, or modify the ESP-IDF checkout.

set -euo pipefail

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
ROOT_DIR=$(cd "${SCRIPT_DIR}/.." && pwd)
FIRMWARE_DIR="${ROOT_DIR}/firmware"
TARGET="esp32"
SHIM_DIR=""

cleanup() {
    if [[ -n "${SHIM_DIR}" ]]; then
        rm -rf "${SHIM_DIR}"
    fi
}

die() {
    echo "error: $*" >&2
    exit 1
}

trap cleanup EXIT

python3_is_at_least_312() {
    command -v python3 >/dev/null 2>&1 || return 1
    # A broken interpreter (wrong architecture, or older than 3.12) is a
    # failed probe, not a build failure. The caller then looks for python3.12.
    python3 -c 'import sys; raise SystemExit(0 if sys.version_info >= (3, 12) else 1)' >/dev/null 2>&1
}

# detect_python.sh selects the first python3 on PATH. Prefer 3.12 without
# assuming a particular install prefix such as Homebrew.
prefer_python312() {
    if python3_is_at_least_312; then
        return 0
    fi

    local py312
    py312=$(command -v python3.12 2>/dev/null || true)
    if [[ -z "${py312}" ]]; then
        die "Activating ESP-IDF requires Python 3.12 (python3 on PATH is older or missing). Install Python 3.12, or activate ESP-IDF in this shell and run the script again. This script does not install Python."
    fi

    SHIM_DIR=$(mktemp -d "${TMPDIR:-/tmp}/nodavelyx-python.XXXXXX")
    ln -s "${py312}" "${SHIM_DIR}/python3"
    ln -s "${py312}" "${SHIM_DIR}/python"
    export PATH="${SHIM_DIR}:${PATH}"
    hash -r
    echo "Using Python 3.12 at ${py312} to activate ESP-IDF."
}

activate_idf_if_needed() {
    if [[ -n "${IDF_PATH:-}" ]] && command -v idf.py >/dev/null 2>&1; then
        echo "Using the already activated ESP-IDF at ${IDF_PATH}."
        return 0
    fi

    if [[ -z "${IDF_PATH:-}" ]]; then
        export IDF_PATH="${HOME}/esp/esp-idf"
        echo "IDF_PATH is not set. Using ${IDF_PATH}."
    else
        echo "Activating ESP-IDF at ${IDF_PATH}."
    fi

    if [[ ! -f "${IDF_PATH}/export.sh" ]]; then
        die "export.sh was not found at ${IDF_PATH}/export.sh. Set IDF_PATH to an ESP-IDF checkout. This script does not install ESP-IDF."
    fi

    prefer_python312

    # export.sh and the script it evaluates reference optional variables.
    set +u
    # shellcheck disable=SC1091
    . "${IDF_PATH}/export.sh"
    set -u

    if ! command -v idf.py >/dev/null 2>&1; then
        die "idf.py is not on PATH after sourcing ${IDF_PATH}/export.sh."
    fi
}

target_is_configured() {
    local sdkconfig="${FIRMWARE_DIR}/sdkconfig"
    local cache="${FIRMWARE_DIR}/build/CMakeCache.txt"

    [[ -f "${sdkconfig}" ]] || return 1
    grep -q '^CONFIG_IDF_TARGET="esp32"$' "${sdkconfig}" || return 1

    if [[ -f "${cache}" ]]; then
        grep -q '^IDF_TARGET:STRING=esp32$' "${cache}" || return 1
    fi
}

activate_idf_if_needed

if [[ ! -d "${FIRMWARE_DIR}" ]]; then
    die "Firmware directory not found at ${FIRMWARE_DIR}."
fi

cd "${FIRMWARE_DIR}"

if target_is_configured; then
    echo "ESP-IDF target ${TARGET} is already configured. Skipping idf.py set-target."
else
    echo "Configuring ESP-IDF target ${TARGET}."
    idf.py set-target "${TARGET}"
fi

idf.py build
idf.py size
idf.py partition-table
