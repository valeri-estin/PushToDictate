PushToDictate for Windows x64 | Portable development build

Extract the entire ZIP into a folder you control. Keep the executable, DLLs,
plugins and qt.conf together. Launch PushToDictate.exe as a standard user.
This build does not require MSYS2 or a separate Qt installation.

Select a speech model in Models. Download one explicitly or import a trusted
local model. Model weights are not included. Choose a microphone in Audio
and configure a global shortcut. Preview is the safe starting mode.

For the paste test, open Paste-test.html in a browser. Click Prepare paste
test in the app, then click the empty field on the page and briefly hold
and release the shortcut. The browser address bar is not a supported field.

A Windows installation with Media Foundation is required for the native
multimedia backend. Windows N editions may need the Media Feature Pack.

Settings, models and optional history stay in the Windows user profile.
This is a portable application folder, not a portable data profile.
Disable Start at login before moving or deleting the folder. Quit from the
tray before replacing it. Extract updates into a fresh folder.

This experimental build is unsigned. Use only a trusted archive and verify
the SHA-256 digest from the corresponding Windows CI run.
See LICENSE.txt and licenses/ for license texts, dependencies and source links.

WordCraft (experimental): Open a blank document. Under Text output, allow
Windows direct output, then Manage Unicode typing for apps. Verify the
editor path, check it and save. Run Prepare paste test in the document
before dictating. Keep the document focused. This grants app-wide access.
Internal password fields and focus changes may be invisible to Windows.
Uncheck the editor and save to revoke access.
