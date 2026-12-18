# Native desktop integration and persistence

## Decision

Use Qt 6 Widgets and the pinned whisper.cpp library, with a CPU-first CMake build. A controller independent of the desktop toolkit checks monotonic job IDs. Use the GlobalShortcuts portal for press/release, and prefer an external per-device remapper before considering privileged device access. Opt-in RemoteDesktop keyboard simulation is a fixed paste request following explicit global confirmation and AT-SPI focus validation. Restrict the overlay to a LayerShellQt subprocess to preserve the regular shell integration of the main window. Configuration is a single schema-versioned JSON file written atomically with QSaveFile. This refines the QSettings example in the original specification.

## Alternatives and rollback

Native KDE shortcuts and input method protocols remain candidates if the portal does not provide suitable release events or focus safety. Direct evdev/uinput can suppress events but requires sensitive permissions and full event forwarding; do not implement without a separate approved design. Clipboard preview and manual copy are available when the focus or input interface is unknown. A tray-only interface works when the overlay cannot be used. The runtime can operate with local model imports when model retrieval fails.

The first release targets Debian 13 KDE Wayland. No real device behavior has been inferred from portal interface versions. See the test protocol for evidence.
