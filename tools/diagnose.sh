#!/usr/bin/env bash
set -eu
cat /etc/os-release
printf 'Session: %s\nDesktop: %s\n' "${XDG_SESSION_TYPE:-unknown}" "${XDG_CURRENT_DESKTOP:-unknown}"
for package in plasma-workspace kwin-wayland xdg-desktop-portal xdg-desktop-portal-kde pipewire libqt6core6t64 qt6-base-dev qt6-multimedia-dev libsamplerate0-dev cmake ninja-build; do
  dpkg-query -W -f='${Package} ${Version} ${db:Status-Status}\n' "$package" 2>/dev/null || printf '%s: missing\n' "$package"
done
if command -v busctl >/dev/null; then
  for iface in GlobalShortcuts RemoteDesktop; do
    busctl --user get-property org.freedesktop.portal.Desktop /org/freedesktop/portal/desktop "org.freedesktop.portal.$iface" version || true
  done
fi
