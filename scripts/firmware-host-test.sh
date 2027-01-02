#!/usr/bin/env bash
# Compile and run firmware host tests. Does not use ESP-IDF.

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

# The light sensor driver builds against a host-only GPIO stub.
"${CC_BIN}" -std=c11 -Wall -Wextra -Werror -Wpedantic \
    -I "${ROOT_DIR}/firmware/host_test/stubs" \
    -I "${ROOT_DIR}/firmware/components/board/include" \
    -I "${ROOT_DIR}/firmware/components/sensor/include" \
    -I "${ROOT_DIR}/firmware/components/sensor_light/include" \
    "${ROOT_DIR}/firmware/components/sensor/sensor.c" \
    "${ROOT_DIR}/firmware/components/sensor_light/sensor_light.c" \
    "${ROOT_DIR}/firmware/host_test/test_sensor_light.c" \
    -o "${OUT_DIR}/test_sensor_light"

"${OUT_DIR}/test_sensor_light"

C="${ROOT_DIR}/firmware/components"
T="${ROOT_DIR}/firmware/host_test"

# host_test NAME [compiler arguments...]
host_test() {
    local name="$1"
    shift
    "${CC_BIN}" -std=c11 -Wall -Wextra -Werror -Wpedantic \
        -I "${T}/stubs" -I "${C}/board/include" -I "${C}/sensor/include" \
        -I "${C}/sensor_dht11/include" -I "${C}/sensor_poll/include" \
        -I "${C}/oled/include" -I "${C}/status_screen/include" \
        -I "${C}/cat_animation/include" -I "${C}/screen_manager/include" \
        -I "${C}/wifi_scan/include" \
        "${C}/sensor/sensor.c" "${T}/test_${name}.c" "$@" -o "${OUT_DIR}/test_${name}"
    "${OUT_DIR}/test_${name}"
}

host_test measurements "${C}/oled/oled_canvas.c" "${C}/status_screen/status_screen.c" \
    "${C}/status_screen/wifi_connection.c" "${C}/wifi_scan/wifi_discovery.c"
host_test wifi_discovery "${C}/wifi_scan/wifi_discovery.c"
host_test sensor_dht11 -DSTUB_GPIO_ALLOW_OUTPUT "${C}/sensor_dht11/sensor_dht11.c"
host_test oled "${C}/oled/oled.c" "${C}/oled/oled_canvas.c"
host_test sensor_poll "${C}/sensor_poll/sensor_poll.c"
host_test screens "${C}/oled/oled_canvas.c" "${C}/status_screen/status_screen.c" \
    "${C}/status_screen/wifi_connection.c" "${C}/cat_animation/cat_animation.c" \
    "${C}/screen_manager/screen_manager.c" "${C}/wifi_scan/wifi_discovery.c"
