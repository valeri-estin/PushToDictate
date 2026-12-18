#!/usr/bin/env bash
set -eu
file=$(mktemp)
trap 'rm -f "$file"' EXIT
printf 'invalid model fixture' > "$file"
set +e
"$1" --probe-model "$file"
status=$?
set -e
[ "$status" -eq 1 ]
