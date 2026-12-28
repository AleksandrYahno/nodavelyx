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

canonical_path() {
    local path="$1"

    if [[ -z "${path}" ]]; then
        return 1
    fi
    if command -v realpath >/dev/null 2>&1; then
        realpath "${path}"
        return
    fi
    die "realpath is required to compare ESP-IDF paths on this system."
}

idf_py_path() {
    local resolved
    resolved=$(command -v idf.py 2>/dev/null || true)
    if [[ "${resolved}" != */* ]]; then
        return 1
    fi
    canonical_path "${resolved}"
}

# The SDK's detect_python.sh accepts any interpreter at or above its minimum.
# The virtualenv directory is named for the interpreter that created it, so
# activation has to use a Python version whose environment already exists.
read_min_python() {
    local detect="$1"
    local major minor

    [[ -f "${detect}" ]] || die "Python detection script not found at ${detect}."
    major=$(sed -n 's/^OLDEST_PYTHON_SUPPORTED_MAJOR=\([0-9][0-9]*\).*/\1/p' "${detect}")
    minor=$(sed -n 's/^OLDEST_PYTHON_SUPPORTED_MINOR=\([0-9][0-9]*\).*/\1/p' "${detect}")
    [[ -n "${major}" && -n "${minor}" ]] || die "Could not read the minimum Python version from ${detect}."
    printf '%s.%s\n' "${major}" "${minor}"
}

read_idf_version() {
    local header="$1"
    local major minor

    [[ -f "${header}" ]] || die "ESP-IDF version header not found at ${header}."
    major=$(sed -n 's/^#define ESP_IDF_VERSION_MAJOR[[:space:]]*\([0-9][0-9]*\).*/\1/p' "${header}")
    minor=$(sed -n 's/^#define ESP_IDF_VERSION_MINOR[[:space:]]*\([0-9][0-9]*\).*/\1/p' "${header}")
    [[ -n "${major}" && -n "${minor}" ]] || die "Could not read the ESP-IDF version from ${header}."
    printf '%s.%s\n' "${major}" "${minor}"
}

python_version() {
    local interpreter="$1"
    # A broken interpreter is a failed probe. The caller tries the next candidate.
    "${interpreter}" -c 'import sys; print("%d.%d" % sys.version_info[:2])' 2>/dev/null || true
}

# command -v stops at the first executable. A broken copy earlier on PATH must
# not hide a later working interpreter of the same name.
first_working_interpreter() {
    local name="$1"
    local dir version
    local IFS=:

    for dir in ${PATH}; do
        [[ -n "${dir}" ]] || dir="."
        if [[ -x "${dir}/${name}" ]]; then
            version=$(python_version "${dir}/${name}")
            if [[ -n "${version}" ]]; then
                printf '%s\n' "${dir}/${name}"
                return 0
            fi
        fi
    done
    return 1
}

version_ge() {
    local actual="$1"
    local minimum="$2"
    awk -v actual="${actual}" -v minimum="${minimum}" 'BEGIN {
        split(actual, a, ".");
        split(minimum, m, ".");
        exit !((a[1] + 0 > m[1] + 0) || (a[1] + 0 == m[1] + 0 && a[2] + 0 >= m[2] + 0));
    }'
}

venv_python() {
    local tools_path="$1"
    local idf_version="$2"
    local py_version="$3"
    local venv="${tools_path}/python_env/idf${idf_version}_py${py_version}_env/bin/python"

    if [[ -x "${venv}" ]] && "${venv}" -c 'import sys' >/dev/null 2>&1; then
        printf '%s\n' "${venv}"
        return 0
    fi
    return 1
}

select_activation_python() {
    local detect="${IDF_PATH}/tools/detect_python.sh"
    local header="${IDF_PATH}/components/esp_common/include/esp_idf_version.h"
    local minimum idf_version tools_path candidates candidate resolved version venv

    minimum=$(read_min_python "${detect}")
    idf_version=$(read_idf_version "${header}")
    tools_path="${IDF_TOOLS_PATH:-${HOME}/.espressif}"

    candidates=$(sed -n 's/^for p_cmd in \(.*\); do/\1/p' "${detect}")
    if [[ -z "${candidates}" ]]; then
        candidates="python3 python python3.9 python3.10 python3.11 python3.12 python3.13"
    fi

    for candidate in ${candidates}; do
        resolved=$(first_working_interpreter "${candidate}" || true)
        [[ -n "${resolved}" ]] || continue
        version=$(python_version "${resolved}")
        [[ -n "${version}" ]] || continue
        version_ge "${version}" "${minimum}" || continue
        venv=$(venv_python "${tools_path}" "${idf_version}" "${version}" || true)
        [[ -n "${venv}" ]] || continue

        if [[ "$(python_version "$(first_working_interpreter python3 || true)")" != "${version}" ]]; then
            SHIM_DIR=$(mktemp -d "${TMPDIR:-/tmp}/nodavelyx-python.XXXXXX")
            ln -s "${resolved}" "${SHIM_DIR}/python3"
            ln -s "${resolved}" "${SHIM_DIR}/python"
            export PATH="${SHIM_DIR}:${PATH}"
            hash -r
        fi
        echo "Activating ESP-IDF ${idf_version} with Python ${version} at ${resolved}."
        echo "The SDK accepts Python ${minimum} or newer. This interpreter was selected because ${venv} already exists."
        return 0
    done

    die "No working Python interpreter matches an existing ESP-IDF ${idf_version} virtualenv under ${tools_path}/python_env. The SDK accepts Python ${minimum} or newer. This script does not install Python or create the virtualenv. Activate ESP-IDF in this shell, or run the ESP-IDF install script once."
}

activate_idf_if_needed() {
    local active_idf_py expected_idf_py inferred_root

    if [[ -n "${IDF_PATH:-}" ]] && active_idf_py=$(idf_py_path); then
        if [[ ! -f "${IDF_PATH}/tools/idf.py" ]]; then
            die "idf.py is ${active_idf_py}, but IDF_PATH is ${IDF_PATH} and ${IDF_PATH}/tools/idf.py does not exist. Refusing to mix ESP-IDF installations. Unset the other environment or set IDF_PATH to the checkout that provides this idf.py."
        fi
        expected_idf_py=$(canonical_path "${IDF_PATH}/tools/idf.py")
        if [[ "${active_idf_py}" != "${expected_idf_py}" ]]; then
            die "idf.py is ${active_idf_py}, which does not belong to IDF_PATH ${IDF_PATH} (expected ${expected_idf_py}). Refusing to mix ESP-IDF toolchains or Python environments. Unset the other environment or point IDF_PATH at the installation that provides idf.py."
        fi
        echo "Using the already activated ESP-IDF at ${IDF_PATH}."
        return 0
    fi

    if [[ -z "${IDF_PATH:-}" ]] && active_idf_py=$(idf_py_path); then
        inferred_root=$(dirname "$(dirname "${active_idf_py}")")
        if [[ "$(basename "$(dirname "${active_idf_py}")")" == "tools" && -f "${inferred_root}/export.sh" ]]; then
            export IDF_PATH="${inferred_root}"
            echo "Using the already activated ESP-IDF at ${IDF_PATH}."
            return 0
        fi
        die "idf.py is ${active_idf_py}, which is not tools/idf.py from an ESP-IDF checkout, and IDF_PATH is unset. Set IDF_PATH or activate ESP-IDF before running this script."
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

    select_activation_python

    # export.sh and the script it evaluates reference optional variables.
    set +u
    # shellcheck disable=SC1091
    . "${IDF_PATH}/export.sh"
    set -u

    if ! active_idf_py=$(idf_py_path); then
        die "idf.py is not on PATH after sourcing ${IDF_PATH}/export.sh."
    fi
    expected_idf_py=$(canonical_path "${IDF_PATH}/tools/idf.py")
    if [[ "${active_idf_py}" != "${expected_idf_py}" ]]; then
        die "After sourcing ${IDF_PATH}/export.sh, idf.py is ${active_idf_py}, expected ${expected_idf_py}."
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
