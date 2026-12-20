#!/usr/bin/env bash
set -eu
# Restrict privileged install/remove recipes to a known system module directory.
# Prefer the native Debian triplet over any compatibility libraries.
if command -v dpkg-architecture >/dev/null; then
  triplet=$(dpkg-architecture -qDEB_HOST_MULTIARCH)
  if [[ $triplet =~ ^[[:alnum:]_-]+$ && -d /usr/lib/$triplet/fcitx5 ]]; then
    printf '/usr/lib/%s/fcitx5\n' "$triplet"
    exit 0
  fi
fi
for dir in /usr/lib64/fcitx5 /usr/lib/fcitx5; do
  if [[ -f $dir/libdbus.so ]]; then
    printf '%s\n' "$dir"
    exit 0
  fi
done
printf 'Cannot identify the system Fcitx5 module directory. Check the Fcitx5 installation.\n' >&2
exit 1
