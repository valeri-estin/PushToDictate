#!/usr/bin/env bash
set -euo pipefail
source /etc/os-release
echo "Installing build and test dependencies for $PRETTY_NAME"
common=(ca-certificates git cmake just)
case "$ID" in
  debian|ubuntu)
    export DEBIAN_FRONTEND=noninteractive
    apt-get -o Acquire::Retries=3 update
    apt-get -o Acquire::Retries=3 install -y --no-install-recommends "${common[@]}" \
      build-essential ninja-build pkg-config qt6-base-dev qt6-multimedia-dev \
      libqt6sql6-sqlite libsamplerate0-dev libatspi2.0-dev liblayershellqtinterface-dev \
      fcitx5 libfcitx5core-dev dbus-daemon systemd fonts-dejavu-core
    ;;
  fedora)
    dnf -y install --setopt=install_weak_deps=False "${common[@]}" \
      gcc-c++ ninja-build pkgconf-pkg-config qt6-qtbase-devel qt6-qtmultimedia-devel \
      libsamplerate-devel at-spi2-core-devel layer-shell-qt-devel fcitx5 fcitx5-devel \
      dbus-daemon systemd dejavu-sans-fonts
    ;;
  arch)
    pacman -Syu --noconfirm --needed "${common[@]}" gcc make ninja pkgconf \
      qt6-base qt6-multimedia qt6-multimedia-ffmpeg libsamplerate at-spi2-core \
      layer-shell-qt fcitx5 dbus systemd ttf-dejavu
    ;;
  opensuse-tumbleweed)
    zypper --non-interactive install --no-recommends "${common[@]}" \
      gcc-c++ ninja pkg-config qt6-base-devel qt6-multimedia-devel \
      libsamplerate-devel at-spi2-core-devel layer-shell-qt6-devel fcitx5 fcitx5-devel \
      dbus-1 systemd dejavu-fonts
    ;;
  *) echo "Unexpected container distribution: $ID" >&2; exit 1 ;;
esac
