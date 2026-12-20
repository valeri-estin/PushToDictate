#!/usr/bin/env bash
set -eu
runtime=$(mktemp -d)
trap 'rm -rf "$runtime"' EXIT
export XDG_RUNTIME_DIR="$runtime/run" XDG_CONFIG_HOME="$runtime/config" XDG_DATA_HOME="$runtime/data" QT_QPA_PLATFORM=offscreen
mkdir -m 700 "$XDG_RUNTIME_DIR"
"$1" --smoke-test
"$1" --smoke-test --expect-german

# Repeat with one local fixture so the newly installed candidate is selectable.
fixture="$2"
model_dir="$XDG_DATA_HOME/PushToDictate/PushToDictate/models"
mkdir -p "$model_dir"
hash=$(sha256sum "$fixture" | cut -d ' ' -f1)
cp "$fixture" "$model_dir/$hash.bin"
"$1" --autostart --smoke-test --expect-installed-model
