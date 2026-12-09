#!/usr/bin/env bash
set -euo pipefail
# Run from the repository root. Requires a C11 compiler; no Flipper SDK.
mkdir -p tests/build
cc_bin="${CC:-cc}"
flags=(-std=c11 -Wall -Wextra -Werror -pedantic -Ifirmware)
if [[ "${SANITIZE:-0}" == 1 ]]; then flags+=(-fsanitize=address,undefined -g); fi
build_run() {
    local name="$1"
    shift
    "$cc_bin" "${flags[@]}" "$@" -lm -o "tests/build/$name"
    "tests/build/$name"
}
build_run test_protocol tests/test_protocol.c firmware/zb_lm1a_protocol.c firmware/math_pythagoras.c
build_run test_tilt tests/test_tilt.c firmware/tilt_math.c
build_run test_mounted_poses tests/test_mounted_poses.c firmware/tilt_math.c
build_run test_height_flow tests/test_height_flow.c firmware/height_flow.c firmware/tilt_math.c
build_run test_accel_lifecycle -Itests/stubs tests/test_accel_lifecycle.c firmware/accel_i2c.c
build_run test_uart_lifecycle -Itests/uart_stubs tests/test_uart_lifecycle.c firmware/zb_lm1a_uart.c firmware/zb_lm1a_protocol.c
build_run test_laser_runtime -Itests/uart_stubs tests/test_laser_runtime.c firmware/lrf_laser.c
build_run test_settings -Itests/settings_stubs tests/test_settings.c firmware/lrf_settings.c firmware/tilt_math.c
