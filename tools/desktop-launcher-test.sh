#!/usr/bin/env bash
set -eu
launcher=$1
binary=$2
template=$3
sandbox=$(mktemp -d)
trap 'rm -rf -- "$sandbox"' EXIT
export XDG_DATA_HOME="$sandbox/data"
entry="$XDG_DATA_HOME/applications/dev.estin.PushToDictate.desktop"

bash "$launcher" "$binary" "$template"
grep -Fxq "Exec=\"$(realpath -- "$binary")\"" "$entry"
grep -Fxq 'Terminal=false' "$entry"
grep -Fxq 'X-PushToDictate-Managed=true' "$entry"
bash "$launcher" "$binary" "$template"
bash "$launcher" --remove
test ! -e "$entry"
printf '[Desktop Entry]\nName=Other application\n' > "$entry"
if bash "$launcher" "$binary" "$template"; then
    echo 'Unexpectedly overwrote a foreign desktop entry.' >&2
    exit 1
fi
if bash "$launcher" --remove; then
    echo 'Unexpectedly removed a foreign desktop entry.' >&2
    exit 1
fi
grep -Fxq 'Name=Other application' "$entry"
