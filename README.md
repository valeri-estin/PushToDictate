# PushToDictate

Local push-to-talk dictation for Debian 13, KDE Plasma 6 and Wayland. Native Qt Widgets interface in English or German, CPU-based whisper.cpp and local model storage. The interface uses the light reference design with a complete application palette, including dialogs and controls, on both light and dark KDE desktops. This is a development build. Actual microphone, shortcut, focus, external paste and overlay behavior must be verified in the target session before release.

English is the default interface language. To switch to German, choose **General → Interface language → Deutsch**, select **Quit** from the tray, and reopen PushToDictate. To switch back, choose **Allgemein → Oberflächensprache → English**, select **Beenden**, and reopen the app. Dictation languages are independent. KDE dialogs follow the desktop language.

The [portable Windows x64 ZIP](docs/windows.md#portable-development-zip) runs without MSYS2 or a separate Qt installation. It supports optional login startup, background and tray controls, preview, a click-through recording overlay, a configurable global shortcut and guarded direct output to selected native edit controls and eligible browser or Electron inputs at the caret. Linux remains the reference desktop.

## Build and run on Debian 13

From the project directory, install the development packages once (the command requires your administrator password):

```sh
sudo apt install build-essential cmake ninja-build pkg-config qt6-base-dev qt6-multimedia-dev libqt6sql6-sqlite libsamplerate0-dev libatspi2.0-dev liblayershellqtinterface-dev
```

A local verification build already exists at `build/pushtodictate` if this checkout is the original development workspace. Run that binary directly for the first device test. Before rebuilding the temporary-sysroot verification checkout with system packages, reset its configure cache once with `cmake --fresh --preset dev`.

Then use the project commands:

```sh
just build
just check
just dev
```

The first build fetches whisper.cpp v1.7.6 at the pinned commit. It never fetches model weights. `just core-test` runs the platform-independent C++ tests without Qt development packages. `just diagnose` reports system and portal versions without opening input devices. `./build/pushtodictate --probe-environment` additionally reports the actual Qt platform, audio device count and tray availability without opening the microphone.

## First run

1. In **Audio**, select your microphone and click **Test level** for a ten-second check.
2. In **Models**, click **Import local file** and choose a trusted Whisper `.bin` file to import, or explicitly start a catalog download. Select the imported model and click **Activate**. Start with Small multilingual; Tiny can be used to explore performance. When the library is empty, the selection and activation controls are disabled and the recommended download is offered directly. The newly downloaded model is selected for explicit activation.
3. In **Dictation**, hold **Hold to dictate**, speak, release, and check the internal field. German is the default dictation language. Use **Languages** to configure English/Italian or other available codes.
4. In **Shortcuts**, click **Set global shortcut**. In the KDE shortcut settings, assign a key to **Hold to dictate** and click **Apply**. The assigned key appears in PushToDictate. Use **Test key (without microphone)** to verify press and release, then return to **Dictation** and hold the key to record. A previous development build may have left `token_ptd_…` components in KDE; if the same key is still assigned to the old PushToDictate action, choose **Reassign** once for the new stable component. A mouse-side-button-to-F13 remapper is a separate manual experiment, not installed by this application.
5. In **Text output**, choose an output adapter. For Fcitx5 direct output, follow the [Fcitx5 setup](#optional-fcitx5-direct-text-output) below. For the desktop portal, click **Allow keyboard simulation** and authorize keyboard input in the KDE dialog. Click **Prepare paste test**, focus an empty Kate or other editor field, then briefly hold and release your dictation key. This sends only the fixed Unicode test text. If it appears correctly, return to Text output and click **Test passed · Enable automatic paste**. Verify that **Output mode** displays **Paste automatically**. The desktop portal requests Ctrl+V when the original editable AT-SPI target is still valid, using the KDE clipboard manager if needed. If output cannot be validated, the text stays in the visible preview. Further dictations remain possible, and withheld text is appended until copied, discarded or expired. The **Copy only** mode is also available. A global dictation begun on the app's Dictation page goes to the internal test field.
6. In **Audio**, click **Test overlay for five seconds**. It uses an optional LayerShellQt child process and falls back to tray status if unavailable.

The application needs only ordinary user permissions. Portal dialogs may request shortcuts and keyboard simulation; they are revocable. Never run the application as root or add the account to the `input` group for this project. Models and transcripts are not sent to a service.

## Installation and removal

`just install` installs the binary and desktop entry into `~/.local` using CMake. `just uninstall` removes exactly these two installed files. Turn off **General → Start at login** before uninstalling (the application removes its own managed autostart entry). Quit it from the tray first. The local configuration and models remain available for reuse. To purge them deliberately, use the paths reported below and confirm that no other application data is present.

- Configuration: `$XDG_CONFIG_HOME/PushToDictate/PushToDictate/settings.json` (default `~/.config`).
- Data: `$XDG_DATA_HOME/PushToDictate/PushToDictate/` (default `~/.local/share`). Includes managed model copies and an optional history database. External imported originals are untouched.

## Specifications and evidence

- [Implementation plan](docs/IMPLEMENTATION_PLAN.md)
- [Product specification](docs/README.md)
- [Linux CI and local container checks](docs/08-tests.md#linux-ci)
- [Test protocol](docs/09-protokoll.md)
- [Security and limitations](docs/security.md)
- [Architecture decisions](docs/decisions/0001-desktop-integration.md)

## Optional Fcitx5 direct text output

The optional Fcitx5 adapter commits text through the active input-method context. Fixed-text insertion has been confirmed in Brave and Codex on the target KDE Wayland session. Complete the following setup once:

1. Install the additional Debian packages:

   ```sh
   sudo apt install fcitx5 fcitx5-config-qt fcitx5-frontend-qt6 fcitx5-frontend-gtk3 fcitx5-frontend-gtk4 libfcitx5core-dev
   ```

2. From the project directory, build and install the add-on:

   ```sh
   just build
   just install-fcitx5
   ```

   The installation command requires administrator rights and verifies that the installed library matches the new build.

3. Open KDE System Settings and search for **Virtual Keyboard**. Select **Fcitx 5**, then click **Apply**. After updating the add-on, select **None**, apply, select **Fcitx 5** again, and apply to load the updated library.
4. Restart PushToDictate using `./build/pushtodictate`. Open **Text output**, click **Connect Fcitx5 · Direct text output**, and check that the status shows **Fcitx5 verbunden**.
5. Click **Prepare paste test**, focus an empty text field in your intended external application, and briefly press and release the dictation key. Confirm that the fixed Unicode test text appears.
6. Return to **Text output**, click **Test passed · Enable automatic paste**, and verify that **Output mode** reads **Paste automatically**. Now focus an external text field, hold the configured key, dictate, and release it.

Fcitx5 provides the direct commit without clipboard use. Unknown, changed or protected input contexts retain the existing safe output handling. To switch output back to the desktop portal, click **Allow keyboard simulation** and repeat the insertion test. See [Fcitx5 setup and rollback](docs/06-setup.md#optionale-direkte-textausgabe-über-fcitx5) for removal and further target-specific checks.

## Start automatically in the background

In **General**, enable **Start at login**, **Start in background at login**, and **Keep in system tray when closed**. PushToDictate adds its managed KDE autostart entry and starts without opening the main window at login after a model and global shortcut are configured, provided the system tray is available. You can reopen it from the tray icon or launch the desktop application again. The tray menu's **Quit** action exits the process. A manual launch still opens the main window.

## Launch from the KDE application menu

Run `just install-launcher` once after building the application. This installs a per-user desktop entry with an absolute path to the project's current `build/pushtodictate` executable. Open **PushToDictate** from the KDE application menu or search for it in KRunner. You can pin the launcher to the taskbar or favorites. Subsequent builds are available through the same launcher; `just uninstall-launcher` removes the managed menu entry. The separate `just install` workflow remains available for an installed executable.

## Desktop compatibility

Debian 13 with KDE Plasma 6 on Wayland remains the native target. Existing
settings, keyboard bindings, output confirmations and the Fcitx5 protocol keep
their previous format. If the selected adapter is unknown, automatic output
stays in preview until you explicitly select and test a supported adapter.

Run `just platform-test` to build the shared Qt window and test it offscreen
with simulated desktop services in `build-platform/`. It requires the common
Qt, compiler, libsamplerate, CMake, Ninja, pkg-config and whisper.cpp prerequisites.
It skips the Linux backend, packaging and native service tests. The native
`just check` also runs the shared test. Windows, macOS and additional Linux
desktop environments still need native integration and device validation.
See the [adapter guide](docs/decisions/0002-platform-services.md).

### Checking other Linux desktops

Open **Diagnostics → System check**. PushToDictate checks the current session on
startup. Use **Check capabilities** after starting a service or changing your
desktop configuration. The report identifies the distribution and desktop,
checks global shortcuts and keyboard simulation separately, and reports
accessibility, optional Fcitx5, the overlay and missing audio inputs or tray.
A service can be unavailable because it is stopped or inaccessible. A warning
alone is insufficient evidence that a package needs to be installed.

Without global shortcuts, hold the recording button in the window. Without a
verified insertion path, use preview and manual copy. The window remains
accessible at login without a tray. GNOME uses the window status instead of
the LayerShellQt overlay. The app does not install software or grant permissions.

The native build also needs Qt Concurrent from Qt Base. Run `just diagnose`
for tool and library discovery without a Debian package database. See the
[Linux validation matrix](docs/03-linux.md#linux-desktop-coverage) for scope.

## License

PushToDictate is free software licensed under the [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`). It is distributed without warranty. Third-party libraries and model weights retain their respective licenses.
