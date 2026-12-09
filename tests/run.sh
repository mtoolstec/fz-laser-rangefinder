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
build_run test_protocol tests/test_protocol.c firmware/drivers/zb_lm1a_protocol.c firmware/measurement/math_pythagoras.c
build_run test_tilt tests/test_tilt.c firmware/measurement/tilt_math.c
build_run test_mounted_poses tests/test_mounted_poses.c firmware/measurement/tilt_math.c
build_run test_ab_flow tests/test_ab_flow.c firmware/measurement/ab_flow.c
build_run test_height_flow tests/test_height_flow.c firmware/measurement/height_flow.c firmware/measurement/tilt_math.c
build_run test_accel_lifecycle -Itests/stubs tests/test_accel_lifecycle.c firmware/drivers/accel_i2c.c
build_run test_uart_lifecycle -Itests/uart_stubs tests/test_uart_lifecycle.c firmware/drivers/zb_lm1a_uart.c firmware/drivers/zb_lm1a_protocol.c
build_run test_laser_runtime -Itests/uart_stubs tests/test_laser_runtime.c firmware/drivers/lrf_laser.c
build_run test_settings -Itests/settings_stubs tests/test_settings.c firmware/services/lrf_settings.c firmware/measurement/tilt_math.c
