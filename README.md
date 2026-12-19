# PushToDictate

Local push-to-talk dictation for Debian 13, KDE Plasma 6 and Wayland. Native German Qt Widgets interface, CPU-based whisper.cpp and local model storage. The interface uses the light reference design with a complete application palette, including dialogs and controls, on both light and dark KDE desktops. This is a development build. Actual microphone, shortcut, focus, external paste and overlay behavior must be verified in the target session before release.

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

1. In **Audio**, select your microphone and run the ten-second level test.
2. In **Modelle**, choose a local trusted Whisper `.bin` file to import, or explicitly start a catalog download. Select the imported model and click **Aktivieren**. Start with Small multilingual; Tiny can be used to explore performance. When the library is empty, the selection and activation controls are disabled and the recommended download is offered directly. The newly downloaded model is selected for explicit activation.
3. In **Diktat**, hold **Zum Diktieren halten**, speak, release, and check the internal field. German is the default. Use **Sprachen** to configure English/Italian or other available codes.
4. In **Tastenbelegung**, click **Globale Taste festlegen**. In the KDE shortcut settings, assign a key to **Zum Diktieren halten** and click **Anwenden**. The assigned key appears in PushToDictate. Use **Taste testen (ohne Mikrofon)** to verify press and release, then return to **Diktat** and hold the key to record. A previous development build may have left `token_ptd_…` components in KDE; if the same key is still assigned to the old PushToDictate action, choose **Reassign** once for the new stable component. A mouse-side-button-to-F13 remapper is a separate manual experiment, not installed by this application.
5. In **Textausgabe**, choose an output adapter. For Fcitx5 direct output, follow the [Fcitx5 setup](#optional-fcitx5-direct-text-output) below. For the desktop portal, click **Tastatursimulation freigeben** and authorize keyboard input in the KDE dialog. Click **Einfügetest vorbereiten**, focus an empty Kate or other editor field, then briefly hold and release your dictation key. This sends only the fixed Unicode test text. If it appears correctly, return to Textausgabe and click **Test erfolgreich · automatisch einfügen aktivieren**. Verify that **Ausgabemodus** displays **Automatisch einfügen**. The desktop portal requests Ctrl+V when the original editable AT-SPI target is still valid, using the KDE clipboard manager if needed. If output cannot be validated, the text stays in the visible preview. Further dictations remain possible, and withheld text is appended until copied, discarded or expired. The **Nur kopieren** mode is also available. A global dictation begun on the app's Diktat page goes to the internal test field.
6. In **Audio**, test the activity overlay. It uses an optional LayerShellQt child process and falls back to tray status if unavailable.

The application needs only ordinary user permissions. Portal dialogs may request shortcuts and keyboard simulation; they are revocable. Never run the application as root or add the account to the `input` group for this project. Models and transcripts are not sent to a service.

## Installation and removal

`just install` installs the binary and desktop entry into `~/.local` using CMake. `just uninstall` removes exactly these two installed files. Turn off **Allgemein → Beim Anmelden starten** before uninstalling (the application removes its own managed autostart entry). Quit it from the tray first. The local configuration and models remain available for reuse. To purge them deliberately, use the paths reported below and confirm that no other application data is present.

- Configuration: `$XDG_CONFIG_HOME/PushToDictate/PushToDictate/settings.json` (default `~/.config`).
- Data: `$XDG_DATA_HOME/PushToDictate/PushToDictate/` (default `~/.local/share`). Includes managed model copies and an optional history database. External imported originals are untouched.

## Specifications and evidence

- [Implementation plan](docs/IMPLEMENTATION_PLAN.md)
- [Product specification](docs/README.md)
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

3. Open KDE System Settings and search for **Virtuelle Tastatur** (Virtual Keyboard). Select **Fcitx 5**, then click **Anwenden**. After updating the add-on, select **Keine** (None), apply, select **Fcitx 5** again, and apply to load the updated library.
4. Restart PushToDictate using `./build/pushtodictate`. Open **Textausgabe**, click **Fcitx5 verbinden · direkte Textausgabe**, and check that the status shows **Fcitx5 verbunden**.
5. Click **Einfügetest vorbereiten**, focus an empty text field in your intended external application, and briefly press and release the dictation key. Confirm that the fixed Unicode test text appears.
6. Return to **Textausgabe**, click **Test erfolgreich · automatisch einfügen aktivieren**, and verify that **Ausgabemodus** reads **Automatisch einfügen**. Now focus an external text field, hold the configured key, dictate, and release it.

Fcitx5 provides the direct commit without clipboard use. Unknown, changed or protected input contexts retain the existing safe output handling. To switch output back to the desktop portal, click **Tastatursimulation freigeben** and repeat the insertion test. See [Fcitx5 setup and rollback](docs/06-setup.md#optionale-direkte-textausgabe-über-fcitx5) for removal and further target-specific checks.

## Start automatically in the background

In **Allgemein**, enable **Beim Anmelden starten**, **Beim Anmelden im Hintergrund starten**, and **Beim Schließen im Systembereich behalten**. PushToDictate adds its managed KDE autostart entry and starts without opening the main window at login after a model and global shortcut are configured, provided the system tray is available. You can reopen it from the tray icon or launch the desktop application again. The tray menu's **Beenden** action exits the process. A manual launch still opens the main window.

## Launch from the KDE application menu

Run `just install-launcher` once after building the application. This installs a per-user desktop entry with an absolute path to the project's current `build/pushtodictate` executable. Open **PushToDictate** from the KDE application menu or search for it in KRunner. You can pin the launcher to the taskbar or favorites. Subsequent builds are available through the same launcher; `just uninstall-launcher` removes the managed menu entry. The separate `just install` workflow remains available for an installed executable.
