#!/usr/bin/env bash
# Compile and run portable sensor host tests. Does not use ESP-IDF.

set -euo pipefail

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
ROOT_DIR=$(cd "${SCRIPT_DIR}/.." && pwd)
OUT_DIR="${ROOT_DIR}/firmware/host_test/build"
CC_BIN="${CC:-cc}"

mkdir -p "${OUT_DIR}"

"${CC_BIN}" -std=c11 -Wall -Wextra -Werror -Wpedantic \
    -I "${ROOT_DIR}/firmware/components/sensor/include" \
    -I "${ROOT_DIR}/firmware/components/sensor_sim/include" \
    "${ROOT_DIR}/firmware/components/sensor/sensor.c" \
    "${ROOT_DIR}/firmware/components/sensor_sim/sensor_sim.c" \
    "${ROOT_DIR}/firmware/host_test/test_sensor.c" \
    -o "${OUT_DIR}/test_sensor"

"${OUT_DIR}/test_sensor"
