#!/usr/bin/env bash
set -eu

entry="${XDG_DATA_HOME:-$HOME/.local/share}/applications/dev.estin.PushToDictate.desktop"
marker='X-PushToDictate-Managed=true'

if [[ ${1:-} == --remove ]]; then
    if [[ -e "$entry" ]]; then
        grep -Fxq "$marker" "$entry" || { echo 'Existing desktop entry is not managed by this launcher.' >&2; exit 1; }
        rm -- "$entry"
    fi
    exit 0
fi

binary=$(realpath -- "$1")
template=$2
if [[ ! -f "$binary" || ! -x "$binary" ]]; then
    echo 'Build PushToDictate with just build first.' >&2
    exit 1
fi
if [[ "$binary" == *$'\n'* || "$binary" == *$'\r'* ]]; then
    echo 'Executable path contains a line break.' >&2
    exit 1
fi
if [[ -e "$entry" ]] && ! grep -Fxq "$marker" "$entry" && ! cmp -s "$template" "$entry"; then
    echo 'Existing desktop entry is not managed by this launcher.' >&2
    exit 1
fi

# Escape the Desktop Entry Exec field, including field-code percent signs.
escaped=${binary//\\/\\\\\\\\}
escaped=${escaped//\"/\\\\\"}
escaped=${escaped//\$/\\\\\$}
escaped=${escaped//\`/\\\\\`}
escaped=${escaped//%/%%}
mkdir -p "$(dirname "$entry")"
temporary=$(mktemp "$(dirname "$entry")/.pushtodictate.XXXXXX")
trap 'rm -f -- "$temporary"' EXIT
while IFS= read -r line || [[ -n "$line" ]]; do
    if [[ "$line" == Exec=* ]]; then
        printf 'Exec="%s"\n' "$escaped"
    else
        printf '%s\n' "$line"
    fi
done < "$template" > "$temporary"
printf '%s\n' "$marker" >> "$temporary"
chmod 644 "$temporary"
mv -- "$temporary" "$entry"
printf 'PushToDictate is available in the application menu.\n'
