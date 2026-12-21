# Windows x64

## Portable development ZIP

1. Sign in to GitHub and open [Windows CI](https://github.com/valeri-estin/PushToDictate/actions/workflows/windows-ci.yml).
   Choose a successful push or manual run on the intended branch. On its
   **Summary** page, download **PushToDictate-Windows-x64.zip** under **Artifacts**.
   Downloads expire after one day. To rebuild, select **Run workflow**, choose
   the branch and click **Run workflow** if the workflow is on the default
   branch. Otherwise rerun the branch's existing Windows job.
2. In PowerShell, from the download directory, run
   `Get-FileHash .\PushToDictate-Windows-x64.zip -Algorithm SHA256`.
   Compare the hash with the **Verified** notice from the packaging step.
   Do not use a mismatched archive. These development binaries are unsigned.
3. Use **Extract All** into a new user-owned folder. Open the extracted
   **PushToDictate-Windows-x64** folder and run **PushToDictate.exe**.
   Keep all DLLs, plugins and qt.conf together. No compiler, MSYS2 or separate
   Qt installation is required. Windows N may require the Media Feature Pack.
4. Choose or import a trusted speech model in **Models**, select the microphone
   in **Audio**, then test the hold button. The ZIP contains no model or user data.

Settings, models and optional history remain in the Windows user profile.
To upgrade, disable login startup, quit from the tray, extract the new build
to a fresh directory, verify it and re-enable login startup. Keep the old
folder for rollback. To remove the app, disable startup, quit and remove
the extracted directory. This leaves profile data intact.

## Build from source

1. Install [MSYS2](https://www.msys2.org/) and open the **UCRT64** shell as a
   standard user. Run `pacman -Syu`. If asked to restart the shell, reopen
   UCRT64 and repeat the update.
2. Install the same build tools as [Windows CI](../.github/workflows/windows-ci.yml).

   ```bash
   pacman -S --needed git mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,pkgconf,qt6-base,qt6-multimedia,qt6-multimedia-wmf,qt6-svg,qt6-translations,python,libsamplerate,just}
   ```

3. In a clean checkout run `just check` and then `just dev` from UCRT64.
   The first build fetches pinned whisper.cpp source. No microphone or
   personal recording is needed to run tests.
   Run `just windows-package` to create `build/PushToDictate-Windows-x64.zip`.
   The recipe expects the standard FetchContent checkout in build/_deps.
   Run `just windows-package-test` with Python 3 to test the dependency rules
   independently of a Windows build.
4. Choose a model explicitly, select a microphone and test the in-window
   hold button. The Dictation page uses the internal test field.
5. Under **Shortcuts**, choose **Set global shortcut** or **Change global
   shortcut**. Click the field, press one combination and choose **Save**.
   Use **Test key (without microphone)** to check press and release. Hold the
   combination to dictate and release its main key to finish.
6. With another app focused, dictate and return to PushToDictate to review
   and manually copy the preview. Windows clipboard history may retain copies.
   After session lock or disconnect, re-enable the shortcut.

## Global dictation shortcut

- The initial suggestion is Ctrl+Alt+F9. Existing assignments are restored on
  launch and after a pause. **Default** loads the suggestion into the editor.
  Choose **Save** to apply it. **Cancel** preserves the current binding.
  **Remove** clears both the active key and the stored assignment.
- Use Ctrl or Alt, optionally with Shift, and A–Z, 0–9, Caps Lock, Space, Enter,
  Backspace, Insert, Delete, Home, End, Page Up, Page Down or an arrow.
  F1–F24 except F12 can also be used alone. F13 is suitable for devices
  already configured to send it. Multi-step sequences, Windows-key shortcuts,
  Ctrl+Alt+Delete, Alt+F4 and F12 are not supported.
- For **Alt+Caps Lock**, hold Alt, tap Caps Lock, release both and click
  **Save**. Caps Lock alone remains unavailable. Windows or keyboard software
  may still change the keyboard's lock state. Test on the intended keyboard.
- Windows may reserve other combinations. A failed change keeps the original
  registration. If another application claims the saved key before startup,
  select a different shortcut or use the hold button. The app does not take
  over an existing registration or silently switch to a different key.
- Global shortcuts can override local app commands. Avoid common editing
  shortcuts and Ctrl+Alt combinations used as AltGr on your keyboard layout.
  Use left Alt for Ctrl+Alt shortcuts. Test a real press and release, pause
  and resume, restart and session lock on the target keyboard.

## Optional automatic output

1. Open a new blank Notepad document or open **Paste-test.html** from the
   extracted ZIP in Brave, Chrome or Edge. Use the actual document or web
   input, never the address bar. The local page has no script or network
   access. Under **Text output**, select **Allow Windows direct output**.
2. Select **Prepare paste test** and focus an empty, disposable supported
   text field within 30 seconds. Hold the selected shortcut briefly and
   release its main key. The test uses fixed Unicode text without a microphone.
3. Check that the text appeared exactly once without Enter. Only then
   select **Test passed · Enable automatic paste**. The app restores this
   choice on restart and keeps it when reauthorizing the same adapter.
   Use **Revoke permission** to return to preview.
4. Keep the same field focused throughout recording and transcription.
   Native Edit and RichEdit insertion replaces the selection or inserts at the caret.
   Check the destination manually after an ambiguous timeout. Never retry
   automatically. After a session lock, reauthorize the output if needed.

For a real dictation, click the destination, hold the global shortcut while
speaking and release it without switching windows. The in-app hold button
always uses the internal test field. Check the target before repeating an
unconfirmed write. A pending preview from a previous dictation may still
be visible. Native output checks the resulting caret and scrolls it into
view. Web output checks the resulting value even for initially empty fields.

### If the paste test does not insert text

- If **Prepare paste test** is disabled, verify that the global shortcut
  is bound and that direct output is allowed. Either setup order works.
- Click the document area of a new Notepad tab, wait for focus to settle
  and hold the shortcut briefly. Do not select text or switch windows.
- If Windows cannot confirm focus, identity or password status, the test
  stays unconfirmed. Try the empty field on **Paste-test.html** instead.
  Never confirm unless the test phrase appeared exactly once. Passing in
  one editor does not authorize an unsupported field in another.
- A real Windows 11 Notepad build may expose different accessibility
  metadata from classic Edit controls. The desktop CI checks an isolated
  native Edit child and Chrome/Electron fixtures, not a local Notepad or
  Brave installation.

### Browser and Electron fields

With Windows direct output enabled, place the caret in a plain text input
in Chrome or Electron and dictate. Keep the field, its contents and the
caret unchanged until transcription finishes. The app preserves the text
on both sides and tries to put the caret immediately after the insertion.
Spacing is literal. Selections stay in preview to avoid deleting text.
No extension, remote debugging port or automatic clipboard access is required.

For a populated input, Windows UI Automation must report one collapsed
selection and matching text ranges and field value. The app temporarily
processes that value in memory after checking password status. It keeps
only a digest and offset alongside target identity during dictation. Output
uses one whole-value update and checks the result before repositioning the
caret. Inspect the result if the page reformats or limits the input. Avoid
editing concurrently because Windows provides no atomic conditional write.

Fields with ambiguous ranges, incompatible line endings or more than 65,536
UTF-16 units including the insertion stay in preview. Firefox requires
separate live validation. Address bars, rich editors, custom widgets such as
the VS Code editor and apps lacking required metadata are not supported
targets. Password fields are blocked when identified. Unrecognized or
uncertain fields use preview. Treat web sites as recipients of anything
inserted, including synthetic tests. Never test a login form with real data.
Use **Revoke permission** to stop automatic output on all routes.

## Login and system tray

1. Keep the executable in a stable location. Configure a model and a global shortcut.
2. Open **General → Desktop** and turn on **Start at login**. It is off by default.
3. Enable **Start in background at login** to hide the window on sign-in.
   A missing tray, absent or invalid model, or shortcut conflict keeps the window
   accessible. A failed model load reopens it.
4. Choose **Keep in system tray when minimized** to hide the taskbar window
   when minimizing. This defaults to off. **Keep in system tray when closed**
   is independent and defaults to on.
5. Click the white microphone on a purple background in the notification area (possibly under hidden
   icons) or launch the app again to reopen it. Use the tray menu to quit.

Sign out and back in to verify one instance starts. Verify that a second manual
launch restores the window and that disabling login startup prevents the next
automatic launch. Windows startup settings and administrator policy can block
a registered entry. The checkbox reflects registration, not policy approval.

The app manages only the **PushToDictate** value in
`HKCU\Software\Microsoft\Windows\CurrentVersion\Run`. Disable **Start at login**
before moving or deleting the executable. If the path has changed, restore it
at the original location to turn off registration. Other commands are preserved.

## Verification and rollback

CI exercises the offscreen adapter, a hidden native edit control and the
single-use output policy. On a real Windows desktop use only synthetic text.
Verify two fields in one window, two windows, leaving and returning to the
same field, a password field, a read-only field, a closed target and session
lock during transcription. Check that the clipboard stays unchanged.
On a real Windows desktop verify microphone permissions,
shortcut conflicts and release, pause, lock during recording, resume,
manual Unicode copy, second launch, tray behavior and model paths containing
non-ASCII characters. Record device results before claiming support.

To roll back, turn off **Start at login**, remove the shortcut and quit from the tray.
No service or driver is installed. Preserve user settings and models.
Use a fresh build directory when changing platforms.


## Isolated web fixture

On Windows run `just windows-browser-test 'C:/Program Files/Google/Chrome/Application/chrome.exe'`
or supply the absolute path to a trusted Electron executable named
`electron.exe`. The test opens a temporary profile with accessibility
enabled and a local page. Allow the window to gain focus. It checks empty-field delivery, two consecutive Unicode insertions
in the middle of existing text, the resulting caret, selection rejection
and password protection.
Exit 77 means the foreground fixture was unavailable and supplies no live
evidence. CI reports this explicitly. The Electron runtime is downloaded
only on the Windows runner and checked against a pinned digest.

Separately verify two empty inputs sharing one browser window, an A-B-A
focus change, navigation, a populated field, a read-only input and a field
changed to password during dictation. Confirm that no automatic retry,
submission, clipboard change or overwrite occurs. Verify each target app
in its normal configuration without forced accessibility before release.

## Recording overlay

In **Audio**, use **Test overlay for five seconds** to preview the indicator
without starting the microphone. The recording overlay is enabled by default.
During dictation, the red dot, recent microphone levels and elapsed time appear
at the top center of the active monitor's work area. A transcription indicator
replaces them after release. The overlay never displays dictated text.

To verify a physical setup, focus an editor and start dictation. Check that the
caret stays in place and the meter follows your voice. Repeat on each display
at its normal scaling. Check that cancellation and session lock clear the
indicator. If rendering fails, use the main window or tray until the next launch.
Exclusive full-screen applications may obscure the indicator.

## WordCraft and Unicode typing (experimental)

Automatic paste uses SendInput for eligible canvas windows without a separate
app grant. Existing automatic mode also applies after upgrading. Previous grants
are ignored. Native controls and web fields keep their own validation paths.

1. Open a disposable WordCraft document. If automatic paste is already enabled,
   dictate with the global shortcut. Otherwise allow Windows direct output,
   prepare the paste test and use the shortcut in the document. Confirm the
   test only if the expected text appears exactly once.
2. To block typing, open the editor first. Under **Text output → Exclude apps
   from SendInput**, check the executable and save. Uncheck and save to allow
   it again. A checked app should stay in preview for this route after restart.
3. Switch away and back during a test recording. Expect preview only.

Exclusions match the full executable path case-insensitively. They survive
updates in place and revoking direct output. Recheck after moving an executable.
Only eligible local winit windows appear. The app cannot reliably detect
passwords, selection changes or internal focus moves inside a canvas. Never
dictate into sensitive screens. SendInput can replace a selection. Windows
may redirect queued keys if focus moves or block them across privilege
levels. A request does not confirm delivery. Inspect the document before
repeating it. Line breaks and tabs become spaces. The limit is 4096 UTF-16
units. The clipboard remains untouched.
