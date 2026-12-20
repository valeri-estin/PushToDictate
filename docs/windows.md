# Windows x64 development build

This is an experimental native Qt application. The executable currently
uses DLLs from MSYS2 UCRT64. A standalone installer is still pending.

1. Install [MSYS2](https://www.msys2.org/) and open the **UCRT64** shell as a
   standard user. Run `pacman -Syu`. If asked to restart the shell, reopen
   UCRT64 and repeat the update.
2. Install the same build tools as [Windows CI](../.github/workflows/windows-ci.yml).

   ```bash
   pacman -S --needed git mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,pkgconf,qt6-base,qt6-multimedia,libsamplerate,just}
   ```

3. In a clean checkout run `just check` and then `just dev` from UCRT64.
   The first build fetches pinned whisper.cpp source. No microphone or
   personal recording is needed to run tests.
4. Choose a model explicitly, select a microphone and test the in-window
   hold button. The Dictation page uses the internal test field.
5. Under **Shortcuts**, choose **Set global shortcut**. Test without a
   microphone first. Hold Ctrl+Alt+F9 and release F9 to finish.
   **Remove global shortcut** clears the assignment. If another program owns
   the combination, use the in-window button.
6. With another app focused, dictate and return to PushToDictate to review
   and manually copy the preview. Windows clipboard history may retain copies.
   After session lock or disconnect, re-enable the shortcut.

There is no automatic external insertion, editable-field detection, overlay
or login startup on Windows yet. Avoid dictating sensitive material in
protected fields. This build cannot identify them.

## Verification and rollback

CI exercises the real adapter offscreen and checks that automatic output
is rejected. On a real Windows desktop verify microphone permissions,
shortcut conflicts and release, pause, lock during recording, resume,
manual Unicode copy, second launch, tray behavior and model paths containing
non-ASCII characters. Record device results before claiming support.

To roll back, remove the shortcut and exit the process. No service, registry
startup entry or driver is installed. Preserve user settings and models.
Use a fresh build directory when changing platforms.
