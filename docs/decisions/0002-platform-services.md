# Desktop services behind a build-time factory

## Decision

Keep a single Qt Widgets UI and local whisper.cpp engine. The executable links
one native factory. Create its services after installing translations, pass
them to the window by reference and destroy them after the window on the GUI
thread. The overlay helper starts before the main QApplication so LayerShellQt
can select its own shell. Linux-specific messages use the same embedded catalog.

The native Linux target owns D-Bus, the KDE registration workaround, AT-SPI,
Klipper, Fcitx5, XDG autostart and LayerShellQt. The Fcitx5 daemon module remains
a separate optional build with a Qt-free wire result enum. No migration or
add-on reinstall is required for this refactor. The desktop ID, portal tokens,
model storage and version 2 settings stay unchanged.

## Adding an adapter

1. Implement the desktop contracts under a new platform directory. Keep native
   headers and dependencies private to that target. Supply the factory and
   overlay entry point only when building that native application.
2. Return stable service objects, translated labels and nonempty distinct
   paste and direct adapter IDs. Expose unsupported features as unavailable
   and fail closed. Use the support-only query during UI construction and the
   live query for diagnostics. Never prompt for permissions during a probe.
3. Emit paired press and release events, suppress repeats, and report a lost
   binding separately. Forward session locks even without a shortcut assignment.
   A lock invalidates outstanding work and clears preview.
4. Keep paste authorization asynchronous and direct authorization explicit.
   A paste requires an editable focus snapshot and unchanged generation before
   and after copying. Direct output uses an opaque, revocable single-use target.
   Report requested, rejected or protected. Never retry through another route.
5. Implement managed autostart and a focus-free overlay. Preserve foreign
   entries and keep tray controls reachable if the overlay fails.
6. Run the common tests, then add native integration tests and record real
   desktop results before claiming support. The test fake is never linked
   into the shipping executable.

## Build and rollback

`ptd_ui` links shared services through `ptd_common` and `ptd_interfaces`.
`PTD_PLATFORM_TEST_ONLY=ON` stops configuration before Linux discovery.
Distribution builds of Qt may themselves use D-Bus internally. This test
checks the application's direct dependencies and does not certify another OS.
The existing core-only option still bypasses Qt entirely.

Roll back by rebuilding the previous revision and restarting the app.
No data conversion is necessary. A foreign adapter ID requires selecting an
available output route and confirming its Unicode test before automatic use.

## Linux discovery update

`support()` captures local build and session information without live portal
queries. `inspect()` returns a future holding a capability snapshot and
translated diagnostic lines. Linux schedules bounded D-Bus reads through Qt
Concurrent using a value snapshot. The window watches one request at a time
and can refresh it explicitly. Results are advisory and never replace the
per-job authorization and target checks. Native calls are kept out of the
shared UI. KDE reattachment and Klipper remain specific to Plasma.

## Windows preview adapter

Windows uses the native x64 MSYS2 UCRT64 toolchain with the same Qt,
libsamplerate and pinned CPU whisper.cpp stack. CMake selects one factory
before Linux dependency discovery. Windows session notifications and
RegisterHotKey belong to a hidden native window on the GUI thread.
The trigger checks key state only for its registered combination and polls
the assigned main key only during a hold. Lock or disconnect cancels the hold without committing
a release. Without session notifications the global shortcut is unavailable.
Use a separate opt-in direct adapter for eligible native Unicode edit fields.
Check Win32 identity, editability and masking plus UI Automation password
metadata at acquisition and commit. Foreground and focus events invalidate
outstanding targets, even on a return to the original field. Send one
EM_REPLACESEL to the verified handle. This route never sends global keystrokes or copies
automatically. Unsupported providers use preview. Revoke the adapter to
disable monitoring and automatic output without changing other settings.

## Windows browser and Electron output

A single host window may contain many virtual controls. Extend the existing
direct adapter with the full UI Automation runtime ID and revalidate it
alongside the native identity and focus generation. Only allow edit controls
below a document in a recognized host. ValuePattern replaces an entire value.
For an empty field use its value length directly. For populated fields,
require a single collapsed TextPattern selection and exact matching prefix
and suffix. Bind the UTF-16 offset and value digest to the one-use ticket.
Reconstruct once from the revalidated field and request caret restoration
only after observing the expected result. Native Edit and RichEdit keep their selection semantics.
Do not introduce a browser extension, debugging port or global input fallback.

## Windows shortcut configuration

Persist one validated Qt PortableText sequence in the existing schema 2
trigger group. The shared window supplies the saved sequence and a
synchronous persistence callback. Windows reserves a candidate under a
new hotkey ID before saving and releasing the previous binding. Failure
releases only the candidate. A modal editor suppresses activation while
capturing a replacement. Restore is noninteractive and never substitutes
a different key on failure. Linux still delegates assignment to the desktop
portal and reports updates through its existing signal.

Windows implements IOverlay in process on the GUI thread. Qt paints a
premultiplied surface for UpdateLayeredWindow. The adapter owns the native
window and monitor scaling. The shared UI owns preview timing and cancellation.
The KDE LayerShellQt helper remains separate and unchanged.

## Windows sign-in and tray

The Windows IAutostart adapter uses one opt-in per-user Run value with the
quoted application path and a fixed --autostart argument. Login and manual
launch share the single-instance lock. Windows knows synchronously whether
the shortcut was registered. KDE can receive its portal response later.
The shared window checks these capabilities and exposes the optional
minimize-to-tray setting only on Windows. The existing close preference is
independent. A painted icon covers installations without a desktop icon theme.

## Portable Windows deployment

Use the Windows UCRT64 build and native Media Foundation and Schannel
plugins. Resolve transitive PE imports with the toolchain's objdump and
record supplying MSYS2 packages. A relative qt.conf locates the packaged
plugins. The installer, model selection and Windows profile storage remain
independent of this ZIP. Keep the Windows GUI subsystem so launching from
Explorer or at sign-in does not open a console.

The direct output adapter can return a localized rejection reason without
issuing a ticket. Keep native field identity and UI Automation metadata
inside the Windows adapter. The shared UI distinguishes a protected field
from an unsupported one and never treats either as a successful test.

## Automatic Unicode typing for opaque Windows canvases

WordCraft 0.21.0 uses a winit canvas without a conventional edit control.
Expose optional SendInput exclusions through ITypingApps. Select this route only at
capture for eligible non-excluded top-level canvases. Bind the executable identity
to the existing one-use focus ticket and invalidate tickets on exclusion changes.
Recheck the host, UI Automation and modifier state before one Unicode batch.
Never retry a failed native or browser write through SendInput.
