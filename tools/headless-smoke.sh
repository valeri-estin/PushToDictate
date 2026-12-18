#!/usr/bin/env bash
set -eu
runtime=$(mktemp -d)
trap 'rm -rf "$runtime"' EXIT
export XDG_RUNTIME_DIR="$runtime/run" XDG_CONFIG_HOME="$runtime/config" XDG_DATA_HOME="$runtime/data" QT_QPA_PLATFORM=offscreen
mkdir -m 700 "$XDG_RUNTIME_DIR"
"$1" --smoke-test
