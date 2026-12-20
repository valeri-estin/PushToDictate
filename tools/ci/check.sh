#!/usr/bin/env bash
set -euo pipefail
cat /etc/os-release
just --version
cmake --version
pkg-config --modversion Qt6Core
command -v busctl
just core-test
just check
# A missing optional dependency must not silently reduce CI coverage.
ctest --test-dir build -N -L headless >build/registered-tests.txt
for test in windows_output windows_web core_test platform_contract native_test portal_lifecycle portal_gnome \
    fcitx_direct_output invalid_model_probe upstream_model_fixture native_ui_smoke desktop_launcher; do
  grep -Eq ": ${test}$" build/registered-tests.txt || { echo "Missing test: $test" >&2; exit 1; }
done
grep -q 'PTD_LAYER_SHELL' build/build.ninja
grep -q 'PTD_ATSPI' build/build.ninja
