#!/usr/bin/env bash
set -eu
# Run only under dbus-run-session, with a private Fcitx profile and no display.
daemon=$1
addon=$2
configuration=$3
client=$4
sandbox=$(mktemp -d "${TMPDIR:-/tmp}/ptd-fcitx-test.XXXXXX")
cleanup() {
    if [[ -n ${pid:-} ]]; then
        kill "$pid" 2>/dev/null || true
        wait "$pid" 2>/dev/null || true
    fi
    rm -rf "$sandbox"
}
trap cleanup EXIT
chmod 700 "$sandbox"
mkdir -p "$sandbox/addons" "$sandbox/data/fcitx5/addon"
cp "$addon" "$sandbox/addons/"
cp "$configuration" "$sandbox/data/fcitx5/addon/"
export XDG_RUNTIME_DIR="$sandbox" XDG_CONFIG_HOME="$sandbox/config" XDG_DATA_HOME="$sandbox/data"
export FCITX_ADDON_DIRS="$sandbox/addons:${PTD_FCITX5_ADDON_DIR:-/usr/lib/$(uname -m)-linux-gnu/fcitx5}"
export FCITX_DATA_DIRS="$sandbox/data/fcitx5:${PTD_FCITX5_DATA_DIR:-/usr/share/fcitx5}"
unset DISPLAY WAYLAND_DISPLAY
"$daemon" --disable all --enable dbus,dbusfrontend,keyboard,pushtodictate --keep > "$sandbox/daemon.log" 2>&1 &
pid=$!
for _ in {1..50}; do
    # Introspection can auto-start the system daemon before our isolated one owns the name.
    if [[ $(busctl --user call org.freedesktop.DBus /org/freedesktop/DBus \
        org.freedesktop.DBus NameHasOwner s org.fcitx.Fcitx5) == "b true" ]] &&
        busctl --user introspect org.fcitx.Fcitx5 /org/freedesktop/portal/inputmethod >/dev/null 2>&1; then
        if "$client"; then
            exit 0
        fi
        cat "$sandbox/daemon.log"
        exit 1
    fi
    sleep .1
done
cat "$sandbox/daemon.log"
exit 1
