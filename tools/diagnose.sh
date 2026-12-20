#!/usr/bin/env bash
set -eu
for release in /etc/os-release /usr/lib/os-release; do
  if [[ -r $release ]]; then
    grep -E '^(PRETTY_NAME|ID|VERSION_ID)=' "$release" || true
    break
  fi
done
printf 'Session: %s\nDesktop: %s\n' "${XDG_SESSION_TYPE:-unknown}" "${XDG_CURRENT_DESKTOP:-${XDG_SESSION_DESKTOP:-unknown}}"
for tool in cmake ninja pkg-config fcitx5; do
  printf '%s: %s\n' "$tool" "$(command -v "$tool" || printf 'not found in PATH')"
done
if command -v pkg-config >/dev/null; then
  for component in Qt6Widgets Qt6Multimedia Qt6DBus Qt6Concurrent Qt6Sql Qt6Network samplerate atspi-2; do
    printf '%s (development): %s\n' "$component" "$(pkg-config --modversion "$component" 2>/dev/null || printf 'not detected')"
  done
fi
if command -v busctl >/dev/null; then
  for iface in GlobalShortcuts RemoteDesktop; do
    printf '%s: ' "$iface"
    busctl --user --auto-start=no --timeout=2s get-property org.freedesktop.portal.Desktop /org/freedesktop/portal/desktop "org.freedesktop.portal.$iface" version 2>/dev/null || printf 'unavailable\n'
  done
fi
