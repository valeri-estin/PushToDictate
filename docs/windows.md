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

## Optional automatic output

1. Under **Text output**, select **Allow Windows direct output**.
2. Select **Prepare paste test** and focus an empty, disposable supported
   text field within 30 seconds. Hold Ctrl+Alt+F9 briefly and
   release F9. The test uses fixed Unicode text without a microphone.
3. Check that the text appeared exactly once without Enter. Only then
   select **Test passed · Enable automatic paste**. The app restores this
   choice on restart. Use **Revoke permission** to return to preview.
4. Keep the same field focused throughout recording and transcription.
   Native Edit and RichEdit insertion replaces the selection or inserts at the caret.
   Check the destination manually after an ambiguous timeout. Never retry
   automatically. After a session lock, reauthorize the output if needed.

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
Use **Revoke permission** to stop automatic output on both routes.

Overlay and login startup remain unavailable.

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

To roll back, remove the shortcut and exit the process. No service, registry
startup entry or driver is installed. Preserve user settings and models.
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
